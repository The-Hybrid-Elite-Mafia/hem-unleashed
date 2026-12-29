// HEM Unleashed sound engine. GPL-3.0-or-later.
#pragma once
#include <complex>
#include <cstddef>
#include <vector>

namespace hem::dsp {

using Cplx = std::complex<double>;

// In-place power-of-two FFT. The tables are built once; run() allocates nothing.
class Fft {
public:
    explicit Fft(std::size_t size);
    std::size_t size() const { return n_; }
    void forward(Cplx* x) const { run<false>(x); }
    void inverse(Cplx* x) const { run<true>(x); }  // not scaled: divide by size()

private:
    template <bool Inverse>
    void run(Cplx* x) const;
    std::size_t n_;
    std::vector<Cplx> twiddle_;
    std::vector<std::size_t> swap_;
};

// std::complex multiplication checks for infinities; this one just multiplies.
inline Cplx mul(Cplx a, Cplx b) {
    return {a.real() * b.real() - a.imag() * b.imag(), a.real() * b.imag() + a.imag() * b.real()};
}

}  // namespace hem::dsp
