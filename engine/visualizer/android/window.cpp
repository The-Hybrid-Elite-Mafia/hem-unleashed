// HEM Unleashed visuals. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/visualizer/window.h"

#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <dlfcn.h>
#include <sys/resource.h>

#include <cmath>

#define SAY(...) __android_log_print(ANDROID_LOG_INFO, "HEM", "visuals: " __VA_ARGS__)

namespace hem::visuals {

Window::Window(Stage& s, Heart h) : stage_(s), heart_(std::move(h)), mono_(Ear::kWindow) {
    thread_ = std::thread([this] { run(); });
}
Window::~Window() {
    {
        std::lock_guard g(m_);
        quit_ = true;
    }
    wake();
    thread_.join();
}
void Window::wake() {
    cv_.notify_all();
    if (auto* l = looper_.load()) ALooper_wake(l);
}
void Window::show(ANativeWindow* w) {
    {
        std::lock_guard g(m_);
        if (w) ANativeWindow_acquire(w);
        if (next_ && change_) ANativeWindow_release(next_);
        next_ = w, change_ = true;
    }
    wake();
}
void Window::hide(ANativeWindow* w) {
    std::unique_lock g(m_);
    if (change_ && next_ == w) {  // never got its turn
        if (w) ANativeWindow_release(w);
        next_ = nullptr;
    }
    if (mine_ != w) return;
    if (!change_) next_ = nullptr, change_ = true;
    g.unlock(), wake(), g.lock();
    cv_.wait(g, [&] { return mine_ != w; });
}

bool Window::open() {
    if (context_ != EGL_NO_CONTEXT) return true;
    display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(display_, nullptr, nullptr)) return false;
    const int want[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR, EGL_SURFACE_TYPE, EGL_WINDOW_BIT | EGL_PBUFFER_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
    int n = 0;
    if (!eglChooseConfig(display_, want, &config_, 1, &n) || n < 1) return false;
    const int es3[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE}, one[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
    context_ = eglCreateContext(display_, config_, EGL_NO_CONTEXT, es3);
    if (context_ == EGL_NO_CONTEXT) return false;
    second_ = eglCreateContext(display_, config_, context_, es3);
    small_ = eglCreatePbufferSurface(display_, config_, one), small2_ = eglCreatePbufferSurface(display_, config_, one);
    if (!eglMakeCurrent(display_, small_, small_, context_)) return close(true), false;
    SAY("%s, %s", reinterpret_cast<const char*>(glGetString(GL_RENDERER)), reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    std::function<bool(bool)> attach;
    if (second_ != EGL_NO_CONTEXT && small2_ != EGL_NO_SURFACE)
        attach = [d = display_, s = small2_, c = second_](bool on) {
            if (on) return eglMakeCurrent(d, s, s, c) == EGL_TRUE;
            eglMakeCurrent(d, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
            return eglReleaseThread() == EGL_TRUE;
        };
    stage_.begin(attach);
    return true;
}
void Window::close(bool lost) {
    if (context_ == EGL_NO_CONTEXT) return;
    stage_.end(lost);
    drop();
    eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    for (auto* s : {&small_, &small2_}) if (*s != EGL_NO_SURFACE) eglDestroySurface(display_, *s), *s = EGL_NO_SURFACE;
    for (auto* c : {&second_, &context_}) if (*c != EGL_NO_CONTEXT) eglDestroyContext(display_, *c), *c = EGL_NO_CONTEXT;
}
void Window::drop() {
    if (surface_ == EGL_NO_SURFACE) return;
    eglMakeCurrent(display_, small_, small_, context_);
    eglDestroySurface(display_, surface_), surface_ = EGL_NO_SURFACE;
}
// Moves to the surface that was asked for last. True while there is one to draw on.
bool Window::surface() {
    std::unique_lock g(m_);
    if (change_) {
        change_ = false;
        auto* const w = next_;
        next_ = nullptr;
        g.unlock();
        if (surface_ != EGL_NO_SURFACE) drop();
        if (w && open()) {
            surface_ = eglCreateWindowSurface(display_, config_, w, nullptr);
            if (surface_ != EGL_NO_SURFACE && eglMakeCurrent(display_, surface_, surface_, context_)) eglSwapInterval(display_, 1);
            else SAY("no surface, %x", eglGetError()), drop();
        }
        if (!w) stage_.rest();
        last_ = 0, drawing_ = false, owed_ = w ? 12 : 0, tries_ = 0;
        g.lock();
        if (mine_) ANativeWindow_release(mine_);
        mine_ = w;
        cv_.notify_all();
    }
    return surface_ != EGL_NO_SURFACE && !change_;
}

void Window::tick(long nanos, void* self) {
    // 32 bit phones hand over a cut off time, so only that a tick came is used there
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    tick64(sizeof(long) == 8 ? int64_t(nanos) : t.tv_sec * 1000000000LL + t.tv_nsec, self);
}
void Window::tick64(int64_t nanos, void* self) {
    auto& w = *static_cast<Window*>(self);
    w.posted_ = false;
    if (w.tickAt_) {
        const double d = double(nanos - w.tickAt_) * 1e-9;
        if (d > .003 && d < 1.5 * w.between_) w.between_ += .2 * (d - w.between_);  // a missed tick is not a slower screen
        else if (d < .05 && d > .003) w.between_ += .01 * (d - w.between_);
    }
    w.tickAt_ = nanos;
    w.picture(nanos);
}
void Window::beat() {
    if (posted_) return;
    posted_ = true;
    if (post64_) post64_(choreographer_, tick64, this);
    else AChoreographer_postFrameCallback(choreographer_, tick, this);
}

void Window::picture(long long now) {
    if (surface_ == EGL_NO_SURFACE) return;
    const auto state = heart_.state();
    if (state == Sound::Paused && !stage_.busy() && owed_ <= 0) {
        if (drawing_) drawing_ = false, stage_.rest();
        last_ = 0;
        return;
    }
    drawing_ = true;
    // About 60 pictures a second on any screen, 30 on a hot phone: every second, or every so many ticks.
    const double wish = stage_.hot() ? 1 / 30. : 1 / 60.;
    const double pace = std::max(1., std::round(wish / between_)) * between_;
    const double since = last_ ? double(now - last_) * 1e-9 : pace;
    if (last_ && since < pace - .4 * between_) return;
    last_ = now;
    const Heard* heard;
    double rate = 48000;
    const int got = state == Sound::Playing ? heart_.listen(mono_.data(), Ear::kWindow, rate) : 0;
    // Silence goes in for every picture too: the motion settles instead of stopping short.
    heard = state == Sound::Nothing || got <= 0 ? &ear_.silence(std::min(since, .1)) : &ear_.step(mono_.data(), got, rate, std::min(since, .1));
    int w = 0, h = 0;
    eglQuerySurface(display_, surface_, EGL_WIDTH, &w), eglQuerySurface(display_, surface_, EGL_HEIGHT, &h);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    const auto before = owed_ > 0 ? stage_.playing().pictures : 0;
    const bool drew = stage_.frame(*heard, w, h, since, pace);
    // Counted off when a real picture came. With nothing to show at all it gives up after some seconds.
    if (owed_ > 0) {
        if (stage_.playing().pictures > before) --owed_;
        else if (++tries_ > 600) owed_ = 0;
    }
    if (!drew) return;
    if (eglSwapBuffers(display_, surface_)) return;
    const int e = eglGetError();
    SAY("the picture did not get to the screen: %x", e);
    if (e == EGL_CONTEXT_LOST) {  // the phone took the graphics away: start again and go on with the same one
        std::lock_guard g(m_);
        if (!change_ && mine_) ANativeWindow_acquire(mine_), next_ = mine_, change_ = true;
        close(true);
    } else drop();
}

void Window::run() {
    pthread_setname_np(pthread_self(), "hem-visuals");
    setpriority(PRIO_PROCESS, 0, -4);  // like the screens, and well under the sound
    ALooper* l = ALooper_prepare(0);
    ALooper_acquire(l);
    looper_ = l;
    choreographer_ = AChoreographer_getInstance();
    post64_ = reinterpret_cast<decltype(post64_)>(dlsym(RTLD_DEFAULT, "AChoreographer_postFrameCallback64"));  // Android 10 and later
    for (;;) {
        {
            std::lock_guard g(m_);
            if (quit_) break;
        }
        const bool there = surface();
        const bool go = there && (heart_.state() != Sound::Paused || stage_.busy() || owed_ > 0);
        if (go) beat();
        // Paused but in sight: look now and then whether the music goes on. Out of sight: sleep until someone calls.
        ALooper_pollOnce(go ? 500 : there ? 100 : -1, nullptr, nullptr, nullptr);
    }
    close(false);
    std::lock_guard g(m_);
    if (mine_) ANativeWindow_release(mine_), mine_ = nullptr;
    if (change_ && next_) ANativeWindow_release(next_);
    cv_.notify_all();
    looper_ = nullptr;
    ALooper_release(l);
}

}  // namespace hem::visuals
