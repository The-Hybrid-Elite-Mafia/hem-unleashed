// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <expected>
#include <string>

namespace hem::playback {

struct Error {
    std::string message;
};
template <class T>
using Result = std::expected<T, Error>;
inline std::unexpected<Error> fail(std::string m) { return std::unexpected(Error{std::move(m)}); }

// What a sound device is fed. Interleaved, little endian.
enum class SampleFormat {
    S16,       // 16 bit
    S24,       // 24 bit packed in 3 bytes
    S24in32,   // 24 bit in the TOP of a 32 bit word
    S32,       // 32 bit
    F32,       // 32 bit float
    DoP,       // DSD hidden in 24 bit PCM, top of a 32 bit word, 0x05/0xFA markers
    DsdMsb8,   // raw DSD bytes, first bit in time is the top bit, interleaved per byte
    DsdLsb8,   // raw DSD bytes, first bit in time is the bottom bit, interleaved per byte
};
constexpr int bytesPerSample(SampleFormat f) {
    switch (f) {
        case SampleFormat::S16: return 2;
        case SampleFormat::S24: return 3;
        case SampleFormat::DsdMsb8:
        case SampleFormat::DsdLsb8: return 2;  // one frame carries 16 DSD bits per channel
        default: return 4;
    }
}
constexpr int bitsOf(SampleFormat f) {
    switch (f) {
        case SampleFormat::S16: return 16;
        case SampleFormat::S24:
        case SampleFormat::S24in32: return 24;
        case SampleFormat::S32:
        case SampleFormat::F32: return 32;
        default: return 1;
    }
}
constexpr bool isDsd(SampleFormat f) {
    return f == SampleFormat::DoP || f == SampleFormat::DsdMsb8 || f == SampleFormat::DsdLsb8;
}
const char* name(SampleFormat f);

}  // namespace hem::playback
