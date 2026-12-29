// HEM Unleashed sound engine tests. GPL-3.0-or-later.
// Every check runs real sound through the real engine and measures what comes out.
//   hem_dsp_tests [group]   groups: eq envelope tone dynamics space engine presets headphones speed
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <numbers>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "hem/dsp/engine.h"
#include "hem/dsp/filters.h"
#include "hem/dsp/headphones.h"
#include "hem/dsp/presets.h"

using namespace hem::dsp;

static int failures = 0, checks = 0;
#define CHECK(cond, ...)                                             \
    do {                                                             \
        ++checks;                                                    \
        if (!(cond)) {                                               \
            ++failures;                                              \
            std::printf("  FAIL line %d: %s  ", __LINE__, #cond);    \
            std::printf(" " __VA_ARGS__);                            \
            std::printf("\n");                                       \
        }                                                            \
    } while (0)

constexpr double kPi = std::numbers::pi;
using Sound = std::vector<double>;  // interleaved stereo

static Sound tone(double hz, double level, double rate, int frames, bool left = true, bool right = true) {
    Sound x(std::size_t(frames) * 2);
    for (int i = 0; i < frames; ++i) {
        const double v = level * std::sin(2 * kPi * hz * i / rate);
        x[2 * i] = left ? v : 0;
        x[2 * i + 1] = right ? v : 0;
    }
    return x;
}
static Sound noise(double level, int frames, unsigned seed = 1) {
    std::mt19937 r(seed);
    Sound x(std::size_t(frames) * 2);
    for (auto& v : x) v = level * (double(r()) / 2147483648.0 - 1);
    return x;
}
static void run(Engine& e, Sound& x, int block = 480) {
    const int frames = int(x.size() / 2);
    for (int at = 0; at < frames; at += block) e.process(&x[std::size_t(at) * 2], std::min(block, frames - at));
}
static Settings quietSettings() {  // everything neutral, limiter out of the way
    Settings s;
    s.limiterOn = false;
    s.smoothEqGains = false;
    s.smoothToneGains = false;
    return s;
}
// Impulse response and its level at one frequency.
struct Response {
    Sound h;
    double rate;
    double db(double hz, int ch = 0) const {
        std::complex<double> sum = 0;
        const std::complex<double> step = std::polar(1.0, -2 * kPi * hz / rate);
        std::complex<double> w = 1;
        for (std::size_t i = 0; i < h.size() / 2; ++i) {
            sum += h[2 * i + ch] * w;
            w *= step;
            if ((i & 1023) == 1023) w /= std::abs(w);
        }
        return 20 * std::log10(std::max(std::abs(sum), 1e-12));
    }
};
static Response measure(const Settings& s, double rate, double seconds = 1.0) {
    Engine e;
    e.setSettings(s);
    e.prepare(rate);
    Sound x(std::size_t(rate * seconds) * 2, 0.0);
    x[0] = x[1] = 1;
    run(e, x);
    return {x, rate};
}
static double rms(const Sound& x, int from, int to, int ch) {
    double sum = 0;
    for (int i = from; i < to; ++i) sum += x[2 * i + ch] * x[2 * i + ch];
    return std::sqrt(sum / (to - from));
}
static double peak(const Sound& x, int from = 0) {
    double p = 0;
    for (std::size_t i = std::size_t(from) * 2; i < x.size(); ++i) p = std::max(p, std::abs(x[i]));
    return p;
}
static const char* name(FilterType t) {
    static const char* n[] = {"low pass", "high pass", "band pass", "peak", "low shelf", "high shelf"};
    return n[int(t)];
}

// The public Audio EQ Cookbook formulas, written out separately, to check our filters against.
static double cookbookDb(FilterType t, double f, double gain, double q, double rate, double hz) {
    const double A = std::pow(10, gain / 40), w = 2 * kPi * f / rate, c = std::cos(w), al = std::sin(w) / (2 * q);
    const double r = 2 * std::sqrt(A) * al;
    double b0, b1, b2, a0, a1, a2;
    switch (t) {
        case FilterType::LowPass: b1 = 1 - c, b0 = b2 = b1 / 2, a0 = 1 + al, a1 = -2 * c, a2 = 1 - al; break;
        case FilterType::HighPass: b1 = -(1 + c), b0 = b2 = (1 + c) / 2, a0 = 1 + al, a1 = -2 * c, a2 = 1 - al; break;
        case FilterType::BandPass: b0 = al, b1 = 0, b2 = -al, a0 = 1 + al, a1 = -2 * c, a2 = 1 - al; break;
        case FilterType::Peak: b0 = 1 + al * A, b1 = a1 = -2 * c, b2 = 1 - al * A, a0 = 1 + al / A, a2 = 1 - al / A; break;
        case FilterType::LowShelf:
            b0 = A * (A + 1 - (A - 1) * c + r), b1 = 2 * A * (A - 1 - (A + 1) * c), b2 = A * (A + 1 - (A - 1) * c - r);
            a0 = A + 1 + (A - 1) * c + r, a1 = -2 * (A - 1 + (A + 1) * c), a2 = A + 1 + (A - 1) * c - r;
            break;
        default:
            b0 = A * (A + 1 + (A - 1) * c + r), b1 = -2 * A * (A - 1 + (A + 1) * c), b2 = A * (A + 1 + (A - 1) * c - r);
            a0 = A + 1 - (A - 1) * c + r, a1 = 2 * (A - 1 - (A + 1) * c), a2 = A + 1 - (A - 1) * c - r;
    }
    const std::complex<double> z = std::polar(1.0, -2 * kPi * hz / rate);
    return 20 * std::log10(std::max(std::abs((b0 + b1 * z + b2 * z * z) / (a0 + a1 * z + a2 * z * z)), 1e-12));
}

static void testEq() {
    // Each filter type: sound through the engine against the cookbook curve, within 0.1 dB.
    for (double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        double worst = 0;
        for (int t = 0; t < 6; ++t)
            for (auto [f, g, q] : {std::array{60.0, 15.0, 0.7}, {1000.0, -15.0, 12.0}, {9000.0, 6.0, 1.5}, {200.0, 9.0, 0.1}}) {
                Settings s = quietSettings();
                s.mode = EqMode::Parametric;
                s.parametricCount = 1;
                s.parametric[0] = {FilterType(t), Side::Both, true, f, g, q};
                const auto r = measure(s, rate, 0.5);
                for (double hz : {25.0, 60.0, 150.0, 400.0, 1000.0, 1050.0, 3000.0, 9000.0, 15000.0, 20000.0}) {
                    const double want = cookbookDb(FilterType(t), f, g, q, rate, hz);
                    if (want < -80) continue;
                    const double got = r.db(hz), drawn = eqResponseDb(s, rate, hz, Side::Left);
                    worst = std::max({worst, std::abs(got - want), std::abs(drawn - want)});
                    CHECK(std::abs(got - want) < 0.1, "%s %.0f Hz at %.0f, rate %.0f: got %.3f want %.3f", name(FilterType(t)), f, hz, rate, got, want);
                    CHECK(std::abs(drawn - want) < 0.01, "drawn curve %.3f want %.3f", drawn, want);
                }
            }
        std::printf("  six filter types at %.0f Hz: worst error %.4f dB\n", rate, worst);
    }
    {   // Right-only band leaves the left bit for bit alone.
        Settings s = quietSettings();
        s.mode = EqMode::Parametric;
        s.parametricCount = 1;
        s.parametric[0] = {FilterType::Peak, Side::Right, true, 1000, 12, 1};
        Engine e;
        e.setSettings(s);
        e.prepare(48000);
        Sound in = noise(0.2, 24000), x = in;
        run(e, x);
        const int late = e.latencyFrames();
        bool same = true, changed = false;
        for (int i = 0; i + late < 24000; ++i) {
            same = same && x[2 * (i + late)] == in[2 * i];
            changed = changed || x[2 * (i + late) + 1] != in[2 * i + 1];
        }
        CHECK(same);
        CHECK(changed);
    }
    {   // Bands past half the sample rate are skipped; 24 kHz works when the rate allows.
        Settings s = quietSettings();
        s.mode = EqMode::Parametric;
        s.parametricCount = 1;
        s.parametric[0] = {FilterType::Peak, Side::Both, true, 24000, 12, 1};
        CHECK(std::abs(measure(s, 44100, 0.2).db(20000)) < 1e-9);
        CHECK(std::abs(measure(s, 96000, 0.2).db(24000) - 12) < 0.1);
        CHECK(eqResponseDb(s, 44100, 20000, Side::Left) == 0);
    }
    {   // Sixty-four bands together still land on the drawn curve.
        Settings s = quietSettings();
        s.mode = EqMode::Parametric;
        s.parametricCount = 64;
        for (int i = 0; i < 64; ++i)
            s.parametric[i] = {FilterType::Peak, i % 3 ? Side::Both : Side::Left, true, 25 * std::pow(2, i * 0.15), i % 2 ? 4.0 : -3.5, 3};
        const auto r = measure(s, 48000);
        for (double hz = 25; hz < 20000; hz *= 1.3)
            for (int ch = 0; ch < 2; ++ch) {
                const double want = eqResponseDb(s, 48000, hz, ch ? Side::Right : Side::Left);
                CHECK(std::abs(r.db(hz, ch) - want) < 0.1, "64 bands at %.0f: %.3f want %.3f", hz, r.db(hz, ch), want);
            }
    }
    {   // Preamp.
        for (double g : {-24.0, -6.0, 24.0}) {
            Settings s = quietSettings();
            s.preampDb = g;
            CHECK(std::abs(measure(s, 48000, 0.1).db(1000) - g) < 0.001);
        }
    }
    {   // Smooth gains: overlapping boosts are never louder than the tallest band.
        Settings s = quietSettings();
        s.mode = EqMode::Parametric;
        s.parametricCount = 3;
        for (int i = 0; i < 3; ++i) s.parametric[i] = {FilterType::Peak, Side::Both, true, 900.0 + 100 * i, 6, 1};
        CHECK(measure(s, 48000, 0.2).db(1000) > 17);
        s.smoothEqGains = true;
        const double top = measure(s, 48000, 0.2).db(1000);
        CHECK(std::abs(top - 6) < 0.1, "%.3f", top);
    }
    // Slider layouts, every count, in Cascade: sound matches the drawn curve.
    for (int n = kMinGraphicBands; n <= kMaxGraphicBands; ++n) {
        Settings s = quietSettings();
        s.graphicOverlap = Overlap::Cascade;
        setGraphicLayout(s, n);
        for (int i = 0; i < n; ++i) s.graphicGain[i] = (i % 3 - 1) * 5.0;
        const auto r = measure(s, 48000, 0.5);
        for (int i = 0; i < n; ++i) {
            const double f = s.graphicFreq[i], want = eqResponseDb(s, 48000, f, Side::Left);
            CHECK(std::abs(r.db(f) - want) < 0.1, "%d sliders at %.0f: %.3f want %.3f", n, f, r.db(f), want);
        }
    }
}

static void testEnvelope() {
    struct Case { double rate; int block; bool fine; double limit; };
    for (const auto c : {Case{44100, 4096, false, 0.1}, {48000, 4096, false, 0.1}, {48000, 8192, false, 0.1}, {48000, 16384, false, 0.1},
                         {48000, 4096, true, 0.1}, {96000, 8192, false, 0.1}, {192000, 8192, false, 0.1}}) {
        double worst = 0, atHz = 0, worstHigh = 0;
        for (int n : {5, 10, 15, 31, 32}) {
            Settings s = quietSettings();
            setGraphicLayout(s, n);
            s.blockSize = s.hiResBlockSize = c.block;
            s.increasedAccuracy = c.fine;
            for (int i = 0; i < n; ++i) s.graphicGain[i] = (i % 3 - 1) * 6.0;
            const auto r = measure(s, c.rate, 0.6);
            for (int i = 0; i < n; ++i) {
                CHECK(std::abs(eqResponseDb(s, c.rate, s.graphicFreq[i], Side::Left) - s.graphicGain[i]) < 1e-9);
                const double off = std::abs(r.db(s.graphicFreq[i]) - s.graphicGain[i]);
                if (off > worst) worst = off, atHz = s.graphicFreq[i];
                if (s.graphicFreq[i] > 200) worstHigh = std::max(worstHigh, off);
            }
        }
        std::printf("  sliders, Envelope, %.0f Hz, block %d%s: worst error %.4f dB (at %.0f Hz), above 200 Hz %.5f dB\n", c.rate, c.block,
                    c.fine ? ", increased accuracy" : "", worst, atHz, worstHigh);
        CHECK(worst < c.limit, "%.3f", worst);
        CHECK(worstHigh < 0.05);
    }
    {   // Two overlapping bands: Envelope follows the taller, Cascade adds them. Left and right apart.
        Settings s = quietSettings();
        s.mode = EqMode::Parametric;
        s.parametricCount = 3;
        s.parametric[0] = {FilterType::Peak, Side::Both, true, 1000, 1.5, 1};
        s.parametric[1] = {FilterType::Peak, Side::Both, true, 1000, 3, 1};
        s.parametric[2] = {FilterType::Peak, Side::Right, true, 5000, -6, 2};
        CHECK(std::abs(measure(s, 48000, 0.3).db(1000) - 4.5) < 0.05);
        s.parametricOverlap = Overlap::Envelope;
        const auto r = measure(s, 48000, 0.3);
        CHECK(std::abs(r.db(1000) - 3) < 0.05, "%.3f", r.db(1000));
        CHECK(std::abs(r.db(5000, 1) - eqResponseDb(s, 48000, 5000, Side::Right)) < 0.05, "%.3f", r.db(5000, 1));
        CHECK(r.db(5000, 1) < -5.8);
        CHECK(std::abs(r.db(5000, 0) - eqResponseDb(s, 48000, 5000, Side::Left)) < 0.05);
        CHECK(std::abs(r.db(5000, 0)) < 0.5);
    }
    {   // No pre-echo: nothing but dust before the click comes out.
        Settings s = quietSettings();
        s.graphicGain = {6, -6, 6, -6, 6, -6, 6, -6, 6, -6};
        Engine e;
        e.setSettings(s);
        Sound x(48000 * 2, 0.0);
        x[24000 * 2] = x[24000 * 2 + 1] = 1;
        run(e, x);
        double before = 0;
        const int out = 24000 + e.latencyFrames();
        for (int i = 0; i < out * 2; ++i) before = std::max(before, std::abs(x[i]));
        std::printf("  Envelope, loudest thing before the click: %.1f dB\n", 20 * std::log10(before + 1e-12));
        CHECK(before < 1e-3);
        CHECK(std::abs(x[out * 2]) > 0.1);
    }
}

static void testTone() {
    for (double f : {20.0, 90.0, 250.0})
        for (double g : {22.5, -12.0}) {
            Settings s = quietSettings();
            s.bassDb = g, s.bassFreq = f, s.bassQ = 0.7;
            const auto r = measure(s, 48000, 1.5);
            for (double hz : {20.0, 90.0, 250.0, 1000.0, 8000.0}) {
                const double want = cookbookDb(FilterType::LowShelf, f, g, 0.7, 48000, hz);
                CHECK(std::abs(r.db(hz) - want) < 0.1, "bass %.0f at %.0f: %.3f want %.3f", f, hz, r.db(hz), want);
            }
        }
    for (double f : {5000.0, 10000.0, 15000.0})
        for (double q : {0.1, 0.6, 2.0}) {
            Settings s = quietSettings();
            s.trebleDb = 15, s.trebleFreq = f, s.trebleQ = q;
            const auto r = measure(s, 48000, 0.5);
            for (double hz : {100.0, 3000.0, 10000.0, 18000.0}) {
                const double want = cookbookDb(FilterType::HighShelf, f, 15, q, 48000, hz);
                CHECK(std::abs(r.db(hz) - want) < 0.1, "treble %.0f at %.0f", f, hz);
            }
        }
    Settings s = quietSettings();  // the boost really drops near full volume, a cut does not
    s.bassDb = 12;
    s.smoothToneGains = true;
    s.systemVolume = 0.5;
    const double half = measure(s, 48000, 1).db(20);
    s.systemVolume = 1;
    const double full = measure(s, 48000, 1).db(20);
    std::printf("  +12 dB bass at half volume: %.2f dB, at full volume: %.2f dB\n", half, full);
    CHECK(half - full > 5);
    s.bassDb = -12;
    CHECK(measure(s, 48000, 1).db(20) < -11);
}

static void testDynamics() {
    for (double rate : {44100.0, 48000.0, 96000.0}) {  // Limiter never lets anything over full scale
        Engine e;
        Settings s;
        s.preampDb = 24;
        s.graphicOverlap = Overlap::Cascade;
        s.graphicGain[2] = 12;
        s.smoothEqGains = false;
        e.setSettings(s);
        e.prepare(rate);
        Sound x = noise(1, int(rate));
        for (std::size_t i = 0; i < x.size(); i += 5000) x[i] = 1;
        const Sound in = x;
        std::vector<float> f(x.begin(), x.end());
        for (std::size_t at = 0; at < f.size(); at += 960) e.process(&f[at], int(std::min<std::size_t>(480, (f.size() - at) / 2)));
        const float top = std::abs(*std::max_element(f.begin(), f.end(), [](float a, float b) { return std::abs(a) < std::abs(b); }));
        std::printf("  limiter at %.0f Hz, +24 dB into loud noise: highest sample %.7f\n", rate, top);
        CHECK(top <= 1.0f);
        CHECK(top > 0.9f);
    }
    {   // Same cut on both sides, and exactly nothing done to sound that fits.
        Engine e;
        Settings s = quietSettings();
        s.limiterOn = true;
        s.eqOn = false;
        e.setSettings(s);
        e.prepare(48000);
        Sound x = tone(100, 3.0, 48000, 48000);
        for (int i = 0; i < 48000; ++i) x[2 * i + 1] *= 0.1;
        run(e, x);
        double worst = 0;
        for (int i = 0; i < 48000; ++i) worst = std::max(worst, std::abs(x[2 * i] * 0.1 - x[2 * i + 1]));
        CHECK(worst < 1e-12);
        CHECK(peak(x) <= 1.0);
        Sound fit = noise(1.0, 48000 * 2, 3), y = fit;
        Engine e2;
        e2.setSettings(s);
        e2.prepare(48000);
        run(e2, y);
        bool same = true;
        for (std::size_t i = 0; i + 2 * e2.latencyFrames() < fit.size(); ++i) same = same && y[i + 2 * e2.latencyFrames()] == fit[i];
        CHECK(same);
    }
    // Compressor: settled turn-down against the textbook answer.
    for (auto [thr, ratio, level] : {std::array{-24.0, 4.0, -6.0}, {-50.0, 8.7, -10.0}, {-24.0, 4.0, -40.0}, {-10.0, 50.0, 0.0}}) {
        Settings s = quietSettings();
        s.eqOn = false;
        s.compOn = true;
        s.compThresholdDb = thr, s.compRatio = ratio, s.compKneeDb = 0, s.compGainDb = 3;
        s.compAttackMs = 1, s.compReleaseMs = 2000;
        Engine e;
        e.setSettings(s);
        e.prepare(48000);
        Sound x = tone(1000, std::pow(10, level / 20), 48000, 96000);
        run(e, x);
        const double got = 20 * std::log10(rms(x, 72000, 96000, 0) * std::sqrt(2.0));
        const double want = level + 3 - std::max(0.0, level - thr) * (1 - 1 / ratio);
        std::printf("  compressor %.0f dB, %.1f to 1, sound at %.0f dB: out %.2f dB, textbook %.2f dB\n", thr, ratio, level, got, want);
        CHECK(std::abs(got - want) < 0.5);
    }
    {   // Attack and release times: 63% of the way after the set time.
        Settings s = quietSettings();
        s.eqOn = false, s.compOn = true, s.compThresholdDb = -20, s.compRatio = 4, s.compKneeDb = 0;
        s.compAttackMs = 50, s.compReleaseMs = 200;
        Engine e;
        e.setSettings(s);
        e.prepare(48000);
        Sound x(48000 * 4, 0.0);  // steady levels show the gain directly
        for (int i = 0; i < 96000; ++i) x[2 * i] = x[2 * i + 1] = i >= 24000 && i < 60000 ? 1.0 : 0.01;
        run(e, x);
        const int late = e.latencyFrames();
        auto cutDb = [&](int i) { return 20 * std::log10(x[2 * (i + late)] / (i >= 24000 && i < 60000 ? 1.0 : 0.01)); };
        const double a = cutDb(24000 + 2400), r = cutDb(60000 + 9600), full = -15;
        std::printf("  attack: %.2f dB after 50 ms (want %.2f), release: %.2f dB left after 200 ms (want %.2f)\n", a, full * 0.632, r, full * 0.368);
        CHECK(std::abs(a - full * 0.632) < 0.2);
        CHECK(std::abs(r - full * 0.368) < 0.2);
    }
    {   // Frequency knob: lows are compressed, highs above it pass at full level.
        Settings s = quietSettings();
        s.eqOn = false, s.compOn = true, s.compThresholdDb = -40, s.compRatio = 10, s.compFreq = 400;
        for (auto [hz, low, high] : {std::array{60.0, -40.0, -20.0}, {8000.0, -0.3, 0.3}}) {
            Engine e;
            e.setSettings(s);
            e.prepare(48000);
            Sound x = tone(hz, 0.5, 48000, 96000);
            run(e, x);
            const double change = 20 * std::log10(rms(x, 48000, 96000, 0) * std::sqrt(2.0) / 0.5);
            std::printf("  compressor below 400 Hz only: %.0f Hz changes by %.2f dB\n", hz, change);
            CHECK(change > low && change < high);
        }
    }
    {   // Limit light: lit when heard, refreshed 10 times a second, held at least 150 ms.
        Engine e;
        Settings s = quietSettings();
        s.limiterOn = true;
        e.setSettings(s);
        e.prepare(48000);
        Sound x(48000 * 2 * 2, 0.0);
        for (int i = 48000; i < 48100; ++i) x[2 * i] = 2.0;
        MeterReader meters(e.meterLog(), 48000);
        const int device = 9600;  // a 200 ms Bluetooth-like delay
        int on = -1, off = -1, flips = 0;
        bool lit = false;
        for (int at = 0; at < 96000; at += 480) {
            e.process(&x[std::size_t(at) * 2], 480);
            const auto now = e.framesOut();
            const bool light = meters.update(now > std::uint64_t(device) ? now - device : 0).limitLight;
            if (light != lit) ++flips, (light ? on : off) = int(now);
            lit = light;
        }
        const double heard = 48000 + e.latencyFrames() + device;
        std::printf("  Limit light: on %.0f ms after the loud click is heard, stays %.0f ms\n", (on - heard) / 48, (off - on) / 48.0);
        CHECK(flips == 2);
        CHECK(on >= heard - 480 && on <= heard + 5300);
        CHECK(off - on >= 48 * 95);
        CHECK(off - heard >= 48 * 150 - 480);
    }
}

static void testSpace() {
    auto levels = [](const Settings& s, Sound x) {
        Engine e;
        e.setSettings(s);
        e.prepare(48000);
        run(e, x);
        return std::array{rms(x, 24000, 48000, 0) * std::sqrt(2.0), rms(x, 24000, 48000, 1) * std::sqrt(2.0)};
    };
    Settings s = quietSettings();
    s.eqOn = false;
    s.balance = 0.5;
    auto r = levels(s, tone(500, 0.5, 48000, 48000));
    CHECK(std::abs(r[0] - 0.25) < 1e-4 && std::abs(r[1] - 0.5) < 1e-4);
    s.balance = -1;
    r = levels(s, tone(500, 0.5, 48000, 48000));
    CHECK(std::abs(r[0] - 0.5) < 1e-4 && r[1] == 0);
    s.balance = 0, s.mono = true;
    r = levels(s, tone(500, 0.5, 48000, 48000, true, false));
    CHECK(std::abs(r[0] - 0.25) < 1e-4 && r[0] == r[1]);
    s.mono = false, s.stereoExpand = 1;  // sides doubled, middle untouched
    r = levels(s, tone(500, 0.5, 48000, 48000));
    CHECK(std::abs(r[0] - 0.5) < 1e-4 && std::abs(r[1] - 0.5) < 1e-4);
    r = levels(s, tone(500, 0.5, 48000, 48000, true, false));
    CHECK(std::abs(r[0] - 0.75) < 1e-4 && std::abs(r[1] - 0.25) < 1e-4);

    // Reverb: measured tail length against the Fade knob, for every preset.
    for (const auto& p : builtInReverbs()) {
        Settings v = quietSettings();
        v.eqOn = false;
        v.reverbOn = true;
        p.applyTo(v);
        v.reverbMix = 1, v.reverbDamp = 0, v.reverbFilter = 0;
        const double want = reverbSeconds(v.reverbFade);
        Engine e;
        e.setSettings(v);
        e.prepare(48000);
        const int frames = int(48000 * (want * 1.2 + 1));
        Sound x(std::size_t(frames) * 2, 0.0);
        x[4800] = x[4801] = 1;
        run(e, x);
        std::vector<double> left(frames + 1, 0.0);  // energy still to come, read backwards
        for (int i = frames; i-- > 0;) left[i] = left[i + 1] + x[2 * i] * x[2 * i];
        auto at = [&](double db) {
            int i = 0;
            while (left[i] > left[0] * std::pow(10, db / 10)) ++i;
            return i / 48000.0;
        };
        const double got = (at(-35) - at(-5)) * 2;
        std::printf("  reverb %-11s tail %.2f s, knob says %.2f s\n", p.name.c_str(), got, want);
        CHECK(std::abs(got / want - 1) < 0.15);
        CHECK(peak(x) < 1.5);
    }
    {   // Damping really shortens the highs, and longest fade stays stable.
        Settings v = quietSettings();
        v.eqOn = false, v.reverbOn = true, v.reverbMix = 1, v.reverbFade = 1, v.reverbSize = 0, v.reverbDamp = 0, v.reverbFilter = 0;
        Engine e;
        e.setSettings(v);
        e.prepare(48000);
        Sound x = noise(0.5, 48000 * 8);
        std::fill(x.begin() + 48000 * 2, x.end(), 0.0);
        run(e, x);
        CHECK(rms(x, 48000 * 7, 48000 * 8, 0) < rms(x, 48000, 48000 * 2, 0));
        auto highs = [&](double damp) {
            v.reverbDamp = damp, v.reverbFade = 0.5;
            Engine d;
            d.setSettings(v);
            d.prepare(48000);
            Sound y = tone(9000, 0.5, 48000, 48000);
            std::fill(y.begin() + 24000, y.end(), 0.0);
            run(d, y);
            return rms(y, 24000, 28000, 0);
        };
        CHECK(highs(1) < highs(0) * 0.1);
    }
    {   // Pre-delay.
        Settings v = quietSettings();
        v.eqOn = false, v.reverbOn = true, v.reverbMix = 1, v.reverbPreDelay = 0.8, v.reverbSize = 0;
        Engine e;
        e.setSettings(v);
        e.prepare(48000);
        Sound x(48000 * 2, 0.0);
        x[0] = x[1] = 1;
        run(e, x);
        int first = 0;
        while (std::abs(x[2 * first]) < 1e-6) ++first;
        CHECK(first > 48 * 200 && first < 48 * 215, "%d", first);
    }
}

// Energy a sine should not have: everything outside a narrow band around it, in dB below the sine.
static double splatter(const Sound& x, double hz, double rate, int from, int to) {
    double worst = 0;
    const int n = to - from;
    for (double f = 3000; f < 20000; f += 211) {
        std::complex<double> sum = 0;
        for (int i = 0; i < n; ++i)
            sum += x[2 * (from + i)] * (0.5 - 0.5 * std::cos(2 * kPi * i / n)) * std::polar(1.0, -2 * kPi * f * i / rate);
        worst = std::max(worst, std::abs(sum) * 4 / n);
    }
    (void)hz;
    return 20 * std::log10(worst + 1e-12);
}

static void testEngine() {
    {   // Everything off: bit for bit the same.
        Settings s;
        s.processing = false;
        s.preampDb = 12, s.bassDb = 10, s.compOn = true, s.reverbOn = true, s.balance = 0.4;
        for (double rate : {44100.0, 48000.0, 384000.0}) {
            Engine e;
            e.setSettings(s);
            e.prepare(rate);
            const Sound in = noise(1, 60000);
            Sound x = in;
            run(e, x, 1000);
            const std::size_t late = std::size_t(e.latencyFrames()) * 2;
            CHECK(std::equal(in.begin(), in.end() - std::ptrdiff_t(late), x.begin() + std::ptrdiff_t(late)));
        }
    }
    Settings busy;
    busy.preampDb = 6;
    busy.graphicGain = {5, -3, 2, 0, 4, -6, 1, 2, 3, 4};
    busy.bassDb = 6, busy.trebleDb = 3, busy.compOn = true, busy.compFreq = 3000;
    busy.reverbOn = true, busy.balance = -0.3, busy.stereoExpand = 0.4, busy.volumeOn = true, busy.volume = 0.9;
    {   // The size of the pieces it is fed makes no difference at all.
        const Sound in = noise(0.7, 48000);
        Sound ref;
        for (int block : {48000, 1, 7, 192, 480, 1024}) {
            Engine e;
            e.setSettings(busy);
            e.prepare(48000);
            Sound x = in;
            run(e, x, block);
            if (ref.empty()) ref = x;
            CHECK(x == ref, "block %d", block);
        }
    }
    {   // Moving any control on a pure note makes no click.
        struct Move { const char* what; std::function<void(Settings&)> go; };
        const std::vector<Move> moves = {
            {"preamp", [](Settings& s) { s.preampDb = -12; }},
            {"slider, Envelope", [](Settings& s) { s.graphicGain[4] = 12; s.graphicGain[2] = -12; }},
            {"Envelope to Cascade", [](Settings& s) { s.graphicOverlap = Overlap::Cascade; }},
            {"sliders to bands", [](Settings& s) { s.mode = EqMode::Parametric; }},
            {"EQ off", [](Settings& s) { s.eqOn = false; }},
            {"band gain", [](Settings& s) { s.mode = EqMode::Parametric; s.parametric[0].gain = -12; }},
            {"band frequency", [](Settings& s) { s.mode = EqMode::Parametric; s.parametric[0].freq = 200; }},
            {"band type", [](Settings& s) { s.mode = EqMode::Parametric; s.parametric[0].type = FilterType::HighPass; }},
            {"band side", [](Settings& s) { s.mode = EqMode::Parametric; s.parametric[0].side = Side::Right; }},
            {"bass", [](Settings& s) { s.bassDb = 15; }},
            {"treble", [](Settings& s) { s.trebleDb = 15; }},
            {"compressor on", [](Settings& s) { s.compOn = true; }},
            {"compressor on, split", [](Settings& s) { s.compOn = true; s.compFreq = 500; }},
            {"balance", [](Settings& s) { s.balance = 1; }},
            {"mono", [](Settings& s) { s.mono = true; }},
            {"expand", [](Settings& s) { s.stereoExpand = 1; }},
            {"reverb on", [](Settings& s) { s.reverbOn = true; }},
            {"volume", [](Settings& s) { s.volumeOn = true; s.volume = 0.3; }},
            {"limiter off", [](Settings& s) { s.limiterOn = false; }},
            {"master off", [](Settings& s) { s.processing = false; }},
        };
        double worst = -200;
        const char* which = "";
        for (const auto& m : moves) {
            Settings s;
            s.smoothEqGains = false, s.smoothToneGains = false;
            s.parametricCount = 1;
            s.parametric[0] = {FilterType::Peak, Side::Both, true, 700, 9, 1};
            Settings after = s;
            m.go(after);
            // Moves inside the bands need the bands playing beforehand.
            if (std::string_view(m.what).starts_with("band")) s.mode = EqMode::Parametric;
            Engine e;
            e.setSettings(s);
            e.prepare(48000);
            Sound x = tone(300, 0.15, 48000, 24000);
            e.process(x.data(), 12000);
            e.setSettings(after);
            e.process(&x[24000], 12000);
            const double d = std::max(splatter(x, 300, 48000, 11000, 15000), splatter(x, 300, 48000, 11900, 13000));
            if (d > worst) worst = d, which = m.what;
            CHECK(d < -80, "%s: %.1f dB", m.what, d);
        }
        std::printf("  moving 20 controls on a note: worst noise %.1f dB (%s)\n", worst, which);
    }
    {   // Broken input and broken settings do no lasting harm.
        Engine e;
        Settings bad;
        bad.preampDb = std::nan(""), bad.graphicFreq[3] = -5, bad.parametricCount = 999, bad.compRatio = 0;
        bad.volume = std::nan(""), bad.mode = EqMode(77), bad.blockSize = -1;
        e.setSettings(bad);
        const Settings got = e.settings();
        CHECK(got.preampDb == 0 && got.graphicFreq[3] == 250 && got.parametricCount == 64 && got.compRatio == 1);
        CHECK(got.volume == 0 && got.mode == EqMode::Graphic && got.blockSize == 4096);
        e.setSettings(busy);
        Sound x = noise(0.5, 96000);
        x[1000] = std::nan(""), x[2001] = INFINITY, x[3000] = -1e300;
        run(e, x);
        bool fine = true;
        for (double v : x) fine = fine && std::isfinite(v) && std::abs(v) <= 1;
        CHECK(fine);
        CHECK(rms(x, 90000, 96000, 0) > 0.01);
    }
    {   // One thread plays while another keeps changing everything: always finite, never above full scale.
        Engine e;
        e.prepare(48000);
        std::atomic<bool> stop{false};
        std::thread hands([&] {
            std::mt19937 r(5);
            auto u = [&] { return r() / 4294967296.0; };
            while (!stop) {
                Settings s;
                s.mode = u() < 0.5 ? EqMode::Graphic : EqMode::Parametric;
                s.graphicOverlap = u() < 0.5 ? Overlap::Envelope : Overlap::Cascade;
                s.parametricOverlap = u() < 0.5 ? Overlap::Envelope : Overlap::Cascade;
                s.blockSize = u() < 0.5 ? 4096 : 16384;
                setGraphicLayout(s, 5 + int(u() * 28));
                for (int i = 0; i < s.graphicCount; ++i) s.graphicGain[i] = u() * 30 - 15;
                s.parametricCount = int(u() * 65);
                for (auto& b : s.parametric)
                    b = {FilterType(int(u() * 6)), Side(int(u() * 3)), u() < 0.8, 20 * std::pow(1200, u()), u() * 30 - 15, 0.1 + u() * 11};
                s.preampDb = u() * 48 - 24, s.bassDb = u() * 45 - 22.5, s.trebleDb = u() * 30 - 15;
                s.compOn = u() < 0.5, s.compFreq = 40 * std::pow(500, u()), s.compGainDb = u() * 40;
                s.reverbOn = u() < 0.5, s.reverbSize = u(), s.reverbFade = u(), s.reverbPreDelay = u();
                s.stereoExpand = u(), s.mono = u() < 0.2, s.eqOn = u() < 0.9, s.processing = u() < 0.95;
                e.setSettings(s);
            }
        });
        MeterReader meters(e.meterLog(), 48000);
        Spectrum spectrum(48000);
        float bars[64];
        bool fine = true, metersFine = true;
        const Sound in = noise(0.8, 480);
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(4);
        while (std::chrono::steady_clock::now() < until) {
            Sound x = in;
            e.process(x.data(), 480);
            for (double v : x) fine = fine && std::isfinite(v);
            const auto m = meters.update(e.framesOut());
            metersFine = metersFine && std::isfinite(m.peakLeftDb);
            spectrum.read(e.soundTap(), e.framesOut(), bars, 64);
        }
        stop = true;
        hands.join();
        CHECK(fine);
        CHECK(metersFine);
    }
    {   // Meters and spectrum show what is really playing.
        for (double rate : {48000.0, 192000.0}) {
            Engine e;
            Settings s = quietSettings();
            s.eqOn = false;
            e.setSettings(s);
            e.prepare(rate);
            Sound x = tone(1000, 0.5, rate, int(rate));
            for (std::size_t i = 1; i < x.size(); i += 2) x[i] *= 0.1;
            run(e, x);
            MeterReader meters(e.meterLog(), rate);
            const auto m = meters.update(e.framesOut());
            CHECK(std::abs(m.peakLeftDb + 6.02) < 0.05 && std::abs(m.peakRightDb + 26.02) < 0.05, "%.2f %.2f", m.peakLeftDb, m.peakRightDb);
            Spectrum sp(rate);
            float bars[30];
            CHECK(sp.read(e.soundTap(), e.framesOut(), bars, 30));
            const int top = int(std::max_element(bars, bars + 30) - bars);
            const double lo = 20 * std::pow(1000, top / 30.0), hi = 20 * std::pow(1000, (top + 1) / 30.0);
            std::printf("  spectrum at %.0f Hz: 1000 Hz note shows in bar %.0f to %.0f Hz at %.1f dB (true -6.0)\n", rate, lo, hi, bars[top]);
            CHECK(lo <= 1010 && hi >= 990);
            CHECK(std::abs(bars[top] + 6) < 1.5);
        }
    }
}

static void testPresets() {
    CHECK(builtInPresets().size() == 25);
    CHECK(builtInReverbs().size() == 8);
    for (const auto& p : builtInPresets()) {  // none of ours can overload by itself at normal volume
        Settings s, clean = p.sound;
        p.applyTo(s);
        sanitize(clean);
        CHECK(clean.preampDb == p.sound.preampDb && clean.graphicGain == p.sound.graphicGain, "%s", p.name.c_str());
        double top = -99;
        for (double hz = 20; hz < 20000; hz *= 1.05)
            top = std::max(top, eqResponseDb(s, 48000, hz, Side::Left) + toneResponseDb(s, 48000, hz) + s.preampDb);
        CHECK(top <= 1.01, "%s peaks at %.2f", p.name.c_str(), top);
    }
    Library lib;
    for (const auto& p : builtInPresets()) lib.presets.push_back(p);
    lib.presets.push_back(lib.presets[4]);
    auto& odd = lib.presets.back();
    odd.name = "Steven's = \"best\" \\ one\nline two \xC3\xA9";
    odd.sound.parametric[0] = {FilterType::BandPass, Side::Left, false, 123.456, -7.25, 11.5};
    for (const auto& r : builtInReverbs()) lib.reverbs.push_back(r);
    lib.assigned.outputs[int(OutputKind::Bluetooth)] = "Bass";
    lib.assigned.devices["WH-1000XM5"] = odd.name;
    lib.assigned.songs["/Music/a=b.mp3"] = "Rock";
    lib.hasSettings = true;
    lib.settings.compOn = true, lib.settings.compThresholdDb = -33.3, lib.settings.parametricOverlap = Overlap::Envelope;
    lib.settings.hiResBlockSize = 16384, lib.settings.volume = 0.42, lib.settings.mono = true;
    const std::string text = writeLibrary(lib);
    Library back;
    std::string why;
    CHECK(readLibrary(text, back, why), "%s", why.c_str());
    CHECK(writeLibrary(back) == text);
    CHECK(back.presets.size() == 26 && back.presets.back().name == odd.name);
    CHECK(back.presets.back().sound.parametric[0].freq == 123.456 && !back.presets.back().sound.parametric[0].on);
    CHECK(back.settings.compThresholdDb == -33.3 && back.settings.mono && back.settings.hiResBlockSize == 16384);
    CHECK(back.assigned.songs.at("/Music/a=b.mp3") == "Rock");

    const auto& a = back.assigned;  // song beats device, device beats output, else keep the current sound
    CHECK(*a.find("/Music/a=b.mp3", "WH-1000XM5", OutputKind::Bluetooth) == "Rock");
    CHECK(*a.find("other", "WH-1000XM5", OutputKind::Bluetooth) == odd.name);
    CHECK(*a.find("other", "Car", OutputKind::Bluetooth) == "Bass");
    CHECK(a.find("other", "Car", OutputKind::Speaker) == nullptr);
    back.assigned.renamed("Bass", "Low");
    CHECK(*back.assigned.find("", "", OutputKind::Bluetooth) == "Low");
    back.assigned.removed("Low");
    CHECK(back.assigned.find("", "", OutputKind::Bluetooth) == nullptr);

    {   // Loading a preset leaves the other mode and other sections alone.
        Settings s;
        s.graphicGain[0] = 7, s.compOn = true, s.reverbOn = true;
        builtInPresets()[4].applyTo(s);
        CHECK(s.mode == EqMode::Parametric && s.graphicGain[0] == 7 && s.compOn && s.reverbOn);
    }
    // Damaged files are refused or cleaned, never crash.
    CHECK(!readLibrary("hello", back, why));
    CHECK(!readLibrary("HEM-UNLEASHED 1\n[preset]\nname=x\nslider=abc,1\n", back, why));
    CHECK(!readLibrary("HEM-UNLEASHED 1\n[preset]\npreamp=1\n", back, why));
    CHECK(readLibrary("HEM-UNLEASHED 1\r\n[preset]\r\nname=x\r\npreamp=900\r\nsomething=new\r\n[future]\r\nz\r\n", back, why), "%s", why.c_str());
    CHECK(back.presets.size() == 1 && back.presets[0].sound.preampDb == 24);
    std::mt19937 rng(9);
    for (int i = 0; i < 3000; ++i) {
        std::string t = text;
        for (int k = 0; k < 4; ++k) t[rng() % t.size()] = char(rng());
        if (i % 3 == 0) t.resize(rng() % t.size());
        Library l;
        if (readLibrary(t, l, why)) CHECK(l.settings.preampDb <= 24);
    }
    Settings s;
    CHECK(readFilterText("Preamp: -6.2 dB\r\nFilter 1: ON LSC Fc 105 Hz Gain -3.2 dB Q 0.70\r\nFilter 2: OFF PK Fc 2448 Hz Gain 6.9 dB Q 2.46\r\n", s, why));
    CHECK(s.preampDb == -6.2 && s.parametricCount == 2 && s.parametric[0].type == FilterType::LowShelf && !s.parametric[1].on);
    CHECK(s.parametric[1].freq == 2448 && s.parametric[1].q == 2.46);
    CHECK(readFilterText("GraphicEQ: 20 -2; 1000 0; 20000 5", s, why) && s.mode == EqMode::Graphic && s.graphicCount == 31);
    CHECK(std::abs(s.graphicGain[0] + 2) < 1e-9 && std::abs(s.graphicGain[17]) < 1e-9 && std::abs(s.graphicGain[30] - 5) < 1e-9);
    CHECK(!readFilterText("Filter 1: ON PK Fc 100 Hz Gain 40 dB Q 1", s, why));
    CHECK(!readFilterText("Filter 1: ON PK Fc 5 Hz Gain 4 dB Q 1", s, why));
    for (auto [word, type, f] : {std::tuple{"LSC", FilterType::LowShelf, 105.0}, {"HSC", FilterType::HighShelf, 10000.0}}) {
        CHECK(readFilterText(std::string("Filter 1: ON ") + word + " Fc " + std::to_string(f) + " Hz Gain 18 dB Q 0.7", s, why) && s.parametricCount == 2);
        for (double hz = 25; hz < 20000; hz *= 1.2)
            CHECK(std::abs(eqResponseDb(s, 48000, hz, Side::Left) - cookbookDb(type, f, 18, 0.7, 48000, hz)) < 1e-6);
    }
    for (double g : {20.0, -17.5}) {  // a big peak becomes two bands with exactly the same curve
        CHECK(readFilterText("Filter 1: ON PK Fc 3000 Hz Gain " + std::to_string(g) + " dB Q 2", s, why) && s.parametricCount == 2);
        for (double hz = 100; hz < 20000; hz *= 1.2)
            CHECK(std::abs(eqResponseDb(s, 48000, hz, Side::Left) - cookbookDb(FilterType::Peak, 3000, g, 2, 48000, hz)) < 1e-6);
    }
    CHECK(!readFilterText("", s, why));
}

static void testHeadphones() {
    std::vector<HeadphoneRecord> records;
    for (auto [n, src] : {std::pair{"Sony WH-1000XM5", "Rtings"}, {"Sony WH-1000XM5", "oratory1990"}, {"Sony WH-1000XM4", "crinacle"},
                          {"Sony WH-1000XM5 (ANC off)", "oratory1990"}, {"Beyerdynamic DT 770 PRO 80 Ohm", "oratory1990"}, {"Samsung Galaxy Buds2 Pro", "Super Review"}}) {
        HeadphoneRecord r{n, src, "over-ear", {}, {}};
        r.bands.preampDb = -6.2, r.bands.parametricCount = 2;
        r.bands.parametric[0] = {FilterType::LowShelf, Side::Both, true, 105, -3.2, 0.7};
        r.bands.parametric[1] = {FilterType::Peak, Side::Both, true, 2448, 6.9, 2.46};
        r.sliders.preampDb = -9, r.sliders.graphicGain[9] = 9;
        records.push_back(r);
    }
    const auto file = packHeadphones(records, "test");
    HeadphoneList list;
    CHECK(list.load(file));
    CHECK(list.size() == 6 && list.models() == 5 && list.version() == "test");
    const auto p = list.bands(1);
    CHECK(p.sound.preampDb == -6.2 && std::abs(p.sound.parametric[1].freq - 2448) < 1e-9 && p.sound.parametric[1].gain == 6.9 && p.sound.parametric[1].q == 2.46);
    CHECK(list.sliders(1).sound.graphicGain[9] == 9);
    auto hit = list.search("xm5 sony");
    CHECK(hit.size() == 3 && list.item(hit[0]).source == "oratory1990" && list.item(hit[0]).name == "Sony WH-1000XM5");
    CHECK(list.search("dt770").size() == 1);
    CHECK(list.search("").size() == 6);
    hit = list.suggest("LE_WH-1000XM5");
    CHECK(!hit.empty() && list.item(hit[0]).name == "Sony WH-1000XM5" && list.item(hit[0]).source == "oratory1990");
    hit = list.suggest("Galaxy Buds2 Pro (4F2A)");
    CHECK(!hit.empty() && list.item(hit[0]).name == "Samsung Galaxy Buds2 Pro");
    CHECK(list.suggest("Sony").empty());
    CHECK(list.suggest("Car Audio 2000").empty());
    CHECK(list.suggest("WH-1000XM").empty());
    std::mt19937 rng(4);
    for (int i = 0; i < 5000; ++i) {
        auto f = file;
        f[rng() % f.size()] = std::uint8_t(rng());
        if (i % 2) f.resize(rng() % f.size());
        HeadphoneList l;
        if (l.load(f))
            for (std::size_t k = 0; k < l.size(); ++k) l.bands(k), l.sliders(k);
    }
}

// Against the real list: hem_dsp_tests list <packed file> <AutoEq results folder>. Every entry must give
// the curve its source file describes.
static int testRealList(const char* packed, const std::string& results) {
    auto slurp = [](const std::string& p) {
        std::ifstream f(p, std::ios::binary);
        return std::string{std::istreambuf_iterator<char>(f), {}};
    };
    const std::string bytes = slurp(packed);
    HeadphoneList list;
    CHECK(list.load({reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()}));
    double worst = 0;
    for (std::size_t i = 0; i < list.size(); ++i) {
        const auto& it = list.item(i);
        const std::string n(it.name), base = results + "/" + std::string(it.source) + "/" + std::string(it.rig) + "/" + n + "/" + n;
        for (bool slider : {false, true}) {
            std::string text = slurp(base + (slider ? " FixedBandEQ.txt" : " ParametricEQ.txt"));
            CHECK(!text.empty(), "%s", base.c_str());
            // Read the source file here with nothing of the engine's own reader.
            struct F { FilterType t; double f, g, q; };
            std::vector<F> want;
            double preamp = 0;
            for (std::size_t at = 0; at < text.size();) {
                const std::size_t end = std::min(text.find('\n', at), text.size());
                const std::string line = text.substr(at, end - at);
                at = end + 1;
                char kind[8];
                double f, g, q;
                std::sscanf(line.c_str(), "Preamp: %lf", &preamp);
                if (std::sscanf(line.c_str(), "Filter %*d: ON %7s Fc %lf Hz Gain %lf dB Q %lf", kind, &f, &g, &q) == 4)
                    want.push_back({kind[0] == 'P' ? FilterType::Peak : kind[0] == 'L' ? FilterType::LowShelf : FilterType::HighShelf, f, g, q});
            }
            const Preset p = slider ? list.sliders(i) : list.bands(i);
            CHECK(std::abs(p.sound.preampDb - preamp) < 0.006, "%s", n.c_str());
            if (slider) {
                for (std::size_t k = 0; k < 10; ++k) CHECK(std::abs(p.sound.graphicGain[k] - want[k].g) < 0.006, "%s", n.c_str());
                continue;
            }
            const EqCurve curve(p.sound, 48000);
            for (double hz = 25; hz < 20000; hz *= 1.6) {
                double db = 0;
                for (const F& w : want) db += cookbookDb(w.t, w.f, w.g, w.q, 48000, hz);
                worst = std::max(worst, std::abs(db - curve.db(hz, Side::Left)));
            }
        }
    }
    CHECK(worst < 0.1);
    std::printf("%zu measurements, %zu models, worst difference from the source files %.4f dB\n%d checks, %d failed\n", list.size(),
                list.models(), worst, checks, failures);
    for (const char* device : {"WH-1000XM5", "AirPods Pro", "Galaxy Buds2 Pro (4F2A)", "JBL TUNE 760NC", "Momentum 4", "My Car"}) {
        const auto hit = list.suggest(device);
        std::printf("  device \"%s\": %s\n", device, hit.empty() ? "no suggestion" : std::string(list.item(hit[0]).name).c_str());
    }
    return failures != 0;
}

static void testSpeed() {
    for (double rate : {48000.0, 192000.0, 384000.0}) {
        Settings s;
        s.mode = EqMode::Parametric;
        s.parametricCount = 64;
        for (int i = 0; i < 64; ++i) s.parametric[i] = {FilterType::Peak, Side::Both, true, 30 * std::pow(2, i * 0.14), 3, 3};
        s.bassDb = s.trebleDb = 3;
        s.compOn = s.reverbOn = true;
        s.compFreq = 5000;
        for (bool envelope : {false, true}) {
            s.parametricOverlap = envelope ? Overlap::Envelope : Overlap::Cascade;
            s.blockSize = s.hiResBlockSize = 16384;
            Engine e;
            e.prepare(rate);
            const auto b0 = std::chrono::steady_clock::now();
            e.setSettings(s);
            const double build = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - b0).count();
            Sound x = noise(0.5, int(rate));
            run(e, x);
            x = noise(0.5, int(rate));
            const auto t0 = std::chrono::steady_clock::now();
            run(e, x);
            const double load = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() * 100;
            std::printf("  everything on, 64 bands, %s, %.0f Hz: uses %.1f%% of one core here, settings change %.0f ms\n",
                        envelope ? "Envelope" : "Cascade", rate, load, build);
#ifdef NDEBUG
            CHECK(load < 100);
#endif
        }
    }
}

int main(int argc, char** argv) {
    if (argc == 4 && !std::strcmp(argv[1], "list")) return testRealList(argv[2], argv[3]);
    const std::pair<const char*, void (*)()> groups[] = {
        {"eq", testEq}, {"envelope", testEnvelope}, {"tone", testTone}, {"dynamics", testDynamics}, {"space", testSpace},
        {"engine", testEngine}, {"presets", testPresets}, {"headphones", testHeadphones}, {"speed", testSpeed}};
    bool ran = false;
    for (auto [n, f] : groups)
        if (argc < 2 || !std::strcmp(argv[1], n)) std::printf("%s\n", n), f(), ran = true;
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures || !ran;
}
