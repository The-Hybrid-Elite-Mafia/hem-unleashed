// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/session/options.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>

namespace hem::session {
namespace {
using K = Option::Kind;
using W = Option::For;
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

        {"out.driver", "Sound output", "Driver", "The way into the phone's sound. Try the other one if something sounds wrong", K::Choice, "0", {"Automatic", "AAudio", "OpenSL ES", "Straight to a USB DAC"}, 0, 0, 1, "", W::Phone},
        {"out.dsd", "Sound output", "DSD songs", "Straight to a USB DAC only. DSD skips the equalizer and the app's volume", K::Choice, "0", {"Play as normal sound", "Hidden in PCM (DoP)", "Raw DSD"}, 0, 0, 1, "", W::Phone},
        {"out.remaster", "Sound output", "Turn everything into DSD", "Straight to a USB DAC only, with DSD songs set to DoP or raw. Uses more battery", K::Choice, "0", {"No", "DSD64", "DSD128", "DSD256", "DSD512", "DSD1024"}, 0, 0, 1, "", W::Phone},
        {"out.usbFull", "Sound output", "Allow full level to the USB DAC", "Untouched sound and DSD can not be turned down in the app. Turn this on only when your DAC or amp has its own knob", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"out.usbExact", "Sound output", "Exact USB sound", "Asks the phone to send a USB DAC each song at its own rate with nothing mixed in. Needs Android 14. The phone's volume may stop working, so start with the DAC turned down", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"out.rate", "Sound output", "Sample rate", "", K::Choice, "0",
         {"Automatic", "44.1 kHz", "48 kHz", "88.2 kHz", "96 kHz", "176.4 kHz", "192 kHz", "352.8 kHz", "384 kHz"}},
        {"out.follow", "Sound output", "Match each song's sample rate", "Can leave a short gap when the rate changes", K::Switch, "0"},
        {"out.format", "Sound output", "Sample size", "", K::Choice, "0", {"32 bit float", "16 bit", "24 bit", "32 bit"}},
        {"out.buffer", "Sound output", "Extra buffer", "0 is the device's own size. Raise it if the sound breaks up", K::Number, "0", {}, 0, 500, 10, "ms"},
        {"out.dither", "Sound output", "Dither", "For 16 and 24 bit", K::Choice, "0", {"None", "Flat", "Triangle", "Triangle, high", "Shaped, gentle", "Shaped, strong", "Bell curve", "Shaped, simple", "Shaped, deepest"}},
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
        {"play.fresh", "Playing", "Shuffle: songs you heard least come first", "", K::Choice, "0", {"No, a plain mix", "A little", "Strongly"}},
        {"queue.start", "Queue", "Start the queue", "", K::Choice, "1", {"Now", "After this song", "After this list"}},
        {"queue.end", "Queue", "When the queue ends", "", K::Choice, "0", {"Go back to the list", "Play the queue again"}},
        {"queue.fresh", "Queue", "Adding songs empties the queue first", "Play next still adds to it", K::Switch, "0"},
        {"queue.mix", "Queue", "Add songs mixed up", "", K::Switch, "0"},

