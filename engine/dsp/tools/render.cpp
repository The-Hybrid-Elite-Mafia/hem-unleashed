// HEM Unleashed sound engine. GPL-3.0-or-later.
// Sound file in, processed file out, same format:
//   hem_render in.wav out.wav [settings.hempreset]
// The file's [settings] are used if it has them, otherwise its first preset. No file = everything off.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

#include "hem/dsp/engine.h"
#include "hem/dsp/presets.h"

using namespace hem::dsp;
using Bytes = std::vector<unsigned char>;

static Bytes slurp(const char* p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
static std::uint32_t le(const unsigned char* p, int n) {
    std::uint32_t v = 0;
    for (int i = n; i-- > 0;) v = v << 8 | p[i];
    return v;
}

int main(int argc, char** argv) {
    if (argc < 3) return std::fprintf(stderr, "usage: hem_render in.wav out.wav [settings.hempreset]\n"), 2;
    Bytes file = slurp(argv[1]);
    std::size_t fmt = 0, data = 0, size = 0;
    if (file.size() > 12 && !std::memcmp(&file[0], "RIFF", 4) && !std::memcmp(&file[8], "WAVE", 4))
        for (std::size_t at = 12; at + 8 <= file.size();) {
            const std::size_t n = std::min<std::size_t>(le(&file[at + 4], 4), file.size() - at - 8);
            if (!std::memcmp(&file[at], "fmt ", 4) && n >= 16) fmt = at + 8;
            if (!std::memcmp(&file[at], "data", 4)) data = at + 8, size = n;
            at += 8 + n + (n & 1);
        }
    if (!fmt || !data) return std::fprintf(stderr, "not a WAV file\n"), 1;
    int kind = int(le(&file[fmt], 2));
    const int channels = int(le(&file[fmt + 2], 2)), bytes = int(le(&file[fmt + 14], 2)) / 8;
    const double rate = le(&file[fmt + 4], 4);
    if (kind == 0xFFFE && data > fmt + 26) kind = int(le(&file[fmt + 24], 2));
    if ((kind != 1 && kind != 3) || (kind == 3 && bytes != 4) || bytes < 2 || bytes > 4 || channels < 1 || channels > 2)
        return std::fprintf(stderr, "only 16, 24, 32 bit and float WAV, mono or stereo\n"), 1;

    Settings s;
    s.processing = false;
    if (argc > 3) {
        const Bytes text = slurp(argv[3]);
        Library lib;
        std::string why;
        if (!readLibrary({reinterpret_cast<const char*>(text.data()), text.size()}, lib, why))
            return std::fprintf(stderr, "%s\n", why.c_str()), 1;
        s = lib.settings;
        if (!lib.hasSettings && !lib.presets.empty()) lib.presets[0].applyTo(s);
    }
    Engine engine;
    engine.setSettings(s);
    engine.prepare(rate);

    const std::size_t frames = size / (std::size_t(bytes) * channels);
    const std::size_t late = std::size_t(engine.latencyFrames());
    std::vector<double> x((frames + late) * 2);
    const double full = std::pow(2.0, bytes * 8 - 1);
    for (std::size_t i = 0; i < frames; ++i)
        for (int ch = 0; ch < 2; ++ch) {
            const unsigned char* p = &file[data + (i * channels + std::min(ch, channels - 1)) * bytes];
            if (kind == 3) {
                float f;
                std::memcpy(&f, p, 4);
                x[2 * i + ch] = f;
            } else {
                const int shift = 32 - bytes * 8;
                x[2 * i + ch] = double(std::int32_t(le(p, bytes) << shift) >> shift) / full;
            }
        }
    for (std::size_t at = 0; at < frames + late; at += 512)
        engine.process(&x[at * 2], int(std::min<std::size_t>(512, frames + late - at)));
    for (std::size_t i = 0; i < frames; ++i)
        for (int ch = 0; ch < channels; ++ch) {
            unsigned char* p = &file[data + (i * channels + ch) * bytes];
            const double v = x[2 * (i + late) + ch];
            if (kind == 3) {
                const float f = float(v);
                std::memcpy(p, &f, 4);
            } else {
                const auto n = std::uint32_t(std::llround(std::clamp(v * full, -full, full - 1)));
                for (int b = 0; b < bytes; ++b) p[b] = (unsigned char)(n >> (8 * b));
            }
        }
    std::ofstream out(argv[2], std::ios::binary);
    out.write(reinterpret_cast<const char*>(file.data()), std::streamsize(file.size()));
    return out ? 0 : 1;
}
