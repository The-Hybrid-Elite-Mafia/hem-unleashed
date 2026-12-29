// HEM Unleashed sound engine. GPL-3.0-or-later.
#include "dynamics.h"

#include "band_bank.h"

namespace hem::dsp {

void Compressor::prepare(double sampleRate) {
    rate_ = sampleRate;
    const Settings d;
    for (auto* p : {&threshold_, &slope_, &knee_, &makeupDb_, &freq_}) p->setTime(0.015, rate_ / kTick);
    in_.setTime(0.010, rate_);
    split_.setTime(0.010, rate_);
    in_.snap(false);
    split_.snap(false);
    held_ = deepest_ = 0;
    set(d);
}

void Compressor::set(const Settings& s) {
    if (in_.isOff() && s.compOn) {  // coming on from silence: no old values to glide from
        held_ = 0;
        std::fill(&st_[0][0][0], &st_[0][0][0] + 16, 0.0);
        threshold_.snap(s.compThresholdDb);
        slope_.snap(1 - 1 / s.compRatio);
        knee_.snap(s.compKneeDb);
        makeupDb_.snap(s.compGainDb);
        freq_.snap(std::log2(s.compFreq));
        makeup_ = dbToGain(s.compGainDb);
        cross_ = designFilter(FilterType::LowPass, std::min(s.compFreq, rate_ * 0.45), 0, std::sqrt(0.5), rate_);
        split_.snap(s.compFreq < 19999 && s.compFreq < rate_ * 0.45);
    }
    in_.to(s.compOn);
    threshold_.to(s.compThresholdDb);
    slope_.to(1 - 1 / s.compRatio);
    knee_.to(s.compKneeDb);
    makeupDb_.to(s.compGainDb);
    freq_.to(std::log2(s.compFreq));
    split_.to(s.compFreq < 19999 && s.compFreq < rate_ * 0.45);
    attack_ = std::exp(-1000 / (s.compAttackMs * rate_));
    release_ = std::exp(-1000 / (s.compReleaseMs * rate_));
}

void Compressor::tick() {
    if (in_.isOff()) return;
    threshold_.next();
    slope_.next();
    knee_.next();
    if (makeupDb_.moving()) makeup_ = dbToGain(makeupDb_.next());
    if (freq_.moving())
        cross_ = designFilter(FilterType::LowPass, std::min(std::exp2(freq_.next()), rate_ * 0.45), 0, std::sqrt(0.5), rate_);
}

double Compressor::curve(double level) const {
    const double over = level - threshold_.value(), knee = knee_.value();
    if (over <= -knee / 2) return 0;
    if (over < knee / 2) {
        const double t = over + knee / 2;
        return -slope_.value() * t * t / (2 * knee);
    }
    return -slope_.value() * over;
}

void Compressor::process(double* x, int n) {
    if (in_.isOff()) return;
    const FilterCoefs c = cross_;
    auto pass = [&](int stage, int ch, double v0, double& low, double& high) {
        double& s1 = st_[stage][ch][0];
        double& s2 = st_[stage][ch][1];
        const double v3 = v0 - s2;
        const double v1 = c.a1 * s1 + c.a2 * v3;
        const double v2 = s2 + c.a2 * s1 + c.a3 * v3;
        s1 = 2 * v1 - s1;
        s2 = 2 * v2 - s2;
        low = v2;
        high = v0 - c.k * v1 - v2;
    };
    for (int i = 0; i < n; ++i) {
        double* f = x + 2 * i;
        double act[2] = {f[0], f[1]}, rest[2] = {0, 0};
        const double split = split_.next();
        if (!split_.isOff()) {
            for (int ch = 0; ch < 2; ++ch) {
                double low, high, low2, high2, unused;
                pass(0, ch, f[ch], low, high);
                pass(1, ch, low, low2, unused);
                pass(2, ch, high, unused, high2);
                act[ch] += split * (low2 - act[ch]);
                rest[ch] = split * high2;
            }
        }
        const double level = gainToDb(std::max(std::abs(act[0]), std::abs(act[1])));
        const double want = curve(level);
        held_ = want + (want < held_ ? attack_ : release_) * (held_ - want);
        if (held_ > -1e-9) held_ = std::min(held_, 0.0);
        deepest_ = std::min(deepest_, held_);
        const double gain = (held_ == 0 ? 1.0 : dbToGain(held_)) * makeup_;
        const double in = in_.next();
        for (int ch = 0; ch < 2; ++ch) f[ch] += in * (act[ch] * gain + rest[ch] - f[ch]);
    }
}

void Limiter::prepare(double sampleRate) {
    look_ = std::max(16, int(std::lround(sampleRate * 0.002)));
    delay_.assign(std::size_t(look_) * 2, 0.0);
    box_.assign(look_, 1.0);
    candGain_.assign(look_ + 2, 1.0);
    candTime_.assign(look_ + 2, 0);
    release_ = std::exp(-1 / (0.080 * sampleRate));
    held_ = lowest_ = 1;
    sum_ = look_;
    pos_ = candHead_ = candCount_ = reduced_ = 0;
    time_ = 0;
}

void Limiter::process(double* x, int n) {
    const int cap = look_ + 2;
    auto at = [&](int i) { return (candHead_ + i) % cap; };
    for (int i = 0; i < n; ++i) {
        double* f = x + 2 * i;
        const double peak = std::max(std::abs(f[0]), std::abs(f[1]));
        const double need = on_ && peak > 1.0 ? 1.0 / peak : 1.0;

        while (candCount_ > 0 && candGain_[at(candCount_ - 1)] >= need) --candCount_;
        candGain_[at(candCount_)] = need;
        candTime_[at(candCount_)] = time_;
        ++candCount_;
        while (candTime_[candHead_] < time_ - look_) candHead_ = (candHead_ + 1) % cap, --candCount_;
        const double lowest = candGain_[candHead_];
        ++time_;

        held_ = lowest < held_ ? lowest : lowest + release_ * (held_ - lowest);
        if (held_ > 1 - 1e-7) held_ = 1;

        // The average over the look-ahead window reaches the needed gain exactly when the peak comes out.
        double& slot = box_[pos_];
        reduced_ += int(held_ < 1) - int(slot < 1);
        sum_ += held_ - slot;
        slot = held_;
        if (reduced_ == 0) sum_ = look_;
        const double gain = reduced_ == 0 ? 1.0 : std::min(1.0, sum_ / look_);
        lowest_ = std::min(lowest_, gain);

        double* d = &delay_[std::size_t(pos_) * 2];
        for (int ch = 0; ch < 2; ++ch) {
            double out = d[ch];
            if (reduced_ != 0) {
                out *= gain;
                if (on_) out = std::clamp(out, -1.0, 1.0);  // only rounding dust ever reaches this
            }
            d[ch] = f[ch];
            f[ch] = out;
        }
        if (++pos_ == look_) pos_ = 0;
    }
}

}  // namespace hem::dsp
