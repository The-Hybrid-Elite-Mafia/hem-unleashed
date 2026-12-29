// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Everything that happens on the audio thread, in one place: take queued sound, run the
// equalizer, fades, volume, look-back copy, then the device's number format.
// Rules: no allocating, no locks, no waiting, no files.
#include <atomic>
#include <memory>
#include <vector>

#include "dither.h"
#include "dsd.h"
#include "queue.h"
#include "types.h"

namespace hem::playback {

// The equalizer engine plugs in here. process() runs on the audio thread.
class Processor {
public:
    virtual ~Processor() = default;
    virtual void prepare(double sampleRate, int maxFrames) = 0;  // sound is stopped
    virtual void reset() noexcept {}
    virtual void process(double* left, double* right, int frames) noexcept = 0;
    virtual int latencyFrames() const noexcept { return 0; }
};

struct RenderSetup {
    int engineRate = 48000;               // rate of the queue
    SampleFormat format = SampleFormat::F32;
    Dither dither = Dither::None;
    bool wordsAreDsd = false;             // the queue already holds DSD words
    int remasterDsdRate = 0;              // above 0: turn the sound into DSD at this rate
    bool untouched = false;               // perfect mode: no equalizer, no volume, no fades
    bool precision64 = true;              // off: round to 32-bit float before the equalizer
};

class Renderer {
public:
    static constexpr int kMaxBlock = 1024;

    // Only while the device is stopped.
    bool prepare(const RenderSetup&, std::shared_ptr<SoundQueue>, std::shared_ptr<Processor>);

    // Audio thread. `frames` counts device frames (DSD: 16 bits per channel each).
    void render(void* out, int frames) noexcept;

    // Any thread
    void setVolume(float linear) { volume_.store(linear); }
    void setDuck(float linear) { duck_.store(linear); }
    void setPlaying(bool on, int fadeFrames) {
        fadeFrames_.store(fadeFrames < 1 ? 1 : fadeFrames);
        playing_.store(on);
    }
    bool silent() const { return silent_.load(); }           // paused and fully faded out
    void setEnding(bool e) { ending_.store(e); }             // running dry is expected
    int64_t underruns() const { return underruns_.load(); }
    int deviceFramesPerFrame() const { return ratio_; }
    const SoundTap& tap() const { return tap_; }

private:
    void block(uint8_t* out, int frames) noexcept;
    RenderSetup s_;
    std::shared_ptr<SoundQueue> queue_;
    std::shared_ptr<Processor> proc_;
    Quantizer quant_;
    DsdPacker packer_;
    DsdRemaster remaster_;
    SoundTap tap_;
    std::vector<double> l_, r_, wl_, wr_;
    int ratio_ = 1, wordsLeft_ = 0, wordsAt_ = 0;
    double gain_ = 0, vol_ = 1;
    bool started_ = false;
    std::atomic<float> volume_{1}, duck_{1};
    std::atomic<bool> playing_{false}, silent_{true}, ending_{false};
    std::atomic<int> fadeFrames_{1};
    std::atomic<int64_t> underruns_{0};
};

}  // namespace hem::playback
