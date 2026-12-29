// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Faster or slower without changing the pitch.
#include <vector>

namespace hem::playback {

class Tempo {
public:
    static constexpr double kMin = 0.25, kMax = 4.0;
    void prepare(int sampleRate);
    void setTempo(double t);  // 1 = untouched, bit for bit
    double tempo() const { return tempo_; }
    void reset();
    void push(const double* interleaved, int frames);
    void finish();            // no more input
    int pull(double* interleaved, int frames);
    int available() const { return int(out_.size() / 2 - outPos_); }
    // Input frames that the frames pulled so far stand for.
    double inputPulled() const;

private:
    void grind();
    void plain(const double*, int frames);
    int rate_ = 48000, win_ = 0, hop_ = 0, search_ = 0;
    double tempo_ = 1;
    std::vector<double> in_, out_, tail_, window_;
    size_t outPos_ = 0;
    double want_ = 0;       // ideal start of the next slice, in frames from in_[0]
    long long lead_ = 0;    // back at normal speed: frames still to skip,
    int blend_ = 0;         // and how far the overlap has come
    bool first_ = true, finished_ = false;
    double pushed_ = 0, made_ = 0, due_ = 0, pad_ = 0;
};

}  // namespace hem::playback
