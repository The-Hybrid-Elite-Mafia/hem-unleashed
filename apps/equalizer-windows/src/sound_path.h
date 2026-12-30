// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// The cable -> our engine -> the speakers.
#pragma once
#include <atomic>
#include <string>
#include <thread>
#include <utility>
#include "drift.h"
#include "hem/dsp/engine.h"

namespace hem::win {

class SoundPath {
public:
    ~SoundPath() { stop(); }
    // Listens to what programs play into `cable`. That is not a microphone to Windows, so it asks for no permission and shows no microphone sign.
    // With `exit` true, `cable` is the cable's exit instead, which Windows does treat as a microphone. Only there to compare the two.
    bool start(const std::wstring& cable, const std::wstring& speakerId, bool exit = false);  // false: see error()
    void stop();
    bool broken() const { return broken_.load(); }   // a device went away; stop, then start again
    const std::string& error() const { return error_; }
    void set(const dsp::Settings& s) { engine_.setSettings(s); }
    int ranDry() const { return drift_.ranDry(); }
    int skips() const { return drift_.skips(); }
    int gaps() const { return gaps_.load(); }        // times Windows itself said it lost sound from the cable
    double waitMs() const { return drift_.waitingFrames() / inRate_ * 1000 + (engine_.latencyFrames() + outFrames_) / outRate_ * 1000; }
    std::pair<double, double> longestMs() { return {drift_.longestIn() * 1000, drift_.longestOut() * 1000}; }
    double outStepMs() const { return outFrames_ / outRate_ * 1000; }
    double inStepMs() const { return inFrames_ / inRate_ * 1000; }
private:
    struct Io;
    void in(); void out();
    dsp::Engine engine_;
    Drift drift_;
    Io* io_ = nullptr;
    std::thread inThread_, outThread_;
    std::atomic<bool> stop_{false}, broken_{false};
    std::atomic<int> gaps_{0};
    double inRate_ = 48000, outRate_ = 48000; int inFrames_ = 0, outFrames_ = 0;
    std::string error_;
};

}  // namespace hem::win
