// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "window.h"

#include <android/log.h>
#include <dlfcn.h>
#include <sys/resource.h>
#include <time.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include <filament/Engine.h>
#include <filament/Renderer.h>
#include <filament/SwapChain.h>

#define SAY(...) __android_log_print(ANDROID_LOG_INFO, "HEM3D", __VA_ARGS__)

namespace hem::rig {
namespace {
long long clockNow() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000LL + t.tv_nsec; }
}  // namespace

Window::Window(Files f, Song s) : files_(std::move(f)), song_(std::move(s)), mono_(visuals::Ear::kWindow) { std::thread([this] { run(); }).detach(); }  // lives as long as the app
void Window::wake() { cv_.notify_all(); if (auto* l = looper_.load()) ALooper_wake(l); }
void Window::show(ANativeWindow* w) {
    { std::lock_guard g(m_); ANativeWindow_acquire(w); if (next_) ANativeWindow_release(next_); next_ = w; change_ = true; touched_ = true; }
    wake();
}
void Window::hide() {
    std::unique_lock g(m_); if (next_) ANativeWindow_release(next_), next_ = nullptr;
    change_ = true; g.unlock(); wake(); g.lock(); cv_.wait(g, [&] { return !change_; });
}
void Window::drag(float dx, float dy) { { std::lock_guard g(m_); dx_ += dx; dy_ += dy; } touched_ = true; wake(); }
void Window::pinch(float by) { { std::lock_guard g(m_); by_ *= by; } touched_ = true; wake(); }

void Window::surface() {
    std::unique_lock g(m_); if (!change_) return;
    ANativeWindow* w = next_; next_ = nullptr; g.unlock();
    try {
        if (!engine_ && w) {
            const auto t = clockNow(); engine_ = filament::Engine::Builder().backend(filament::Engine::Backend::OPENGL).build(); if (!engine_) throw std::runtime_error("this phone can not start the 3D engine");
            renderer_ = engine_->createRenderer(); scene_ = std::make_unique<Scene>(*engine_, files_); SAY("scene ready in %.2f s", double(clockNow() - t) * 1e-9);
        }
        if (chain_) { engine_->destroy(chain_); chain_ = nullptr; engine_->flushAndWait(); }
        if (w && engine_ && scene_) { chain_ = engine_->createSwapChain(w); width_ = height_ = 0; last_ = since_ = shown_ = 0; pictures_ = 0; slowest_ = 0; }
    } catch (const std::exception& x) { SAY("failed: %s", x.what()); std::lock_guard n(numbersM_); error_ = x.what(); }
    g.lock(); if (mine_) ANativeWindow_release(mine_);
    slow_ = 0; mine_ = w; change_ = next_ != nullptr; cv_.notify_all();
}

void Window::tickOld(long, void* self) { tick(clockNow(), self); }
void Window::tick(int64_t nanos, void* self) {
    auto& w = *static_cast<Window*>(self); w.posted_ = false;
    if (w.tickAt_) { const double d = double(nanos - w.tickAt_) * 1e-9; if (d > .003 && d < 1.5 * w.between_) w.between_ += .2 * (d - w.between_); else if (d < .05 && d > .003) w.between_ += .01 * (d - w.between_); }
    w.tickAt_ = nanos; w.picture(nanos);
}
void Window::beat() {
    if (posted_) return;
    posted_ = true; if (post64_) post64_(choreographer_, tick, this); else AChoreographer_postFrameCallback(choreographer_, tickOld, this);
}

