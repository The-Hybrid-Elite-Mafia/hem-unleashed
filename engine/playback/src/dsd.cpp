// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/playback/dsd.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <cstring>
#include <numbers>

namespace hem::playback {

namespace {
constexpr uint8_t flip(uint8_t b) {
    b = uint8_t((b & 0xF0) >> 4 | (b & 0x0F) << 4);
    b = uint8_t((b & 0xCC) >> 2 | (b & 0x33) << 2);
    return uint8_t((b & 0xAA) >> 1 | (b & 0x55) << 1);
}
double bessel0(double x) {
    double sum = 1, t = 1;
    for (int k = 1; k < 50; ++k) {
        t *= (x / (2 * k)) * (x / (2 * k));
        sum += t;
    }
    return sum;
}
// Half-band low pass, Kaiser window, gain 2 so that zero-stuffing keeps the level.
std::vector<double> halfBand(int half, double beta) {
    const int n = 2 * half + 1;
    std::vector<double> h(static_cast<size_t>(n));
    double sum = 0;
    for (int i = 0; i < n; ++i) {
        const int k = i - half;
        const double s = k == 0 ? 0.5 : std::sin(std::numbers::pi * k / 2) / (std::numbers::pi * k);
        const double u = double(k) / (half + 1);
        h[size_t(i)] = s * bessel0(beta * std::sqrt(1 - u * u)) / bessel0(beta);
        sum += h[size_t(i)];
    }
    for (auto& v : h) v *= 2 / sum;
    return h;
}
}  // namespace

void DsdPacker::process(const double* l, const double* r, void* out, int frames) noexcept {
    auto* p = static_cast<uint8_t*>(out);
    const double* in[2] = {l, r};
    for (int i = 0; i < frames; ++i) {
        if (format_ == SampleFormat::DoP) {
            const uint32_t mark = marker_ ? 0xFAu : 0x05u;
            marker_ = !marker_;
            for (auto* c : in) {
                const uint32_t v = mark << 24 | uint32_t(c[i]) << 8;
                std::memcpy(p, &v, 4);
                p += 4;
            }
        } else {
            const auto a = uint32_t(l[i]), b = uint32_t(r[i]);
            uint8_t v[4] = {uint8_t(a >> 8), uint8_t(b >> 8), uint8_t(a), uint8_t(b)};
            if (format_ == SampleFormat::DsdLsb8)
                for (auto& x : v) x = flip(x);
            std::memcpy(p, v, 4);
            p += 4;
        }
    }
}

void DsdRemaster::Up2::reset() {
    std::fill(hist.begin(), hist.end(), 0.0);
    pos = 0;
}

int DsdRemaster::Up2::run(const double* in, int n, double* out) noexcept {
    // hist is kept twice over so the filter can read it in one straight line.
    const int half = int(taps.size()) / 2, len = int(hist.size()) / 2;
    for (int i = 0; i < n; ++i) {
        hist[size_t(pos)] = hist[size_t(pos + len)] = in[i];
        pos = (pos + 1) % len;
        const double* h = &hist[size_t(pos)];  // oldest first, h[len-1] is newest
        // Half is odd, so every second tap is zero except the middle one.
        double even = 0;
        for (int k = 0, j = len - 1; k < int(taps.size()); k += 2, --j) even += taps[size_t(k)] * h[j];
        out[i * 2] = even;
        out[i * 2 + 1] = taps[size_t(half)] * h[len - 1 - half / 2];
    }
    return n * 2;
}

bool DsdRemaster::prepare(int inRate, int dsdRate, int maxFrames) {
    if (inRate <= 0 || dsdRate % inRate) return false;
    factor_ = dsdRate / inRate;
    if (factor_ < 16 || factor_ > 1024 || !std::has_single_bit(unsigned(factor_))) return false;
    const int steps = std::countr_zero(unsigned(factor_));
    for (auto& c : ch_) {
        c.stages.clear();
        int rate = inRate;
        for (int s = 0; s < steps; ++s, rate *= 2) {
            // Sharp where music sits close to the edge, short further up.
            const int half = rate <= 50000 ? 127 : rate <= 100000 ? 47 : rate <= 200000 ? 23 : rate <= 800000 ? 11 : 7;
            Up2 u;
            u.taps = halfBand(half, rate <= 50000 ? 11 : 9);
            u.hist.assign(size_t(half + 2) * 2, 0.0);
            c.stages.push_back(std::move(u));
        }
    }
    // Noise shape: five zeros spread over 0..20 kHz, poles of a 5th-order Butterworth high pass
    // placed for a peak gain near 1.45, which keeps a one-bit loop steady.
    using C = std::complex<double>;
    const double w = 2 * std::numbers::pi * 20000.0 / dsdRate;
    std::array<C, 5> z = {C(1, 0), std::polar(1.0, w * 0.538), std::polar(1.0, -w * 0.538), std::polar(1.0, w * 0.906),
                          std::polar(1.0, -w * 0.906)};
    std::array<C, 5> p;
    const double wc = std::tan(std::numbers::pi * 0.0361);
    for (int k = 0; k < 5; ++k) {
        const C s = std::polar(wc, std::numbers::pi * (2 * k + 1) / 10 + std::numbers::pi / 2);
        p[size_t(k)] = (1.0 + s) / (1.0 - s);
    }
    auto poly = [](const std::array<C, 5>& roots) {
        std::array<C, 6> a{};
        a[0] = 1;
        for (int i = 0; i < 5; ++i)
            for (int j = i + 1; j > 0; --j) a[size_t(j)] -= roots[size_t(i)] * a[size_t(j - 1)];
        return a;
    };
    const auto a = poly(z), b = poly(p);
    for (size_t k = 0; k < 5; ++k) {
        b_[k] = b[k + 1].real();
        ab_[k] = a[k + 1].real() - b_[k];
    }
    a_.assign(size_t(maxFrames) * size_t(factor_), 0.0);
    bBuf_ = a_;
    reset();
    return true;
}

void DsdRemaster::reset() {
    for (auto& c : ch_) {
        for (auto& s : c.stages) s.reset();
        c.e = {};
        c.w = {};
    }
}

void DsdRemaster::modulate(Channel& c, const double* in, int n, double* words) noexcept {
    auto e = c.e, w = c.w;
    uint32_t word = 0;
    for (int i = 0; i < n; ++i) {
        // Full scale sits at half modulation, the usual DSD level; louder than that is held.
        const double u = std::clamp(in[i], -1.2, 1.2) * 0.5;
        double s = 0;
        for (size_t k = 0; k < 5; ++k) s += ab_[k] * e[k] - b_[k] * w[k];
        const double v = u + s, y = v >= 0 ? 1.0 : -1.0;
        double err = y - v;
        if (std::abs(err) > 8) {  // the loop ran away: start it afresh
            e = {};
            w = {};
            err = 0;
            s = 0;
            ++overloads_;
        }
        e = {err, e[0], e[1], e[2], e[3]};
        w = {s, w[0], w[1], w[2], w[3]};
        word = word << 1 | (y > 0 ? 1u : 0u);
        if ((i & 15) == 15) {
            *words++ = double(word & 0xFFFF);
            word = 0;
        }
    }
    c.e = e;
    c.w = w;
}

void DsdRemaster::process(const double* l, const double* r, int frames, double* wl, double* wr) noexcept {
    const double* in[2] = {l, r};
    double* words[2] = {wl, wr};
    for (size_t c = 0; c < 2; ++c) {
        std::copy_n(in[c], frames, a_.begin());
        int n = frames;
        double *from = a_.data(), *to = bBuf_.data();
        for (auto& s : ch_[c].stages) {
            n = s.run(from, n, to);
            std::swap(from, to);
        }
        modulate(ch_[c], from, n, words[c]);
    }
}

}  // namespace hem::playback
