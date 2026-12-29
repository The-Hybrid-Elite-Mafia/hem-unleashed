// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// ASIO, under the GPLv3 choice of Steinberg's license. The SDK is fetched at build time.
// Drivers expect one steady thread with a message loop, so every call goes through ours.
#include <windows.h>
#include <objbase.h>

#include <iasiodrv.h>

#include <algorithm>
#include <cstring>
#include <functional>
#include <future>
#include <thread>

#include "outputs.h"
#include "win_asio.h"

namespace hem::playback {
IUnknown* (*asioStandIn)() = nullptr;

namespace {
std::string text(HKEY k, const wchar_t* name) {
    wchar_t b[512]{};
    DWORD n = sizeof b - 2;
    if (RegGetValueW(k, nullptr, name, RRF_RT_REG_SZ, nullptr, b, &n) != ERROR_SUCCESS) return {};
    std::string s(size_t(WideCharToMultiByte(CP_UTF8, 0, b, -1, nullptr, 0, nullptr, nullptr)), 0);
    WideCharToMultiByte(CP_UTF8, 0, b, -1, s.data(), int(s.size()), nullptr, nullptr);
    s.resize(std::strlen(s.c_str()));
    return s;
}

class HomeThread {
public:
    HomeThread() {
        std::promise<void> up;
        t_ = std::thread([&] {
            const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            MSG m;
            PeekMessageW(&m, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
            id_ = GetCurrentThreadId();
            up.set_value();
            while (GetMessageW(&m, nullptr, 0, 0) > 0) {
                if (m.message == WM_APP && !m.hwnd) (*reinterpret_cast<std::function<void()>*>(m.lParam))();
                else {
                    TranslateMessage(&m);
                    DispatchMessageW(&m);
                }
            }
            if (SUCCEEDED(hr)) CoUninitialize();
        });
        up.get_future().wait();
    }
    ~HomeThread() {
        PostThreadMessageW(id_, WM_QUIT, 0, 0);
        t_.join();
    }
    template <class F>
    auto call(F f) {
        using R = decltype(f());
        std::promise<R> p;
        std::function<void()> g = [&] {
            if constexpr (std::is_void_v<R>) f(), p.set_value();
            else p.set_value(f());
        };
        PostThreadMessageW(id_, WM_APP, 0, reinterpret_cast<LPARAM>(&g));
        return p.get_future().get();
    }

private:
    std::thread t_;
    DWORD id_ = 0;
};

class Asio : public Output {
public:
    ~Asio() override { close(); }

