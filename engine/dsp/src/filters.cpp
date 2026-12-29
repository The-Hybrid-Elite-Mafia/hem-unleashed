// HEM Unleashed sound engine. GPL-3.0-or-later.
#include "hem/dsp/filters.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace hem::dsp {
namespace {

constexpr double kPi = std::numbers::pi;

void keep(double& v, double lo, double hi, double fallback) {
    v = std::isfinite(v) ? std::clamp(v, lo, hi) : fallback;
}

int nearestBlock(int n) { return n <= 6144 ? 4096 : n <= 12288 ? 8192 : 16384; }

template <class E>
void keepEnum(E& e, E last, E fallback) {
    if (static_cast<unsigned>(e) > static_cast<unsigned>(last)) e = fallback;
}

double coefsResponseDb(const FilterCoefs& c, double fs, double hz) {
    const std::complex<double> s(0, std::tan(kPi * std::min(hz, fs * 0.49999) / fs) / c.g);
    const auto den = 1.0 / (s * s + c.k * s + 1.0);
    const auto h = c.m0 + (c.m1 * s + c.m2) * den;
    return 10 * std::log10(std::max(std::norm(h), 1e-20));
}

}  // namespace

void sanitize(Settings& s) {
    const Settings d;
    keepEnum(s.mode, EqMode::Parametric, d.mode);
    keepEnum(s.graphicOverlap, Overlap::Cascade, d.graphicOverlap);
    keepEnum(s.parametricOverlap, Overlap::Cascade, d.parametricOverlap);
    keep(s.preampDb, -24, 24, 0);
    s.graphicCount = std::clamp(s.graphicCount, kMinGraphicBands, kMaxGraphicBands);
    bool rising = true;
    for (int i = 0; i < s.graphicCount; ++i) {
        keep(s.graphicGain[i], -15, 15, 0);
        const double f = s.graphicFreq[i];
        rising = rising && std::isfinite(f) && f >= 10 && f <= 24000 && (i == 0 || f > s.graphicFreq[i - 1] * 1.001);
    }
    if (!rising) {
        const auto gains = s.graphicGain;
        setGraphicLayout(s, s.graphicCount);
        s.graphicGain = gains;
    }
    s.parametricCount = std::clamp(s.parametricCount, 0, kMaxParametricBands);
    for (auto& b : s.parametric) {
        keepEnum(b.type, FilterType::HighShelf, FilterType::Peak);
        keepEnum(b.side, Side::Right, Side::Both);
        keep(b.freq, 20, 24000, 1000);
        keep(b.gain, -15, 15, 0);
        keep(b.q, 0.1, 12, 1.5);
    }
    s.blockSize = nearestBlock(s.blockSize);
    s.hiResBlockSize = nearestBlock(s.hiResBlockSize);
    keep(s.bassDb, -22.5, 22.5, 0);
    keep(s.bassFreq, 20, 250, d.bassFreq);
    keep(s.bassQ, 0.1, 2, d.bassQ);
    keep(s.trebleDb, -15, 15, 0);
    keep(s.trebleFreq, 5000, 15000, d.trebleFreq);
    keep(s.trebleQ, 0.1, 2, d.trebleQ);
    keep(s.compThresholdDb, -80, 0, d.compThresholdDb);
    keep(s.compRatio, 1, 50, d.compRatio);
    keep(s.compAttackMs, 1, 500, d.compAttackMs);
    keep(s.compReleaseMs, 1, 2000, d.compReleaseMs);
    keep(s.compFreq, 40, 20000, d.compFreq);
    keep(s.compGainDb, 0, 40, 0);
    keep(s.compKneeDb, 0, 24, d.compKneeDb);
    keep(s.balance, -1, 1, 0);
    keep(s.stereoExpand, 0, 1, 0);
    keep(s.reverbDamp, 0, 1, d.reverbDamp);
    keep(s.reverbFilter, 0, 1, d.reverbFilter);
    keep(s.reverbFade, 0, 1, d.reverbFade);
    keep(s.reverbPreDelay, 0, 1, d.reverbPreDelay);
    keep(s.reverbPreDelayMix, 0, 1, d.reverbPreDelayMix);
    keep(s.reverbSize, 0, 1, d.reverbSize);
    keep(s.reverbMix, 0, 1, d.reverbMix);
    keep(s.volume, 0, 1, 0);  // a bad volume goes quiet, never loud
    keep(s.systemVolume, 0, 1, 1);
}

