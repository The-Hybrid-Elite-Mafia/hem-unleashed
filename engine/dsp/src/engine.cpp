// HEM Unleashed sound engine. GPL-3.0-or-later.
#include "hem/dsp/engine.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>

#include "band_bank.h"
#include "curve_filter.h"
#include "dynamics.h"
#include "reverb.h"

#if defined(__SSE2__) || defined(_M_X64)
#include <emmintrin.h>
#endif

namespace hem::dsp {
namespace {

// Numbers too tiny to hear can be very slow to compute with. Treat them as zero while we run.
class TinyIsZero {
public:
#if defined(__SSE2__) || defined(_M_X64)
    TinyIsZero() : old_(_mm_getcsr()) { _mm_setcsr(old_ | 0x8040); }
    ~TinyIsZero() { _mm_setcsr(old_); }

private:
    unsigned old_;
#elif defined(__aarch64__)
    TinyIsZero() {
        __asm__ volatile("mrs %0, fpcr" : "=r"(old_));
        __asm__ volatile("msr fpcr, %0" : : "r"(old_ | (1ull << 24)));
    }
    ~TinyIsZero() { __asm__ volatile("msr fpcr, %0" : : "r"(old_)); }

private:
    std::uint64_t old_;
#elif defined(__arm__) && defined(__ARM_FP)
    TinyIsZero() {
        __asm__ volatile("vmrs %0, fpscr" : "=r"(old_));
        __asm__ volatile("vmsr fpscr, %0" : : "r"(old_ | (1u << 24)));
    }
    ~TinyIsZero() { __asm__ volatile("vmsr fpscr, %0" : : "r"(old_)); }

private:
    std::uint32_t old_;
#else
    TinyIsZero() {}
#endif
};

struct Plan {  // what the audio thread needs, worked out beforehand
    Settings s;
    double preamp = 1;
    double bassDb = 0, trebleDb = 0;
};

// Newest-value mailbox: the writer never waits for the reader, nor the reader for the writer.
class Mailbox {
public:
    void put(const Plan& p) {
        slot_[back_] = p;
        back_ = middle_.exchange(back_ | kNew, std::memory_order_acq_rel) & 3;
    }
    const Plan* take() {
        if (!(middle_.load(std::memory_order_relaxed) & kNew)) return nullptr;
        front_ = middle_.exchange(front_, std::memory_order_acq_rel) & 3;
        return &slot_[front_];
    }

private:
    static constexpr int kNew = 4;
    Plan slot_[3];
    int back_ = 0, front_ = 2;
    std::atomic<int> middle_{1};
};

enum Path { kDry, kSliders, kBands, kCurve, kPaths };

Path pathFor(const Settings& s) {
    if (!s.eqOn) return kDry;
    if (s.mode == EqMode::Graphic) return s.graphicOverlap == Overlap::Envelope ? kCurve : kSliders;
    return s.parametricOverlap == Overlap::Envelope ? kCurve : kBands;
}

bool sameCurve(const Settings& a, const Settings& b) {
    if (a.mode != b.mode || a.blockSize != b.blockSize || a.hiResBlockSize != b.hiResBlockSize ||
        a.increasedAccuracy != b.increasedAccuracy)
        return false;
    if (a.mode == EqMode::Graphic)
        return a.graphicCount == b.graphicCount &&
               std::equal(a.graphicFreq.begin(), a.graphicFreq.begin() + a.graphicCount, b.graphicFreq.begin()) &&
               std::equal(a.graphicGain.begin(), a.graphicGain.begin() + a.graphicCount, b.graphicGain.begin());
    return a.parametricCount == b.parametricCount &&
           std::equal(a.parametric.begin(), a.parametric.begin() + a.parametricCount, b.parametric.begin(),
                      [](const Band& x, const Band& y) {
                          return x.type == y.type && x.side == y.side && x.on == y.on && x.freq == y.freq &&
                                 x.gain == y.gain && x.q == y.q;
                      });
}

}  // namespace

struct Engine::Impl {
    // Control side
    mutable std::mutex control;  // never touched by the audio thread
    Settings settings, builtFor;
    bool curveBuilt = false;
    Mailbox mail;

    // Audio side
    double rate = 48000;
    int inTick = 0;
    Smooth preamp, left, right, side, volume;
    BandBank sliders, bands, tone;
    CurveFilter curve;
    Compressor compressor;
    Reverb reverb;
    Limiter limiter;
    double pathGain[kPaths]{1, 0, 0, 0};
    Path path = kDry;
    double pathStep = 1;
    int hop = 240, hopFill = 0;
    MeterLog::Entry meter;
    MeterLog log;
    SoundTap tap;
    std::atomic<std::uint64_t> out{0};
    std::atomic<int> latency{0};

