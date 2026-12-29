// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>

#include "hem/playback/decoder.h"
#include "hem/playback/player.h"
#include "hem/playback/tags.h"
#include "test.h"

using namespace hem::playback;
namespace fs = std::filesystem;

namespace {
fs::path pathOf(const std::string& n) { return fs::path(std::u8string(n.begin(), n.end())); }
std::vector<double> all(Decoder& d, int step = 777) {
    std::vector<double> v, b(size_t(step) * 2);
    for (int n; (n = d.read(b.data(), step)) > 0;) v.insert(v.end(), b.begin(), b.begin() + n * 2);
    return v;
}
std::vector<double> load(const std::string& n, StreamInfo* i = nullptr) {
    auto d = openDecoder(fixture(n));
    if (!d) {
        report(false, __FILE__, __LINE__, n + ": " + d.error().message);
        return {};
    }
    auto v = all(**d);
    CHECK((*d)->ended());
    if (i) *i = (*d)->info();
    return v;
}
double worst(const std::vector<double>& a, const std::vector<double>& b, size_t from = 0) {
    double w = 0;
    for (size_t i = from; i < std::min(a.size(), b.size()); ++i) w = std::max(w, std::abs(a[i] - b[i]));
    return w;
}
}  // namespace

TEST("decode", "lossless files come out bit for bit") {
    const auto ref = load("ref.wav");
    CHECK(ref.size() == 44100 * 3 * 2);
    for (const char* n : {"t.flac", "alac.m4a", "t.wv", "t.tta", "t.aiff", "t.caf", "t.w64", "t.au", "t.mka", "s32.wav", "f32.wav", "sp ace ünï.wav"}) {
        StreamInfo i;
        const auto v = load(n, &i);
        const bool same = v == ref;
        report(same, __FILE__, __LINE__, std::string(n) + " differs, " + std::to_string(v.size() / 2) + " frames");
        report(i.lossless && i.sampleRate == 44100, __FILE__, __LINE__, std::string(n) + " info");
        report(std::abs(i.durationSec - 3) < 0.001, __FILE__, __LINE__, std::string(n) + " length " + std::to_string(i.durationSec));
    }
    StreamInfo i;
    CHECK(load("hi.flac", &i) == load("ref96.wav"));
    CHECK(i.sampleRate == 96000 && i.bits == 24);
    load("hi384.wav", &i);
    CHECK(i.sampleRate == 384000 && i.bits == 32);
    NEAR(worst(load("u8.wav"), ref), 0, 0.009);
}

TEST("decode", "lossy files line up with the original") {
    const auto ref = load("ref.wav");
    struct Case {
        const char* n;
        int rate;
        bool exactLength;
    };
    // Raw AAC, AC-3, MP2 and WMA files do not say how much padding they start with.
    for (auto c : {Case{"cbr.mp3", 44100, true}, Case{"vbr.mp3", 44100, true}, Case{"t.ogg", 44100, true}, Case{"aac.m4a", 44100, true},
                   Case{"t.opus", 48000, true}, Case{"t.webm", 48000, true}, Case{"t.aac", 44100, false}, Case{"t.wma", 44100, false},
                   Case{"t.ac3", 44100, false}, Case{"t.mp2", 44100, false}}) {
        StreamInfo i;
        const auto v = load(c.n, &i);
        report(i.sampleRate == c.rate && !i.lossless, __FILE__, __LINE__, std::string(c.n) + " info");
        const double frames = double(v.size() / 2), want = 3.0 * c.rate;
        report(std::abs(frames - want) <= (c.exactLength ? 1 : 5000), __FILE__, __LINE__, std::string(c.n) + " frames " + std::to_string(frames));
        // The 1 kHz tone on the right tells us the exact delay from its phase.
        double re = 0, im = 0;
        const size_t a = size_t(c.rate), n = size_t(c.rate);
        for (size_t k = 0; k < n && (a + k) * 2 + 1 < v.size(); ++k) {
            const double p = 2 * std::numbers::pi * 1000 * double(a + k) / c.rate + 0.3;
            re += v[(a + k) * 2 + 1] * std::sin(p);
            im += v[(a + k) * 2 + 1] * std::cos(p);
        }
        NEAR(2 * std::hypot(re, im) / double(n), 0.4, 0.02);
        if (c.exactLength) report(std::abs(std::atan2(im, re)) < 0.07, __FILE__, __LINE__, std::string(c.n) + " is shifted, angle " + std::to_string(std::atan2(im, re)));
    }
}

