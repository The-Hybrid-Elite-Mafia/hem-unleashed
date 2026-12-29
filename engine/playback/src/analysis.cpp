// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/playback/analysis.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <numbers>
#include <numeric>

namespace hem::playback {
namespace {
constexpr double kPi = std::numbers::pi;
double db(double power) { return power > 1e-20 ? 10 * std::log10(power) : Analysis::kNone; }

struct Biquad {
    double b0, b1, b2, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    double operator()(double x) {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1, x1 = x, y2 = y1, y1 = y;
        return y;
    }
};
// The two filters of BS.1770, worked out for any sample rate from their analog shapes.
Biquad shelf(double fs) {
    const double k = std::tan(kPi * 1681.974450955533 / fs), q = 0.7071752369554196;
    const double vh = std::pow(10, 3.999843853973347 / 20), vb = std::pow(vh, 0.4996667741545416), a = 1 + k / q + k * k;
    return {(vh + vb * k / q + k * k) / a, 2 * (k * k - vh) / a, (vh - vb * k / q + k * k) / a, 2 * (k * k - 1) / a, (1 - k / q + k * k) / a};
}
Biquad highPass(double fs) {
    const double k = std::tan(kPi * 38.13547087602444 / fs), q = 0.5003270373238773, a = 1 + k / q + k * k;
    return {1, -2, 1, 2 * (k * k - 1) / a, (1 - k / q + k * k) / a};
}

// Finds peaks between the samples: 4 times oversampled with a windowed sinc.
class TruePeak {
public:
    TruePeak() {
        for (int p = 0; p < 4; ++p) {
            double sum = 0;
            for (int i = 0; i < kTaps; ++i) {
                const double t = i - (kTaps / 2 - 1) - p / 4.0, w = t / (kTaps / 2);
                const double v = std::abs(w) >= 1 ? 0 : (t == 0 ? 1 : std::sin(kPi * t) / (kPi * t)) * (0.5 + 0.5 * std::cos(kPi * w));
                h_[size_t(p)][size_t(i)] = v;
                sum += v;
            }
            for (auto& v : h_[size_t(p)]) v /= sum;
        }
    }
    void add(double x) {
        z_[at_] = z_[at_ + kTaps] = x;
        at_ = (at_ + 1) % kTaps;
        const double* w = &z_[at_];
        for (const auto& h : h_) {
            double y = 0;
            for (size_t i = 0; i < kTaps; ++i) y += w[i] * h[kTaps - 1 - i];
            peak = std::max(peak, std::abs(y));
        }
    }
    double peak = 0;

private:
    static constexpr int kTaps = 32;
    std::array<std::array<double, kTaps>, 4> h_{};
    std::array<double, kTaps * 2> z_{};
    size_t at_ = 0;
};

constexpr size_t kFft = 4096;
class Fft {
public:
    Fft() {
        for (size_t i = 0; i < kFft / 2; ++i) w_[i] = std::polar(1.0, -2 * kPi * double(i) / kFft);
    }
    void run(std::vector<std::complex<double>>& x) const {
        for (size_t i = 1, j = 0; i < kFft; ++i) {
            size_t bit = kFft >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap(x[i], x[j]);
        }
        for (size_t len = 2; len <= kFft; len <<= 1)
            for (size_t i = 0; i < kFft; i += len)
                for (size_t k = 0; k < len / 2; ++k) {
                    const auto a = x[i + k], b = x[i + k + len / 2], w = w_[k * (kFft / len)];
                    const std::complex<double> c(b.real() * w.real() - b.imag() * w.imag(), b.real() * w.imag() + b.imag() * w.real());
                    x[i + k] = a + c;
                    x[i + k + len / 2] = a - c;
                }
    }

private:
    std::array<std::complex<double>, kFft / 2> w_;
};
}  // namespace

Result<Analysis> analyze(Decoder& d, const std::atomic<bool>* cancel, const std::function<void(double)>& progress) {
    Analysis a;
    a.file = d.info();
    if (a.file.rawDsd || a.file.sampleRate <= 0) return fail("this file can not be measured");
    const double fs = a.file.sampleRate;
    std::array<Biquad, 2> f1{shelf(fs), shelf(fs)}, f2{highPass(fs), highPass(fs)};
    std::array<TruePeak, 2> tp;

    const int step = std::max(1, int(std::lround(fs / 10)));  // loudness counts in tenths of a second
    std::vector<double> tenths;
    double tenth = 0;
    int inTenth = 0;

    std::array<double, 2> peak{}, square{}, sum{};
    double cross = 0, mid = 0, side = 0;
    const int64_t block3 = int64_t(fs * 3);
    std::array<double, 2> bSquare{}, bPeak{};
    std::array<std::vector<double>, 2> blockRms, blockPeak;
    int64_t inBlock = 0, n = 0;

    std::array<int, 2> run{};
    int64_t quietFrom = 0, firstSound = -1, lastSound = -1;
    double corLL = 0, corRR = 0, corLR = 0;
    int64_t inCor = 0;

    uint32_t bitsSeen = 0;
    bool whole = a.file.lossless && !a.file.dsd && a.file.bits > 0 && a.file.bits <= 24;

    const Fft fft;
    std::vector<double> window(kFft), power(kFft / 2 + 1), one(kFft / 2 + 1);
    for (size_t i = 0; i < kFft; ++i) window[i] = 0.5 - 0.5 * std::cos(2 * kPi * double(i) / kFft);
    std::vector<std::complex<double>> x(kFft);
    size_t filled = 0;
    int64_t spectra = 0;
    // Columns are joined in pairs whenever there are too many, so a song of any length fits.
    constexpr int kMost = 512;
    std::vector<std::array<float, Analysis::kRows>> cols;
    std::array<double, Analysis::kRows> col{};
    int perCol = 1, inCol = 0;
    std::array<size_t, Analysis::kRows + 1> edge{};
    const double top = fs / 2, low = std::min(30.0, top / 2);
    for (size_t r = 0; r <= Analysis::kRows; ++r)
        edge[r] = std::min(kFft / 2, size_t(std::lround(low * std::pow(top / low, double(r) / Analysis::kRows) * kFft / fs)));

    std::vector<double> buf(size_t(8192) * 2);
    const double total = a.file.durationSec > 0 ? a.file.durationSec * fs : 0;
    for (;;) {
        if (cancel && *cancel) return fail("stopped");
        const int got = d.read(buf.data(), 8192);
        if (got < 0) return fail("the file is damaged");
        for (int i = 0; i < got; ++i, ++n) {
            const double v[2] = {buf[size_t(i) * 2], buf[size_t(i) * 2 + 1]};
            for (size_t c = 0; c < 2; ++c) {
                const double m = std::abs(v[c]);
                peak[c] = std::max(peak[c], m);
                bPeak[c] = std::max(bPeak[c], m);
                square[c] += m * m;
                bSquare[c] += m * m;
                sum[c] += v[c];
                tp[c].add(v[c]);
                const double k = f2[c](f1[c](v[c]));
                tenth += k * k;
                if (m >= 0.99996) {
                    if (++run[c] == 3) {
                        if (!a.clips++) a.clipAt = double(n) / fs;
                    }
                } else run[c] = 0;
                if (whole) {
                    const double z = v[c] * 8388608;
                    if (z != std::nearbyint(z)) whole = false;
                    else bitsSeen |= uint32_t(int32_t(z));
                }
            }
            cross += v[0] * v[1];
            const double ms = (v[0] + v[1]) / 2, ss = (v[0] - v[1]) / 2;
            mid += ms * ms;
            side += ss * ss;
            corLL += v[0] * v[0], corRR += v[1] * v[1], corLR += v[0] * v[1];
            if (++inCor >= int64_t(fs)) {
                if (corLL > 1e-6 * fs && corRR > 1e-6 * fs) a.correlationMin = std::min(a.correlationMin, corLR / std::sqrt(corLL * corRR));
                corLL = corRR = corLR = 0;
                inCor = 0;
            }
            if (std::max(std::abs(v[0]), std::abs(v[1])) > 0.001) {
                if (firstSound < 0) firstSound = n;
                else if (const double gap = double(n - quietFrom) / fs; gap > 0.5) {
                    ++a.gaps;
                    if (gap > a.longestGap) a.longestGap = gap, a.longestGapAt = double(quietFrom) / fs;
                }
                lastSound = n;
                quietFrom = n + 1;
            }
            if (++inTenth == step) {
                tenths.push_back(tenth / step);
                tenth = 0;
                inTenth = 0;
            }
            if (++inBlock == block3) {
                for (size_t c = 0; c < 2; ++c) {
                    blockRms[c].push_back(std::sqrt(2 * bSquare[c] / double(block3)));
                    blockPeak[c].push_back(bPeak[c]);
                    bSquare[c] = bPeak[c] = 0;
                }
                inBlock = 0;
            }
            // Left in the real part, right in the imaginary one: two spectra for the price of one.
            x[filled] = {v[0] * window[filled], v[1] * window[filled]};
            if (++filled == kFft) {
                filled = 0;
                fft.run(x);
                for (size_t k = 0; k <= kFft / 2; ++k) {
                    const auto p = x[k], q = std::conj(x[(kFft - k) % kFft]);
                    one[k] = (std::norm(p + q) + std::norm(p - q)) / 4;
                    power[k] += one[k];
                }
                ++spectra;
                for (size_t r = 0; r < Analysis::kRows; ++r) {
                    const size_t from = edge[r], to = std::max(from + 1, edge[r + 1]);
                    double most = 0;
                    for (size_t k = from; k < to && k <= kFft / 2; ++k) most = std::max(most, one[k]);
                    col[r] = std::max(col[r], most);
                }
                if (++inCol == perCol) {
                    auto& c = cols.emplace_back();
                    for (size_t r = 0; r < Analysis::kRows; ++r) c[r] = float(col[r]);
                    col = {};
                    inCol = 0;
                    if (int(cols.size()) == kMost) {
                        for (size_t k = 0; k < cols.size() / 2; ++k)
                            for (size_t r = 0; r < Analysis::kRows; ++r) cols[k][r] = std::max(cols[k * 2][r], cols[k * 2 + 1][r]);
                        cols.resize(cols.size() / 2);
                        perCol *= 2;
                    }
                }
            }
        }
        if (progress && total > 0) progress(std::min(1.0, double(n) / total));
        if (got < 8192 && (d.ended() || got == 0)) break;
    }
    if (!n) return fail("there is no sound in this file");
    a.seconds = double(n) / fs;

    // ---- loudness. The two channels were added up, as the standard says.
    const auto lk = [](double p) { return p > 1e-20 ? -0.691 + 10 * std::log10(p) : Analysis::kNone; };
    std::vector<double> prefix(tenths.size() + 1);
    for (size_t i = 0; i < tenths.size(); ++i) prefix[i + 1] = prefix[i] + tenths[i];
    const auto over = [&](size_t len) {
        std::vector<double> v;
        for (size_t i = len; i <= tenths.size(); ++i) v.push_back(std::max(0.0, prefix[i] - prefix[i - len]) / double(len));
        return v;
    };
    const auto gated = [&](const std::vector<double>& v, double below) {
        std::vector<double> loud;
        for (const double p : v) if (lk(p) > -70) loud.push_back(p);
        if (loud.empty()) return loud;
        const double gate = lk(std::accumulate(loud.begin(), loud.end(), 0.0) / double(loud.size())) - below;
        std::erase_if(loud, [&](double p) { return lk(p) <= gate; });
        return loud;
    };
    const auto shortBlocks = over(4), longBlocks = over(30);
    if (const auto v = gated(shortBlocks, 10); !v.empty()) a.lufs = lk(std::accumulate(v.begin(), v.end(), 0.0) / double(v.size()));
    if (auto v = gated(longBlocks, 20); v.size() > 1) {
        std::ranges::sort(v);
        const auto at = [&](double q) { return lk(v[size_t(std::lround(q * double(v.size() - 1)))]); };
        a.range = at(.95) - at(.10);
    }
    for (size_t i = 0; i < shortBlocks.size(); ++i) if (const double l = lk(shortBlocks[i]); l > a.momentaryMax) a.momentaryMax = l, a.momentaryAt = double(i) / 10;
    for (size_t i = 0; i < longBlocks.size(); ++i) if (const double l = lk(longBlocks[i]); l > a.shortMax) a.shortMax = l, a.shortAt = double(i) / 10;
    for (size_t i = 0; i < longBlocks.size(); i += 10) a.loudness.push_back(float(lk(longBlocks[i])));
    if (a.lufs > -70) a.gainDb = -18 - a.lufs;

    // ---- level
    double drSum = 0;
    int drChannels = 0;
    for (size_t c = 0; c < 2; ++c) {
        a.peakDb[c] = db(peak[c] * peak[c]);
        a.truePeakDb[c] = db(std::pow(std::max(peak[c], tp[c].peak), 2));
        a.rmsDb[c] = db(square[c] / double(n));
        a.dc[c] = sum[c] / double(n);
        auto &r = blockRms[c], &p = blockPeak[c];
        if (r.size() < 2) continue;
        std::ranges::sort(r, std::greater());
        std::ranges::sort(p, std::greater());
        const size_t some = std::max<size_t>(1, r.size() / 5);
        double s = 0;
        for (size_t i = 0; i < some; ++i) s += r[i] * r[i];
        if (s <= 0 || p[1] <= 0) continue;
        drSum += 20 * std::log10(p[1] / std::sqrt(s / double(some)));
        ++drChannels;
    }
    if (drChannels) a.dr = std::max(0, int(std::lround(drSum / drChannels)));
    const double rms = db((square[0] + square[1]) / 2 / double(n)), high = std::max(a.peakDb[0], a.peakDb[1]);
    if (rms > Analysis::kNone) a.crestDb = high - rms;
    if (a.lufs > Analysis::kNone) a.plr = std::max(a.truePeakDb[0], a.truePeakDb[1]) - a.lufs;
    a.silenceStart = firstSound < 0 ? a.seconds : double(firstSound) / fs;
    a.silenceEnd = lastSound < 0 ? a.seconds : double(n - 1 - lastSound) / fs;

    // ---- stereo
    if (square[0] > 0 && square[1] > 0) a.correlation = cross / std::sqrt(square[0] * square[1]);
    a.midDb = db(mid / double(n));
    a.sideDb = db(side / double(n));
    a.monoLossDb = mid > 0 ? std::max(-60.0, 10 * std::log10(mid / ((square[0] + square[1]) / 2))) : square[0] + square[1] > 0 ? -60 : 0;

    // ---- tone, and where it stops
    const double bin = fs / kFft;
    const double all = std::accumulate(power.begin() + 1, power.end(), 0.0);
    constexpr double ends[] = {60, 250, 4000, 12000, 1e9};
    double from = 0;
    for (size_t b = 0; b < 5; ++b) {
        double p = 0;
        for (size_t k = 1; k <= kFft / 2; ++k) if (double(k) * bin >= from && double(k) * bin < ends[b]) p += power[k];
        a.bands[b] = all > 0 ? std::max(-100.0, db(p / all)) : -100;
        from = ends[b];
    }
    if (spectra > 8 && all > 0) {
        std::vector<double> level(kFft / 2 + 2);  // running sum of dB
        for (size_t k = 0; k <= kFft / 2; ++k) level[k + 1] = level[k] + db(power[k] / double(spectra) / (kFft * kFft / 16.0) + 1e-17);
        const auto mean = [&](double lo, double hi) {
            const auto i = size_t(std::clamp(lo / bin, 0.0, double(kFft / 2))), j = std::max(i + 1, size_t(std::clamp(hi / bin, 0.0, double(kFft / 2 + 1))));
            return (level[j] - level[i]) / double(j - i);
        };
        // A lossy encoder or a low-rate original leaves a cliff: loud just below it, next to nothing above.
        double best = 0;
        for (double f = 10000; f < top - 700; f += 50) {
            const double under = mean(f - 1500, f - 200), above = mean(f + 200, std::min(top, f + 1500));
            const double rest = mean(f + 200, top);
            if (under > -115 && under - above > 18 && under - rest > 18 && under - above > best) best = under - above, a.cutoffHz = f;
        }
    }
    if (a.file.lossless && a.cutoffHz > 0) {
        a.looksUpsampled = fs >= 88000 && a.cutoffHz >= 20600 && a.cutoffHz < fs / 2 * .56;
        a.looksLossy = a.cutoffHz < 20600;
    }
    if (whole && bitsSeen) {
        a.usedBits = 24 - std::min(23, std::countr_zero(bitsSeen));
        a.padded = a.file.bits > 16 && a.usedBits <= 16;
    }
    a.columns = int(cols.size());
    for (const auto& c : cols)
        for (const float p : c) a.picture.push_back(uint8_t(std::clamp((db(double(p) / (kFft * kFft / 16.0)) + 110) / 110, 0.0, 1.0) * 255));
    return a;
}

}  // namespace hem::playback