    void send() {
        Plan p;
        p.s = settings;
        Settings& s = p.s;
        if (!s.processing) {
            s.eqOn = s.toneOn = s.compOn = s.mono = s.reverbOn = s.volumeOn = s.limiterOn = false;
            s.balance = s.stereoExpand = 0;
        }
        p.preamp = s.eqOn ? dbToGain(s.preampDb - eqTrimDb(s, rate)) : 1.0;
        const double ease = s.smoothToneGains ? toneEase(s.volumeOn ? s.volume : s.systemVolume) : 1.0;
        p.bassDb = s.toneOn ? s.bassDb * (s.bassDb > 0 ? ease : 1) : 0;
        p.trebleDb = s.toneOn ? s.trebleDb * (s.trebleDb > 0 ? ease : 1) : 0;
        if (pathFor(s) == kCurve && !(curveBuilt && sameCurve(s, builtFor))) {
            curve.build(s);
            builtFor = s;
            curveBuilt = true;
        }
        mail.put(p);
    }

    void apply(const Plan& p) {
        const Settings& s = p.s;
        preamp.to(p.preamp);
        for (int i = 0; i < kMaxGraphicBands; ++i)
            sliders.set(i, {FilterType::Peak, Side::Both, i < s.graphicCount, s.graphicFreq[i] > 0 ? s.graphicFreq[i] : 1000,
                            s.graphicGain[i], i < s.graphicCount ? graphicBandQ(s, i) : 1.0});
        for (int i = 0; i < kMaxParametricBands; ++i) {
            Band b = s.parametric[i];
            b.on = b.on && i < s.parametricCount;
            bands.set(i, b);
        }
        tone.set(0, {FilterType::LowShelf, Side::Both, true, s.bassFreq, p.bassDb, s.bassQ});
        tone.set(1, {FilterType::HighShelf, Side::Both, true, s.trebleFreq, p.trebleDb, s.trebleQ});
        const Path next = pathFor(s);
        if (next != path) {
            path = next;
            if (pathGain[next] == 0) {
                if (next == kSliders) sliders.reset();
                if (next == kBands) bands.reset();
                if (next == kCurve) curve.reset();
            }
        }
        compressor.set(s);
        left.to(s.balance > 0 ? 1 - s.balance : 1);
        right.to(s.balance < 0 ? 1 + s.balance : 1);
        side.to(s.mono ? 0 : 1 + s.stereoExpand);
        reverb.set(s);
        volume.to(s.volumeOn ? volumeGain(s.volume) : 1);
        limiter.set(s.limiterOn);
        latency.store(limiter.latency() + (path == kCurve ? curve.latency() : 0), std::memory_order_relaxed);
    }

    void prepare(double sampleRate) {
        rate = std::isfinite(sampleRate) ? std::clamp(sampleRate, 8000.0, 768000.0) : 48000.0;
        inTick = 0;
        for (auto* p : {&preamp, &left, &right, &side, &volume}) p->setTime(0.010, rate);
        sliders.prepare(kMaxGraphicBands, rate);
        bands.prepare(kMaxParametricBands, rate);
        tone.prepare(2, rate);
        curve.prepare(rate);
        compressor.prepare(rate);
        reverb.prepare(rate);
        limiter.prepare(rate);
        pathStep = 1 / (0.020 * rate);
        hop = std::max(1, int(rate / 200));
        hopFill = 0;
        meter = {};
        log.clear();
        tap.clear();
        out = 0;
        curveBuilt = false;
        send();
        // Begin exactly on the settings, with nothing gliding.
        apply(*mail.take());
        for (auto* p : {&preamp, &left, &right, &side, &volume}) p->snap(p->target());
        for (auto& g : pathGain) g = 0;
        pathGain[path] = 1;
        sliders.reset();
        bands.reset();
        tone.reset();
        compressor.settle();
        reverb.settle();
    }

    void equalize(double* x, int n) {
        double total = 0;
        int active = 0;
        for (double g : pathGain) active += g > 0, total += g;
        if (active == 1 && pathGain[path] == 1) return runPath(path, x, n);
        double in[2 * kTick], mix[2 * kTick]{};
        std::copy(x, x + 2 * n, in);
        double from[kPaths], to[kPaths], toTotal = 0;
        for (int p = 0; p < kPaths; ++p) {
            from[p] = pathGain[p] / std::max(total, 1e-12);
            pathGain[p] = p == path ? std::min(1.0, pathGain[p] + pathStep * n) : std::max(0.0, pathGain[p] - pathStep * n);
            toTotal += pathGain[p];
        }
        for (int p = 0; p < kPaths; ++p) {
            to[p] = pathGain[p] / toTotal;
            if (from[p] == 0 && to[p] == 0) continue;
            std::copy(in, in + 2 * n, x);
            runPath(Path(p), x, n);
            for (int i = 0; i < n; ++i) {
                const double g = from[p] + (to[p] - from[p]) * (i + 1) / n;
                mix[2 * i] += g * x[2 * i];
                mix[2 * i + 1] += g * x[2 * i + 1];
            }
        }
        std::copy(mix, mix + 2 * n, x);
    }

