// HEM Unleashed sound engine. GPL-3.0-or-later.
#pragma once
#include <vector>

#include "hem/dsp/filters.h"
#include "smooth.h"

namespace hem::dsp {

inline constexpr int kTick = 32;  // samples between coefficient updates

// A row of filters, one after the other. All moves are smoothed. Works on interleaved stereo.
class BandBank {
public:
    void prepare(int bands, double sampleRate);
    void reset();  // next tick starts from the targets with clean filters
    void set(int index, const Band& band);
    void tick();                      // call every kTick samples
    void process(double* x, int n);   // n <= kTick

private:
    struct Slot {
        Band want;
        FilterType type = FilterType::Peak;
        FilterCoefs c, step;  // step: change per sample while moving
        bool gliding = false;
        Smooth freq, gain, q;  // freq in octaves
        Fade in[2];
        double s1[2]{}, s2[2]{};
        bool audible = false;
    };
    void startClean(Slot& s);
    std::vector<Slot> slots_;
    double rate_ = 48000;
};

}  // namespace hem::dsp
