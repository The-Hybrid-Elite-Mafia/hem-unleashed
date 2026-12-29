// HEM Unleashed sound engine. GPL-3.0-or-later.
#include "curve_filter.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "hem/dsp/filters.h"

namespace hem::dsp {
namespace {

int rateScale(double rate, double base) {
    int k = 1;
    while (rate > base * k * 1.05) k *= 2;
    return k;
}

// Four times the block size, so that narrow moves in the deep bass come out right. Longer costs
// a little work but no delay.
constexpr int kLong = 4;

int tapsFor(const Settings& s, double rate) {
    return kLong * (rate > 50000 ? s.hiResBlockSize * rateScale(rate, 96000) : s.blockSize);
}

}  // namespace

void CurveFilter::prepare(double sampleRate) {
    rate_ = sampleRate;
    block_ = 256 * rateScale(rate_, 48000);
    maxParts_ = kLong * 16384 * (rate_ > 50000 ? rateScale(rate_, 96000) : 1) / block_;
    fft_ = std::make_unique<Fft>(block_ * 2);
    const std::size_t all = std::size_t(maxParts_) * block_ * 2;
    for (auto& k : kernels_) {
        k.same.assign(all, {});
        k.diff.assign(all, {});
        k.parts = 0;
        k.busy = false;
    }
    pending_ = nullptr;
    current_ = nullptr;
    input_.assign(block_ * 2, {});
    history_.assign(all, {});
    work_.assign(block_ * 2, {});
    workNew_.assign(block_ * 2, {});
    output_.assign(block_, {});
    reset();
}

// Minimum-phase filter for the curve: no pre-ringing, the shortest natural decay.
std::vector<double> CurveFilter::impulse(const Settings& s, Side ear, int taps, int grid, bool fine) const {
    const Fft fft(grid);
    std::vector<Cplx> x(grid);
    const EqCurve curve(s, rate_);
    constexpr double toLog = std::numbers::ln10 / 20;
    auto level = [&](double bin) { return std::max(curve.db(bin * rate_ / grid, ear), -120.0) * toLog; };
    x[0] = level(0.25);
    // Every point at the low end. Higher up, points a thousandth of the frequency apart with straight
    // lines between, unless increased accuracy asks for all of them.
    for (int i = 1; i <= grid / 2;) {
        int step = 1;
        while (!fine && i >= step * 2048) step *= 2;
        x[i] = level(i);
        if (i + step <= grid / 2) {
            const double a = x[i].real(), b = step > 1 ? level(i + step) : 0;
            for (int k = 1; k < step; ++k) x[i + k] = a + (b - a) * k / step;
        }
        i += step;
    }
    for (int i = 1; i < grid / 2; ++i) x[grid - i] = x[i];
    fft.inverse(x.data());
    x[0] /= grid;
    x[grid / 2] /= grid;
    for (int i = 1; i < grid / 2; ++i) {
        x[i] = x[i].real() * 2 / grid;
        x[grid - i] = 0;
    }
    fft.forward(x.data());
    for (auto& v : x) v = std::exp(v);
    fft.inverse(x.data());
    std::vector<double> h(taps);
    const int tail = taps / 4;
    for (int i = 0; i < taps; ++i) {
        const int intoTail = i - (taps - tail);
        const double w = intoTail < 0 ? 1.0 : 0.5 + 0.5 * std::cos(std::numbers::pi * (intoTail + 1) / (tail + 1));
        h[i] = x[i].real() / grid * w;
    }
    return h;
}

void CurveFilter::build(const Settings& s) {
    const int taps = std::min(tapsFor(s, rate_), maxParts_ * block_);
    const bool fine = s.increasedAccuracy;
    const int grid = taps * 2;
    const auto left = impulse(s, Side::Left, taps, grid, fine);
    bool split = false;
    if (s.mode == EqMode::Parametric)
        for (int i = 0; i < s.parametricCount; ++i) split = split || (s.parametric[i].on && s.parametric[i].side != Side::Both);
    const auto right = split ? impulse(s, Side::Right, taps, grid, fine) : left;

    // The audio thread holds at most two and one can be waiting, so one of four is always free.
    Kernel* k = nullptr;
    for (auto& c : kernels_)
        if (!c.busy.load(std::memory_order_acquire)) k = &c;
    if (!k) return;
    k->busy.store(true, std::memory_order_relaxed);
    k->parts = taps / block_;
    k->split = split;
    const int size = block_ * 2;
    const double scale = 1.0 / size;
    std::fill(k->same.begin(), k->same.end(), Cplx{});
    std::fill(k->diff.begin(), k->diff.end(), Cplx{});
    for (int p = 0; p < k->parts; ++p) {
        Cplx* a = &k->same[std::size_t(p) * size];
        Cplx* b = &k->diff[std::size_t(p) * size];
        for (int i = 0; i < block_; ++i) {
            const double l = left[p * block_ + i], r = right[p * block_ + i];
            a[i] = (l + r) * 0.5 * scale;
            b[i] = (l - r) * 0.5 * scale;
        }
        fft_->forward(a);
        if (split) fft_->forward(b);
    }
    if (Kernel* unused = pending_.exchange(k, std::memory_order_acq_rel)) unused->busy.store(false, std::memory_order_release);
}

void CurveFilter::reset() {
    fill_ = head_ = filled_ = 0;
    std::fill(input_.begin(), input_.end(), Cplx{});
    std::fill(output_.begin(), output_.end(), Cplx{});
}

void CurveFilter::process(double* x, int n) {
    for (int i = 0; i < n; ++i) {
        input_[block_ + fill_] = {x[2 * i], x[2 * i + 1]};
        x[2 * i] = output_[fill_].real();
        x[2 * i + 1] = output_[fill_].imag();
        if (++fill_ == block_) {
            runBlock();
            fill_ = 0;
        }
    }
}

void CurveFilter::convolve(const Kernel& k, std::vector<Cplx>& out) {
    const int size = block_ * 2;
    std::fill(out.begin(), out.end(), Cplx{});
    const int parts = std::min(k.parts, filled_);
    for (int p = 0; p < parts; ++p) {
        const Cplx* z = &history_[std::size_t((head_ - p + maxParts_) % maxParts_) * size];
        const Cplx* a = &k.same[std::size_t(p) * size];
        for (int i = 0; i < size; ++i) out[i] += mul(z[i], a[i]);
        if (k.split) {
            const Cplx* b = &k.diff[std::size_t(p) * size];
            for (int i = 0; i < size; ++i) out[i] += mul(std::conj(z[(size - i) & (size - 1)]), b[i]);
        }
    }
    fft_->inverse(out.data());
}

void CurveFilter::runBlock() {
    const int size = block_ * 2;
    head_ = (head_ + 1) % maxParts_;
    filled_ = std::min(filled_ + 1, maxParts_);
    Cplx* z = &history_[std::size_t(head_) * size];
    std::copy(input_.begin(), input_.end(), z);
    std::copy(input_.begin() + block_, input_.end(), input_.begin());
    fft_->forward(z);

    Kernel* next = pending_.exchange(nullptr, std::memory_order_acq_rel);
    if (!current_) std::swap(current_, next);
    if (!current_) {  // nothing built yet: pass the sound through, equally late
        std::copy(input_.begin(), input_.begin() + block_, output_.begin());
        return;
    }
    convolve(*current_, work_);
    if (next) {
        convolve(*next, workNew_);
        for (int i = 0; i < block_; ++i) {
            const double t = 0.5 - 0.5 * std::cos(std::numbers::pi * (i + 0.5) / block_);
            output_[i] = work_[block_ + i] * (1 - t) + workNew_[block_ + i] * t;
        }
        current_->busy.store(false, std::memory_order_release);
        current_ = next;
    } else {
        std::copy(work_.begin() + block_, work_.end(), output_.begin());
    }
}

}  // namespace hem::dsp
