// HEM Unleashed. GPL-3.0-or-later. Two pretend devices with clocks that disagree. Runs on any computer.
#include <atomic>
#include <cstdio>
#include <cmath>
#include <vector>
#include <thread>
#include "../src/drift.h"
using hem::win::Drift;
static std::atomic<int> bad = 0;
static void check(bool ok, const char* what, double got, const char* where = "") { std::printf("%s  %s: %g  %s\n", ok ? "ok  " : "FAIL", what, got, where); bad += !ok; }

static double jit() { static thread_local unsigned r = 1; r = r * 1103515245u + 12345u; return ((r >> 16) & 1023) / 1023. * .0005; }  // threads never wake exactly on time
// Sound in at inRate*(1+off), 10 ms lumps; out at outRate, 10 ms lumps. Returns how pure a 997 Hz tone comes out, in dB.
static void run(double inRate, double outRate, double off, const char* name) {
    Drift d; const int lumpIn = int(inRate / 100), lumpOut = int(outRate / 100); const int target = lumpIn + int(inRate * .003);
    d.prepare(inRate, outRate, target);
    const int seconds = 60; std::vector<float> in(lumpIn * 2), out(lumpOut * 2), tail;
    double ti = 0, to = .0037, ph = 0;
    double low = 1e9, high = 0;
    while (to < seconds) {
        if (ti <= to) { for (int i = 0; i < lumpIn; ++i) { in[i * 2] = in[i * 2 + 1] = float(.5 * std::sin(ph)); ph += 2 * M_PI * 997 / inRate; } d.put(in.data(), 2, lumpIn, ti + jit()); ti += .01 / (1 + off); }
        else { d.take(out.data(), lumpOut, to + jit()); to += .01; if (to > 30) { for (int i = 0; i < lumpOut; ++i) tail.push_back(out[i * 2]); low = std::fmin(low, d.waitingFrames()); high = std::fmax(high, d.waitingFrames()); } }
    }
    check(d.ranDry() == 0 && d.skips() == 0, "never ran dry or skipped", d.ranDry() + d.skips(), name);
    check(high < (target + 32) * 1.25 + 20, "wait stays short, ms", high / inRate * 1000, name);
    // Fit the tone over half seconds (its pitch moves with the clocks) and see what is left.
    const std::size_t n = std::size_t(outRate / 2); double worst = -200;
    for (std::size_t s = 0; s + n <= tail.size(); s += n) {
        double f = 997 * (1 + off), best = 1e9;
        for (double span = .002, c = f; span > 1e-9; span *= .3) { double bf = c;
            for (int k = -5; k <= 5; ++k) { const double w = 2 * M_PI * c * (1 + span * k / 5) / outRate; double a = 0, b = 0, e = 0; for (std::size_t i = 0; i < n; ++i) { a += tail[s + i] * std::sin(w * i); b += tail[s + i] * std::cos(w * i); } a *= 2. / n; b *= 2. / n;
                for (std::size_t i = 0; i < n; ++i) { const double q = tail[s + i] - a * std::sin(w * i) - b * std::cos(w * i); e += q * q; } e /= n; if (e < best) { best = e; bf = c * (1 + span * k / 5); } } c = bf; }
        worst = std::fmax(worst, 10 * std::log10(best / .125));
    }
    check(worst < -70, "what is not the tone, dB", worst, name);
}
int main() {
    std::thread all[] = {std::thread(run, 48000, 48000, 0, "same speed"), std::thread(run, 48000, 48000, 2e-4, "in 200 ppm fast"), std::thread(run, 48000, 48000, -2e-4, "in 200 ppm slow"),
                         std::thread(run, 48000, 44100, 1e-4, "48 to 44.1"), std::thread(run, 48000, 96000, -1e-4, "48 to 96")};
    for (auto& t : all) t.join();
    Drift d; d.prepare(48000, 48000, 480); std::vector<float> o(960, 1.f); d.take(o.data(), 480, 0); check(o[0] == 0 && o[959] == 0, "silence when nothing came", 0);
    return bad != 0;
}
