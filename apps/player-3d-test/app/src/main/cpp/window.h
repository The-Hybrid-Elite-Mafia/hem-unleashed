// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Draws the 3D scene on the phone's screen, on its own thread. The sound never waits for anything here.
#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <android/choreographer.h>
#include <android/looper.h>
#include <android/native_window.h>

#include "scene.h"

namespace filament { class Engine; class Renderer; class SwapChain; }
namespace hem::rig {

struct Numbers {  // measured, for the last second
    float perSecond = 0, slowestMs = 0, chipMs = 0, scale = 0;
    int width = 0, height = 0, level = 2, resting = 0, ready = 0, why = 0;  // why it draws less: 1 the sound, 2 too slow, 3 the heat
};

class Window {
public:
    struct Song {
        std::function<bool()> playing;
        std::function<int(float* mono, int count, double& rate)> listen;
        std::function<long long()> gaps;
    };
    Window(Files, Song);
    void show(ANativeWindow*);
    void hide();  // comes back when nothing draws on it any more
    void drag(float dx, float dy);
    void pinch(float by);
    void full(bool on) { full_ = on; wake(); }  // as fast as the screen goes, instead of 60
    void hot(bool on) { hot_ = on; }
    Numbers numbers() const { std::lock_guard g(numbersM_); return numbers_; }
    std::string error() const { std::lock_guard g(numbersM_); return error_; }

private:
    void run();
    void surface();
    void beat();
    void picture(long long now);
    static void tick(int64_t nanos, void*);
    static void tickOld(long nanos, void*);
    void wake();
    Files files_;
    Song song_;
    visuals::Ear ear_;
    std::vector<float> mono_;
    std::mutex m_;
    std::condition_variable cv_;
    ANativeWindow *next_ = nullptr, *mine_ = nullptr;
    bool change_ = false;
    float dx_ = 0, dy_ = 0, by_ = 1;
    std::atomic<bool> full_{false}, hot_{false}, touched_{true};
    std::atomic<ALooper*> looper_{nullptr};
    mutable std::mutex numbersM_;
    Numbers numbers_;
    std::string error_;
    // only the drawing thread
    filament::Engine* engine_ = nullptr;
    filament::Renderer* renderer_ = nullptr;
    filament::SwapChain* chain_ = nullptr;
    std::unique_ptr<Scene> scene_;
    AChoreographer* choreographer_ = nullptr;
    void (*post64_)(AChoreographer*, void (*)(int64_t, void*), void*) = nullptr;
    bool posted_ = false;
    int width_ = 0, height_ = 0, pictures_ = 0, why_ = 0, slow_ = 0, drawn_ = 0;
    long long tickAt_ = 0, last_ = 0, since_ = 0, shown_ = 0, quietSince_ = 0, gaps_ = 0, first_ = 0;
    double between_ = 1 / 60., slowest_ = 0;
};

}  // namespace hem::rig
