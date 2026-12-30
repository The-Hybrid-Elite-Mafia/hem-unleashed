// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Two sound devices never run at exactly the same speed. This sits between them: one thread puts sound in,
// the other takes it out a tiny bit faster or slower, so the wait in between stays short and never runs dry.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace hem::win {

class Drift {
public:
    // Allocates. Call while both threads are stopped. `target`: frames (at the incoming rate) to keep waiting.
    void prepare(double inRate, double outRate, int target) {
        ratio_ = inRate / outRate;
        target_ = target;
        inRate_ = inRate;
        ring_.assign(std::size_t(kRing) * 2, 0.f);
        const double cut = std::min(1.0, outRate / inRate);
        table_.assign(std::size_t(kPhases + 1) * kTaps, 0.f);
        for (int p = 0; p <= kPhases; ++p) {
            double sum = 0;
            std::vector<double> row(kTaps);
            for (int t = 0; t < kTaps; ++t) {
                const double x = t - (kTaps / 2 - 1) - double(p) / kPhases;
                const double w = x / (kTaps / 2);
                const double win = std::abs(w) >= 1 ? 0 : 0.42 + 0.5 * std::cos(std::numbers::pi * w) + 0.08 * std::cos(2 * std::numbers::pi * w);
                const double a = std::numbers::pi * x * cut;
                row[t] = (std::abs(a) < 1e-12 ? 1.0 : std::sin(a) / a) * win;
                sum += row[t];
            }
            for (int t = 0; t < kTaps; ++t) table_[std::size_t(p) * kTaps + t] = float(row[t] / sum);
        }
        head_ = 0; tail_ = 0; came_ = 0; lump_ = 0; went_ = 0; gapIn_ = 0; gapOut_ = 0;
        frac_ = 0; mean_ = target; speed_ = 0; lean_ = 0; running_ = false; dry_ = 0; skipped_ = 0;
    }

    // Incoming thread. A null pointer means silence. `now`: seconds on a clock both threads share.
    void put(const float* in, int channels, int frames, double now) noexcept {
        const auto h = head_.load(std::memory_order_relaxed);
        const auto room = kRing - (h - tail_.load(std::memory_order_acquire));
        const auto n = std::min<std::uint64_t>(std::uint64_t(frames), room);
        for (std::uint64_t i = 0; i < n; ++i) {
            const auto at = std::size_t((h + i) & (kRing - 1)) * 2;
            ring_[at] = in ? in[i * channels] : 0.f;
            ring_[at + 1] = in ? in[i * channels + (channels > 1 ? 1 : 0)] : 0.f;
        }
        if (const double was = came_.load(std::memory_order_relaxed); was > 0 && now - was > gapIn_.load(std::memory_order_relaxed)) gapIn_.store(now - was, std::memory_order_relaxed);
        came_.store(now, std::memory_order_relaxed);
        lump_.store(frames, std::memory_order_relaxed);
        head_.store(h + n, std::memory_order_release);
    }

    // Outgoing thread: fills `frames` stereo frames, with silence where there is nothing.
    void take(float* out, int frames, double now) noexcept {
        auto t = tail_.load(std::memory_order_relaxed);
        if (went_ > 0 && now - went_ > gapOut_.load(std::memory_order_relaxed)) gapOut_.store(now - went_, std::memory_order_relaxed);
        went_ = now;
        const auto end = head_.load(std::memory_order_acquire);
        // Sound comes in lumps. Counting what is already on its way gives a smooth number to steer by.
        const double coming = std::clamp((now - came_.load(std::memory_order_relaxed)) * inRate_, 0., double(lump_.load(std::memory_order_relaxed)));
        double have = double(end - t) + coming;
        if (!running_) {
            if (have < target_ + kTaps + frames * ratio_ || double(end - t) < kTaps + frames * ratio_ + 1) { std::fill(out, out + frames * 2, 0.f); return; }
            t += std::uint64_t(have - target_ - kTaps - frames * ratio_);  // start with exactly the wait we want
            running_ = true; mean_ = target_; lean_ = 0;
        }
        have = double(end - t) + coming;
        const double left = have - kTaps - frames * ratio_;  // what stays waiting after this turn
        if (left > target_ + inRate_ * .1) { t += std::uint64_t(left - target_); skipped_.fetch_add(1, std::memory_order_relaxed); mean_ = target_; }
        // Steer gently: never more than 0.2%, a change nobody hears.
        const double turn = frames * ratio_ / inRate_;
        mean_ += (std::min(left, target_ + inRate_ * .1) - mean_) * std::min(1.0, turn / 2);
        const double off = (mean_ - target_) / inRate_;  // seconds too much
        lean_ = std::clamp(lean_ + off * turn * .004, -.001, .001);
        speed_ += (std::clamp(off * .1 + lean_, -.002, .002) - speed_) * std::min(1.0, turn);  // eased, so uneven wake-ups are not heard
        const double step = ratio_ * (1 + speed_);
        for (int i = 0; i < frames; ++i) {
            if (t + kTaps > end) {
                std::fill(out + i * 2, out + frames * 2, 0.f);
                running_ = false; dry_.fetch_add(1, std::memory_order_relaxed);
                target_ = std::min(target_ + inRate_ * .005, inRate_ * .08);  // this computer needs a longer wait; learn it once
                break;
            }
            const double ph = frac_ * kPhases; const int p = int(ph); const float mix = float(ph - p);
            const float* a = &table_[std::size_t(p) * kTaps]; const float* b = a + kTaps;
            float l = 0, r = 0;
            for (int k = 0; k < kTaps; ++k) {
                const float c = a[k] + (b[k] - a[k]) * mix;
                const auto at = std::size_t((t + k) & (kRing - 1)) * 2;
                l += ring_[at] * c; r += ring_[at + 1] * c;
            }
            out[i * 2] = l; out[i * 2 + 1] = r;
            frac_ += step; const int whole = int(frac_); t += whole; frac_ -= whole;
        }
        tail_.store(t, std::memory_order_release);
        waiting_.store(mean_, std::memory_order_relaxed);
    }

    // For the screen and the tests.
    int ranDry() const { return dry_.load(std::memory_order_relaxed); }
    int skips() const { return skipped_.load(std::memory_order_relaxed); }
    double longestIn() { return gapIn_.exchange(0); }    // longest time between two arrivals since last asked, seconds
    double longestOut() { return gapOut_.exchange(0); }
    double waitingFrames() const { return waiting_.load(std::memory_order_relaxed) + kTaps / 2.0; }

private:
    static constexpr std::uint64_t kRing = 1 << 16;
    static constexpr int kTaps = 64, kPhases = 512;
    std::vector<float> ring_, table_;
    std::atomic<std::uint64_t> head_{0}, tail_{0};
    std::atomic<int> dry_{0}, skipped_{0};
    std::atomic<double> waiting_{0}, came_{0}, gapIn_{0}, gapOut_{0};
    std::atomic<int> lump_{0};
    double ratio_ = 1, inRate_ = 48000, target_ = 0, frac_ = 0, mean_ = 0, speed_ = 0, lean_ = 0;
    double went_ = 0;
    bool running_ = false;
};

}  // namespace hem::win