        {"phone.unplug", "Headphones and calls", "Pause when headphones come out", "", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"phone.plug", "Headphones and calls", "Play when headphones are plugged in", "Works while the player is still running", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"phone.bt", "Headphones and calls", "Play when Bluetooth sound connects", "Works while the player is still running", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"phone.buttons", "Headphones and calls", "Answer headphone buttons", "Also the buttons in a car and on a keyboard", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"phone.open", "Headphones and calls", "Play when the app opens", "Goes on where you stopped", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"phone.calm", "Headphones and calls", "No Bluetooth buttons right after connecting", "Some headphones and cars press play by themselves", K::Number, "1", {}, 0, 20, 1, "s", W::Phone},
        {"phone.beep", "Headphones and calls", "Beep when a headphone button is pressed", "", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"phone.zero", "Headphones and calls", "Pause when the volume goes to 0", "", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"phone.wait", "Headphones and calls", "Wait before playing by itself", "After headphones or Bluetooth connect", K::Number, "0", {}, 0, 20, 1, "s", W::Phone},
        {"phone.usb", "Headphones and calls", "Pause when a USB DAC connects", "So nothing plays before you are ready", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"phone.presses", "Headphones and calls", "Headphone button: 2 presses next, 3 back", "With this off, every press plays or pauses", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"phone.focus", "Headphones and calls", "Stop when another app plays", "With this off, both play at the same time", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"phone.back", "Headphones and calls", "After a call or another app", "", K::Choice, "1", {"Stay paused", "Play again after a short stop"}, 0, 0, 1, "", W::Phone},
        {"phone.short", "Headphones and calls", "During short sounds", "Like messages and directions", K::Choice, "0", {"Turn the music down", "Pause", "Change nothing"}, 0, 0, 1, "", W::Phone},
        {"phone.jump", "Headphones and calls", "Ask before a big jump in volume", "In the player's own volume pop-up", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"phone.low", "Headphones and calls", "Turned down to", "", K::Number, "25", {}, 0, 90, 5, "%", W::Phone},
        {"phone.suggest", "Headphones and calls", "Offer corrections for new headphones", "When the phone knows their name", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"note.one", "Lock screen and notification", "First extra button", "", K::Choice, "2", {"None", "Close", "Like", "Dislike", "Repeat", "Shuffle", "Back 10 seconds", "Forward 10 seconds", "Previous album or folder", "Next album or folder"}, 0, 0, 1, "", W::Phone},
        {"note.two", "Lock screen and notification", "Second extra button", "", K::Choice, "1", {"None", "Close", "Like", "Dislike", "Repeat", "Shuffle", "Back 10 seconds", "Forward 10 seconds", "Previous album or folder", "Next album or folder"}, 0, 0, 1, "", W::Phone},
        {"note.cover", "Lock screen and notification", "Show the cover", "", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"note.keep", "Lock screen and notification", "Stay ready while paused", "Keeps the notification, so the phone does not close the player", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"phone.swipe", "Lock screen and notification", "Swiping the player away closes it", "From the list of open apps, also while a song plays. Off: the music goes on", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"look.lock", "Lock screen and notification", "Player over the lock screen", "The whole app opens without unlocking the phone", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"widget.style", "Widgets", "Colors", "For the player on your home screen", K::Choice, "0", {"Dark", "Light", "Like the phone"}, 0, 0, 1, "", W::Phone},
        {"widget.clear", "Widgets", "See-through", "", K::Number, "10", {}, 0, 100, 5, "%", W::Phone},
        {"widget.text", "Widgets", "Size of the words", "", K::Choice, "1", {"Small", "Normal", "Large"}, 0, 0, 1, "", W::Phone},
        {"widget.letters", "Widgets", "Letters", "", K::Choice, "0", {"Plain", "Narrow", "Book", "Typewriter"}, 0, 0, 1, "", W::Phone},
        {"widget.corner", "Widgets", "Corners", "", K::Choice, "1", {"Square", "Round", "Very round"}, 0, 0, 1, "", W::Phone},
        {"widget.full", "Widgets", "Cover fills the big widget", "", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"widget.artist", "Widgets", "Show the artist", "", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"widget.keys", "Widgets", "Buttons beside play", "", K::Choice, "0", {"Previous and next song", "Previous and next album or folder", "Back and forward 10 seconds", "None"}, 0, 0, 1, "", W::Phone},
        {"vis.size", "Visuals", "Open in", "The full screen button is always there too", K::Choice, "0", {"The window", "Full screen"}},
        {"vis.seconds", "Visuals", "A new one every", "", K::Choice, "1", {"5 seconds", "10 seconds", "20 seconds", "30 seconds", "Stay on this one"}},
        {"vis.groove", "Visuals", "Groove: pulse, swirl, spin", "Bass pulses, voices swirl, drums and guitar push the spin. 0 is none", K::Number, "100", {}, 0, 200, 10, "%"},
        {"vis.shine", "Visuals", "3D shine", "Raised edges, a moving light and glow. 0 is the plain picture", K::Number, "100", {}, 0, 100, 5, "%"},
        {"vis.likes", "Visuals", "Play only my likes", "With no likes yet, everything plays", K::Switch, "0"},
        {"vis.awake", "Visuals", "Screen stays on", "While you watch them", K::Switch, "1"},
        {"look.start", "Player screen", "Open the app on", "", K::Choice, "0", {"The player", "The library"}, 0, 0, 1, "", W::Phone},
        {"look.full", "Player screen", "Hide the bar with the clock", "Swipe down from the top to see it", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"look.rate", "Player screen", "Like buttons", "", K::Choice, "0", {"Thumbs", "Five stars", "None", "Hearts"}, 0, 0, 1, "", W::Phone},
        {"look.swipe", "Player screen", "Swipe the cover for the next or previous song", "", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"look.tap", "Player screen", "Tap the cover", "", K::Choice, "0", {"Nothing", "Words of the song", "Song menu", "What the sound goes through", "Play or pause"}, 0, 0, 1, "", W::Phone},
        {"look.hold", "Player screen", "Hold the cover", "", K::Choice, "2", {"Nothing", "Words of the song", "Song menu", "What the sound goes through", "Play or pause"}, 0, 0, 1, "", W::Phone},
        {"look.line", "Player screen", "Place in the song on the small player", "A thin line. Touch it to move in the song", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"look.count", "Player screen", "Show the place in the list", "", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"look.tips", "Player screen", "Tips on the first visit to a page", "", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"look.quote", "Player screen", "Line of the day", "A short line about getting through hard days. A new one every midnight", K::Switch, "1", {}, 0, 0, 1, "", W::Both},
        {"look.color", "Player screen", "Color from the cover", "Tints the player with the main color of the cover", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"look.awake", "Player screen", "Keep the screen on", "", K::Choice, "0", {"No", "On the player and lyrics", "In the whole app"}, 0, 0, 1, "", W::Phone},
        {"look.turn", "Player screen", "Screen direction", "", K::Choice, "0", {"Like the phone", "Upright", "Sideways"}, 0, 0, 1, "", W::Phone},
        {"look.size", "Player screen", "Size of everything", "", K::Number, "100", {}, 70, 150, 5, "%", W::Phone},
        {"lyrics.size", "Lyrics", "Size of the words", "", K::Choice, "1", {"Small", "Normal", "Large", "Very large"}, 0, 0, 1, "", W::Phone},
        {"lyrics.middle", "Lyrics", "Words in the middle", "", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"lyrics.awake", "Lyrics", "Keep the screen on", "", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"search.titles", "Search", "Songs: look only at titles", "Off: also artist, album, file name and more", K::Switch, "0"},
        {"search.artists", "Search", "Show artists", "", K::Switch, "1"},
        {"search.albums", "Search", "Show albums", "", K::Switch, "1"},
        {"search.playlists", "Search", "Show playlists", "", K::Switch, "1"},
        {"search.folders", "Search", "Show folders", "", K::Switch, "1"},
        {"search.genres", "Search", "Show genres", "", K::Switch, "1"},
        {"search.composers", "Search", "Show composers", "", K::Switch, "0"},
        {"list.tap", "Lists", "When you tap a song", "", K::Choice, "0", {"Play it", "Play it and open the player", "Add it to the queue"}, 0, 0, 1, "", W::Phone},
        {"list.albums", "Lists", "Albums on top of an artist's songs", "Also for genres, composers and years", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"list.size", "Lists", "Size of the lines", "", K::Choice, "1", {"Small", "Normal", "Large"}, 0, 0, 1, "", W::Phone},
        {"list.file", "Lists", "File names instead of titles", "", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"list.number", "Lists", "Show track numbers", "", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},
        {"list.unknown", "Lists", "Show lines without a name", "Artists, albums and other groups for songs that do not say theirs", K::Switch, "1", {}, 0, 0, 1, "", W::Phone},
        {"list.stars", "Lists", "Show stars", "", K::Switch, "0", {}, 0, 0, 1, "", W::Phone},

