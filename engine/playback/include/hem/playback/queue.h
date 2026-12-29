// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Lock-free plumbing between the engine thread and the audio thread.
#include <algorithm>
#include <atomic>
#include <bit>
#include <cstdint>
#include <limits>
#include <memory>

namespace hem::playback {

// Stereo sample queue, one writer and one reader. Positions only ever count up.
// The writer can also take back sound that was queued but not played yet, so that a skip, seek or
// tempo change is heard at once and can still fade out of what was playing.
class SoundQueue {
public:
    explicit SoundQueue(int frames)
        : cap_(std::bit_ceil(static_cast<uint32_t>(std::max(frames, 16)))), buf_(new double[size_t(cap_) * 2]()) {}

    int capacity() const { return static_cast<int>(cap_); }
    int64_t written() const { return write_.load(std::memory_order_acquire); }
    int64_t played() const { return read_.load(std::memory_order_acquire); }
    int queued() const { return static_cast<int>(written() - played()); }

    // Writer
    int space() const { return static_cast<int>(cap_) - queued(); }
    int write(const double* lr, int frames) {
        const int n = std::min(frames, space());
        const int64_t w = write_.load(std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) {
            const size_t k = size_t((w + i) & (cap_ - 1)) * 2;
            buf_[k] = lr[i * 2];
            buf_[k + 1] = lr[i * 2 + 1];
        }
        write_.store(w + n, std::memory_order_release);
        return n;
    }
    // Takes back everything after the next `keep` frames. Hands the taken sound to `taken`
    // (room for capacity() frames) and returns how many frames that was.
    int takeBack(int keep, double* taken) {
        const int64_t w = write_.load(std::memory_order_relaxed);
        int64_t at = std::min(w, read_.load(std::memory_order_seq_cst) + keep);
        for (;;) {
            limit_.store(at, std::memory_order_seq_cst);
            const int64_t c = claim_.load(std::memory_order_seq_cst);
            if (c <= at) break;
            at = c;  // the audio thread is already past our mark: move it
        }
        const int n = static_cast<int>(w - at);
        for (int i = 0; i < n; ++i) {
            const size_t k = size_t((at + i) & (cap_ - 1)) * 2;
            taken[i * 2] = buf_[k];
            taken[i * 2 + 1] = buf_[k + 1];
        }
        write_.store(at, std::memory_order_seq_cst);
        limit_.store(std::numeric_limits<int64_t>::max(), std::memory_order_seq_cst);
        return n;
    }

    // Reader (audio thread): never waits.
    int read(double* l, double* r, int frames) noexcept {
        const int64_t at = read_.load(std::memory_order_relaxed);
        int64_t to = at;
        for (int tries = 0;; ++tries) {
            const int64_t w = write_.load(std::memory_order_seq_cst);
            to = std::max(at, std::min({at + frames, w, limit_.load(std::memory_order_seq_cst)}));
            if (tries == 4) to = at;
            claim_.store(to, std::memory_order_seq_cst);
            // Check again after claiming: the writer may have taken sound back in between.
            if (to == at || (limit_.load(std::memory_order_seq_cst) >= to && write_.load(std::memory_order_seq_cst) >= to))
                break;
        }
        const int n = static_cast<int>(to - at);
        for (int i = 0; i < n; ++i) {
            const size_t k = size_t((at + i) & (cap_ - 1)) * 2;
            l[i] = buf_[k];
            r[i] = buf_[k + 1];
        }
        read_.store(to, std::memory_order_release);
        return n;
    }

private:
    const int64_t cap_;
    std::unique_ptr<double[]> buf_;
    alignas(64) std::atomic<int64_t> write_{0};
    alignas(64) std::atomic<int64_t> read_{0};
    alignas(64) std::atomic<int64_t> claim_{0};
    std::atomic<int64_t> limit_{std::numeric_limits<int64_t>::max()};
};

// The last second or so of finished sound, for the visualizer, spectrum and meters.
// The audio thread writes; any thread may look back in time. Never blocks the audio thread.
class SoundTap {
public:
    explicit SoundTap(int frames = 1 << 18)
        : cap_(std::bit_ceil(static_cast<uint32_t>(frames))), buf_(new std::atomic<float>[size_t(cap_) * 2]()) {}
    void write(const double* l, const double* r, int frames) noexcept {
        const int64_t w = pos_.load(std::memory_order_relaxed);
        head_.store(w + frames, std::memory_order_release);  // these slots are about to change
        std::atomic_thread_fence(std::memory_order_seq_cst);
        for (int i = 0; i < frames; ++i) {
            const size_t k = size_t((w + i) & (cap_ - 1)) * 2;
            buf_[k].store(float(l[i]), std::memory_order_relaxed);
            buf_[k + 1].store(float(r[i]), std::memory_order_relaxed);
        }
        pos_.store(w + frames, std::memory_order_release);
    }
    int64_t position() const { return pos_.load(std::memory_order_acquire); }
    // Copies `frames` that end `delay` frames ago. False = not there (yet, or any more).
    bool read(float* lr, int frames, int64_t delay) const {
        const int64_t end = position() - delay, start = end - frames;
        if (start < 0 || delay < 0) return false;
        for (int i = 0; i < frames; ++i) {
            const size_t k = size_t((start + i) & (cap_ - 1)) * 2;
            lr[i * 2] = buf_[k].load(std::memory_order_relaxed);
            lr[i * 2 + 1] = buf_[k + 1].load(std::memory_order_relaxed);
        }
        std::atomic_thread_fence(std::memory_order_seq_cst);
        return head_.load(std::memory_order_acquire) - start <= cap_;
    }

private:
    const int64_t cap_;
    std::unique_ptr<std::atomic<float>[]> buf_;
    std::atomic<int64_t> pos_{0}, head_{0};
};

}  // namespace hem::playback
