// HEM Unleashed sound engine. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <cmath>

namespace hem::dsp {

inline double dbToGain(double db) { return std::pow(10.0, db / 20.0); }
inline double gainToDb(double g) { return 20.0 * std::log10(std::max(g, 1e-10)); }

// Eases toward a target and lands on it exactly, so a finished move costs and changes nothing.
class Smooth {
public:
    void setTime(double seconds, double stepsPerSecond) { c_ = 1 - std::exp(-1 / (seconds * stepsPerSecond)); }
    void snap(double v) { value_ = target_ = v; }
    void to(double v) { target_ = v; }
    bool moving() const { return value_ != target_; }
    double value() const { return value_; }
    double target() const { return target_; }
    double next() {
        if (value_ != target_) {
            const double d = target_ - value_;
            value_ = std::abs(d) < 1e-6 ? target_ : value_ + d * c_;
        }
        return value_;
    }

private:
    double value_ = 0, target_ = 0, c_ = 1;
};

// Straight-line move between 0 and 1, for switching something in or out.
class Fade {
public:
    void setTime(double seconds, double rate) { step_ = 1 / (seconds * rate); }
    void snap(bool on) { value_ = target_ = on; }
    void to(bool on) { target_ = on; }
    double value() const { return value_; }
    double target() const { return target_; }
    bool isOff() const { return value_ == 0 && target_ == 0; }
    bool isOn() const { return value_ == 1 && target_ == 1; }
    double next() {
        if (value_ < target_) value_ = std::min(target_, value_ + step_);
        else if (value_ > target_) value_ = std::max(target_, value_ - step_);
        return value_;
    }

private:
    double value_ = 0, target_ = 0, step_ = 1;
};

}  // namespace hem::dsp
