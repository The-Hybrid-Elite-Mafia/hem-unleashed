// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/session/options.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>

namespace hem::session {
namespace {
using K = Option::Kind;
const std::vector<Option>& all() {
    static const std::vector<Option> list = {
        {"fade.auto", "Fades and gaps", "Between songs", "What happens when one song ends and the next begins", K::Choice, "0",
         {"Straight on, no fade", "Crossfade, but not inside an album", "Crossfade every time", "Crossfade only when shuffling"}},
        {"fade.manual", "Fades and gaps", "When you skip", "", K::Choice, "1", {"Cut", "Short fade", "Full crossfade"}},
        {"fade.cross", "Fades and gaps", "Crossfade length", "", K::Number, "5000", {}, 100, 15000, 100, "ms"},
        {"fade.short", "Fades and gaps", "Short fade length", "", K::Number, "400", {}, 10, 1000, 10, "ms"},
        {"fade.pause", "Fades and gaps", "Fade on play and pause", "", K::Switch, "1"},
        {"fade.pauseMs", "Fades and gaps", "Play and pause fade length", "", K::Number, "400", {}, 10, 1000, 10, "ms"},
        {"fade.seek", "Fades and gaps", "Fade when moving in a song", "", K::Switch, "1"},
        {"fade.seekMs", "Fades and gaps", "Moving fade length", "", K::Number, "100", {}, 10, 500, 10, "ms"},
        {"fade.silence", "Fades and gaps", "Silence between songs", "Not added inside one long file cut into songs", K::Number, "0", {}, 0, 5000, 100, "ms"},
        {"fade.preload", "Fades and gaps", "Get the next song ready", "More helps with slow storage", K::Choice, "1", {"Only at the end", "Normal", "Early"}},

        {"gain.mode", "Even loudness", "Use ReplayGain", "Plays songs at the loudness written in their tags", K::Choice, "0", {"Off", "On", "On, and never clip"}},
        {"gain.source", "Even loudness", "Which value", "", K::Choice, "0", {"Whole album", "Each song"}},
        {"gain.preamp", "Even loudness", "Songs with a value", "", K::Number, "0", {}, -16, 16, .5, "dB"},
        {"gain.untagged", "Even loudness", "Songs without a value", "", K::Number, "0", {}, -16, 16, .5, "dB"},

        {"out.rate", "Sound output", "Sample rate", "", K::Choice, "0",
         {"Automatic", "44.1 kHz", "48 kHz", "88.2 kHz", "96 kHz", "176.4 kHz", "192 kHz", "352.8 kHz", "384 kHz"}},
        {"out.follow", "Sound output", "Match each song's sample rate", "Can leave a short gap when the rate changes", K::Switch, "0"},
        {"out.format", "Sound output", "Sample size", "", K::Choice, "0", {"32 bit float", "16 bit", "24 bit", "32 bit"}},
        {"out.buffer", "Sound output", "Extra buffer", "0 is the device's own size. Raise it if the sound breaks up", K::Number, "0", {}, 0, 500, 10, "ms"},
        {"out.dither", "Sound output", "Dither", "For 16 and 24 bit", K::Choice, "0", {"None", "Flat", "Triangle", "Triangle, high", "Shaped, gentle", "Shaped, strong"}},
        {"out.perfect", "Sound output", "Untouched sound", "Sends the file as it is: no equalizer, loudness, volume or fades", K::Switch, "0"},
        {"out.resampler", "Sound output", "Rate converter", "", K::Choice, "0", {"High quality", "Highest quality"}},
        {"out.cutoff", "Sound output", "Converter cutoff", "", K::Number, "97", {}, 80, 99, 1, "%"},
        {"out.fine", "Sound output", "64 bit sound engine", "", K::Switch, "1"},

        {"play.tempo", "Playing", "Speed", "The pitch stays the same", K::Number, "100", {}, 50, 200, 1, "%"},
        {"play.back", "Playing", "Previous starts the song again first", "", K::Switch, "0"},
        {"play.resume", "Playing", "Remember the place in long songs", "", K::Switch, "1"},
        {"play.long", "Playing", "A long song is at least", "", K::Number, "45", {}, 1, 120, 1, "min"},
        {"play.counted", "Playing", "Count a song as played after", "", K::Number, "50", {}, 0, 100, 5, "%"},
        {"play.skipShort", "Playing", "Skip songs shorter than", "", K::Number, "0", {}, 0, 120, 1, "s"},
        {"queue.start", "Queue", "Start the queue", "", K::Choice, "1", {"Now", "After this song", "After this list"}},
        {"queue.end", "Queue", "When the queue ends", "", K::Choice, "0", {"Go back to the list", "Play the queue again"}},
        {"queue.mix", "Queue", "Add songs mixed up", "", K::Switch, "0"},

        {"lib.shortest", "Library", "Leave out songs shorter than", "Works at the next scan", K::Number, "6", {}, 0, 60, 1, "s"},
        {"lib.listSize", "Library", "Songs in recent and top lists", "", K::Number, "500", {}, 50, 5000, 50, ""},
        {"lib.join", "Library", "Keep albums with many artists together", "", K::Switch, "1"},
        {"lib.artists", "Library", "Marks between several artists", "", K::Text, ";"},
        {"lib.genres", "Library", "Marks between several genres", "", K::Text, ";"},
        {"lib.composers", "Library", "Marks between several composers", "", K::Text, ";"},
        {"lib.whole", "Library", "Names never to split", "One comma between names", K::Text, ""},
        {"lib.showWhole", "Library", "Also list names as written together", "", K::Switch, "0"},
        {"lib.articles", "Library", "Sort \"The Beat\" under T", "", K::Switch, "0"},
        {"list.doubles", "Library", "Do not add a song twice to a playlist", "", K::Switch, "0"},

        {"web.timeout", "Internet stations", "Give up after", "", K::Number, "30", {}, 1, 300, 1, "s"},
        {"web.buffer", "Internet stations", "Buffer", "A bigger buffer starts later but breaks up less", K::Number, "1", {}, .5, 4, .5, "MB"},

        {"tracker.gain", "Tracker files", "Loudness", "For MOD, XM, IT and S3M files", K::Number, "3", {}, -10, 10, .5, "dB"},
        {"tracker.width", "Tracker files", "Stereo width", "", K::Number, "100", {}, 0, 200, 5, "%"},
        {"tracker.smooth", "Tracker files", "Smoothing", "", K::Choice, "0", {"The file's own", "None", "Linear", "Cubic", "Best"}},
    };
    return list;
}
}  // namespace

std::span<const Option> options() { return all(); }
const Option* findOption(const std::string& id) {
    const auto i = std::ranges::find_if(all(), [&](const Option& o) { return id == o.id; });
    return i == all().end() ? nullptr : &*i;
}
std::string Option::clean(const std::string& v) const {
    if (kind == Kind::Text) return v.substr(0, 1000);
    double x = 0;
    const auto r = std::from_chars(v.data(), v.data() + v.size(), x);
    if (r.ec != std::errc() || !std::isfinite(x)) return standard;
    if (kind == Kind::Switch) return x != 0 ? "1" : "0";
    if (kind == Kind::Choice) return std::to_string(int(std::clamp(x, 0.0, double(choices.size() - 1))));
    char b[32];
    const auto e = std::to_chars(b, b + sizeof b, std::clamp(x, least, most));
    return {b, e.ptr};
}

}  // namespace hem::session
