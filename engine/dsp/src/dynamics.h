// HEM Unleashed sound engine. GPL-3.0-or-later.
#pragma once
#include <vector>

#include "hem/dsp/filters.h"
#include "smooth.h"

namespace hem::dsp {

// Compressor linked across both sides. Acts below the chosen frequency; the rest passes untouched.
class Compressor {
public:
    void prepare(double sampleRate);
    void set(const Settings& s);
    void settle() { in_.snap(in_.target() > 0); }  // skip the fade-in: sound has not started yet
    void tick();
    void process(double* x, int n);  // n <= kTick
    double takeReductionDb() { const double r = deepest_; deepest_ = 0; return r; }

private:
    double curve(double levelDb) const;  // dB of turn-down, 0 or less
    double rate_ = 48000;
    Fade in_, split_;
    Smooth threshold_, slope_, knee_, makeupDb_, freq_;  // slope = 1 - 1/ratio, freq in octaves
    double makeup_ = 1, attack_ = 0, release_ = 0, held_ = 0, deepest_ = 0;
    FilterCoefs cross_;
    double st_[4][2][2]{};  // four crossover filters, two sides, two memories
};

// Look-ahead peak limiter. Both sides turn down together; nothing leaves above full scale.
class Limiter {
public:
    void prepare(double sampleRate);
    void set(bool on) { on_ = on; }
    int latency() const { return look_; }
    void process(double* x, int n);
    double takeLowestGain() { const double g = lowest_; lowest_ = 1; return g; }

private:
    bool on_ = true;
    int look_ = 96, pos_ = 0;
    std::vector<double> delay_;
    std::vector<double> box_;
    double release_ = 0, held_ = 1, sum_ = 0, lowest_ = 1;
    int reduced_ = 0;  // entries in box_ below 1
    // Smallest needed gain inside the window, as a queue of falling candidates.
    std::vector<double> candGain_;
    std::vector<long long> candTime_;
    long long time_ = 0;
    int candHead_ = 0, candCount_ = 0;
};

}  // namespace hem::dsp
