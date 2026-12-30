// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Sound devices.
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "renderer.h"
#include "types.h"

namespace hem::playback {

enum class Driver {
    Auto,
    WasapiShared, WasapiExclusive, Asio,  // Windows
    AAudio, OpenSLES,                     // Android
    Usb,                                  // straight to a USB DAC, see usb_dac.h
    Silent,                               // no device: keeps time, makes no sound
    Capture                               // tests and file rendering
};
const char* name(Driver);

struct OutputRequest {
    Driver driver = Driver::Auto;
    std::string deviceId;       // empty = system default
    int sampleRate = 48000;     // DSD: the DSD rate
    SampleFormat format = SampleFormat::F32;
    bool straight = false;      // ask the system for its straight way to a USB device, when it has one
    bool exactRate = false;     // fail instead of picking the nearest the device allows
    bool fixedLevel = false;    // nothing may change the sound, so nothing can turn it down either
    bool fullLevelOk = false;   // and the listener is fine with that
    int bufferMs = 0;           // 0 = the driver's normal size
    int bufferCount = 2;
    void* window = nullptr;     // ASIO drivers want a window handle
};
struct OutputInfo {
    Driver driver = Driver::Silent;
    std::string deviceId, deviceName, note;
    int sampleRate = 0;         // what the device really runs at
    SampleFormat format = SampleFormat::F32;
    int bufferFrames = 0;       // per buffer
    int buffers = 0;
    int maxRenderFrames = 0;    // the most frames asked for in one go
    bool exclusive = false, lowLatency = false;
};
using RenderFn = void (*)(void* user, void* out, int frames) noexcept;

class Output {
public:
    virtual ~Output() = default;
    virtual Result<OutputInfo> open(const OutputRequest&) = 0;  // stopped
    virtual bool start(RenderFn, void* user) = 0;
    virtual void stop() = 0;        // the callback never runs again after this returns
    virtual void close() = 0;
    virtual double latencySec() const = 0;  // from render() to the ear, as far as the system tells
    virtual bool lost() const { return lost_.load(); }  // unplugged or taken away

protected:
    std::atomic<bool> lost_{false};
};

struct DeviceInfo {
    Driver driver = Driver::Auto;
    std::string id, name;
    bool isDefault = false;
};
std::vector<Driver> availableDrivers();
std::vector<DeviceInfo> listDevices(Driver);
std::unique_ptr<Output> makeOutput(Driver);

#ifdef __ANDROID__
// The number other apps (a separate equalizer) find our sound by. Used from the next open on, Android 9 and newer.
// Never put on sound that has to arrive untouched. 0 = none.
void setPhoneSession(int id);
int phoneSession();  // what the open output really carries, 0 = none
#endif

// Gathers what would have gone to the device. Runs as fast as the engine can feed it.
class CaptureOutput : public Output {
public:
    using Sink = std::function<void(const void* data, int frames)>;
    // Return true from `ready` when it is fine to take `frames` more.
    CaptureOutput(Sink sink, std::function<bool(int frames)> ready, int block = 256);
    ~CaptureOutput() override;
    Result<OutputInfo> open(const OutputRequest&) override;
    bool start(RenderFn, void*) override;
    void stop() override;
    void close() override { stop(); }
    double latencySec() const override { return 0; }

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

}  // namespace hem::playback
