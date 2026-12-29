// HEM Unleashed sound engine. GPL-3.0-or-later.
// Real readings for the screens. The audio thread writes; one screen thread reads. Nobody waits.
//
// Every reader takes `heardFrame`: the frame coming out of the speaker right now, which is
// Engine::framesOut() minus the delay of the device. That keeps lights and bars on the beat you hear.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace hem::dsp {

class MeterLog {
public:
    static constexpr int kSize = 1024;  // 5 ms each, so about five seconds
    struct Entry {
        std::uint64_t endFrame = 0;
        float peakLeft = 0, peakRight = 0;  // 1 = full scale
        float limiterGain = 1;              // lowest gain, 1 = not limiting
        float compressorDb = 0;             // deepest turn-down, 0 or less
    };
    void clear();
    void add(const Entry& e);                      // audio thread
    std::uint64_t count() const { return count_.load(std::memory_order_acquire); }
    bool read(std::uint64_t index, Entry& e) const;  // false once overwritten

private:
    struct Cell {
        std::atomic<std::uint64_t> endFrame{0};
        std::atomic<float> left{0}, right{0}, limiter{1}, compressor{0};
    };
    std::array<Cell, kSize> cells_;
    std::atomic<std::uint64_t> count_{0};
};

struct MeterReading {
    float peakLeftDb = -120, peakRightDb = -120;
    float limiterDb = 0, compressorDb = 0;  // turn-down right now, 0 or less
    bool limitLight = false;
};

// Call update() from the screen. Levels are the peaks since the last call, with no afterglow.
class MeterReader {
public:
    MeterReader(const MeterLog& log, double sampleRate) : log_(log), rate_(sampleRate) {}
    MeterReading update(std::uint64_t heardFrame);

private:
    const MeterLog& log_;
    double rate_;
    std::uint64_t next_ = 0;
    MeterReading now_;
    // The Limit light: refreshed 10 times a second, held at least 150 ms.
    std::uint64_t lastLimited_ = 0, lastRefresh_ = 0;
    bool everLimited_ = false, refreshed_ = false;
};

// The last second or so of finished sound.
class SoundTap {
public:
    static constexpr int kFrames = 1 << 17;
    SoundTap() : data_(std::make_unique<std::atomic<float>[]>(kFrames * 2)) {}
    void clear();
    void write(const double* stereo, int frames);  // audio thread
    // Fills `stereo` with the `frames` frames that end at endFrame. False if they are not there.
    bool read(std::uint64_t endFrame, float* stereo, int frames) const;

private:
    std::unique_ptr<std::atomic<float>[]> data_;
    std::atomic<std::uint64_t> count_{0};
};

// Spectrum for the picture behind the EQ curve: loudest partial in each bar, in dB, 0 = full-scale sine.
class Spectrum {
public:
    explicit Spectrum(double sampleRate);
    ~Spectrum();
    // Bars are evenly spaced in octaves from lowHz to highHz.
    bool read(const SoundTap& tap, std::uint64_t heardFrame, float* barsDb, int bars, double lowHz = 20, double highHz = 20000);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace hem::dsp
