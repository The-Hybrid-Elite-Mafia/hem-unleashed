// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
#include <memory>

#include "types.h"

namespace hem::playback {

enum class ResamplerKind { Swr, Sox };
struct ResamplerOptions {
    ResamplerKind kind = ResamplerKind::Swr;
    double cutoff = 0.97;    // part of the usable range that is kept, 0.80 to 0.995
    bool precision64 = true; // off = 32-bit float inside
};

// Stereo, interleaved. Output lines up with input: frame 0 in is frame 0 out.
class Resampler {
public:
    virtual ~Resampler() = default;
    // Takes all input. Returns frames written, never more than outMax. in = nullptr: finish up.
    virtual int process(const double* in, int inFrames, double* out, int outMax) = 0;
    virtual void reset() = 0;
};
Result<std::unique_ptr<Resampler>> makeResampler(int inRate, int outRate, const ResamplerOptions&);

}  // namespace hem::playback
