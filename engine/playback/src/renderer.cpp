// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/playback/renderer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace hem::playback {

bool Renderer::prepare(const RenderSetup& s, std::shared_ptr<SoundQueue> q, std::shared_ptr<Processor> p) {
    s_ = s;
    queue_ = std::move(q);
    proc_ = s.untouched || s.wordsAreDsd ? nullptr : std::move(p);
    l_.assign(kMaxBlock, 0.0);
    r_ = l_;
    ratio_ = 1;
    if (s.remasterDsdRate > 0) {
        if (!isDsd(s.format) || !remaster_.prepare(s.engineRate, s.remasterDsdRate, kMaxBlock)) return false;
        ratio_ = remaster_.wordsPerFrame();
        wl_.assign(size_t(kMaxBlock) * size_t(ratio_), 0.0);
        wr_ = wl_;
    }
    wordsLeft_ = wordsAt_ = 0;
    if (isDsd(s.format)) packer_.prepare(s.format);
    else quant_.prepare(s.format, s.untouched ? Dither::None : s.dither, s.engineRate);
    if (proc_) proc_->prepare(s.engineRate, kMaxBlock);
    gain_ = 0;
    vol_ = volume_.load() * duck_.load();
    started_ = false;
    silent_ = true;
    ending_ = false;
    return true;
}

void Renderer::render(void* out, int frames) noexcept {
    auto* p = static_cast<uint8_t*>(out);
    const size_t step = size_t(bytesPerSample(s_.format)) * 2;
    if (ratio_ == 1) {
        while (frames > 0) {
            const int n = std::min(frames, kMaxBlock);
            block(p, n);
            p += size_t(n) * step;
            frames -= n;
        }
        return;
    }
    // Remastering makes DSD words in groups; keep what does not fit for next time.
    while (frames > 0) {
        if (!wordsLeft_) {
            block(nullptr, std::min(kMaxBlock, (frames + ratio_ - 1) / ratio_));
            wordsAt_ = 0;
        }
        const int n = std::min(frames, wordsLeft_);
        packer_.process(&wl_[size_t(wordsAt_)], &wr_[size_t(wordsAt_)], p, n);
        wordsAt_ += n;
        wordsLeft_ -= n;
        p += size_t(n) * step;
        frames -= n;
    }
}

void Renderer::block(uint8_t* out, int frames) noexcept {
    const bool plain = s_.untouched || s_.wordsAreDsd;
    const double quiet = s_.wordsAreDsd ? DsdPacker::kSilence : 0.0;
    double *l = l_.data(), *r = r_.data();
    int done = 0;
    while (done < frames) {
        const bool play = playing_.load(std::memory_order_acquire);
        const double fade = 1.0 / fadeFrames_.load(std::memory_order_relaxed);
        if (plain) gain_ = play ? 1 : 0;
        if (!play && gain_ <= 0) {
            std::fill(l + done, l + frames, quiet);
            std::fill(r + done, r + frames, quiet);
            silent_.store(true, std::memory_order_release);
            break;
        }
        silent_.store(false, std::memory_order_release);
        int n = frames - done;
        // Fading out: take only the sound the fade needs, so resume carries on at the right spot.
        if (!play) n = std::min(n, std::max(1, int(std::ceil(gain_ / fade))));
        const int got = queue_->read(l + done, r + done, n);
        if (got < n) {
            std::fill(l + done + got, l + done + n, quiet);
            std::fill(r + done + got, r + done + n, quiet);
            if (started_ && !ending_.load(std::memory_order_relaxed)) underruns_.fetch_add(1, std::memory_order_relaxed);
        }
        if (got) started_ = true;
        if (!plain) {
            if (!s_.precision64)
                for (int i = done; i < done + n; ++i) {
                    l[i] = float(l[i]);
                    r[i] = float(r[i]);
                }
            if (proc_) proc_->process(l + done, r + done, n);
            const double want = double(volume_.load(std::memory_order_relaxed)) * duck_.load(std::memory_order_relaxed);
            const double glide = 200.0 / s_.engineRate;  // about 5 ms
            for (int i = done; i < done + n; ++i) {
                if (play ? gain_ < 1 : gain_ > 0) gain_ = std::clamp(gain_ + (play ? fade : -fade), 0.0, 1.0);
                if (vol_ != want) {
                    vol_ += (want - vol_) * glide;
                    if (std::abs(want - vol_) < 1e-5) vol_ = want;
                }
                const double g = gain_ * gain_ * (3 - 2 * gain_) * vol_;
                l[i] *= g;
                r[i] *= g;
            }
        }
        done += n;
    }
    if (!s_.wordsAreDsd) tap_.write(l, r, frames);
    if (ratio_ > 1 || s_.remasterDsdRate > 0) {
        remaster_.process(l, r, frames, wl_.data(), wr_.data());
        wordsLeft_ = frames * ratio_;
        if (out) {
            packer_.process(wl_.data(), wr_.data(), out, frames);
            wordsLeft_ = 0;
        }
    } else if (s_.wordsAreDsd) packer_.process(l, r, out, frames);
    else quant_.process(l, r, out, frames);
}

}  // namespace hem::playback
