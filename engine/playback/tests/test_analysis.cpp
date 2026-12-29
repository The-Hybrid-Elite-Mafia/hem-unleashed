// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include <algorithm>
#include <random>

#include "hem/playback/analysis.h"
#include "test.h"

using namespace hem::playback;

namespace {
constexpr double kPi = std::numbers::pi;
// A song made of a formula.
class Made : public Decoder {
public:
    using F = std::function<void(int64_t, double&, double&)>;
    Made(int rate, double sec, F f, int bits = 0) : n_(int64_t(rate * sec)), f_(std::move(f)) {
        i_.sampleRate = i_.fileSampleRate = rate;
        i_.channels = 2;
        i_.durationSec = sec;
        i_.lossless = true;
        i_.bits = bits;
    }
    const StreamInfo& info() const override { return i_; }
    int read(double* o, int frames) override {
        const int k = int(std::min<int64_t>(frames, n_ - at_));
        for (int i = 0; i < k; ++i) f_(at_++, o[i * 2], o[i * 2 + 1]);
        return k;
    }
    bool ended() const override { return at_ >= n_; }
    bool seek(double) override { return false; }
    double position() const override { return 0; }

private:
    StreamInfo i_;
    int64_t n_, at_ = 0;
    F f_;
};
double lin(double db) { return std::pow(10, db / 20); }
Analysis run(int rate, double sec, Made::F f, int bits = 0) {
    Made m(rate, sec, std::move(f), bits);
    auto r = analyze(m);
    CHECK(r);
    return r ? *r : Analysis{};
}
Made::F sine(double hz, double level, int rate, double phase = 0) {
    return [=](int64_t i, double& l, double& r) { l = r = level * std::sin(2 * kPi * std::fmod(hz * double(i) / rate, 1.0) + phase); };
}
// Noise without anything above a frequency, as a lossy encoder leaves it.
Made::F cutNoise(double hz, int rate) {
    constexpr int kTaps = 801;
    auto g = std::make_shared<std::mt19937>(5);
    auto z = std::make_shared<std::vector<double>>(kTaps);
    auto h = std::make_shared<std::vector<double>>(kTaps);
    for (int i = 0; i < kTaps; ++i) {
        const double t = i - kTaps / 2, w = 0.42 + 0.5 * std::cos(kPi * t / (kTaps / 2)) + 0.08 * std::cos(2 * kPi * t / (kTaps / 2)), c = 2 * hz / rate;
        (*h)[size_t(i)] = w * (t == 0 ? c : std::sin(kPi * c * t) / (kPi * t));
    }
    return [=](int64_t i, double& l, double& r) {
        (*z)[size_t(i % kTaps)] = std::uniform_real_distribution(-.3, .3)(*g);
        double y = 0;
        for (int k = 0; k < kTaps; ++k) y += (*h)[size_t(k)] * (*z)[size_t((i - k + kTaps) % kTaps)];
        l = r = y;
    };
}
}  // namespace