void Window::picture(long long now) {
    if (!chain_) return;
    const double wish = hot_ ? 1 / 30. : full_ ? 1 / 240. : 1 / 60., pace = std::max(1., std::round(wish / between_)) * between_;
    const double since = last_ ? double(now - last_) * 1e-9 : pace; if (last_ && since < pace - .4 * between_) return;
    last_ = now; const int w = ANativeWindow_getWidth(mine_), h = ANativeWindow_getHeight(mine_);
    if (w != width_ || h != height_) {
        width_ = w; height_ = h; scene_->resize(w, h); renderer_->setDisplayInfo({.refreshRate = float(1 / between_)});
    }
    renderer_->setFrameRateOptions({.headRoomRatio = .12f, .scaleRate = .125f, .history = 15, .interval = uint8_t(std::clamp(std::lround(pace / between_), 1L, 8L))});
    float dx, dy, by; { std::lock_guard g(m_); dx = dx_; dy = dy_; by = by_; dx_ = dy_ = 0; by_ = 1; }
    if (dx != 0 || dy != 0) scene_->drag(dx, dy);
    if (by != 1) scene_->pinch(by);
    const bool playing = song_.playing(); double rate = 48000; const int got = playing ? song_.listen(mono_.data(), visuals::Ear::kWindow, rate) : 0; const double dt = std::min(since, .1);
    const auto& heard = got > 0 ? ear_.step(mono_.data(), got, rate, dt) : ear_.silence(dt); scene_->step(heard, playing, dt);
    // When the chip is still busy with the pictures before, this one is left out instead of waiting for it.
    if (renderer_->beginFrame(chain_, uint64_t(now))) {
        scene_->draw(*renderer_); renderer_->endFrame(); pictures_++; if (!drawn_++) first_ = now;
        if (shown_) slowest_ = std::max(slowest_, double(now - shown_) * 1e-6);
        shown_ = now;
    }
    if (!since_) { since_ = now; pictures_ = 0; slowest_ = 0; gaps_ = song_.gaps(); return; }
    const double secs = double(now - since_) * 1e-9; if (secs < 1) return;
    Numbers n; n.perSecond = float(pictures_ / secs); n.slowestMs = float(slowest_); n.width = w; n.height = h; n.scale = scene_->scale(); n.level = scene_->quality();
    if (auto f = renderer_->getFrameInfoHistory(1); !f.empty() && f[0].denoisedGpuFrameDuration > 0) n.chipMs = float(double(f[0].denoisedGpuFrameDuration) * 1e-6);
    const long long gaps = song_.gaps();
    // The first seconds do not count: the chip is still getting its programs ready.
    const bool ready = drawn_ > 5 && now - first_ > 8'000'000'000LL; slow_ = ready && n.perSecond * pace < .6 ? slow_ + 1 : 0; n.ready = drawn_ > 2;
    // The sound comes first: one gap while this draws, and the picture gets lighter. It stays that way until the app starts again.
    if (int why = gaps > gaps_ ? 1 : hot_ && scene_->quality() > 1 ? 3 : slow_ >= 3 ? 2 : 0; why && scene_->quality() > 0) {
        SAY("drawing less, reason %d, %lld gaps", why, gaps - gaps_); scene_->quality(scene_->quality() - 1); why_ = why; slow_ = 0;
    }
    n.level = scene_->quality(); n.why = why_;
    gaps_ = gaps; since_ = now; pictures_ = 0; slowest_ = 0;
    SAY("%.1f a second, slowest %.0f ms, chip %.1f ms, drawn at %.2f of %dx%d, level %d, gaps %lld, screen %.0f", n.perSecond, n.slowestMs, n.chipMs, n.scale, w, h, n.level, gaps, 1 / between_);
    std::lock_guard g(numbersM_); numbers_ = n;
}

void Window::run() {
    pthread_setname_np(pthread_self(), "hem-3d"); setpriority(PRIO_PROCESS, 0, -4);  // like the screens, and well under the sound
    ALooper* l = ALooper_prepare(0); ALooper_acquire(l); looper_ = l; choreographer_ = AChoreographer_getInstance();
    post64_ = reinterpret_cast<decltype(post64_)>(dlsym(RTLD_DEFAULT, "AChoreographer_postFrameCallback64"));
    for (;;) {
        surface(); const auto now = clockNow(); if (touched_.exchange(false) || song_.playing()) quietSince_ = now;
        // Paused and nobody touches it: the truck rolls out, then nothing is drawn until a finger or a song comes.
        const bool rest = now - quietSince_ > 7'000'000'000LL, go = chain_ && !rest; if (go) beat(); else last_ = since_ = shown_ = 0;
        { std::lock_guard g(numbersM_); numbers_.resting = !go; }
        ALooper_pollOnce(go ? 200 : chain_ ? 150 : -1, nullptr, nullptr, nullptr);
    }
}
}  // namespace hem::rig
