// HEM Unleashed sound engine. GPL-3.0-or-later.
#pragma once
#include "hem/dsp/settings.h"

namespace hem::dsp {

// State-variable filter that gives the same curves as the public Audio EQ Cookbook shapes
// and stays steady while its settings move.
struct FilterCoefs {
    double g = 0, k = 1;
    double a1 = 1, a2 = 0, a3 = 0;
    double m0 = 1, m1 = 0, m2 = 0;
};

FilterCoefs designFilter(FilterType type, double freq, double gainDb, double q, double sampleRate);

// A band at or above this cannot exist at the given sample rate and is skipped.
constexpr double highestBandFreq(double sampleRate) { return sampleRate * 0.499; }

// The curves the screens draw. They are the same maths the sound goes through.
double filterResponseDb(FilterType type, double freq, double gainDb, double q, double sampleRate, double atHz);
double bandResponseDb(const Band& b, double sampleRate, double atHz, Side ear);  // ear: Left or Right
double eqResponseDb(const Settings& s, double sampleRate, double atHz, Side ear);    // sliders or bands, no preamp

// The same curve for many points at once: set up once, then ask cheaply.
class EqCurve {
public:
    EqCurve(const Settings& s, double sampleRate);
    double db(double atHz, Side ear) const;

private:
    struct Part {
        FilterCoefs coefs;
        Side side;
        bool stacks;  // adds to the others, instead of joining the envelope
    };
    std::array<Part, kMaxParametricBands> parts_;
    int count_ = 0;
    double rate_;
    bool sliderCurve_ = false;
    int sliders_ = 0;
    std::array<double, kMaxGraphicBands> x_{}, y_{}, slope_{};
};

double toneResponseDb(const Settings& s, double sampleRate, double atHz);
double graphicBandQ(const Settings& s, int band);

// Level taken off by smoothEqGains so that overlapping bands do not overload. Zero or more dB.
double eqTrimDb(const Settings& s, double sampleRate);

}  // namespace hem::dsp