TEST("decode", "seek lands on the exact sample") {
    for (const char* n : {"ref.wav", "t.flac", "alac.m4a", "t.wv", "t.tta", "t.aiff", "t.mka", "cbr.mp3", "vbr.mp3", "t.ogg", "aac.m4a", "t.opus", "t.webm", "t.wma"}) {
        const auto whole = load(n);
        auto d = openDecoder(fixture(n));
        NEED(d);
        const int rate = (*d)->info().sampleRate;
        for (double t : {1.7, 0.0, 2.5, 0.01, 1.2345}) {
            CHECK((*d)->seek(t));
            const auto at = size_t(std::llround(t * rate));
            NEAR((*d)->position() * rate, at, 1.01);
            std::vector<double> b(2000 * 2);
            const int got = (*d)->read(b.data(), 2000);
            report(got == 2000, __FILE__, __LINE__, std::string(n) + " short read after seek " + std::to_string(t));
            double w = 0;
            for (size_t i = 0; i < size_t(std::max(got, 0)) * 2 && at * 2 + i < whole.size(); ++i) w = std::max(w, std::abs(b[i] - whole[at * 2 + i]));
            const double ok = (*d)->info().lossless ? 1e-12 : 0.02;
            report(w <= ok, __FILE__, __LINE__, std::string(n) + " at " + std::to_string(t) + " is off by " + std::to_string(w));
        }
        CHECK((*d)->seek(99));
        double b[8];
        CHECK((*d)->read(b, 4) == 0 && (*d)->ended());
        CHECK((*d)->seek(1) && (*d)->read(b, 4) == 4);
    }
}

TEST("decode", "CUE tracks join up to the whole file") {
    const auto ref = load("ref.wav");
    std::vector<double> sum;
    for (auto [a, b] : {std::pair{0.0, 1.0 + 7 / 75.0}, {1.0 + 7 / 75.0, 2.2}, {2.2, -1.0}}) {
        DecoderOptions o;
        o.startSec = a;
        o.endSec = b;
        auto d = openDecoder(fixture("t.flac"), o);
        NEED(d);
        NEAR((*d)->info().durationSec, (b < 0 ? 3 : b) - a, 1e-3);
        const auto v = all(**d);
        sum.insert(sum.end(), v.begin(), v.end());
        CHECK((*d)->seek(0.5));
        NEAR((*d)->position(), 0.5, 1e-4);
    }
    CHECK(sum == ref);
}

TEST("decode", "mono, surround and damaged files") {
    const auto m = load("mono.flac");
    bool same = !m.empty();
    for (size_t i = 0; i < m.size(); i += 2) same &= m[i] == m[i + 1];
    CHECK(same);
    const auto s = load("fl51.flac");
    NEED(s.size() > 20000);
    CHECK(s[10000] > 0.05 && std::abs(s[10001]) < 1e-9);
    for (const char* n : {"noise.mp3", "empty.flac", "text.wav", "not there.mp3"}) {
        auto d = openDecoder(fixture(n));
        if (d) all(**d);  // may find something in noise, must simply survive
        else CHECK(!d.error().message.empty());
    }
    auto d = openDecoder(fixture("broken.mp3"));
    if (d) CHECK(all(**d).size() < 44100);
}

