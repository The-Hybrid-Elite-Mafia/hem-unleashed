// HEM Unleashed sound engine. GPL-3.0-or-later.
// Presets, which preset goes with what, and the text file both apps share.
// Not for the audio thread.
#pragma once
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hem/dsp/settings.h"

namespace hem::dsp {

// Equalizer, preamp, bass and treble. Loading one leaves every other setting alone.
struct Preset {
    std::string name;
    Settings sound;  // only the equalizer and tone parts count
    void applyTo(Settings& s) const;
};

struct ReverbPreset {
    std::string name;
    double damp, filter, fade, preDelay, preDelayMix, size, mix;
    void applyTo(Settings& s) const;  // sets the knobs, not the on/off switch
    static ReverbPreset from(std::string name, const Settings& s);
};

std::span<const Preset> builtInPresets();
std::span<const ReverbPreset> builtInReverbs();

enum class OutputKind : std::uint8_t { Wired, Speaker, Bluetooth, Usb, Cast, Other };
inline constexpr int kOutputKinds = 6;

// Song beats device, device beats kind of output, and with none of them the current sound stays.
struct Assignments {
    std::map<std::string, std::string, std::less<>> songs, devices;  // key to preset name
    std::array<std::string, kOutputKinds> outputs;                    // empty = nothing assigned
    const std::string* find(std::string_view song, std::string_view device, OutputKind kind) const;
    void renamed(std::string_view from, std::string_view to);
    void removed(std::string_view preset);
};

struct Library {
    std::vector<Preset> presets;
    std::vector<ReverbPreset> reverbs;
    Assignments assigned;
    bool hasSettings = false;
    Settings settings;  // every setting, when hasSettings
};

// The .hempreset text file. Safe to feed files from strangers.
std::string writeLibrary(const Library& lib);
bool readLibrary(std::string_view text, Library& out, std::string& problem);

// Headphone corrections and presets in the common "Preamp: / Filter 1: ON PK Fc ..." text form,
// and the one-line "GraphicEQ: 20 -3.1; 21 -3.0; ..." form.
bool readFilterText(std::string_view text, Settings& s, std::string& problem);

}  // namespace hem::dsp