void setGraphicLayout(Settings& s, int count) {
    static constexpr double iso10[] = {31.25, 62.5, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
    static constexpr double iso15[] = {25, 40, 63, 100, 160, 250, 400, 630, 1000, 1600, 2500, 4000, 6300, 10000, 16000};
    static constexpr double iso31[] = {20,  25,  31.5, 40,   50,   63,   80,   100,  125,  160,  200,
                                       250, 315, 400,  500,  630,  800,  1000, 1250, 1600, 2000, 2500,
                                       3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000};
    count = std::clamp(count, kMinGraphicBands, kMaxGraphicBands);
    const double* fixed = count == 10 ? iso10 : count == 15 ? iso15 : count == 31 ? iso31 : nullptr;
    for (int i = 0; i < count; ++i)
        s.graphicFreq[i] = fixed ? fixed[i] : 31.25 * std::pow(512.0, double(i) / (count - 1));
    s.graphicCount = count;
    s.graphicGain.fill(0);
}

double reverbSeconds(double fade) { return 0.2 * std::pow(60.0, fade); }
double reverbPreDelayMs(double p) { return 250.0 * p; }

double volumeGain(double p) { return p <= 0 ? 0.0 : p >= 1 ? 1.0 : std::pow(10.0, -3.0 * (1 - p)); }

double toneEase(double p) {
    const double t = std::clamp((p - 0.7) / 0.3, 0.0, 1.0);
    return 1.0 - 0.5 * t * t * (3 - 2 * t);
}

FilterCoefs designFilter(FilterType type, double freq, double gainDb, double q, double fs) {
    FilterCoefs c;
    const double A = std::pow(10.0, gainDb / 40.0);
    c.g = std::tan(kPi * freq / fs);
    c.k = 1.0 / q;
    switch (type) {
        case FilterType::LowPass: c.m0 = 0; c.m1 = 0; c.m2 = 1; break;
        case FilterType::HighPass: c.m0 = 1; c.m1 = -c.k; c.m2 = -1; break;
        case FilterType::BandPass: c.m0 = 0; c.m1 = c.k; c.m2 = 0; break;
        case FilterType::Peak:
            c.k = 1.0 / (q * A);
            c.m0 = 1; c.m1 = c.k * (A * A - 1); c.m2 = 0;
            break;
        case FilterType::LowShelf:
            c.g /= std::sqrt(A);
            c.m0 = 1; c.m1 = c.k * (A - 1); c.m2 = A * A - 1;
            break;
        case FilterType::HighShelf:
            c.g *= std::sqrt(A);
            c.m0 = A * A; c.m1 = c.k * (1 - A) * A; c.m2 = 1 - A * A;
            break;
    }
    c.a1 = 1.0 / (1.0 + c.g * (c.g + c.k));
    c.a2 = c.g * c.a1;
    c.a3 = c.g * c.a2;
    return c;
}

double filterResponseDb(FilterType type, double freq, double gainDb, double q, double fs, double hz) {
    if (freq >= highestBandFreq(fs)) return 0;
    return coefsResponseDb(designFilter(type, freq, gainDb, q, fs), fs, hz);
}

double bandResponseDb(const Band& b, double fs, double hz, Side ear) {
    if (!b.on || (b.side != Side::Both && b.side != ear)) return 0;
    return filterResponseDb(b.type, b.freq, b.gain, b.q, fs, hz);
}

double graphicBandQ(const Settings& s, int i) {
    const int n = s.graphicCount;
    const double lo = s.graphicFreq[std::max(i - 1, 0)], hi = s.graphicFreq[std::min(i + 1, n - 1)];
    const double octaves = std::log2(hi / lo) / (i > 0 && i < n - 1 ? 2 : 1);
    const double r = std::pow(2.0, octaves);
    return std::sqrt(r) / (r - 1);
}

EqCurve::EqCurve(const Settings& s, double fs) : rate_(fs) {
    if (!s.eqOn) return;
    auto add = [&](FilterType type, double f, double gain, double q, Side side, bool stacks) {
        if (f < highestBandFreq(fs) && !(usesGain(type) && gain == 0))
            parts_[count_++] = {designFilter(type, f, gain, q, fs), side, stacks};
    };
    if (s.mode == EqMode::Parametric) {
        for (int i = 0; i < s.parametricCount; ++i) {
            const Band& b = s.parametric[i];
            // Cutting filters always apply in full.
            if (b.on) add(b.type, b.freq, b.gain, b.q, b.side, s.parametricOverlap == Overlap::Cascade || !usesGain(b.type));
        }
    } else if (s.graphicOverlap == Overlap::Cascade) {
        for (int i = 0; i < s.graphicCount; ++i)
            add(FilterType::Peak, s.graphicFreq[i], s.graphicGain[i], graphicBandQ(s, i), Side::Both, true);
    } else {
        // One smooth curve through the sliders: exact at each one, never overshooting between them.
        sliderCurve_ = true;
        const int n = sliders_ = s.graphicCount;
        for (int i = 0; i < n; ++i) x_[i] = std::log2(s.graphicFreq[i]), y_[i] = s.graphicGain[i];
        for (int i = 1; i < n - 1; ++i) {
            const double h0 = x_[i] - x_[i - 1], h1 = x_[i + 1] - x_[i];
            const double a = (y_[i] - y_[i - 1]) / h0, b = (y_[i + 1] - y_[i]) / h1;
            const double w0 = 2 * h1 + h0, w1 = h1 + 2 * h0;
            slope_[i] = a * b <= 0 ? 0.0 : (w0 + w1) / (w0 / a + w1 / b);
        }
    }
}

double EqCurve::db(double hz, Side ear) const {
    if (sliderCurve_) {
        const double x = std::log2(std::max(hz, 1e-3));
        const int n = sliders_;
        if (x <= x_[0]) return y_[0];
        if (x >= x_[n - 1]) return y_[n - 1];
        int i = 0;
        while (i < n - 2 && x >= x_[i + 1]) ++i;
        const double h = x_[i + 1] - x_[i], t = (x - x_[i]) / h, t2 = t * t, t3 = t2 * t;
        return (2 * t3 - 3 * t2 + 1) * y_[i] + (t3 - 2 * t2 + t) * h * slope_[i] + (3 * t2 - 2 * t3) * y_[i + 1] +
               (t3 - t2) * h * slope_[i + 1];
    }
    double sum = 0, up = 0, down = 0;
    for (int i = 0; i < count_; ++i) {
        const Part& p = parts_[i];
        if (p.side != Side::Both && p.side != ear) continue;
        const double db = coefsResponseDb(p.coefs, rate_, hz);
        if (p.stacks) {
            sum += db;
        } else {
            up = std::max(up, db);
            down = std::min(down, db);
        }
    }
    return sum + up + down;
}

double eqResponseDb(const Settings& s, double fs, double hz, Side ear) { return EqCurve(s, fs).db(hz, ear); }

double toneResponseDb(const Settings& s, double fs, double hz) {
    if (!s.toneOn) return 0;
    const double ease = s.smoothToneGains ? toneEase(s.volumeOn ? s.volume : s.systemVolume) : 1.0;
    const double bass = s.bassDb > 0 ? s.bassDb * ease : s.bassDb;
    const double treble = s.trebleDb > 0 ? s.trebleDb * ease : s.trebleDb;
    return filterResponseDb(FilterType::LowShelf, s.bassFreq, bass, s.bassQ, fs, hz) +
           filterResponseDb(FilterType::HighShelf, s.trebleFreq, treble, s.trebleQ, fs, hz);
}

double eqTrimDb(const Settings& s, double fs) {
    const auto overlap = s.mode == EqMode::Graphic ? s.graphicOverlap : s.parametricOverlap;
    if (!s.eqOn || !s.smoothEqGains || overlap == Overlap::Envelope) return 0;
    double single = 0;
    int boosts = 0;
    if (s.mode == EqMode::Graphic) {
        for (int i = 0; i < s.graphicCount; ++i)
            if (s.graphicGain[i] > 0) single = std::max(single, s.graphicGain[i]), ++boosts;
    } else {
        for (int i = 0; i < s.parametricCount; ++i) {
            const Band& b = s.parametric[i];
            if (b.on && usesGain(b.type) && b.gain > 0) single = std::max(single, b.gain), ++boosts;
        }
    }
    if (boosts < 2) return 0;
    double peak = 0;
    const double top = std::min(20000.0, fs * 0.49);
    constexpr int kPoints = 256;
    const EqCurve curve(s, fs);
    for (int i = 0; i <= kPoints; ++i) {
        const double hz = 20 * std::pow(top / 20, double(i) / kPoints);
        peak = std::max({peak, curve.db(hz, Side::Left), curve.db(hz, Side::Right)});
    }
    return std::max(0.0, peak - single);
}

}  // namespace hem::dsp
