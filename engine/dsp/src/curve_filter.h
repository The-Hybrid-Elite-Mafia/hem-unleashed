// HEM Unleashed sound engine. GPL-3.0-or-later.
#pragma once
#include <atomic>
#include <memory>
#include <vector>

#include "fft.h"
#include "hem/dsp/settings.h"

namespace hem::dsp {

// Plays any drawn curve, for the Envelope modes. The curve is turned into a filter on the
// caller's thread; the audio thread picks it up without waiting and glides over to it.
class CurveFilter {
public:
    void prepare(double sampleRate);

    // Control side. One caller at a time.
    void build(const Settings& s);

    // Audio side.
    void reset();                    // start from silence
    void process(double* x, int n);  // interleaved stereo, any n
    int latency() const { return block_; }

private:
    // Left and right travel together as one complex signal. `same` filters both alike,
    // `diff` holds what sets them apart.
    struct Kernel {
        std::vector<Cplx> same, diff;
        int parts = 0;
        bool split = false;
        std::atomic<bool> busy{false};
    };
    void runBlock();
    void convolve(const Kernel& k, std::vector<Cplx>& out);
    std::vector<double> impulse(const Settings& s, Side ear, int taps, int gridSize, bool fine) const;

    double rate_ = 48000;
    int block_ = 256;
    int maxParts_ = 0;
    std::unique_ptr<Fft> fft_;
    Kernel kernels_[4];
    std::atomic<Kernel*> pending_{nullptr};
    Kernel* current_ = nullptr;
    std::vector<Cplx> input_, history_, work_, workNew_, output_;
    int fill_ = 0, head_ = 0, filled_ = 0;
};

}  // namespace hem::dsp