        {"lib.shortest", "Library", "Leave out songs shorter than", "Minutes and seconds. What is left out keeps its stars, likes and counts, and no file is touched", K::Number, "120", {}, 0, 600, 1, "m:s"},
        {"lib.music", "Library", "Leave out sounds that are not music", "Ringtones, alarms, notification sounds, voice and call recordings. Goes by what the phone says and by the folder they are in", K::Switch, "1"},
        {"lib.stems", "Library", "Leave out stems", "Parts of songs, like 10 Drums or 12 Vocals, and the whole song numbered 0 beside them. See them all under Left out", K::Switch, "1"},
        {"lib.listSize", "Library", "Songs in recent and top lists", "", K::Number, "500", {}, 50, 5000, 50, ""},
        {"lib.join", "Library", "Keep albums with many artists together", "", K::Switch, "1"},
        {"lib.artists", "Library", "Marks between several artists", "", K::Text, ";"},
        {"lib.genres", "Library", "Marks between several genres", "", K::Text, ";"},
        {"lib.composers", "Library", "Marks between several composers", "", K::Text, ";"},
        {"lib.whole", "Library", "Names never to split", "One comma between names", K::Text, ""},
        {"lib.showWhole", "Library", "Also list names as written together", "", K::Switch, "0"},
        {"lib.articles", "Library", "Sort \"The Beat\" under T", "", K::Switch, "0"},
        {"list.place", "Library", "New songs in a playlist go", "", K::Choice, "0", {"To the end", "To the start", "To the end, mixed up"}},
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
    // "out.rate@3" is the same setting, for one kind of output only.
    const size_t at = id.find('@');
    const auto name = std::string_view(id).substr(0, at);
    if (at != std::string::npos && (!name.starts_with("out.") || id.size() != at + 2 || id[at + 1] < '0' || id[at + 1] > '5')) return nullptr;
    const auto i = std::ranges::find_if(all(), [&](const Option& o) { return name == o.id; });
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
