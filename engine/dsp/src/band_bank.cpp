// HEM Unleashed sound engine. GPL-3.0-or-later.
#include "band_bank.h"

namespace hem::dsp {
namespace {
constexpr double FilterCoefs::*kGliding[] = {&FilterCoefs::a1, &FilterCoefs::a2, &FilterCoefs::a3,
                                             &FilterCoefs::m0, &FilterCoefs::m1, &FilterCoefs::m2};
}

void BandBank::prepare(int bands, double sampleRate) {
    rate_ = sampleRate;
    slots_.assign(bands, {});
    for (auto& s : slots_) {
        s.want.on = false;
        for (auto* p : {&s.freq, &s.gain, &s.q}) p->setTime(0.012, sampleRate / kTick);
        for (auto& f : s.in) f.setTime(0.010, sampleRate);
    }
}

void BandBank::startClean(Slot& s) {
    s.type = s.want.type;
    s.freq.snap(std::log2(s.want.freq));
    s.gain.snap(s.want.gain);
    s.q.snap(s.want.q);
    s.c = designFilter(s.type, s.want.freq, s.want.gain, s.want.q, rate_);
    s.gliding = false;
    s.s1[0] = s.s1[1] = s.s2[0] = s.s2[1] = 0;
}

void BandBank::reset() {
    for (auto& s : slots_) {
        const bool on = s.want.on && s.want.freq < highestBandFreq(rate_);
        s.in[0].snap(on && s.want.side != Side::Right);
        s.in[1].snap(on && s.want.side != Side::Left);
        startClean(s);
        s.audible = false;
    }
}

void BandBank::set(int index, const Band& band) { slots_[index].want = band; }

void BandBank::tick() {
    for (auto& s : slots_) {
        // A different shape, or a frequency this sample rate cannot hold, fades out first.
        const bool on = s.want.on && s.want.freq < highestBandFreq(rate_);
        if (on && s.in[0].isOff() && s.in[1].isOff()) startClean(s);
        const bool allowed = on && s.type == s.want.type;
        s.in[0].to(allowed && s.want.side != Side::Right);
        s.in[1].to(allowed && s.want.side != Side::Left);
        if (allowed) {
            s.freq.to(std::log2(s.want.freq));
            s.gain.to(s.want.gain);
            s.q.to(s.want.q);
        }
        if (s.gliding) s.c = designFilter(s.type, std::exp2(s.freq.value()), s.gain.value(), s.q.value(), rate_);
        s.gliding = s.freq.moving() || s.gain.moving() || s.q.moving();
        if (s.gliding) {
            const auto to = designFilter(s.type, std::exp2(s.freq.next()), s.gain.next(), s.q.next(), rate_);
            for (auto m : kGliding) s.step.*m = (to.*m - s.c.*m) / kTick;
        }
        const bool flat = usesGain(s.type) && s.gain.value() == 0 && !s.gain.moving();
        const bool audible = !flat && !(s.in[0].isOff() && s.in[1].isOff());
        if (audible && !s.audible) s.s1[0] = s.s1[1] = s.s2[0] = s.s2[1] = 0;
        s.audible = audible;
    }
}

void BandBank::process(double* x, int n) {
    for (auto& s : slots_) {
        if (!s.audible) {
            for (auto& f : s.in)
                for (int i = 0; i < n && !f.isOff() && !f.isOn(); ++i) f.next();
            continue;
        }
        FilterCoefs c = s.c;
        const bool settled = s.in[0].isOn() && s.in[1].isOn();
        double s1[2] = {s.s1[0], s.s1[1]}, s2[2] = {s.s2[0], s.s2[1]};
        for (int i = 0; i < n; ++i) {
            double* frame = x + 2 * i;
            if (s.gliding)
                for (auto m : kGliding) c.*m += s.step.*m;
            double y[2];
            for (int ch = 0; ch < 2; ++ch) {
                const double v0 = frame[ch];
                const double v3 = v0 - s2[ch];
                const double v1 = c.a1 * s1[ch] + c.a2 * v3;
                const double v2 = s2[ch] + c.a2 * s1[ch] + c.a3 * v3;
                s1[ch] = 2 * v1 - s1[ch];
                s2[ch] = 2 * v2 - s2[ch];
                y[ch] = c.m0 * v0 + c.m1 * v1 + c.m2 * v2;
            }
            if (settled) {
                frame[0] = y[0];
                frame[1] = y[1];
            } else {
                for (int ch = 0; ch < 2; ++ch) frame[ch] += s.in[ch].next() * (y[ch] - frame[ch]);
            }
        }
        s.c = c;
        for (int ch = 0; ch < 2; ++ch) s.s1[ch] = s1[ch], s.s2[ch] = s2[ch];
    }
}

}  // namespace hem::dsp