    Result<OutputInfo> open(const OutputRequest& q) override {
        close();
        if (active_.load()) return fail("ASIO is already in use here");
        auto r = home_.call([&] { return openHere(q); });
        if (!r) close();
        return r;
    }
    bool start(RenderFn fn, void* user) override {
        if (!drv_ || running_) return false;
        fn_ = fn;
        user_ = user;
        lost_ = false;
        gate_ = true;
        running_ = home_.call([&] {
            // Two buffers are played before our first callback is heard: start them silent.
            for (auto& b : bufs_)
                for (void* p : b.buffers) std::memset(p, dsd_ ? 0x69 : 0, planeBytes_);
            return drv_->start() == ASE_OK;
        });
        if (!running_) gate_ = false;
        return running_;
    }
    void stop() override {
        if (!running_) return;
        gate_ = false;
        home_.call([&] { drv_->stop(); });
        // stop() returns with callbacks finished in good drivers; wait for the rest.
        while (inside_.load()) Sleep(1);
        running_ = false;
    }
    void close() override {
        stop();
        home_.call([&] {
            if (!drv_) return;
            if (made_) drv_->disposeBuffers();
            made_ = false;
            drv_->Release();
            drv_ = nullptr;
        });
        Asio* me = this;
        active_.compare_exchange_strong(me, nullptr);
    }
    double latencySec() const override { return latency_; }

private:
    Result<OutputInfo> openHere(const OutputRequest& q) {
        std::string id = q.deviceId;
        if (asioStandIn) drv_ = static_cast<IASIO*>(asioStandIn());
        else {
            if (id.empty()) {
                const auto all = listAsio();
                if (all.empty()) return fail("No ASIO driver is installed");
                id = all.front().id;
            }
            CLSID c;
            std::wstring w(id.begin(), id.end());
            if (FAILED(CLSIDFromString(w.c_str(), &c)) || FAILED(CoCreateInstance(c, nullptr, CLSCTX_INPROC_SERVER, c, reinterpret_cast<void**>(&drv_))) || !drv_)
                return fail("This ASIO driver can not be loaded");
        }
        auto trouble = [&](const char* what) {
            char b[256]{};
            drv_->getErrorMessage(b);
            return fail(std::string(what) + (b[0] ? std::string(": ") + b : std::string()));
        };
        if (!drv_->init(q.window ? q.window : GetDesktopWindow())) return trouble("The ASIO driver did not start");
        dsd_ = isDsd(q.format) && q.format != SampleFormat::DoP;
        ASIOIoFormat io{};
        io.FormatType = dsd_ ? kASIODSDFormat : kASIOPCMFormat;
        const auto set = drv_->future(kAsioSetIoFormat, &io);
        if (dsd_ && set != ASE_SUCCESS) return fail("This ASIO device does not take DSD");
        const int asked = q.format == SampleFormat::DoP ? q.sampleRate / 16 : q.sampleRate;
        ASIOSampleRate now = 0;
        drv_->getSampleRate(&now);
        int rate = 0;
        std::vector<int> tries;
        if (asked) tries.push_back(asked);
        if (!q.exactRate) {
            if (!asked && now > 0) tries.push_back(int(now));
            const bool cd = asked % 11025 == 0 && asked;
            for (int r : cd ? std::vector{44100, 88200, 176400, 352800, 48000, 96000, 192000} : std::vector{48000, 96000, 192000, 384000, 44100, 88200, 176400})
                if (r >= asked) tries.push_back(r);
            tries.insert(tries.end(), {192000, 96000, 48000, 44100});
        }
        for (int r : tries)
            if (drv_->canSampleRate(r) == ASE_OK && drv_->setSampleRate(r) == ASE_OK) {
                rate = r;
                break;
            }
        if (!rate) return fail("This ASIO device does not take this sample rate");
        ASIOInt32 in = 0, outs = 0;
        if (drv_->getChannels(&in, &outs) != ASE_OK || outs < 1) return fail("This ASIO device has no outputs");
        channels_ = std::min<int>(outs, 2);
        ASIOChannelInfo ci{};
        ci.channel = 0;
        ci.isInput = ASIOFalse;
        if (drv_->getChannelInfo(&ci) != ASE_OK) return trouble("The ASIO driver gave no channel details");
        type_ = ci.type;
        SampleFormat f;
        switch (type_) {
            case ASIOSTInt16LSB: f = SampleFormat::S16; break;
            case ASIOSTInt24LSB: f = SampleFormat::S24; break;
            case ASIOSTInt32LSB: f = SampleFormat::S32; break;
            case ASIOSTInt32LSB16:
            case ASIOSTInt32LSB18:
            case ASIOSTInt32LSB20: f = SampleFormat::S32; break;
            case ASIOSTInt32LSB24: f = SampleFormat::S24in32; break;
            case ASIOSTFloat32LSB:
            case ASIOSTFloat64LSB: f = SampleFormat::F32; break;
            case ASIOSTDSDInt8LSB1: f = SampleFormat::DsdLsb8; break;
            case ASIOSTDSDInt8MSB1: f = SampleFormat::DsdMsb8; break;
            default: return fail("This ASIO device uses a number format we do not know");
        }
        if (q.format == SampleFormat::DoP) {
            if (type_ != ASIOSTInt32LSB && type_ != ASIOSTInt32LSB24 && type_ != ASIOSTInt24LSB) return fail("DSD over PCM needs a 24 or 32 bit ASIO device");
            f = SampleFormat::DoP;
        }
        dop_ = q.format == SampleFormat::DoP;
        if (dsd_ != (type_ == ASIOSTDSDInt8LSB1 || type_ == ASIOSTDSDInt8MSB1)) return fail("This ASIO device mixed up its formats");
        flip_ = dsd_ && f != q.format;
        ASIOInt32 lo = 0, hi = 0, best = 0, step = 0;
        if (drv_->getBufferSize(&lo, &hi, &best, &step) != ASE_OK) return trouble("The ASIO driver gave no buffer size");
        int size = best;
        if (q.bufferMs > 0 && lo > 0 && hi > lo) {
            const int want = std::clamp<int>(int(int64_t(rate) * q.bufferMs / 1000), lo, hi);
            if (step < 0) {
                size = lo;
                while (size < want && size * 2 <= hi) size *= 2;
            } else size = step > 0 ? lo + (want - lo) / step * step : best;
        }
        if (size <= 0 || (dsd_ && size % 16)) return fail("The ASIO driver asked for a buffer size we can not use");
        for (int c = 0; c < 2; ++c) {
            bufs_[c] = {};
            bufs_[c].isInput = ASIOFalse;
            bufs_[c].channelNum = c;
        }
        frames_ = dsd_ ? size / 16 : size;
        const int one = dsd_ ? 0 : type_ == ASIOSTInt16LSB ? 2 : type_ == ASIOSTInt24LSB ? 3 : type_ == ASIOSTFloat64LSB ? 8 : 4;
        planeBytes_ = dsd_ ? size_t(size / 8) : size_t(size * one);
        scratch_.assign(size_t(frames_) * 8, 0);
        active_ = this;
        static ASIOCallbacks cb{&Asio::onSwitch, &Asio::onRate, &Asio::onMessage, &Asio::onSwitchTime};
        if (drv_->createBuffers(bufs_, channels_, size, &cb) != ASE_OK) return trouble("The ASIO driver could not make its buffers");
        made_ = true;
        ready_ = drv_->outputReady() == ASE_OK;
        ASIOInt32 li = 0, lo2 = 0;
        drv_->getLatencies(&li, &lo2);
        latency_ = double(lo2 > 0 ? lo2 : size * 2) / rate;
        char name[64]{};
        drv_->getDriverName(name);
        OutputInfo i;
        i.driver = Driver::Asio;
        i.deviceId = id;
        i.deviceName = name;
        i.exclusive = i.lowLatency = true;
        i.sampleRate = q.format == SampleFormat::DoP ? rate * 16 : rate;
        // DSD either way round is fine for us; report what was asked and turn the bits here.
        i.format = dsd_ ? q.format : f;
        i.bufferFrames = i.maxRenderFrames = frames_;
        i.buffers = 2;
        if (q.sampleRate && i.sampleRate != q.sampleRate) i.note = "The device does not take the asked rate; using the nearest good one";
        return i;
    }