TEST("decode", "tracker music plays, ends and seeks") {
    // The smallest MOD: one square-wave sample, one pattern.
    std::string f(1084 + 1024 + 64, '\0');
    f.replace(0, 4, "test");
    f[20 + 23] = 32;               // sample length in words
    f[20 + 25] = 64;               // volume
    f[20 + 29] = 32;               // loop length
    f[950] = 1;
    f[951] = 127;
    f.replace(1080, 4, "M.K.");
    f[1084] = 0x01, f[1085] = 0x7D, f[1086] = 0x10;  // a note on channel 1
    for (int i = 0; i < 64; ++i) f[size_t(1084 + 1024 + i)] = char(i < 32 ? 100 : -100);
    auto src = openMemory(f);
    DecoderOptions o;
    o.moduleInterpolation = ModuleInterpolation::Sinc8;
    auto d = openDecoder(*src, "x.mod", o);
    NEED(d);
    CHECK((*d)->info().container == "module");
    const auto v = all(**d);
    CHECK(v.size() > 48000 * 2 && (*d)->ended());
    double top = 0;
    for (double x : v) top = std::max(top, std::abs(x));
    CHECK(top > 0.05);
    CHECK((*d)->seek(2.0));
    NEAR((*d)->position(), 2.0, 0.1);
}

TEST("decode", "song shape and cancel") {
    auto d = openDecoder(fixture("whole.wav"));
    NEED(d);
    auto s = songShape(**d, 200);
    NEED(s);
    CHECK(s->size() == 200);
    CHECK(*std::min_element(s->begin(), s->end()) > 0.9f && *std::max_element(s->begin(), s->end()) == 1.0f);
    std::atomic<bool> stop{true};
    CHECK(!songShape(**d, 10, &stop));
}

TEST("tags", "read from every format") {
    for (const char* n : {"t.flac", "alac.m4a", "t.wv", "t.tta", "t.aiff", "cbr.mp3", "vbr.mp3", "t.ogg", "t.opus", "aac.m4a", "t.wma", "t.mka", "t.webm"}) {
        auto t = readTags(fixture(n));
        NEED(t);
        report(t->title == "Tëst tone" && t->artist == "Bench" && t->album == "Tones", __FILE__, __LINE__, std::string(n) + " names: " + t->title);
        report(t->track == 3 && t->year == 2026 && t->genre == "Test", __FILE__, __LINE__, std::string(n) + " numbers " + std::to_string(t->track) + " " + std::to_string(t->year));
        report(std::abs(t->durationMs - 3000) < 120, __FILE__, __LINE__, std::string(n) + " length " + std::to_string(t->durationMs));
    }
    auto t = readTags(fixture("t.flac"));
    CHECK(t && t->gain.trackDb && std::abs(*t->gain.trackDb + 6.5) < 1e-9 && t->gain.trackPeak && !t->gain.albumDb);
    CHECK(!readTags(fixture("not there.mp3")) && !readTags(fixture("text.wav")).value_or(Tags{}).durationMs);
}

TEST("tags", "write, then read back, sound untouched") {
    std::ifstream pic(pathOf(fixture("cover.png")), std::ios::binary);
    const std::string png((std::istreambuf_iterator<char>(pic)), {});
    const auto dir = fs::temp_directory_path() / "hem-tag-test";
    fs::create_directories(dir);
    for (std::string n : {"t.flac", "alac.m4a", "cbr.mp3", "t.ogg", "t.opus", "t.wv", "t.aiff", "ref.wav", "t.wma"}) {
        const auto to = dir / n;
        fs::copy_file(pathOf(fixture(n)), to, fs::copy_options::overwrite_existing);
        const auto before = load(n);
        TagEdit e;
        e.title = "Ny låt 曲";
        e.artist = "Someone";
        e.year = 1999;
        e.track = 7;
        e.rating = 4;
        e.lyrics = "[00:01.00]one\n[00:02.00]two";
        if (n != "ref.wav") e.picture = Picture{"image/png", png};
        const auto w = writeTags(to.string(), e);
        report(bool(w), __FILE__, __LINE__, n + " write " + (w ? "" : w.error().message));
        auto t = readTags(to.string());
        NEED(t);
        report(t->title == "Ny låt 曲" && t->artist == "Someone" && t->year == 1999 && t->track == 7, __FILE__, __LINE__, n + " read back " + t->title + " " + std::to_string(t->year));
        report(t->rating == 4, __FILE__, __LINE__, n + " rating " + std::to_string(t->rating));
        report(parseLyrics(t->lyrics).lines.size() == 2, __FILE__, __LINE__, n + " lyrics: " + t->lyrics);
        if (n != "ref.wav") report(t->album == "Tones", __FILE__, __LINE__, n + " lost its album");
        const auto p = readPicture(to.string());
        if (n != "ref.wav") report(p && p->data == png, __FILE__, __LINE__, n + " picture");
        auto d = openDecoder(to.string());
        NEED(d);
        report(all(**d) == before, __FILE__, __LINE__, n + " sound changed");
        TagEdit gone;
        gone.title = "";
        gone.picture = Picture{};
        gone.rating = -1;
        CHECK(writeTags(to.string(), gone));
        t = readTags(to.string());
        report(t && t->title.empty() && t->rating == -1 && !readPicture(to.string()), __FILE__, __LINE__, n + " clearing");
    }
    std::error_code ec;
    fs::remove_all(dir, ec);
}

