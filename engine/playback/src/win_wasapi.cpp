// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Windows sound, shared and exclusive, event driven.
#include <initguid.h>
#include <windows.h>
#include <audioclient.h>
#include <avrt.h>
#include <functiondiscoverykeys_devpkey.h>
#include <ksmedia.h>
#include <mmdeviceapi.h>

#include <algorithm>
#include <string>
#include <thread>

#include "outputs.h"

namespace hem::playback {
namespace {

template <class T>
class Com {
public:
    Com() = default;
    ~Com() { reset(); }
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    void reset() {
        if (p_) p_->Release();
        p_ = nullptr;
    }
    T** put() {
        reset();
        return &p_;
    }
    void** voids() { return reinterpret_cast<void**>(put()); }
    T* operator->() const { return p_; }
    T* get() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }

private:
    T* p_ = nullptr;
};
struct ComInit {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~ComInit() {
        if (SUCCEEDED(hr)) CoUninitialize();
    }
};
std::string narrow(const wchar_t* w) {
    if (!w) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(size_t(std::max(n, 1)), 0);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    s.pop_back();
    return s;
}
std::wstring widen(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(size_t(std::max(n, 1)), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    w.pop_back();
    return w;
}
std::string nameOf(IMMDevice* d) {
    Com<IPropertyStore> p;
    std::string s;
    if (FAILED(d->OpenPropertyStore(STGM_READ, p.put()))) return s;
    PROPVARIANT v;
    PropVariantInit(&v);
    if (SUCCEEDED(p->GetValue(PKEY_Device_FriendlyName, &v)) && v.vt == VT_LPWSTR) s = narrow(v.pwszVal);
    PropVariantClear(&v);
    return s;
}
std::string say(const char* what, HRESULT hr) {
    switch (hr) {
        case AUDCLNT_E_DEVICE_IN_USE: return "Another program is using this device by itself";
        case AUDCLNT_E_EXCLUSIVE_MODE_NOT_ALLOWED: return "Windows is set to not allow exclusive use of this device";
        case AUDCLNT_E_UNSUPPORTED_FORMAT: return "The device does not take this sample rate and format";
        case AUDCLNT_E_DEVICE_INVALIDATED: return "The device was unplugged";
        case AUDCLNT_E_SERVICE_NOT_RUNNING: return "The Windows Audio service is not running";
        default: break;
    }
    char b[64];
    std::snprintf(b, sizeof b, " (0x%08lX)", static_cast<unsigned long>(hr));
    return what + std::string(b);
}

WAVEFORMATEXTENSIBLE makeFormat(SampleFormat f, int rate) {
    WAVEFORMATEXTENSIBLE w{};
    auto& x = w.Format;
    x.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    x.nChannels = 2;
    // DSD over PCM: 16 DSD bits ride in each 24-bit sample.
    x.nSamplesPerSec = DWORD(f == SampleFormat::DoP ? rate / 16 : rate);
    x.wBitsPerSample = WORD(bytesPerSample(f) * 8);
    x.nBlockAlign = WORD(x.nChannels * x.wBitsPerSample / 8);
    x.nAvgBytesPerSec = x.nSamplesPerSec * x.nBlockAlign;
    x.cbSize = sizeof w - sizeof x;
    w.Samples.wValidBitsPerSample = WORD(f == SampleFormat::DoP ? 24 : bitsOf(f));
    w.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    w.SubFormat = f == SampleFormat::F32 ? KSDATAFORMAT_SUBTYPE_IEEE_FLOAT : KSDATAFORMAT_SUBTYPE_PCM;
    return w;
}

class Wasapi : public Output {
public:
    explicit Wasapi(bool exclusive) : exclusive_(exclusive) {}
    ~Wasapi() override { close(); }

    Result<OutputInfo> open(const OutputRequest& q) override {
        close();
        ComInit com;
        Com<IMMDeviceEnumerator> all;
        HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), all.voids());
        if (FAILED(hr)) return fail(say("Windows sound is not available", hr));
        hr = q.deviceId.empty() ? all->GetDefaultAudioEndpoint(eRender, eMultimedia, dev_.put())
                                : all->GetDevice(widen(q.deviceId).c_str(), dev_.put());
        if (FAILED(hr)) return fail("No sound device found");
        if (hr = activate(); FAILED(hr)) return fail(say("The sound device can not be opened", hr));
        info_ = {};
        info_.driver = exclusive_ ? Driver::WasapiExclusive : Driver::WasapiShared;
        info_.deviceId = q.deviceId;
        info_.deviceName = nameOf(dev_.get());
        info_.exclusive = exclusive_;
        event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        auto r = exclusive_ ? openExclusive(q) : openShared(q);
        if (!r) {
            const auto e = r.error();
            close();
            return std::unexpected(e);
        }
        UINT32 n = 0;
        if (FAILED(hr = client_->SetEventHandle(event_)) || FAILED(hr = client_->GetBufferSize(&n)) ||
            FAILED(hr = client_->GetService(__uuidof(IAudioRenderClient), render_.voids()))) {
            close();
            return fail(say("The sound device can not be started", hr));
        }
        buffer_ = n;
        client_->GetService(__uuidof(IAudioClock), clock_.voids());
        info_.bufferFrames = int(n);
        info_.buffers = exclusive_ ? 2 : 1;
        info_.maxRenderFrames = int(n);
        return info_;
    }