TEST("analysis", "loudness agrees with the reference signals of the standards") {
    // One channel, 997 Hz at full scale is -3.01 LUFS. Both channels at -23 dB is -23 LUFS.
    for (const int rate : {44100, 48000, 96000}) {
        const auto one = run(rate, 8, [=](int64_t i, double& l, double& r) { l = std::sin(2 * kPi * 997 * double(i) / rate); r = 0; });
        NEAR(one.lufs, -3.01, 0.05);
        const auto two = run(rate, 20, sine(1000, lin(-23), rate));
        NEAR(two.lufs, -23, 0.1);
        NEAR(two.momentaryMax, -23, 0.1);
        NEAR(two.shortMax, -23, 0.1);
        NEAR(two.gainDb, 5, 0.1);
    }
    // Quiet parts do not count: -36, -23, -36 is still -23.
    const auto g = run(48000, 80, [](int64_t i, double& l, double& r) { const double t = double(i) / 48000; l = r = lin(t < 10 || t > 70 ? -36 : -23) * std::sin(2 * kPi * 1000 * t); });
    NEAR(g.lufs, -23, 0.1);
    // Loudness range: 20 s at -20 and 20 s at -30 is 10; -20 and -15 is 5.
    for (const auto& [b, want] : {std::pair{-30.0, 10.0}, {-15.0, 5.0}}) {
        const auto r = run(48000, 40, [b](int64_t i, double& l, double& x) { const double t = double(i) / 48000; l = x = lin(t < 20 ? -20 : b) * std::sin(2 * kPi * 1000 * t); });
        NEAR(r.range, want, 1);
    }
    CHECK(run(48000, 5, [](int64_t, double& l, double& r) { l = r = 0; }).lufs == Analysis::kNone);
}
TEST("analysis", "peaks between samples, dynamics, clipping and silence") {
    // A quarter-rate tone at 45 degrees: the samples only reach -3 dB, the wave reaches 0.
    const auto t = run(48000, 4, sine(12000, 1, 48000, kPi / 4));
    NEAR(t.peakDb[0], -3.01, 0.01);
    NEAR(t.truePeakDb[0], 0, 0.2);
    const auto s = run(44100, 30, sine(440, .5, 44100));
    NEAR(s.peakDb[0], -6.02, 0.01);
    NEAR(s.rmsDb[0], -9.03, 0.01);
    NEAR(s.crestDb, 3.01, 0.02);
    CHECK(s.dr == 0 && s.clips == 0 && s.gaps == 0 && std::abs(s.dc[0]) < 1e-3);
    NEAR(s.correlation, 1, 1e-9);
    NEAR(s.monoLossDb, 0, 0.01);
    // Short loud hits over a quiet floor have a lot of dynamics.
    const auto d = run(44100, 30, [](int64_t i, double& l, double& r) { l = r = (i % 44100 < 441 ? .9 : .02) * std::sin(2 * kPi * 440 * double(i) / 44100); });
    CHECK(d.dr > 12);
    const auto c = run(44100, 6, [](int64_t i, double& l, double& r) {
        const double x = double(i) / 44100;
        l = r = x < 1 || x > 5 || (x > 2 && x < 3) ? 0 : std::clamp(1.5 * std::sin(2 * kPi * 100 * x), -1.0, 1.0);
    });
    CHECK(c.clips == 2 * 2 * 100 * 3);  // both halves of each wave, both channels, three seconds
    NEAR(c.clipAt, 1.0, 0.01);
    NEAR(c.silenceStart, 1, 0.001);
    NEAR(c.silenceEnd, 1, 0.001);
    CHECK(c.gaps == 1);
    NEAR(c.longestGap, 1, 0.001);
    NEAR(c.longestGapAt, 2, 0.001);
    const auto dc = run(44100, 3, [](int64_t, double& l, double& r) { l = .1; r = 0; });
    NEAR(dc.dc[0], .1, 1e-9);
}
TEST("analysis", "stereo and tone") {
    const auto flipped = run(44100, 5, [](int64_t i, double& l, double& r) { l = .5 * std::sin(2 * kPi * 440 * double(i) / 44100); r = -l; });
    NEAR(flipped.correlation, -1, 1e-9);
    NEAR(flipped.correlationMin, -1, 1e-9);
    CHECK(flipped.monoLossDb < -50 && flipped.midDb < -150);
    const auto apart = run(44100, 5, [](int64_t i, double& l, double& r) { const double p = 2 * kPi * 440 * double(i) / 44100; l = .5 * std::sin(p); r = .5 * std::cos(p); });
    NEAR(apart.correlation, 0, 0.01);
    NEAR(apart.monoLossDb, -3.01, 0.05);
    const double hz[] = {40, 120, 1000, 8000, 15000};
    for (size_t b = 0; b < 5; ++b) {
        const auto x = run(44100, 3, sine(hz[b], .5, 44100));
        CHECK(std::ranges::max_element(x.bands) - x.bands.begin() == int(b) && x.bands[b] > -.5);
        // The brightest row of the picture is the tone.
        CHECK(x.columns > 0 && x.picture.size() == size_t(x.columns) * Analysis::kRows);
        const auto col = x.picture.begin() + x.columns / 2 * Analysis::kRows;
        const double row = double(std::max_element(col, col + Analysis::kRows) - col) + .5, at = 30 * std::pow(22050.0 / 30, row / Analysis::kRows);
        CHECK(at > hz[b] * .7 && at < hz[b] * 1.4);
    }
}
TEST("analysis", "files that are less than they say") {
    const auto lossy = run(44100, 6, cutNoise(16000, 44100));
    CHECK(lossy.looksLossy && !lossy.looksUpsampled);
    NEAR(lossy.cutoffHz, 16000, 400);
    const auto up = run(96000, 6, cutNoise(21500, 96000));
    CHECK(up.looksUpsampled && !up.looksLossy);
    const auto real = [](int rate) {
        auto g = std::make_shared<std::mt19937>(3);
        return run(rate, 6, [g](int64_t, double& l, double& r) { l = r = std::uniform_real_distribution(-.3, .3)(*g); });
    };
    for (const int rate : {44100, 96000}) {
        const auto x = real(rate);
        CHECK(!x.looksLossy && !x.looksUpsampled && x.cutoffHz == 0);
    }
    const auto at = [](int keep) {
        return run(48000, 2, [keep](int64_t i, double& l, double& r) { const double k = std::pow(2, keep - 1); l = r = std::nearbyint(.4 * std::sin(double(i) * .1) * k) / k; }, 24);
    };
    CHECK(at(16).usedBits == 16 && at(16).padded && at(24).usedBits == 24 && !at(24).padded && at(20).usedBits == 20);
}
TEST("analysis", "real files, stopping, and nonsense") {
    auto d = openDecoder(fixture("whole.wav"));
    NEED(d);
    double last = 0;
    const auto r = analyze(**d, nullptr, [&](double p) { CHECK(p >= last); last = p; });
    NEED(r);
    NEAR(r->seconds, 4, 0.001);
    CHECK(last > .99);
    const std::atomic<bool> stop{true};
    Made m(44100, 5, sine(440, .5, 44100));
    CHECK(!analyze(m, &stop));
    Made none(44100, 0, sine(440, .5, 44100));
    CHECK(!analyze(none));
    // Long songs keep the picture small.
    CHECK(run(8000, 1200, sine(440, .5, 8000)).columns < 512);
    CHECK(run(8000, .01, sine(440, .5, 8000)).columns == 0);
}
