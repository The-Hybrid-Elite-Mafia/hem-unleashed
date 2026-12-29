// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Slices the sound, slides each slice to where it fits the last one best, and overlaps them.
#include "hem/playback/tempo.h"

#include <cstdint>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace hem::playback {

void Tempo::prepare(int rate) {
    rate_ = rate;
    hop_ = std::max(32, rate * 20 / 1000);   // overlap
    win_ = hop_ * 2;
    search_ = std::max(16, rate * 12 / 1000);
    window_.resize(size_t(hop_));
    for (int i = 0; i < hop_; ++i) window_[size_t(i)] = 0.5 - 0.5 * std::cos(std::numbers::pi * (i + 0.5) / hop_);
    reset();
}

void Tempo::setTempo(double t) {
    t = std::clamp(t, kMin, kMax);
    if (std::abs(t - 1.0) < 0.0005) t = 1.0;
    if (t == 1.0 && tempo_ != 1.0 && !in_.empty()) {
        // Back to normal: overlap the last slice into the plain sound and carry on from there.
        const int64_t n = int64_t(in_.size() / 2), at = std::llround(want_), from = std::clamp<int64_t>(at, 0, n);
        lead_ = std::max<int64_t>(0, at - n);
        blend_ = first_ ? hop_ : 0;
        made_ += double(n - from);
        plain(&in_[0] + from * 2, int(n - from));
        in_.clear();
        want_ = 0;
        first_ = true;
    }
    if (t != 1.0 && tempo_ == 1.0) {
        in_.clear();
        want_ = 0;
        first_ = true;
    }
    tempo_ = t;
}

void Tempo::plain(const double* x, int frames) {
    const auto skip = int(std::min<int64_t>(lead_, frames));
    lead_ -= skip;
    x += skip * 2;
    frames -= skip;
    int i = 0;
    for (; i < frames && blend_ < hop_; ++i, ++blend_) {
        const double w = window_[size_t(blend_)];
        for (size_t c = 0; c < 2; ++c) out_.push_back(x[size_t(i) * 2 + c] * w + tail_[size_t(blend_) * 2 + c] * (1 - w));
    }
    out_.insert(out_.end(), x + i * 2, x + frames * 2);
}

double Tempo::inputPulled() const {
    const double waiting = double(out_.size() / 2 - outPos_);
    if (tempo_ == 1.0) return pushed_ - waiting;
    return std::clamp(pushed_ - double(in_.size() / 2) + pad_ + want_ - waiting * tempo_, 0.0, pushed_);
}

void Tempo::reset() {
    in_.clear();
    out_.clear();
    tail_.assign(size_t(hop_) * 2, 0.0);
    outPos_ = 0;
    want_ = 0;
    first_ = true;
    finished_ = false;
    pushed_ = made_ = due_ = 0;
    pad_ = 0;
    lead_ = 0;
    blend_ = hop_;
}

void Tempo::push(const double* x, int frames) {
    pushed_ += frames;
    due_ += frames / tempo_;
    if (tempo_ == 1.0) {
        made_ += frames;
        plain(x, frames);
        return;
    }
    in_.insert(in_.end(), x, x + size_t(frames) * 2);
    grind();
}

void Tempo::finish() {
    finished_ = true;
    if (tempo_ == 1.0) return;
    // Quiet padding lets the last slices through; the length is then cut to match exactly.
    const auto pad = size_t(win_ + 2 * search_ + int(hop_ * tempo_) + hop_);
    in_.resize(in_.size() + pad * 2, 0.0);
    pad_ += double(pad);
    grind();
    if (made_ > due_) {
        const size_t cut = std::min(size_t(made_ - due_), out_.size() / 2 - outPos_);
        out_.resize(out_.size() - cut * 2);
    }
}

void Tempo::grind() {
    for (;;) {
        const auto avail = int64_t(in_.size() / 2);
        const auto base = int64_t(std::llround(want_));
        const int64_t lo = first_ ? base : std::max<int64_t>(0, base - search_), hi = first_ ? base : base + search_;
        if (hi + win_ > avail) break;
        int64_t best = base;
        if (!first_) {
            // Coarse look on every 4th sample, then fine around the winner.
            auto score = [&](int64_t at, int step) {
                double dot = 0, e = 1e-9;
                for (int i = 0; i < hop_; i += step) {
                    const double m = in_[size_t(at + i) * 2] + in_[size_t(at + i) * 2 + 1];
                    const double t = tail_[size_t(i) * 2] + tail_[size_t(i) * 2 + 1];
                    dot += m * t;
                    e += m * m;
                }
                return dot / std::sqrt(e);
            };
            const int coarse = std::max(1, rate_ / 12000);
            double top = -1e300;
            for (int64_t at = lo; at <= hi; at += coarse)
                if (const double s = score(at, coarse); s > top) top = s, best = at;
            top = -1e300;
            const int64_t mid = best;
            for (int64_t at = std::max(lo, mid - coarse); at <= std::min(hi, mid + coarse); ++at)
                if (const double s = score(at, coarse > 1 ? 2 : 1); s > top) top = s, best = at;
        }
        const double* s = &in_[size_t(best) * 2];
        const size_t o = out_.size();
        out_.resize(o + size_t(hop_) * 2);
        for (int i = 0; i < hop_; ++i) {
            const double w = first_ ? 1.0 : window_[size_t(i)];
            for (size_t c = 0; c < 2; ++c)
                out_[o + size_t(i) * 2 + c] = s[size_t(i) * 2 + c] * w + tail_[size_t(i) * 2 + c] * (1 - w);
        }
        std::copy_n(s + size_t(hop_) * 2, size_t(hop_) * 2, tail_.begin());
        first_ = false;
        made_ += hop_;
        want_ += hop_ * tempo_;
        const auto drop = std::min<int64_t>(int64_t(in_.size() / 2), std::llround(want_) - search_);
        if (drop > rate_ / 4) {
            in_.erase(in_.begin(), in_.begin() + drop * 2);
            want_ -= double(drop);
        }
    }
}

int Tempo::pull(double* out, int frames) {
    const int n = std::min(frames, int(out_.size() / 2 - outPos_));
    std::copy_n(out_.begin() + ptrdiff_t(outPos_ * 2), size_t(n) * 2, out);
    outPos_ += size_t(n);
    if (outPos_ * 2 == out_.size()) {
        out_.clear();
        outPos_ = 0;
    } else if (outPos_ > 16384) {
        out_.erase(out_.begin(), out_.begin() + ptrdiff_t(outPos_ * 2));
        outPos_ = 0;
    }
    return n;
}

}  // namespace hem::playback
