// HEM Unleashed sound engine. GPL-3.0-or-later.
#include "hem/dsp/presets.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "text.h"

namespace hem::dsp {
namespace {

constexpr std::string_view kHeader = "HEM-UNLEASHED 1";
constexpr std::string_view kTypes[] = {"lowpass", "highpass", "bandpass", "peak", "lowshelf", "highshelf"};
constexpr std::string_view kSides[] = {"both", "left", "right"};
constexpr std::string_view kOutputs[] = {"wired", "speaker", "bluetooth", "usb", "cast", "other"};
constexpr std::string_view kOverlaps[] = {"envelope", "cascade"};

struct Number {
    std::string_view key;
    double Settings::*value;
};
struct Switch {
    std::string_view key;
    bool Settings::*value;
};

constexpr Number kToneNumbers[] = {
    {"bass", &Settings::bassDb},     {"bassfreq", &Settings::bassFreq},     {"bassq", &Settings::bassQ},
    {"treble", &Settings::trebleDb}, {"treblefreq", &Settings::trebleFreq}, {"trebleq", &Settings::trebleQ},
};
constexpr Number kOtherNumbers[] = {
    {"comp.threshold", &Settings::compThresholdDb}, {"comp.ratio", &Settings::compRatio},
    {"comp.attack", &Settings::compAttackMs},       {"comp.release", &Settings::compReleaseMs},
    {"comp.freq", &Settings::compFreq},             {"comp.gain", &Settings::compGainDb},
    {"comp.knee", &Settings::compKneeDb},           {"balance", &Settings::balance},
    {"expand", &Settings::stereoExpand},            {"reverb.damp", &Settings::reverbDamp},
    {"reverb.filter", &Settings::reverbFilter},     {"reverb.fade", &Settings::reverbFade},
    {"reverb.predelay", &Settings::reverbPreDelay}, {"reverb.predelaymix", &Settings::reverbPreDelayMix},
    {"reverb.size", &Settings::reverbSize},         {"reverb.mix", &Settings::reverbMix},
    {"volume", &Settings::volume},
};
constexpr Switch kSwitches[] = {
    {"processing.on", &Settings::processing}, {"eq.on", &Settings::eqOn},
    {"accuracy", &Settings::increasedAccuracy}, {"smootheq", &Settings::smoothEqGains},
    {"tone.on", &Settings::toneOn}, {"smoothtone", &Settings::smoothToneGains},
    {"comp.on", &Settings::compOn}, {"mono", &Settings::mono},
    {"reverb.on", &Settings::reverbOn}, {"volume.on", &Settings::volumeOn},
    {"limiter.on", &Settings::limiterOn},
};
constexpr double ReverbPreset::*kReverbKnobs[] = {
    &ReverbPreset::damp, &ReverbPreset::filter, &ReverbPreset::fade, &ReverbPreset::preDelay,
    &ReverbPreset::preDelayMix, &ReverbPreset::size, &ReverbPreset::mix};

template <std::size_t N>
int indexOf(const std::string_view (&names)[N], std::string_view s) {
    for (std::size_t i = 0; i < N; ++i)
        if (names[i] == s) return int(i);
    return -1;
}

bool onOff(std::string_view s, bool& out) {
    if (s != "on" && s != "off") return false;
    out = s == "on";
    return true;
}

// Names may hold anything typed by a person, so line breaks are escaped. '=' only matters in keys.
std::string safe(std::string_view s) {
    std::string r;
    for (char c : s) {
        if (c == '\\') r += "\\\\";
        else if (c == '\n') r += "\\n";
        else if (c == '\r') r += "\\r";
        else if (c == '=') r += "\\e";
        else r += c;
    }
    return r;
}
std::string plain(std::string_view s) {
    std::string r;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 == s.size()) {
            r += s[i];
            continue;
        }
        const char c = s[++i];
        r += c == 'n' ? '\n' : c == 'r' ? '\r' : c == 'e' ? '=' : c;
    }
    return r;
}