    bool start(RenderFn fn, void* user) override {
        if (!client_ || thread_.joinable()) return false;
        on_ = true;
        lost_ = false;
        HANDLE up = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        bool ok = false;
        thread_ = std::thread([&, this, fn, user] {
            ComInit com;
            DWORD task = 0;
            HANDLE mm = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
            client_->Reset();
            sent_ = 0;
            ok = pump(fn, user, true) && SUCCEEDED(client_->Start());
            const bool good = ok;
            SetEvent(up);
            while (good && on_) {
                if (WaitForSingleObject(event_, 500) == WAIT_TIMEOUT) {
                    // Nothing for half a second: ask the device if it is still there.
                    UINT32 pad = 0;
                    if (client_->GetCurrentPadding(&pad) == AUDCLNT_E_DEVICE_INVALIDATED) lost_ = true;
                }
                if (!on_ || lost_) break;
                if (!pump(fn, user, false)) {
                    lost_ = true;
                    break;
                }
            }
            client_->Stop();
            if (mm) AvRevertMmThreadCharacteristics(mm);
        });
        WaitForSingleObject(up, INFINITE);
        CloseHandle(up);
        if (!ok) stop();
        return ok;
    }
    void stop() override {
        on_ = false;
        if (event_) SetEvent(event_);
        if (thread_.joinable()) thread_.join();
    }
    void close() override {
        stop();
        clock_.reset();
        render_.reset();
        client_.reset();
        dev_.reset();
        if (event_) CloseHandle(event_);
        event_ = nullptr;
    }
    double latencySec() const override {
        // What we handed over minus what the device says it has played.
        const int64_t sent = sent_.load();
        UINT64 at = 0, hz = 0;
        if (clock_ && sent > 0 && SUCCEEDED(clock_->GetFrequency(&hz)) && hz && SUCCEEDED(clock_->GetPosition(&at, nullptr))) {
            const double d = double(sent) / rate_ - double(at) / double(hz);
            if (d >= 0 && d < 5) return d;
        }
        return double(buffer_) / std::max(1, rate_);
    }

private:
    HRESULT activate() { return dev_->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, client_.voids()); }

    Result<void> openShared(const OutputRequest& q) {
        WAVEFORMATEX* mixPtr = nullptr;
        HRESULT hr = client_->GetMixFormat(&mixPtr);
        if (FAILED(hr)) return fail(say("The sound device can not be opened", hr));
        const int own = int(mixPtr->nSamplesPerSec);
        CoTaskMemFree(mixPtr);
        if (isDsd(q.format)) return fail("DSD needs exclusive mode or ASIO");
        // Windows mixes at one fixed rate; we go to that rate with our own resampler, not theirs.
        rate_ = own;
        auto w = makeFormat(SampleFormat::F32, own);
        const REFERENCE_TIME want = q.bufferMs > 0 ? REFERENCE_TIME(q.bufferMs) * std::max(1, q.bufferCount) * 10000 : 400000;
        hr = client_->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                 AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_NOPERSIST | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                                     AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
                                 want, 0, &w.Format, nullptr);
        if (FAILED(hr)) return fail(say("The sound device can not be opened", hr));
        info_.sampleRate = own;
        info_.format = SampleFormat::F32;
        if (q.sampleRate && q.sampleRate != own) info_.note = "Windows runs this device at its own rate in shared mode";
        return {};
    }

    Result<void> openExclusive(const OutputRequest& q) {
        std::vector<SampleFormat> forms;
        if (q.format == SampleFormat::DoP) forms = {SampleFormat::DoP};
        else if (isDsd(q.format)) return fail("Raw DSD needs ASIO; here use DSD over PCM");
        else {
            forms = {q.format};
            for (auto f : {SampleFormat::S32, SampleFormat::S24in32, SampleFormat::S24, SampleFormat::S16})
                if (f != q.format) forms.push_back(f);
        }
        std::vector<int> rates;
        if (q.sampleRate) rates.push_back(q.sampleRate);
        if (!q.exactRate) {
            // Same family first (44.1 with 88.2, 48 with 96), so that conversion stays clean.
            const bool cd = q.sampleRate && q.sampleRate % 11025 == 0;
            const std::vector<int> a = {44100, 88200, 176400, 352800}, b = {48000, 96000, 192000, 384000};
            for (const auto* l : {cd ? &a : &b, cd ? &b : &a}) {
                for (int r : *l)
                    if (r >= q.sampleRate) rates.push_back(r);
                for (auto i = l->rbegin(); i != l->rend(); ++i)
                    if (*i < q.sampleRate) rates.push_back(*i);
            }
        }
        for (int r : rates)
            for (auto f : forms) {
                const auto w = makeFormat(f, r);
                if (client_->IsFormatSupported(AUDCLNT_SHAREMODE_EXCLUSIVE, &w.Format, nullptr) != S_OK) continue;
                return startExclusive(q, f, r);
            }
        return fail("The device does not take this sample rate and format in exclusive mode");
    }
    Result<void> startExclusive(const OutputRequest& q, SampleFormat f, int r) {
        const auto w = makeFormat(f, r);
        rate_ = int(w.Format.nSamplesPerSec);
        REFERENCE_TIME normal = 0, least = 0;
        client_->GetDevicePeriod(&normal, &least);
        REFERENCE_TIME period = q.bufferMs > 0 ? std::max<REFERENCE_TIME>(least, REFERENCE_TIME(q.bufferMs) * 10000) : std::max<REFERENCE_TIME>(normal, 100000);
        HRESULT hr = client_->Initialize(AUDCLNT_SHAREMODE_EXCLUSIVE, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_NOPERSIST, period,
                                         period, &w.Format, nullptr);
        if (hr == AUDCLNT_E_BUFFER_SIZE_NOT_ALIGNED) {
            UINT32 n = 0;
            client_->GetBufferSize(&n);
            period = REFERENCE_TIME(10000.0 * 1000 / rate_ * n + 0.5);
            if (hr = activate(); SUCCEEDED(hr))
                hr = client_->Initialize(AUDCLNT_SHAREMODE_EXCLUSIVE, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_NOPERSIST, period,
                                         period, &w.Format, nullptr);
        }
        if (FAILED(hr)) return fail(say("The device can not be opened in exclusive mode", hr));
        info_.sampleRate = r;
        info_.format = f;
        if (q.sampleRate && r != q.sampleRate) info_.note = "The device does not take the asked rate; using the nearest good one";
        return {};
    }

    bool pump(RenderFn fn, void* user, bool first) noexcept {
        UINT32 n = buffer_;
        if (!exclusive_) {
            UINT32 pad = 0;
            if (!first && FAILED(client_->GetCurrentPadding(&pad))) return false;
            n = buffer_ - std::min(pad, buffer_);
            if (!n) return true;
        }
        BYTE* p = nullptr;
        const HRESULT hr = render_->GetBuffer(n, &p);
        if (hr == AUDCLNT_E_BUFFER_TOO_LARGE) return true;  // woken early
        if (FAILED(hr)) return false;
        fn(user, p, int(n));
        sent_.fetch_add(n);
        return SUCCEEDED(render_->ReleaseBuffer(n, 0));
    }

    const bool exclusive_;
    Com<IMMDevice> dev_;
    Com<IAudioClient> client_;
    Com<IAudioRenderClient> render_;
    Com<IAudioClock> clock_;
    HANDLE event_ = nullptr;
    UINT32 buffer_ = 0;
    int rate_ = 48000;
    OutputInfo info_;
    std::atomic<bool> on_{false};
    std::atomic<int64_t> sent_{0};
    std::thread thread_;
};
}  // namespace

std::unique_ptr<Output> makeWasapi(bool exclusive) { return std::make_unique<Wasapi>(exclusive); }

std::vector<DeviceInfo> listWasapi(Driver d) {
    std::vector<DeviceInfo> v;
    ComInit com;
    Com<IMMDeviceEnumerator> all;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), all.voids()))) return v;
    std::string first;
    Com<IMMDevice> def;
    LPWSTR id = nullptr;
    if (SUCCEEDED(all->GetDefaultAudioEndpoint(eRender, eMultimedia, def.put())) && SUCCEEDED(def->GetId(&id))) {
        first = narrow(id);
        CoTaskMemFree(id);
    }
    Com<IMMDeviceCollection> list;
    UINT n = 0;
    if (FAILED(all->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, list.put())) || FAILED(list->GetCount(&n))) return v;
    for (UINT i = 0; i < n; ++i) {
        Com<IMMDevice> one;
        if (FAILED(list->Item(i, one.put())) || FAILED(one->GetId(&id))) continue;
        DeviceInfo x{d, narrow(id), nameOf(one.get()), false};
        CoTaskMemFree(id);
        x.isDefault = x.id == first;
        v.push_back(std::move(x));
    }
    return v;
}

}  // namespace hem::playback
