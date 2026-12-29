// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/playback/dither.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>

namespace hem::playback {

const char* name(SampleFormat f) {
    switch (f) {
        case SampleFormat::S16: return "16 bit";
        case SampleFormat::S24: return "24 bit";
        case SampleFormat::S24in32: return "24 bit in 32";
        case SampleFormat::S32: return "32 bit";
        case SampleFormat::F32: return "32 bit float";
        case SampleFormat::DoP: return "DSD over PCM";
        default: return "DSD";
    }
}

void Quantizer::prepare(SampleFormat f, Dither d, double rate, uint32_t seed) {
    format_ = f;
    dither_ = d;
    rng_ = seed ? seed : 1;
    last_ = {};
    err_ = {};
    shape_ = {};
    // Noise shaping: pairs of zeros push the rounding noise away from where hearing is sharpest.
    // Our own choice of two notches, moved to fit the sample rate.
    auto pair = [&](double hz, double r) {
        const double w = 2 * std::numbers::pi * std::min(hz / rate, 0.45);
        return std::array<double, 2>{-2 * r * std::cos(w), r * r};
    };
    if (d == Dither::ShapedSoft) {
        const auto a = pair(3500, 0.80);
        shape_ = {a[0], a[1], 0, 0};
    } else if (d == Dither::ShapedStrong) {
        const auto a = pair(3300, 0.93), b = pair(11500, 0.80);
        shape_ = {a[0] + b[0], a[1] + b[1] + a[0] * b[0], a[0] * b[1] + a[1] * b[0], a[1] * b[1]};
    } else if (d == Dither::ShapedSimple) {
        shape_ = {-1, 0, 0, 0};  // quieter toward the bass, louder toward the top
    } else if (d == Dither::ShapedDeep) {
        const auto a = pair(3800, 0.98), b = pair(12500, 0.90);
        shape_ = {a[0] + b[0], a[1] + b[1] + a[0] * b[0], a[0] * b[1] + a[1] * b[0], a[1] * b[1]};
    }
}

double Quantizer::white() noexcept {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return (double(rng_) - 2147483648.0) / 4294967296.0;
}

template <int Bits, class Put>
void Quantizer::run(const double* l, const double* r, int frames, Put put) noexcept {
    constexpr double scale = double(int64_t(1) << (Bits - 1)), hi = scale - 1, lo = -scale;
    const double* in[2] = {l, r};
    const bool shaped = dither_ == Dither::ShapedSoft || dither_ == Dither::ShapedStrong || dither_ == Dither::ShapedSimple || dither_ == Dither::ShapedDeep;
    for (int i = 0; i < frames; ++i)
        for (int c = 0; c < 2; ++c) {
            const double x = in[c][i] * scale;
            double noise = 0;
            switch (dither_) {
                case Dither::None: break;
                case Dither::Rectangular: noise = white(); break;
                case Dither::HighPassTriangular: {
                    const double n = white();
                    noise = n - last_[size_t(c)];
                    last_[size_t(c)] = n;
                    break;
                }
                case Dither::Gaussian: noise = (white() + white() + white() + white() + white() + white()) * 0.70710678118654752; break;  // half a step
                default: noise = white() + white(); break;
            }
            double q;
            if (shaped) {
                auto& e = err_[size_t(c)];
                const double v = x + shape_[0] * e[0] + shape_[1] * e[1] + shape_[2] * e[2] + shape_[3] * e[3];
                q = std::floor(v + noise + 0.5);
                e = {std::clamp(q - v, -4.0, 4.0), e[0], e[1], e[2]};
                // e holds output minus wanted; adding shape*e gives the noise the shape 1 + sum(shape z^-k).
            } else {
                q = std::floor(x + noise + 0.5);
            }
            // Not-a-number never reaches the device.
            put(int32_t(std::isfinite(q) ? std::clamp(q, lo, hi) : 0.0));
        }
}

void Quantizer::process(const double* l, const double* r, void* out, int frames) noexcept {
    auto* p = static_cast<uint8_t*>(out);
    auto put32 = [&](uint32_t v) {
        std::memcpy(p, &v, 4);
        p += 4;
    };
    switch (format_) {
        case SampleFormat::S16:
            run<16>(l, r, frames, [&](int32_t v) {
                const auto s = int16_t(v);
                std::memcpy(p, &s, 2);
                p += 2;
            });
            break;
        case SampleFormat::S24:
            run<24>(l, r, frames, [&](int32_t v) {
                p[0] = uint8_t(v);
                p[1] = uint8_t(v >> 8);
                p[2] = uint8_t(v >> 16);
                p += 3;
            });
            break;
        case SampleFormat::S24in32:
            run<24>(l, r, frames, [&](int32_t v) { put32(uint32_t(v) << 8); });
            break;
        case SampleFormat::S32:
            run<32>(l, r, frames, [&](int32_t v) { put32(uint32_t(v)); });
            break;
        default:
            for (int i = 0; i < frames; ++i)
                for (double v : {l[i], r[i]}) {
                    const float f = std::isfinite(v) ? float(v) : 0.0f;
                    std::memcpy(p, &f, 4);
                    p += 4;
                }
    }
}

}  // namespace hem::playback