void writeSound(std::string& o, const Settings& s) {
    o += s.mode == EqMode::Graphic ? "mode=sliders\n" : "mode=bands\n";
    o += "preamp=" + text(s.preampDb) + "\n";
    for (int i = 0; i < s.graphicCount; ++i) o += "slider=" + text(s.graphicFreq[i]) + "," + text(s.graphicGain[i]) + "\n";
    for (int i = 0; i < s.parametricCount; ++i) {
        const Band& b = s.parametric[i];
        (((o += "band=") += kTypes[int(b.type)]) += ",") += kSides[int(b.side)];
        o += (b.on ? ",on," : ",off,") + text(b.freq) + "," + text(b.gain) + "," + text(b.q) + "\n";
    }
    for (const auto& k : kToneNumbers) ((o += k.key) += "=") += text(s.*k.value) + "\n";
}

// Sliders and bands arrive one line at a time; the first of each replaces the defaults.
struct SoundReader {
    int sliders = 0, bands = 0;
    void begin(Settings& s) {
        sliders = bands = 0;
        s.parametricCount = 0;
    }
    bool line(Settings& s, std::string_view key, std::string_view value) {
        if (key == "mode") {
            if (value != "sliders" && value != "bands") return false;
            s.mode = value == "bands" ? EqMode::Parametric : EqMode::Graphic;
            return true;
        }
        if (key == "preamp") return number(value, s.preampDb);
        if (key == "slider") {
            double f, g;
            if (sliders == kMaxGraphicBands || !number(cut(value, ','), f) || !number(value, g)) return false;
            s.graphicFreq[sliders] = f;
            s.graphicGain[sliders] = g;
            s.graphicCount = ++sliders;
            return true;
        }
        if (key == "band") {
            if (bands == kMaxParametricBands) return false;
            Band b;
            const int type = indexOf(kTypes, cut(value, ',')), side = indexOf(kSides, cut(value, ','));
            if (type < 0 || side < 0 || !onOff(cut(value, ','), b.on) || !number(cut(value, ','), b.freq) ||
                !number(cut(value, ','), b.gain) || !number(value, b.q))
                return false;
            b.type = FilterType(type);
            b.side = Side(side);
            s.parametric[bands] = b;
            s.parametricCount = ++bands;
            return true;
        }
        for (const auto& k : kToneNumbers)
            if (k.key == key) return number(value, s.*k.value);
        return true;  // from a newer version: skip it
    }
};

Preset sliders(const char* name, std::initializer_list<double> gains, double preamp, double bass = 0, double treble = 0) {
    Preset p{name, {}};
    std::copy(gains.begin(), gains.end(), p.sound.graphicGain.begin());
    p.sound.preampDb = preamp;
    p.sound.bassDb = bass;
    p.sound.trebleDb = treble;
    return p;
}
Preset bands(const char* name, std::initializer_list<Band> list, double preamp) {
    Preset p{name, {}};
    p.sound.mode = EqMode::Parametric;
    for (const Band& b : list) p.sound.parametric[p.sound.parametricCount++] = b;
    p.sound.preampDb = preamp;
    return p;
}

}  // namespace

void Preset::applyTo(Settings& s) const {
    s.mode = sound.mode;
    s.preampDb = sound.preampDb;
    // The other mode keeps its own setup.
    if (sound.mode == EqMode::Graphic) {
        s.graphicCount = sound.graphicCount;
        s.graphicFreq = sound.graphicFreq;
        s.graphicGain = sound.graphicGain;
    } else {
        s.parametricCount = sound.parametricCount;
        s.parametric = sound.parametric;
    }
    for (const auto& k : kToneNumbers) s.*k.value = sound.*k.value;
}

void ReverbPreset::applyTo(Settings& s) const {
    s.reverbDamp = damp;
    s.reverbFilter = filter;
    s.reverbFade = fade;
    s.reverbPreDelay = preDelay;
    s.reverbPreDelayMix = preDelayMix;
    s.reverbSize = size;
    s.reverbMix = mix;
}

ReverbPreset ReverbPreset::from(std::string name, const Settings& s) {
    return {std::move(name), s.reverbDamp, s.reverbFilter, s.reverbFade, s.reverbPreDelay, s.reverbPreDelayMix, s.reverbSize, s.reverbMix};
}

