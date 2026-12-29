// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// DSD out. Raw DSD travels through the engine as "words": one double per channel holding
// 16 DSD bits as a whole number 0..65535, oldest bit on top. One frame = 16 DSD bits per channel.
#include <array>
#include <cstdint>
#include <vector>

#include "types.h"

namespace hem::playback {

constexpr int kDsd64 = 2822400;

// Packs DSD words for the device. No allocation.
class DsdPacker {
public:
    void prepare(SampleFormat f) { format_ = f; marker_ = false; }
    void process(const double* left, const double* right, void* out, int frames) noexcept;
    static constexpr double kSilence = 0x6969;

private:
    SampleFormat format_ = SampleFormat::DoP;
    bool marker_ = false;
};

// DSD Remastering: normal audio into DSD64 to DSD1024. No allocation after prepare().
class DsdRemaster {
public:
    // dsdRate / inRate must be a power of two and at least 16.
    bool prepare(int inRate, int dsdRate, int maxFrames);
    void reset();
    int wordsPerFrame() const { return factor_ / 16; }
    // Writes frames * wordsPerFrame() DSD words per channel.
    void process(const double* left, const double* right, int frames, double* wordsL, double* wordsR) noexcept;
    long long overloads() const { return overloads_; }

private:
    struct Up2 {  // doubles the rate
        std::vector<double> taps, hist;
        int pos = 0;
        void reset();
        int run(const double* in, int n, double* out) noexcept;
    };
    struct Channel {
        std::vector<Up2> stages;
        std::array<double, 5> e{}, w{};
    };
    void modulate(Channel&, const double* in, int n, double* words) noexcept;
    std::array<Channel, 2> ch_;
    std::array<double, 5> ab_{}, b_{};
    std::vector<double> a_, bBuf_;
    int factor_ = 0;
    long long overloads_ = 0;
};

}  // namespace hem::playback