    void runPath(Path p, double* x, int n) {
        if (p == kSliders) sliders.process(x, n);
        if (p == kBands) bands.process(x, n);
        if (p == kCurve) curve.process(x, n);
    }

    void run(double* x, int n) {  // n <= kTick, never crossing a tick
        if (inTick == 0) {
            if (const Plan* p = mail.take()) apply(*p);
            if (pathGain[kSliders] > 0 || path == kSliders) sliders.tick();
            if (pathGain[kBands] > 0 || path == kBands) bands.tick();
            tone.tick();
            compressor.tick();
            reverb.tick();
        }
        inTick = (inTick + n) % kTick;

        for (int i = 0; i < 2 * n; ++i)  // one broken sample must not poison the filters
            x[i] = std::isfinite(x[i]) ? std::clamp(x[i], -1000.0, 1000.0) : 0.0;
        if (preamp.moving() || preamp.value() != 1)
            for (int i = 0; i < n; ++i) {
                const double g = preamp.next();
                x[2 * i] *= g;
                x[2 * i + 1] *= g;
            }
        equalize(x, n);
        tone.process(x, n);
        compressor.process(x, n);
        if (side.moving() || side.value() != 1)
            for (int i = 0; i < n; ++i) {
                const double mid = (x[2 * i] + x[2 * i + 1]) * 0.5, s = (x[2 * i] - x[2 * i + 1]) * 0.5 * side.next();
                x[2 * i] = mid + s;
                x[2 * i + 1] = mid - s;
            }
        if (left.moving() || right.moving() || left.value() != 1 || right.value() != 1)
            for (int i = 0; i < n; ++i) {
                x[2 * i] *= left.next();
                x[2 * i + 1] *= right.next();
            }
        reverb.process(x, n);
        if (volume.moving() || volume.value() != 1)
            for (int i = 0; i < n; ++i) {
                const double g = volume.next();
                x[2 * i] *= g;
                x[2 * i + 1] *= g;
            }
        limiter.process(x, n);
        tap.write(x, n);
        const auto start = out.load(std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) {
            meter.peakLeft = std::max(meter.peakLeft, float(std::abs(x[2 * i])));
            meter.peakRight = std::max(meter.peakRight, float(std::abs(x[2 * i + 1])));
        }
        out.store(start + n, std::memory_order_release);
        if ((hopFill += n) >= hop) {
            hopFill = 0;
            meter.endFrame = start + n;
            meter.limiterGain = float(limiter.takeLowestGain());
            meter.compressorDb = float(compressor.takeReductionDb());
            log.add(meter);
            meter = {};
        }
    }

    template <class T>
    void process(T* stereo, int frames) {
        const TinyIsZero guard;
        double x[2 * kTick];
        while (frames > 0) {
            const int n = std::min(frames, kTick - inTick);
            for (int i = 0; i < 2 * n; ++i) x[i] = stereo[i];
            run(x, n);
            for (int i = 0; i < 2 * n; ++i) stereo[i] = T(x[i]);
            stereo += 2 * n;
            frames -= n;
        }
    }
};

Engine::Engine() : impl_(std::make_unique<Impl>()) { impl_->prepare(48000); }
Engine::~Engine() = default;

void Engine::prepare(double sampleRate) {
    const std::lock_guard lock(impl_->control);
    impl_->prepare(sampleRate);
}

double Engine::sampleRate() const { return impl_->rate; }

void Engine::setSettings(const Settings& s) {
    const std::lock_guard lock(impl_->control);
    impl_->settings = s;
    sanitize(impl_->settings);
    impl_->send();
}

Settings Engine::settings() const {
    const std::lock_guard lock(impl_->control);
    return impl_->settings;
}

void Engine::process(float* x, int frames) noexcept { impl_->process(x, frames); }
void Engine::process(double* x, int frames) noexcept { impl_->process(x, frames); }
int Engine::latencyFrames() const { return impl_->latency.load(std::memory_order_relaxed); }
std::uint64_t Engine::framesOut() const { return impl_->out.load(std::memory_order_acquire); }
const MeterLog& Engine::meterLog() const { return impl_->log; }
const SoundTap& Engine::soundTap() const { return impl_->tap; }

}  // namespace hem::dsp
