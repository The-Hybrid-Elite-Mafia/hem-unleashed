// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "beat.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <numbers>
#include <vector>

namespace hem::rig {
std::string ourBeat() {
    constexpr int kRate = 44100, kSteps = 128;  // sixteen steps in a bar
    const double step = 60 / 142. / 4; const size_t n = size_t(std::llround(step * kSteps * kRate)); const double two = 2 * std::numbers::pi;
    std::vector<float> l(n), r(n); uint32_t dice = 77; auto noise = [&] { dice = dice * 1664525 + 1013904223; return double(int32_t(dice)) / 2147483648.; };
    // Every sound may ring past the end: it goes on at the start, so the loop has no seam.
    auto put = [&](double at, double secs, double left, double right, auto&& sound) {
        const size_t from = size_t(at * step * kRate), len = size_t(secs * kRate);
        for (size_t i = 0; i < len; i++) { const double t = double(i) / kRate, v = sound(t) * std::min(1., (secs - t) / .01); l[(from + i) % n] += float(v * left); r[(from + i) % n] += float(v * right); }
    };
    auto note = [](double half) { return 440 * std::pow(2, (half - 69) / 12); };
    const double roots[] = {29, 29, 32, 27, 29, 29, 24, 27};
    for (int bar = 0; bar < 8; bar++) {
        const int s = bar * 16; const double f = note(roots[bar]);
        for (double k : {0., 6., 10.}) {
            put(s + k, .35, .8, .8, [&](double t) { return std::sin(two * (46 * t + 150 / 38. * (1 - std::exp(-38 * t)))) * std::exp(-t * 9); });
            put(s + k, k == 0 ? .62 : .42, .5, .5, [&](double t) { return std::tanh(1.9 * std::sin(two * f * t) * std::exp(-t * 2.4)) * std::min(1., t / .004); });
        }
        if (bar % 2) put(s + 14, .3, .75, .75, [&](double t) { return std::sin(two * (46 * t + 150 / 38. * (1 - std::exp(-38 * t)))) * std::exp(-t * 11); });
        for (int k : {4, 12}) put(s + k, .28, .36, .36, [&, low = 0.](double t) mutable { low += .45 * (noise() - low); return (noise() * .5 + low) * (std::exp(-t * 17) + .5 * std::exp(-std::abs(t - .013) * 320)); });
        for (int k = 0; k < 32; k++) {
            if (k % 2 && !((bar % 4 == 3 && k > 22) || k == 13 || k == 27)) continue;
            const double pan = .5 + .25 * std::sin(k * 1.3); put(s + k * .5, .07, .16 * (1 - pan) * 2, .16 * pan * 2, [&, last = 0.](double t) mutable { const double x = noise(), y = x - last; last = x; return y * std::exp(-t * (k % 8 == 4 ? 34 : 70)); });
        }
        const int bell[] = {0, 3, 7, 12, 10, 7, 3, 7};
        for (int k = 0; k < 8; k++) {
            if ((bar * 3 + k * 5) % 7 == 0) continue;
            const double h = note(roots[bar] + 36 + bell[k]); put(s + k * 2, .9, k % 2 ? .06 : .12, k % 2 ? .12 : .06, [&](double t) { return std::sin(two * h * t + 1.6 * std::exp(-t * 6) * std::sin(two * h * 3.01 * t)) * std::exp(-t * 4.5) * std::min(1., t / .002); });
        }
        for (int v : {0, 7, 15}) { const double h = note(roots[bar] + 24 + v); put(s, 16 * step + .25, .045, .045, [&](double t) { const double up = std::min(1., t / .2) * std::min(1., (16 * step + .25 - t) / .25); return (std::sin(two * h * t) + .5 * std::sin(two * h * 1.004 * t) + .33 * std::sin(two * h * 2 * t)) * up * (.6 + .4 * std::sin(two * t / (step * 8))); }); }
    }
    float top = 0; for (size_t i = 0; i < n; i++) l[i] = std::tanh(l[i]), r[i] = std::tanh(r[i]), top = std::max({top, std::abs(l[i]), std::abs(r[i])});
    std::string w(44 + n * 4, '\0'); auto put32 = [&](size_t at, uint32_t v) { std::memcpy(&w[at], &v, 4); }; auto put16 = [&](size_t at, uint16_t v) { std::memcpy(&w[at], &v, 2); };
    std::memcpy(&w[0], "RIFF", 4); put32(4, uint32_t(36 + n * 4)); std::memcpy(&w[8], "WAVEfmt ", 8); put32(16, 16); put16(20, 1); put16(22, 2); put32(24, kRate); put32(28, kRate * 4); put16(32, 4); put16(34, 16); std::memcpy(&w[36], "data", 4); put32(40, uint32_t(n * 4));
    for (size_t i = 0; i < n; i++) { put16(44 + i * 4, uint16_t(int16_t(std::lround(l[i] / top * 29000)))); put16(46 + i * 4, uint16_t(int16_t(std::lround(r[i] / top * 29000)))); }
    return w;
}
}  // namespace hem::rig
