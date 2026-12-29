// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/playback/output.h"

#include <algorithm>
#include <chrono>
#include <thread>

#include "outputs.h"

namespace hem::playback {

const char* name(Driver d) {
    switch (d) {
        case Driver::Auto: return "Automatic";
        case Driver::WasapiShared: return "WASAPI shared";
        case Driver::WasapiExclusive: return "WASAPI exclusive";
        case Driver::Asio: return "ASIO";
        case Driver::AAudio: return "AAudio";
        case Driver::OpenSLES: return "OpenSL ES";
        case Driver::Usb: return "Straight to the USB DAC";
        case Driver::Silent: return "Silent";
        case Driver::Capture: return "File";
    }
    return "";
}

namespace {
// Keeps time like a real device, but plays into nothing.
class SilentOutput : public Output {
public:
    ~SilentOutput() override { stop(); }
    Result<OutputInfo> open(const OutputRequest& q) override {
        i_ = {};
        i_.deviceName = "No device";
        i_.sampleRate = q.sampleRate ? q.sampleRate : 48000;
        i_.format = q.format;
        rate_ = isDsd(q.format) ? i_.sampleRate / 16 : i_.sampleRate;
        i_.bufferFrames = i_.maxRenderFrames = std::max(64, rate_ / 100);
        i_.buffers = 1;
        return i_;
    }
    bool start(RenderFn fn, void* user) override {
        stop();
        on_ = true;
        t_ = std::thread([this, fn, user] {
            std::vector<uint8_t> b(size_t(i_.bufferFrames) * 2 * size_t(bytesPerSample(i_.format)));
            auto next = std::chrono::steady_clock::now();
            while (on_) {
                fn(user, b.data(), i_.bufferFrames);
                next += std::chrono::nanoseconds(int64_t(1e9 * i_.bufferFrames / rate_));
                std::this_thread::sleep_until(next);
            }
        });
        return true;
    }
    void stop() override {
        on_ = false;
        if (t_.joinable()) t_.join();
    }
    void close() override { stop(); }
    double latencySec() const override { return double(i_.bufferFrames) / std::max(1, rate_); }

private:
    OutputInfo i_;
    int rate_ = 48000;
    std::atomic<bool> on_{false};
    std::thread t_;
};
}  // namespace

struct CaptureOutput::Impl {
    Sink sink;
    std::function<bool(int)> ready;
    int block;
    OutputInfo info;
    std::atomic<bool> on{false};
    std::thread t;
};
CaptureOutput::CaptureOutput(Sink s, std::function<bool(int)> r, int block)
    : p_(new Impl{std::move(s), std::move(r), block, {}, {}, {}}) {}
CaptureOutput::~CaptureOutput() { stop(); }
Result<OutputInfo> CaptureOutput::open(const OutputRequest& q) {
    p_->info = {};
    p_->info.driver = Driver::Capture;
    p_->info.deviceName = "File";
    p_->info.sampleRate = q.sampleRate ? q.sampleRate : 48000;
    p_->info.format = q.format;
    p_->info.bufferFrames = p_->info.maxRenderFrames = p_->block;
    p_->info.buffers = 1;
    p_->info.exclusive = true;
    return p_->info;
}
bool CaptureOutput::start(RenderFn fn, void* user) {
    stop();
    p_->on = true;
    p_->t = std::thread([p = p_.get(), fn, user] {
        std::vector<uint8_t> b(size_t(p->block) * 2 * size_t(bytesPerSample(p->info.format)));
        while (p->on) {
            if (p->ready && !p->ready(p->block)) {
                std::this_thread::sleep_for(std::chrono::microseconds(200));
                continue;
            }
            fn(user, b.data(), p->block);
            p->sink(b.data(), p->block);
        }
    });
    return true;
}
void CaptureOutput::stop() {
    p_->on = false;
    if (p_->t.joinable()) p_->t.join();
}

std::vector<Driver> availableDrivers() {
    std::vector<Driver> v;
#if defined(_WIN32)
    v = {Driver::WasapiShared, Driver::WasapiExclusive};
#ifdef HEM_ASIO
    v.push_back(Driver::Asio);
#endif
#elif defined(__ANDROID__)
    v = {Driver::AAudio, Driver::OpenSLES};
#endif
    v.push_back(Driver::Silent);
    return v;
}

std::vector<DeviceInfo> listDevices(Driver d) {
#if defined(_WIN32)
    if (d == Driver::Auto || d == Driver::WasapiShared || d == Driver::WasapiExclusive) return listWasapi(d);
#ifdef HEM_ASIO
    if (d == Driver::Asio) return listAsio();
#endif
#endif
    // Android names its devices through its own Java interface; the app passes their numbers in.
    return {{d, "", "System default", true}};
}

std::unique_ptr<Output> makeOutput(Driver d) {
    switch (d) {
#if defined(_WIN32)
        case Driver::Auto:
        case Driver::WasapiShared: return makeWasapi(false);
        case Driver::WasapiExclusive: return makeWasapi(true);
#ifdef HEM_ASIO
        case Driver::Asio: return makeAsio();
#endif
#elif defined(__ANDROID__)
        case Driver::Auto:
        case Driver::AAudio: return makeAAudio();
        case Driver::OpenSLES: return makeOpenSl();
#else
        case Driver::Auto:
#endif
        case Driver::Silent: return std::make_unique<SilentOutput>();
        default: return nullptr;
    }
}

}  // namespace hem::playback
