// HEM Unleashed sound engine. GPL-3.0-or-later.
#pragma once
#include <vector>

#include "hem/dsp/settings.h"
#include "smooth.h"

namespace hem::dsp {

// Our own room: input smearing into sixteen delay lines that feed each other.
class Reverb {
public:
    void prepare(double sampleRate);
    void set(const Settings& s);
    void settle() { in_.snap(in_.target() > 0); }  // skip the fade-in: sound has not started yet
    void tick();
    void process(double* x, int n);  // n <= kTick

private:
    static constexpr int kLines = 16;
    static constexpr int kSmear = 4;
    // A delay that reads as silence until it has really been filled, so a restart needs no wiping.
    struct Line {
        std::vector<float> data;
        int mask = 0, write = 0, filled = 0;
        void resize(int atLeast);
        void push(double v) {
            data[write] = float(v);
            write = (write + 1) & mask;
            if (filled <= mask) ++filled;
        }
        // delay in samples behind the next push, at least 1
        double read(int delay) const { return delay > filled ? 0.0 : data[(write - delay) & mask]; }
        double read(double delay) const {
            const int whole = int(delay);
            const double part = delay - whole;
            return part == 0 ? read(whole) : read(whole) * (1 - part) + read(whole + 1) * part;
        }
    };
    void retune();

    double rate_ = 48000;
    Fade in_;
    Smooth damp_, filter_, fade_, pre_, preMix_, size_, mix_;
    Line lines_[kLines], smear_[2][kSmear], preLine_[2];
    double length_[kLines]{}, lengthStep_[kLines]{}, back_[kLines]{}, low_[kLines]{};
    double inputLow_[2]{};
    double dampCoef_ = 1, inputCoef_ = 1, wet_ = 0, dry_ = 1, level_ = 1;
    double preDelay_ = 1, preStep_ = 0;
    int smearLength_[2][kSmear]{};
};

}  // namespace hem::dsp
