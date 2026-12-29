// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Last step before the device: 64-bit float to the device's own number format.
#include <array>
#include <cstdint>

#include "types.h"

namespace hem::playback {

enum class Dither { None, Rectangular, Triangular, HighPassTriangular, ShapedSoft, ShapedStrong, Gaussian, ShapedSimple, ShapedDeep };

class Quantizer {
public:
    void prepare(SampleFormat f, Dither d, double sampleRate, uint32_t seed = 0x9E3779B9u);
    void process(const double* left, const double* right, void* interleavedOut, int frames) noexcept;  // no allocation
    Dither dither() const { return dither_; }

private:
    template <int Bits, class Put>
    void run(const double* l, const double* r, int frames, Put put) noexcept;
    double white() noexcept;  // -0.5 to 0.5
    SampleFormat format_ = SampleFormat::F32;
    Dither dither_ = Dither::None;
    uint32_t rng_ = 1;
    std::array<double, 2> last_{};
    std::array<double, 4> shape_{};
    std::array<std::array<double, 4>, 2> err_{};
};

}  // namespace hem::playback
