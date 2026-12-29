// HEM Unleashed sound engine. GPL-3.0-or-later.
//
// Order: preamp, equalizer, bass and treble, compressor, balance and width, reverb, volume, limiter.
//
//   Engine e;
//   e.prepare(48000);            // before sound starts, or while it is stopped
//   e.setSettings(settings);     // any time, from any thread except the audio thread
//   e.process(buffer, frames);   // audio thread: never allocates, locks or waits
//
// With everything off, what goes in comes out bit for bit, later by latencyFrames().
#pragma once
#include <cstdint>
#include <memory>

#include "hem/dsp/meters.h"
#include "hem/dsp/settings.h"

namespace hem::dsp {

class Engine {
public:
    Engine();
    ~Engine();
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    // 8000 to 768000 Hz. Allocates. Do not call while process() may be running.
    void prepare(double sampleRate);
    double sampleRate() const;

    // Out-of-range values are pulled into range. Building an Envelope curve takes a few
    // milliseconds here, on the calling thread. Apps with a busy screen thread should call this elsewhere.
    void setSettings(const Settings& s);
    Settings settings() const;

    // Interleaved left/right, any number of frames, changed in place. 64-bit maths inside.
    void process(float* stereo, int frames) noexcept;
    void process(double* stereo, int frames) noexcept;

    int latencyFrames() const;         // delay added by the engine right now
    std::uint64_t framesOut() const;   // frames processed since prepare()

    const MeterLog& meterLog() const;
    const SoundTap& soundTap() const;  // what leaves the engine, for the spectrum and the visuals

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace hem::dsp
