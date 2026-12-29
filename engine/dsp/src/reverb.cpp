// HEM Unleashed sound engine. GPL-3.0-or-later.
#include "reverb.h"

#include <bit>
#include <numbers>

#include "band_bank.h"

namespace hem::dsp {
namespace {

// Milliseconds at full size. No two share a simple ratio, so their echoes do not pile up.
constexpr double kLineMs[16] = {31.3, 35.9, 40.7, 44.9, 49.1, 53.9, 58.3, 62.9,
                                67.1, 71.9, 76.3, 81.1, 85.7, 90.1, 95.3, 99.7};
constexpr double kSmearMs[2][4] = {{4.77, 3.60, 12.73, 9.31}, {4.91, 3.47, 12.41, 9.67}};

double lowpassCoef(double hz, double rate) {
    return hz >= rate * 0.45 ? 1.0 : 1 - std::exp(-2 * std::numbers::pi * hz / rate);
}

}  // namespace

void Reverb::Line::resize(int atLeast) {
    const int size = int(std::bit_ceil(unsigned(atLeast + 4)));
    data.assign(size, 0.0f);
    mask = size - 1;
    write = filled = 0;
}

void Reverb::prepare(double sampleRate) {
    rate_ = sampleRate;
    in_.setTime(0.030, rate_);
    in_.snap(false);
    for (auto* p : {&damp_, &filter_, &fade_, &pre_, &preMix_, &size_, &mix_}) p->setTime(0.050, rate_ / kTick);
    for (int i = 0; i < kLines; ++i) lines_[i].resize(int(kLineMs[i] * 0.001 * rate_) + 2);
    for (int side = 0; side < 2; ++side) {
        preLine_[side].resize(int(0.250 * rate_) + 2);
        for (int i = 0; i < kSmear; ++i) {
            smearLength_[side][i] = std::max(1, int(kSmearMs[side][i] * 0.001 * rate_));
            smear_[side][i].resize(smearLength_[side][i]);
        }
    }
    set(Settings{});
}

void Reverb::set(const Settings& s) {
    damp_.to(s.reverbDamp);
    filter_.to(s.reverbFilter);
    fade_.to(s.reverbFade);
    pre_.to(s.reverbPreDelay);
    preMix_.to(s.reverbPreDelayMix);
    size_.to(s.reverbSize);
    mix_.to(s.reverbMix);
    if (in_.isOff()) {
        for (auto* p : {&damp_, &filter_, &fade_, &pre_, &preMix_, &size_, &mix_}) p->snap(p->target());
        for (auto& l : lines_) l.filled = 0;
        for (auto& side : smear_)
            for (auto& l : side) l.filled = 0;
        for (auto& l : preLine_) l.filled = 0;
        std::fill(std::begin(low_), std::end(low_), 0.0);
        inputLow_[0] = inputLow_[1] = 0;
        retune();
        for (int i = 0; i < kLines; ++i) length_[i] += lengthStep_[i] * kTick, lengthStep_[i] = 0;
        preDelay_ += preStep_ * kTick;
        preStep_ = 0;
    }
    in_.to(s.reverbOn);
}

void Reverb::retune() {
    const double seconds = reverbSeconds(fade_.value());
    const double scale = 0.15 + 0.85 * size_.value();
    double kept = 0;
    for (int i = 0; i < kLines; ++i) {
        const double want = std::round(kLineMs[i] * 0.001 * rate_ * scale);
        lengthStep_[i] = (want - length_[i]) / kTick;
        back_[i] = std::pow(10.0, -3 * want / (seconds * rate_));
        kept += back_[i] * back_[i] / kLines;
    }
    level_ = std::sqrt(1 - kept) * 0.7;  // same loudness for short and long tails
    dampCoef_ = lowpassCoef(40000 * std::pow(0.025, damp_.value()), rate_);
    inputCoef_ = lowpassCoef(40000 * std::pow(0.0125, filter_.value()), rate_);
    const double wantPre = std::max(1.0, std::round(reverbPreDelayMs(pre_.value()) * 0.001 * rate_));
    preStep_ = (wantPre - preDelay_) / kTick;
    wet_ = std::min(1.0, 2 * mix_.value());
    dry_ = std::min(1.0, 2 - 2 * mix_.value());
}

void Reverb::tick() {
    if (in_.isOff()) return;
    bool moving = false;
    for (auto* p : {&damp_, &filter_, &fade_, &pre_, &preMix_, &size_, &mix_}) {
        moving = moving || p->moving();
        p->next();
    }
    // Land on whole samples, otherwise the in-between reading would dull the tail.
    for (int i = 0; i < kLines; ++i)
        if (lengthStep_[i] != 0) length_[i] = std::round(length_[i]), lengthStep_[i] = 0;
    if (preStep_ != 0) preDelay_ = std::round(preDelay_), preStep_ = 0;
    if (moving) retune();
}

void Reverb::process(double* x, int n) {
    if (in_.isOff()) return;
    constexpr double kThrough = 0.62;
    const double preMix = preMix_.value();
    for (int i = 0; i < n; ++i) {
        double* f = x + 2 * i;
        double feed[2];
        preDelay_ += preStep_;
        for (int side = 0; side < 2; ++side) {
            const double waited = preLine_[side].read(preDelay_);
            preLine_[side].push(f[side]);
            double v = f[side] + preMix * (waited - f[side]);
            inputLow_[side] += inputCoef_ * (v - inputLow_[side]);
            v = inputLow_[side];
            for (int k = 0; k < kSmear; ++k) {
                Line& l = smear_[side][k];
                const double old = l.read(smearLength_[side][k]);
                const double in = v - kThrough * old;
                l.push(in);
                v = old + kThrough * in;
            }
            feed[side] = v;
        }
        double v[kLines], wet[2] = {0, 0};
        for (int k = 0; k < kLines; ++k) {
            length_[k] += lengthStep_[k];
            const double out = lines_[k].read(length_[k]);
            low_[k] += dampCoef_ * (out - low_[k]);
            v[k] = low_[k] * back_[k];
            wet[k & 1] += (k & 2) ? -low_[k] : low_[k];
        }
        for (int half = 1; half < kLines; half *= 2)  // every line feeds every line, energy kept
            for (int a = 0; a < kLines; a += half * 2)
                for (int k = a; k < a + half; ++k) {
                    const double p = v[k], q = v[k + half];
                    v[k] = p + q;
                    v[k + half] = p - q;
                }
        for (int k = 0; k < kLines; ++k) lines_[k].push(v[k] * 0.25 + feed[k & 1] * ((k & 4) ? -0.35 : 0.35));
        const double in = in_.next();
        for (int side = 0; side < 2; ++side) {
            const double y = dry_ * f[side] + wet_ * level_ * wet[side];
            f[side] += in * (y - f[side]);
        }
    }
}

}  // namespace hem::dsp