TEST("sheets", "CUE") {
    auto c = parseCue("\xEF\xBB\xBFREM GENRE Rock\r\nREM DATE 1998\r\nREM REPLAYGAIN_ALBUM_GAIN -7.1 dB\r\nPERFORMER \"The \"\"X\"\" Band\"\r\nTITLE \"Big Album\"\r\n"
                      "FILE \"My File.flac\" WAVE\r\n  TRACK 01 AUDIO\r\n    TITLE \"One\"\r\n    INDEX 01 00:00:00\r\n  TRACK 02 AUDIO\r\n    TITLE \"Two\"\r\n"
                      "    PERFORMER \"Guest\"\r\n    REM REPLAYGAIN_TRACK_GAIN +1.5 dB\r\n    INDEX 00 03:58:10\r\n    INDEX 01 04:00:37\r\n"
                      "FILE other.wav WAVE\r\n  TRACK 03 AUDIO\r\n    INDEX 01 00:02:00\r\n");
    NEED(c);
    CHECK(c->album == "Big Album" && c->genre == "Rock" && c->year == 1998 && c->tracks.size() == 3);
    const auto& t = c->tracks;
    CHECK(t[0].file == "My File.flac" && t[0].artist == c->artist && t[1].artist == "Guest" && t[2].file == "other.wav");
    NEAR(t[0].endSec, 240 + 37 / 75.0, 1e-9);
    CHECK(t[1].endSec == -1 && t[2].startSec == 2);
    CHECK(*t[1].gain.trackDb == 1.5 && *t[2].gain.albumDb == -7.1);
    CHECK(!parseCue("nothing here") && !parseCue(""));
}

TEST("sheets", "playlists") {
    auto v = parsePlaylist("#EXTM3U\n#EXTINF:123,Someone - Song, Part 2\n../Music/a b.mp3\n\nhttp://radio.example/live\n");
    CHECK(v.size() == 2 && v[0].seconds == 123 && v[0].title == "Someone - Song, Part 2" && v[1].title.empty() && v[1].seconds == -1);
    const auto again = parsePlaylist(writeM3u8(v));
    CHECK(again.size() == 2 && again[0].location == v[0].location && again[0].title == v[0].title);
    v = parsePlaylist("[playlist]\nFile2=http://b\nTitle1=A\nFile1=http://a\nLength1=-1\nNumberOfEntries=2\n");
    CHECK(v.size() == 2 && v[0].location == "http://a" && v[0].title == "A" && v[1].location == "http://b");
}

TEST("sheets", "lyrics and old text") {
    auto l = parseLyrics("[ar:X]\n[offset:+500]\n[00:10.00][01:10.5]Chorus\n[00:05.00]<00:05.00>First <00:06.00>line\n");
    NEED(l.synced && l.lines.size() == 3);
    CHECK(l.lines[0].ms == 4500 && l.lines[0].text == "First line" && l.lines[2].ms == 70000 && l.lines[2].text == "Chorus");
    CHECK(l.lineAt(0) == -1 && l.lineAt(4500) == 0 && l.lineAt(9600) == 1 && l.lineAt(999999) == 2);
    l = parseLyrics("plain\n\nwords [x]\n\n");
    CHECK(!l.synced && l.lines.size() == 3 && l.lines[2].text == "words [x]");
    CHECK(toUtf8("caf\xE9 \x93q\x94") == "café “q”" && toUtf8(std::string("\xFF\xFEH\0i\0", 6)) == "Hi" && toUtf8("ok ü") == "ok ü");
}
