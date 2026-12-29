// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Measures a whole song: loudness (ITU-R BS.1770, EBU R 128 and Tech 3342), peaks, dynamics, stereo, tone, and
// whether the file is really as good as it says. Not for the audio thread.
#include <array>
#include <atomic>
#include <functional>
#include <vector>

#include "decoder.h"

namespace hem::playback {

struct Analysis {
    static constexpr int kRows = 96;     // the picture: low notes first
    static constexpr double kNone = -200;  // dB, nothing there

    double seconds = 0;
    StreamInfo file;
    // Loudness
    double lufs = kNone, range = 0;
    double momentaryMax = kNone, momentaryAt = 0, shortMax = kNone, shortAt = 0;
    std::vector<float> loudness;         // short-term, LUFS, one value a second
    double gainDb = 0;                   // what brings it to -18 LUFS, the ReplayGain 2 level
    // Level. [0] left, [1] right
    std::array<double, 2> peakDb{kNone, kNone}, truePeakDb{kNone, kNone}, rmsDb{kNone, kNone}, dc{};
    double crestDb = 0, plr = 0;         // peak to average, peak to loudness
    int dr = 0;                          // loudest fifth of 3 s blocks against the second highest peak
    int64_t clips = 0;                   // times 3 or more samples in a row sit at full scale
    double clipAt = -1;                  // the first one
    // Silence, below -60 dB
    double silenceStart = 0, silenceEnd = 0, longestGap = 0, longestGapAt = 0;
    int gaps = 0;                        // over half a second, inside the song
    // Stereo
    double correlation = 1, correlationMin = 1, midDb = kNone, sideDb = kNone;
    double monoLossDb = 0;               // how much quieter it gets on one speaker, below 0 = quieter
    // Tone: share of the power, dB. Up to 60 Hz, 250 Hz, 4 kHz, 12 kHz, and above
    std::array<double, 5> bands{};
    double cutoffHz = 0;                 // where the sound stops like cut with a knife, 0 = nowhere
    int usedBits = 0;                    // whole-number files: bits that really carry something
    bool looksLossy = false, looksUpsampled = false, padded = false;
    // The picture: kRows values for each column, 0 quiet to 255 loud, spread by pitch from 30 Hz to the top
    int columns = 0;
    std::vector<uint8_t> picture;
};
// progress goes from 0 to 1.
Result<Analysis> analyze(Decoder&, const std::atomic<bool>* cancel = nullptr, const std::function<void(double)>& progress = {});

}  // namespace hem::playback
