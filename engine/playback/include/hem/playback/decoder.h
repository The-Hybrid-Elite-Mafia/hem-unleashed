// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Turns a music file into sound. Always stereo, 64-bit float, at the file's own sample rate.
#include <map>
#include <memory>
#include <string>

#include "byte_source.h"

namespace hem::playback {

enum class ModuleInterpolation { Default, None, Linear, Cubic, Sinc8 };

struct DecoderOptions {
    double startSec = 0;    // CUE track start
    double endSec = -1;     // CUE track end, below 0 = end of file
    bool rawDsd = false;    // DSD files: hand over the untouched DSD bits (see dsd.h)
    // Tracker music files only
    double moduleGainDb = 3;
    int moduleStereoPercent = 100;
    ModuleInterpolation moduleInterpolation = ModuleInterpolation::Default;
};

struct StreamInfo {
    std::string container, codec;
    int sampleRate = 0;       // rate of read(); raw DSD: DSD rate / 16
    int fileSampleRate = 0;   // as a person would say it, 2822400 for DSD64
    int channels = 0;         // in the file
    int bits = 0;             // in the file, 0 = lossy
    int64_t bitRate = 0;      // bits per second, 0 = unknown
    double durationSec = -1;  // below 0 = no known end
    bool lossless = false, dsd = false, seekable = false, gaplessInfo = false;
    bool rawDsd = false;      // read() gives DSD words, not samples
};

class Decoder {
public:
    virtual ~Decoder() = default;
    virtual const StreamInfo& info() const = 0;
    // Interleaved stereo. Fewer frames than asked = the end, or info().sampleRate just changed (radio).
    // Below 0 = error.
    virtual int read(double* out, int frames) = 0;
    virtual bool ended() const = 0;
    virtual bool seek(double sec) = 0;   // sample exact
    virtual double position() const = 0; // seconds, of the next frame read() gives
    virtual void interrupt() {}
};
using DecoderPtr = std::unique_ptr<Decoder>;

Result<DecoderPtr> openDecoder(SourcePtr, const std::string& nameHint, const DecoderOptions& = {});
Result<DecoderPtr> openDecoder(const std::string& path, const DecoderOptions& = {});

// Names stored in the file, as the container spells them, keys in lower case. Slower than readTags,
// which uses this for kinds of file its own reader does not know.
struct ContainerTags {
    std::map<std::string, std::string> names;
    StreamInfo info;
};
Result<ContainerTags> readContainerTags(SourcePtr, const std::string& nameHint);

}  // namespace hem::playback