    void deliver(int half) noexcept {
        inside_.fetch_add(1);
        if (gate_ && half >= 0 && half < 2) {
            fn_(user_, scratch_.data(), frames_);
            for (int c = 0; c < channels_; ++c) spread(c, static_cast<uint8_t*>(bufs_[c].buffers[half]));
            if (ready_) drv_->outputReady();
        }
        inside_.fetch_sub(1);
    }
    // From side-by-side samples to the one-channel-per-buffer form ASIO uses.
    void spread(int c, uint8_t* to) noexcept {
        const uint8_t* s = scratch_.data();
        const auto cc = size_t(c);
        const auto n = size_t(frames_);
        auto word = [&](size_t i) {
            int32_t v;
            std::memcpy(&v, s + (i * 2 + cc) * 4, 4);
            return v;
        };
        auto put = [&](size_t i, int32_t v) { std::memcpy(to + i * 4, &v, 4); };
        switch (type_) {
            case ASIOSTInt16LSB:
                for (size_t i = 0; i < n; ++i) std::memcpy(to + i * 2, s + (i * 2 + cc) * 2, 2);
                break;
            case ASIOSTInt24LSB:
                if (dop_)
                    for (size_t i = 0; i < n; ++i) std::memcpy(to + i * 3, s + (i * 2 + cc) * 4 + 1, 3);
                else
                    for (size_t i = 0; i < n; ++i) std::memcpy(to + i * 3, s + (i * 2 + cc) * 3, 3);
                break;
            case ASIOSTInt32LSB16:
                for (size_t i = 0; i < n; ++i) put(i, word(i) >> 16);
                break;
            case ASIOSTInt32LSB18:
                for (size_t i = 0; i < n; ++i) put(i, word(i) >> 14);
                break;
            case ASIOSTInt32LSB20:
                for (size_t i = 0; i < n; ++i) put(i, word(i) >> 12);
                break;
            case ASIOSTInt32LSB24:
                for (size_t i = 0; i < n; ++i) put(i, word(i) >> 8);
                break;
            case ASIOSTFloat64LSB:
                for (size_t i = 0; i < n; ++i) {
                    float f;
                    std::memcpy(&f, s + (i * 2 + cc) * 4, 4);
                    const double d = f;
                    std::memcpy(to + i * 8, &d, 8);
                }
                break;
            case ASIOSTDSDInt8LSB1:
            case ASIOSTDSDInt8MSB1:
                for (size_t i = 0; i < n * 2; ++i) {
                    uint8_t b = s[i * 2 + cc];
                    if (flip_) {
                        b = uint8_t((b & 0xF0) >> 4 | (b & 0x0F) << 4);
                        b = uint8_t((b & 0xCC) >> 2 | (b & 0x33) << 2);
                        b = uint8_t((b & 0xAA) >> 1 | (b & 0x55) << 1);
                    }
                    to[i] = b;
                }
                break;
            default:
                for (size_t i = 0; i < n; ++i) put(i, word(i));
        }
    }

