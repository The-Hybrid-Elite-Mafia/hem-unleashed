// HEM Unleashed sound engine. GPL-3.0-or-later.
#include "fft.h"

#include <cmath>
#include <numbers>
#include <utility>

namespace hem::dsp {

Fft::Fft(std::size_t size) : n_(size), twiddle_(size / 2) {
    for (std::size_t i = 0; i < n_ / 2; ++i) {
        const double a = -2 * std::numbers::pi * double(i) / double(n_);
        twiddle_[i] = {std::cos(a), std::sin(a)};
    }
    for (std::size_t i = 1, j = 0; i < n_; ++i) {
        std::size_t bit = n_ >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            swap_.push_back(i);
            swap_.push_back(j);
        }
    }
}

template <bool Inverse>
void Fft::run(Cplx* x) const {
    for (std::size_t i = 0; i < swap_.size(); i += 2) std::swap(x[swap_[i]], x[swap_[i + 1]]);
    for (std::size_t half = 1; half < n_; half *= 2) {
        const std::size_t step = n_ / (half * 2);
        for (std::size_t start = 0; start < n_; start += half * 2) {
            for (std::size_t k = 0; k < half; ++k) {
                Cplx w = twiddle_[k * step];
                if constexpr (Inverse) w = std::conj(w);
                const Cplx t = mul(x[start + half + k], w);
                x[start + half + k] = x[start + k] - t;
                x[start + k] += t;
            }
        }
    }
}

template void Fft::run<false>(Cplx*) const;
template void Fft::run<true>(Cplx*) const;

}  // namespace hem::dsp
