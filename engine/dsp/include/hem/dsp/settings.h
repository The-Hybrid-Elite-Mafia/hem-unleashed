// HEM Unleashed sound engine. GPL-3.0-or-later.
// Every sound setting in one plain struct. Copy it, change it, hand it to Engine::setSettings.
#pragma once
#include <array>
#include <cstdint>

namespace hem::dsp {

inline constexpr int kMaxGraphicBands = 32;
inline constexpr int kMinGraphicBands = 5;
inline constexpr int kMaxParametricBands = 64;

enum class FilterType : std::uint8_t { LowPass, HighPass, BandPass, Peak, LowShelf, HighShelf };
enum class Side : std::uint8_t { Both, Left, Right };
enum class EqMode : std::uint8_t { Graphic, Parametric };

// Cascade: overlapping bands add up. Envelope: they do not; the curve follows the strongest one.
enum class Overlap : std::uint8_t { Envelope, Cascade };

// Only the peak and shelf types use gain.
constexpr bool usesGain(FilterType t) {
    return t == FilterType::Peak || t == FilterType::LowShelf || t == FilterType::HighShelf;
}

struct Band {
    FilterType type = FilterType::Peak;
    Side side = Side::Both;
    bool on = true;
    double freq = 1000.0;  // 20 .. 24000 Hz
    double gain = 0.0;     // -15 .. +15 dB
    double q = 1.5;        // 0.1 .. 12
};

struct Settings {
    bool processing = true;  // master switch

    // Equalizer
    bool eqOn = true;
    EqMode mode = EqMode::Graphic;
    double preampDb = 0.0;  // -24 .. +24
    int graphicCount = 10;
    std::array<double, kMaxGraphicBands> graphicFreq{31.25, 62.5, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
    std::array<double, kMaxGraphicBands> graphicGain{};  // -15 .. +15 dB
    int parametricCount = 0;
    std::array<Band, kMaxParametricBands> parametric{};
    Overlap graphicOverlap = Overlap::Envelope;
    Overlap parametricOverlap = Overlap::Cascade;
    int blockSize = 4096;          // 4096, 8192 or 16384. Fineness of the Envelope curve, up to 48 kHz.
    int hiResBlockSize = 8192;     // the same, above 48 kHz
    bool increasedAccuracy = false;  // Envelope curve worked out at every point, not only the ones that matter most
    bool smoothEqGains = true;     // overlapping bands never push louder than the highest single band

    // Bass and treble
    bool toneOn = true;
    double bassDb = 0.0;      // -22.5 .. +22.5
    double bassFreq = 90.0;   // 20 .. 250 Hz
    double bassQ = 0.8;       // 0.1 .. 2
    double trebleDb = 0.0;    // -15 .. +15
    double trebleFreq = 10000.0;  // 5000 .. 15000 Hz
    double trebleQ = 0.6;     // 0.1 .. 2
    bool smoothToneGains = true;  // ease bass and treble boost near full volume

    // Compressor. Works on everything below compFreq; sound above it passes untouched.
    bool compOn = false;
    double compThresholdDb = -24.0;  // -80 .. 0
    double compRatio = 4.0;          // 1 .. 50
    double compAttackMs = 2.5;       // 1 .. 500
    double compReleaseMs = 60.0;     // 1 .. 2000
    double compFreq = 20000.0;       // 40 .. 20000 Hz. 20000 = the whole sound
    double compGainDb = 0.0;         // 0 .. 40
    double compKneeDb = 6.0;         // 0 .. 24

    // Stereo
    double balance = 0.0;       // -1 left .. +1 right
    double stereoExpand = 0.0;  // 0 .. 1 (shown as 0 to 100%)
    bool mono = false;

    // Reverb, every knob 0 .. 1
    bool reverbOn = false;
    double reverbDamp = 0.4;         // how fast the highs die away
    double reverbFilter = 0.2;       // darkens what goes into the room
    double reverbFade = 0.45;        // tail length, 0.2 to 12 seconds
    double reverbPreDelay = 0.1;     // 0 to 250 ms
    double reverbPreDelayMix = 1.0;  // how much of the room waits for the pre-delay
    double reverbSize = 0.5;
    double reverbMix = 0.25;         // 0 dry, 0.5 both full, 1 room only

    // Volume
    bool volumeOn = false;        // our own volume control
    double volume = 1.0;          // 0 .. 1, used when volumeOn
    double systemVolume = 1.0;    // 0 .. 1, tell the engine where the device volume is when volumeOn is false

    bool limiterOn = true;
};

// Puts every value inside its allowed range. Bad numbers (NaN) become the default.
void sanitize(Settings& s);

// Standard layouts for 10, 15 and 31 sliders; even spacing 31.25 Hz to 16 kHz for other counts.
void setGraphicLayout(Settings& s, int count);

double reverbSeconds(double fade);       // tail length to -60 dB
double reverbPreDelayMs(double preDelay);
double volumeGain(double position);      // 0..1 position to linear gain

// How much of a bass/treble boost is kept at this volume position: 1 up to 70%, easing to 0.5 at full.
double toneEase(double volumePosition);

}  // namespace hem::dsp