std::span<const Preset> builtInPresets() {
    using enum FilterType;
    constexpr auto LR = Side::Both;
    //                          31    62   125   250   500    1K    2K    4K    8K   16K
    static const Preset all[] = {
        sliders("Flat",         {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, 0),
        sliders("Bass",         {5.5, 5, 3.5, 1.5, 0, 0, 0, 0, 0, 0}, -5.5),
        sliders("Bass Heavy",   {10, 9.5, 7, 3, 0, -1, 0, 0, 0.5, 1}, -10),
        sliders("Bass Soft",    {3, 3, 2, 1, 0, 0, 0, 0, 0, 0}, -3),
        bands("Bass Soft, bands", {{LowShelf, LR, true, 110, 3, 0.7}}, -3),
        bands("Bass Punch, bands", {{HighPass, LR, true, 28, 0, 0.7}, {Peak, LR, true, 68, 5, 1.1}, {Peak, LR, true, 240, -2.5, 1}, {Peak, LR, true, 3200, 1.5, 0.9}}, -5),
        sliders("Bass and Treble", {5, 4.5, 3, 0.5, -1, -1, 0.5, 2.5, 4, 4.5}, -5),
        bands("Bass and Treble, bands", {{LowShelf, LR, true, 100, 5, 0.7}, {HighShelf, LR, true, 7000, 4, 0.7}}, -5),
        sliders("Treble",       {0, 0, 0, 0, 0, 0.5, 1.5, 3, 4.5, 5}, -5),
        sliders("Treble Soft",  {0, 0, 0, 0, 0, 0, -1, -2, -3, -3.5}, 0),
        sliders("Middle",       {-2, -1.5, -0.5, 1, 2.5, 3, 2.5, 1, -0.5, -1.5}, -3),
        bands("Middle, bands",  {{Peak, LR, true, 1100, 3.5, 0.6}}, -3.5),
        sliders("Rock",         {4, 3.5, 2, 0, -1.5, -1, 1, 2.5, 3.5, 3.5}, -4),
        sliders("Pop",          {1, 2, 2.5, 1, -0.5, 0, 1.5, 2.5, 2.5, 2}, -2.5),
        sliders("Dance",        {5.5, 6, 3.5, 0, -1.5, -0.5, 1, 2, 3, 3}, -6),
        sliders("Techno",       {6, 5.5, 2, -1.5, -2, -0.5, 1, 3, 4, 3.5}, -6),
        sliders("Live",         {-1.5, 0, 1.5, 2, 1.5, 1.5, 2, 2.5, 2, 1.5}, -2.5),
        sliders("Classical",    {2, 1.5, 1, 0.5, 0, 0, -0.5, 0.5, 1.5, 2}, -2),
        sliders("Soft",         {1.5, 1.5, 1, 0.5, 0, -0.5, -1.5, -2, -1.5, -1}, -1.5),
        bands("Clear, bands",   {{Peak, LR, true, 280, -2.5, 0.9}, {Peak, LR, true, 3000, 2.5, 0.8}, {HighShelf, LR, true, 9000, 2.5, 0.7}}, -3.5),
        bands("Voice, bands",   {{HighPass, LR, true, 90, 0, 0.7}, {Peak, LR, true, 300, -2, 1}, {Peak, LR, true, 2600, 4, 0.8}, {Peak, LR, true, 7000, -1.5, 2}}, -4),
        sliders("Phone Speaker, loud", {-12, -9, -4, 1, 3, 3.5, 4, 4, 2.5, 0}, -4),
        sliders("Tone, lows",   {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, -5, 5, 0),
        sliders("Tone, highs",  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, -4, 0, 4),
        sliders("Tone, lows and highs", {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, -5, 5, 4),
    };
    return all;
}

std::span<const ReverbPreset> builtInReverbs() {
    //                                   damp  filter fade  pre   premix size  mix
    static const ReverbPreset all[] = {
        {"Small Room",                   0.45, 0.25, 0.15, 0.01, 1.0, 0.10, 0.20},
        {"Studio",                       0.55, 0.20, 0.22, 0.03, 1.0, 0.25, 0.16},
        {"Club",                         0.60, 0.35, 0.35, 0.06, 0.8, 0.40, 0.22},
        {"Hall",                         0.45, 0.20, 0.52, 0.10, 1.0, 0.60, 0.22},
        {"Auditorium",                   0.50, 0.25, 0.58, 0.14, 0.9, 0.72, 0.24},
        {"Great Hall",                   0.40, 0.20, 0.66, 0.18, 1.0, 0.85, 0.26},
        {"Cathedral",                    0.35, 0.30, 0.82, 0.22, 1.0, 1.00, 0.28},
        {"Stadium",                      0.65, 0.40, 0.74, 0.45, 0.7, 1.00, 0.26},
    };
    return all;
}

const std::string* Assignments::find(std::string_view song, std::string_view device, OutputKind kind) const {
    if (const auto it = songs.find(song); !song.empty() && it != songs.end()) return &it->second;
    if (const auto it = devices.find(device); !device.empty() && it != devices.end()) return &it->second;
    const auto& o = outputs[std::size_t(kind) < kOutputKinds ? std::size_t(kind) : std::size_t(OutputKind::Other)];
    return o.empty() ? nullptr : &o;
}

void Assignments::renamed(std::string_view from, std::string_view to) {
    for (auto* m : {&songs, &devices})
        for (auto& [key, preset] : *m)
            if (preset == from) preset = to;
    for (auto& o : outputs)
        if (o == from) o = to;
}

void Assignments::removed(std::string_view preset) {
    for (auto* m : {&songs, &devices}) std::erase_if(*m, [&](const auto& e) { return e.second == preset; });
    for (auto& o : outputs)
        if (o == preset) o.clear();
}

std::string writeLibrary(const Library& lib) {
    std::string o{kHeader};
    o += '\n';
    for (const auto& p : lib.presets) {
        o += "[preset]\nname=" + safe(p.name) + "\n";
        writeSound(o, p.sound);
    }
    for (const auto& r : lib.reverbs) {
        o += "[reverb]\nname=" + safe(r.name) + "\nknobs=";
        for (std::size_t i = 0; i < std::size(kReverbKnobs); ++i) o += (i ? "," : "") + text(r.*kReverbKnobs[i]);
        o += '\n';
    }
    const auto& a = lib.assigned;
    o += "[assigned]\n";
    for (int i = 0; i < kOutputKinds; ++i)
        if (!a.outputs[i].empty()) ((o += "output.") += kOutputs[i]) += "=" + safe(a.outputs[i]) + "\n";
    for (const auto& [key, preset] : a.devices) o += "device." + safe(key) + "=" + safe(preset) + "\n";
    for (const auto& [key, preset] : a.songs) o += "song." + safe(key) + "=" + safe(preset) + "\n";
    if (lib.hasSettings) {
        const Settings& s = lib.settings;
        o += "[settings]\n";
        writeSound(o, s);
        ((o += "slideroverlap=") += kOverlaps[int(s.graphicOverlap)]) += "\n";
        ((o += "bandoverlap=") += kOverlaps[int(s.parametricOverlap)]) += "\n";
        o += "block=" + std::to_string(s.blockSize) + "\nblock.hires=" + std::to_string(s.hiResBlockSize) + "\n";
        for (const auto& k : kOtherNumbers) ((o += k.key) += "=") += text(s.*k.value) + "\n";
        for (const auto& k : kSwitches) ((o += k.key) += "=") += s.*k.value ? "on\n" : "off\n";
    }
    return o;
}

bool readLibrary(std::string_view in, Library& out, std::string& problem) {
    constexpr std::size_t kMaxBytes = 32u << 20, kMaxItems = 20000, kMaxName = 1024;
    if (in.size() > kMaxBytes) return problem = "The file is too big.", false;
    if (in.starts_with("\xEF\xBB\xBF")) in.remove_prefix(3);
    if (cut(in, '\n') != kHeader) return problem = "This is not a HEM Unleashed file.", false;

    Library lib;
    SoundReader reader;
    enum { None, InPreset, InReverb, InAssigned, InSettings } where = None;
    int lineNumber = 1;
    auto bad = [&] { return problem = "Line " + std::to_string(lineNumber) + " cannot be read.", false; };
    while (!in.empty()) {
        std::string_view line = cut(in, '\n');
        ++lineNumber;
        if (line.empty() || line[0] == '#') continue;
        if (line[0] == '[') {
            where = None;
            if (line == "[preset]") {
                if (lib.presets.size() >= kMaxItems) return bad();
                lib.presets.emplace_back();
                reader.begin(lib.presets.back().sound);
                where = InPreset;
            } else if (line == "[reverb]") {
                if (lib.reverbs.size() >= kMaxItems) return bad();
                lib.reverbs.push_back(ReverbPreset::from("", Settings{}));
                where = InReverb;
            } else if (line == "[assigned]") {
                where = InAssigned;
            } else if (line == "[settings]") {
                lib.hasSettings = true;
                reader.begin(lib.settings);
                where = InSettings;
            }
            continue;
        }
        if (where == None) continue;
        const auto eq = line.find('=');
        if (eq == std::string_view::npos) return bad();
        const auto key = trim(line.substr(0, eq));
        auto value = trim(line.substr(eq + 1));
        if ((key == "name" || where == InAssigned) && (value.size() > kMaxName || key.size() > 8 * kMaxName)) return bad();
        if (where == InPreset) {
            if (key == "name") lib.presets.back().name = plain(value);
            else if (!reader.line(lib.presets.back().sound, key, value)) return bad();
        } else if (where == InReverb) {
            auto& r = lib.reverbs.back();
            if (key == "name") r.name = plain(value);
            if (key == "knobs")
                for (auto knob : kReverbKnobs)
                    if (!number(cut(value, ','), r.*knob) || r.*knob < 0 || r.*knob > 1) return bad();
        } else if (where == InAssigned) {
            auto& a = lib.assigned;
            if (key.starts_with("output.")) {
                if (const int i = indexOf(kOutputs, key.substr(7)); i >= 0) a.outputs[i] = plain(value);
            } else if (key.starts_with("device.")) {
                a.devices[plain(key.substr(7))] = plain(value);
            } else if (key.starts_with("song.")) {
                a.songs[plain(key.substr(5))] = plain(value);
            }
        } else {
            Settings& s = lib.settings;
            bool ok = true;
            double n = 0;
            if (key == "slideroverlap" || key == "bandoverlap") {
                const int i = indexOf(kOverlaps, value);
                ok = i >= 0;
                if (ok) (key == "bandoverlap" ? s.parametricOverlap : s.graphicOverlap) = Overlap(i);
            } else if (key == "block" || key == "block.hires") {
                ok = number(value, n) && n >= 0 && n < 1e6;
                if (ok) (key == "block" ? s.blockSize : s.hiResBlockSize) = int(n);
            } else {
                bool mine = false;
                for (const auto& k : kOtherNumbers)
                    if (k.key == key) mine = true, ok = number(value, s.*k.value);
                for (const auto& k : kSwitches)
                    if (k.key == key) mine = true, ok = onOff(value, s.*k.value);
                if (!mine) ok = reader.line(s, key, value);
            }
            if (!ok) return bad();
        }
    }
    for (auto& p : lib.presets) {
        if (p.name.empty()) return problem = "A preset has no name.", false;
        sanitize(p.sound);
    }
    for (auto& r : lib.reverbs)
        if (r.name.empty()) return problem = "A reverb preset has no name.", false;
    sanitize(lib.settings);
    out = std::move(lib);
    problem.clear();
    return true;
}

bool readFilterText(std::string_view in, Settings& out, std::string& problem) {
    Settings s = out;
    auto fail = [&](const char* why) { return problem = why, false; };
    if (in.size() > (1u << 20)) return fail("The file is too big.");
    int count = 0;
    double preamp = 0;
    std::vector<std::pair<double, double>> points;
    while (!in.empty()) {
        std::string_view line = cut(in, '\n');
        if (line.starts_with("\xEF\xBB\xBF")) line.remove_prefix(3);
        if (line.starts_with("Preamp:")) {
            line.remove_prefix(7);
            line = trim(line);
            if (!number(cut(line, ' '), preamp)) return fail("The preamp cannot be read.");
        } else if (line.starts_with("GraphicEQ:")) {
            line.remove_prefix(10);
            while (!line.empty()) {
                auto pair = cut(line, ';');
                if (pair.empty()) continue;
                double f, g;
                if (!number(cut(pair, ' '), f) || !number(pair, g) || f <= 0 || (!points.empty() && f <= points.back().first))
                    return fail("The curve cannot be read.");
                points.emplace_back(f, g);
            }
        } else if (line.starts_with("Filter")) {
            cut(line, ':');
            line = trim(line);
            const auto state = cut(line, ' ');
            line = trim(line);
            const auto kind = cut(line, ' ');
            if (kind.empty() || kind == "None") continue;
            Band b;
            b.on = state == "ON";
            if (kind == "PK" || kind == "PEQ") b.type = FilterType::Peak;
            else if (kind == "LS" || kind == "LSC" || kind == "LSQ") b.type = FilterType::LowShelf;
            else if (kind == "HS" || kind == "HSC" || kind == "HSQ") b.type = FilterType::HighShelf;
            else if (kind == "LP" || kind == "LPQ") b.type = FilterType::LowPass;
            else if (kind == "HP" || kind == "HPQ") b.type = FilterType::HighPass;
            else if (kind == "BP") b.type = FilterType::BandPass;
            else return fail("A filter kind in this file is not one we have.");
            b.q = std::sqrt(0.5);
            bool freq = false;
            while (!(line = trim(line)).empty()) {
                const auto word = cut(line, ' ');
                line = trim(line);
                double* to = word == "Fc" ? &b.freq : word == "Gain" ? &b.gain : word == "Q" ? &b.q : nullptr;
                if (!to) continue;
                if (!number(cut(line, ' '), *to)) return fail("A filter cannot be read.");
                freq = freq || to == &b.freq;
            }
            // A band of up to 30 dB is the same as two of half the gain: for a peak one wider and one
            // narrower, for a shelf one lower and one higher. (Shelves: exact at 48 kHz.)
            if (usesGain(b.type) && b.freq >= 20 && b.freq < 23900 && std::abs(b.gain) > 15 && std::abs(b.gain) <= 30 &&
                count < kMaxParametricBands) {
                const double apart = std::pow(10.0, b.gain / 80);
                b.gain /= 2;
                Band other = b;
                if (b.type == FilterType::Peak) {
                    b.q /= apart;
                    other.q *= apart;
                } else {
                    auto shifted = [&](double by) {
                        constexpr double k = std::numbers::pi / 48000;
                        return std::atan(std::tan(b.freq * k) * by) / k;
                    };
                    other.freq = shifted(std::sqrt(apart));
                    b.freq = shifted(1 / std::sqrt(apart));
                }
                if (other.q >= 0.1 && other.q <= 12 && other.freq >= 20 && other.freq <= 24000) s.parametric[count++] = other;
                else b.q = 0;  // refused below
            }
            // Refuse, instead of quietly changing the curve to fit.
            if (!freq || b.freq < 20 || b.freq > 24000 || std::abs(b.gain) > 15 || b.q < 0.1 || b.q > 12)
                return fail("A filter is outside our range (20 to 24000 Hz, 15 dB, Q 0.1 to 12).");
            if (count == kMaxParametricBands) return fail("More than 64 filters.");
            s.parametric[count++] = b;
        }
    }
    if (count > 0) {
        s.mode = EqMode::Parametric;
        s.parametricCount = count;
        s.preampDb = preamp;
    } else if (points.size() >= 2) {
        s.mode = EqMode::Graphic;
        setGraphicLayout(s, 31);
        for (int i = 0; i < 31; ++i) {
            const double f = std::clamp(s.graphicFreq[i], points.front().first, points.back().first);
            std::size_t k = 1;
            while (k + 1 < points.size() && points[k].first < f) ++k;
            const auto [f0, g0] = points[k - 1];
            const auto [f1, g1] = points[k];
            s.graphicGain[i] = g0 + (g1 - g0) * std::log(f / f0) / std::log(f1 / f0);
        }
        s.preampDb = preamp;
    } else {
        return fail("No equalizer settings were found in this file.");
    }
    sanitize(s);
    out = s;
    problem.clear();
    return true;
}

}  // namespace hem::dsp