    static void onSwitch(ASIOInt32 half, ASIOBool) {
        if (auto* a = active_.load()) a->deliver(int(half));
    }
    static ASIOTime* onSwitchTime(ASIOTime* t, ASIOInt32 half, ASIOBool) {
        onSwitch(half, ASIOTrue);
        return t;
    }
    static void onRate(ASIOSampleRate) {}
    static ASIOInt32 onMessage(ASIOInt32 what, ASIOInt32 value, void*, double*) {
        switch (what) {
            case kAsioSelectorSupported: return value == kAsioResetRequest || value == kAsioEngineVersion || value == kAsioSupportsTimeInfo;
            case kAsioEngineVersion: return 2;
            case kAsioSupportsTimeInfo: return 1;
            case kAsioResetRequest:
                // The driver's own settings were changed, or it was unplugged: start over.
                if (auto* a = active_.load()) a->lost_ = true;
                return 1;
            default: return 0;
        }
    }

    static std::atomic<Asio*> active_;
    HomeThread home_;
    IASIO* drv_ = nullptr;
    ASIOBufferInfo bufs_[2]{};
    ASIOSampleType type_ = ASIOSTInt32LSB;
    RenderFn fn_ = nullptr;
    void* user_ = nullptr;
    std::vector<uint8_t> scratch_;
    size_t planeBytes_ = 0;
    int channels_ = 2, frames_ = 0;
    double latency_ = 0;
    bool dsd_ = false, dop_ = false, flip_ = false, made_ = false, ready_ = false, running_ = false;
    std::atomic<bool> gate_{false};
    std::atomic<int> inside_{0};
};
std::atomic<Asio*> Asio::active_{nullptr};
}  // namespace

std::unique_ptr<Output> makeAsio() { return std::make_unique<Asio>(); }

std::vector<DeviceInfo> listAsio() {
    std::vector<DeviceInfo> v;
    HKEY root = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\ASIO", 0, KEY_READ, &root) != ERROR_SUCCESS) return v;
    wchar_t sub[256];
    for (DWORD i = 0;; ++i) {
        DWORD n = 256;
        if (RegEnumKeyExW(root, i, sub, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        HKEY k = nullptr;
        if (RegOpenKeyExW(root, sub, 0, KEY_READ, &k) != ERROR_SUCCESS) continue;
        DeviceInfo d{Driver::Asio, text(k, L"CLSID"), text(k, L"Description"), v.empty()};
        if (d.name.empty())
            for (const wchar_t* p = sub; *p; ++p) d.name += *p < 128 ? char(*p) : '?';
        if (!d.id.empty()) v.push_back(std::move(d));
        RegCloseKey(k);
    }
    RegCloseKey(root);
    return v;
}

}  // namespace hem::playback
