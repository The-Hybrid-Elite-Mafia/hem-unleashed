// HEM Unleashed visuals. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Shows a Stage in an Android surface, from a thread of its own. One Window for the whole app: going from one screen
// to another only moves the picture, the show goes on.
#pragma once
#include <EGL/egl.h>
#include <android/choreographer.h>
#include <android/looper.h>
#include <android/native_window.h>

#include "hem/visualizer/stage.h"

namespace hem::visuals {

enum class Sound { Nothing, Paused, Playing };
// Fills `mono` with the newest `count` samples coming out of the speaker now, both sides added and halved, and says their rate.
// Gives back how many there are (0 = none yet). Called on the drawing thread, once for each picture.
struct Heart {
    std::function<Sound()> state;
    std::function<int(float* mono, int count, double& rate)> listen;
};

class Window {
public:
    Window(Stage&, Heart);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    void show(ANativeWindow*);  // any thread. Takes over from the one before
    void hide(ANativeWindow*);  // comes back once nothing touches it any more. Does nothing for one that was already replaced
    void wake();                // something was asked for, or the music goes on

private:
    void run();
    bool open();
    void close(bool lost);
    bool surface();
    void drop();
    void picture(long long now);
    void beat();
    static void tick(long nanos, void* self);
    static void tick64(int64_t nanos, void* self);

    Stage& stage_;
    const Heart heart_;
    std::mutex m_;
    std::condition_variable cv_;
    ANativeWindow *next_ = nullptr, *mine_ = nullptr;  // asked for; being drawn on
    bool change_ = false, quit_ = false;
    std::atomic<ALooper*> looper_ = nullptr;

    // the drawing thread
    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLConfig config_ = nullptr;
    EGLContext context_ = EGL_NO_CONTEXT, second_ = EGL_NO_CONTEXT;
    EGLSurface surface_ = EGL_NO_SURFACE, small_ = EGL_NO_SURFACE, small2_ = EGL_NO_SURFACE;
    AChoreographer* choreographer_ = nullptr;
    void (*post64_)(AChoreographer*, void (*)(int64_t, void*), void*) = nullptr;
    Ear ear_;
    std::vector<float> mono_;
    int owed_ = 0, tries_ = 0;  // pictures a new place still gets while the music is paused, so that it is not empty
    long long last_ = 0, tickAt_ = 0;
    double between_ = 1 / 60.;  // the screen's own ticks
    bool posted_ = false, drawing_ = false;
    std::thread thread_;
};

}  // namespace hem::visuals
