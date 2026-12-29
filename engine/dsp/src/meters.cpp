// HEM Unleashed sound engine. GPL-3.0-or-later.
#include "hem/dsp/meters.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "fft.h"

namespace hem::dsp {
namespace {
constexpr auto relaxed = std::memory_order_relaxed;
float toDb(float v) { return 20 * std::log10(std::max(v, 1e-6f)); }
}  // namespace

void MeterLog::clear() { count_.store(0); }

void MeterLog::add(const Entry& e) {
    const auto n = count_.load(relaxed);
    Cell& c = cells_[n % kSize];
    // Zero marks a cell as being rewritten.
    c.endFrame.store(0, relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    c.left.store(e.peakLeft, relaxed);
    c.right.store(e.peakRight, relaxed);
    c.limiter.store(e.limiterGain, relaxed);
    c.compressor.store(e.compressorDb, relaxed);
    c.endFrame.store(e.endFrame, std::memory_order_release);
    count_.store(n + 1, std::memory_order_release);
}

bool MeterLog::read(std::uint64_t i, Entry& e) const {
    const auto n = count();
    if (i >= n || n - i >= kSize) return false;
    const Cell& c = cells_[i % kSize];
    e.endFrame = c.endFrame.load(std::memory_order_acquire);
    e.peakLeft = c.left.load(relaxed);
    e.peakRight = c.right.load(relaxed);
    e.limiterGain = c.limiter.load(relaxed);
    e.compressorDb = c.compressor.load(relaxed);
    std::atomic_thread_fence(std::memory_order_acquire);
    return e.endFrame != 0 && c.endFrame.load(relaxed) == e.endFrame;
}

MeterReading MeterReader::update(std::uint64_t heard) {
    const auto count = log_.count();
    if (next_ > count) {  // sound was restarted
        next_ = lastLimited_ = lastRefresh_ = 0;
        everLimited_ = refreshed_ = false;
        now_ = {};
    }
    if (count - next_ >= MeterLog::kSize) next_ = count - MeterLog::kSize + 1;
    float left = 0, right = 0, limiter = 1, comp = 0;
    bool any = false;
    for (MeterLog::Entry e; next_ < count; ++next_) {
        if (!log_.read(next_, e)) continue;
        if (e.endFrame > heard) break;
        any = true;
        left = std::max(left, e.peakLeft);
        right = std::max(right, e.peakRight);
        limiter = std::min(limiter, e.limiterGain);
        comp = std::min(comp, e.compressorDb);
        if (e.limiterGain < 0.999f) lastLimited_ = e.endFrame, everLimited_ = true;
    }
    if (any) {
        now_.peakLeftDb = toDb(left);
        now_.peakRightDb = toDb(right);
        now_.limiterDb = toDb(limiter);
        now_.compressorDb = comp;
    }
    if (!refreshed_ || heard >= lastRefresh_ + std::uint64_t(rate_ * 0.0995)) {
        refreshed_ = true;
        lastRefresh_ = heard;
        now_.limitLight = everLimited_ && heard < lastLimited_ + std::uint64_t(rate_ * 0.150);
    }
    return now_;
}

void SoundTap::clear() { count_.store(0); }

void SoundTap::write(const double* x, int frames) {
    const auto n = count_.load(relaxed);
    for (int i = 0; i < frames; ++i) {
        const auto at = ((n + i) % kFrames) * 2;
        data_[at].store(float(x[2 * i]), relaxed);
        data_[at + 1].store(float(x[2 * i + 1]), relaxed);
    }
    count_.store(n + frames, std::memory_order_release);
}

bool SoundTap::read(std::uint64_t end, float* out, int frames) const {
    constexpr std::uint64_t kRoom = 8192;  // the writer may still be adding while we copy
    const auto fresh = [&] {
        const auto n = count_.load(std::memory_order_acquire);
        return end <= n && end >= std::uint64_t(frames) && n + kRoom - (end - frames) <= kFrames;
    };
    if (!fresh()) return false;
    for (int i = 0; i < frames; ++i) {
        const auto at = ((end - frames + i) % kFrames) * 2;
        out[2 * i] = data_[at].load(relaxed);
        out[2 * i + 1] = data_[at + 1].load(relaxed);
    }
    std::atomic_thread_fence(std::memory_order_acquire);
    return fresh();
}

struct Spectrum::Impl {
    static int sizeFor(double rate) {
        int n = 4096;
        while (rate > 60000 && n < 32768) rate /= 2, n *= 2;
        return n;
    }
    explicit Impl(double r) : rate(r), fft(sizeFor(r)), x(fft.size()), window(fft.size()), frames(fft.size() * 2) {
        for (std::size_t i = 0; i < window.size(); ++i)
            window[i] = 0.5 - 0.5 * std::cos(2 * std::numbers::pi * double(i) / double(window.size()));
    }
    double rate;
    Fft fft;
    std::vector<Cplx> x;
    std::vector<double> window;
    std::vector<float> frames;
};

Spectrum::Spectrum(double sampleRate) : impl_(std::make_unique<Impl>(sampleRate)) {}
Spectrum::~Spectrum() = default;

bool Spectrum::read(const SoundTap& tap, std::uint64_t heard, float* bars, int count, double lowHz, double highHz) {
    auto& m = *impl_;
    const int n = int(m.fft.size());
    if (!tap.read(heard, m.frames.data(), n)) return false;
    for (int i = 0; i < n; ++i) m.x[i] = Cplx(m.frames[2 * i], m.frames[2 * i + 1]) * m.window[i];
    m.fft.forward(m.x.data());
    const double scale = 4.0 / n;  // Hann window: a full-scale sine reads 1
    auto power = [&](int k) {      // louder of the two sides
        const Cplx a = m.x[k], b = std::conj(m.x[(n - k) & (n - 1)]);
        return std::max(std::norm(a + b), std::norm(a - b)) * 0.25 * scale * scale;
    };
    const double perBin = m.rate / n;
    for (int i = 0; i < count; ++i) {
        const double lo = lowHz * std::pow(highHz / lowHz, double(i) / count) / perBin;
        const double hi = lowHz * std::pow(highHz / lowHz, double(i + 1) / count) / perBin;
        double p = 0;
        const int first = std::max(1, int(std::ceil(lo))), last = std::min(n / 2 - 1, int(std::floor(hi)));
        for (int k = first; k <= last; ++k) p = std::max(p, power(k));
        if (first > last) {  // bar narrower than one bin: read between its neighbours
            const double at = std::clamp((lo + hi) / 2, 1.0, n / 2 - 2.0);
            const int k = int(at);
            p = power(k) + (at - k) * (power(k + 1) - power(k));
        }
        bars[i] = float(10 * std::log10(std::max(p, 1e-12)));
    }
    return true;
}

}  // namespace hem::dsp
