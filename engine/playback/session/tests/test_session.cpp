// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <set>
#include <thread>

#include "../../tests/test.h"
#include "hem/session/session.h"

using namespace hem;
using namespace hem::session;
using library::Kind;
using library::Library;
using playback::PlayState;
namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {
// A whole player in a folder of its own, with a recorder for a sound device.
struct Room {
    fs::path at;
    std::unique_ptr<Session> s;
    std::mutex m;
    std::vector<std::string> heard, problems;
    std::vector<float> out;
    std::atomic<bool> hold{false};
    std::atomic<Session*> live{nullptr};

    Room() {
        static std::atomic<int> n{0};
        at = fs::temp_directory_path() / ("hem-ses-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" + std::to_string(++n));
        fs::create_directories(at / "music");
    }
    ~Room() {
        close();
        std::error_code e;
        fs::remove_all(at, e);
    }
    void add(const std::string& file, const std::string& title, int track) {
        const auto to = at / "music" / (title + fs::path(file).extension().string());
        fs::copy_file(fixture(file), to);
        playback::TagEdit t;
        t.title = title, t.album = "A", t.artist = "B", t.track = track;
        CHECK(playback::writeTags(to.string(), t).has_value());
    }
    void open() {
        Host h;
        h.now = [] { return int64_t(1000); };
        h.makeOutput = [this](playback::Driver) {
            return std::make_unique<playback::CaptureOutput>(
                [this](const void* d, int f) {
                    std::lock_guard l(m);
                    const auto* v = static_cast<const float*>(d);
                    if (out.size() < 8'000'000) out.insert(out.end(), v, v + f * 2);
                },
                [this](int f) {
                    auto* x = live.load();
                    return x && !hold && x->player().readyFor(f);
                });
        };
        auto r = Session::open((at / "lib.db").string(), h);
        CHECK(r.has_value());
        s = std::move(*r);
        s->setListener([this](Event e, const std::string& t) {
            auto* x = live.load();
            if (!x) return;
            if (e == Event::Problem) {
                std::lock_guard l(m);
                problems.push_back(t);
            }
            if (e == Event::Song) {
                const auto now = x->now();
                const auto song = x->library().song(now.song);
                std::lock_guard l(m);
                heard.push_back(now.sound.state == PlayState::Stopped || !song ? "-" : song->title);
            }
        });
        live = s.get();
    }
    void close() {
        if (!s) return;
        s->player().stop();
        while (s->player().status().state != PlayState::Stopped) std::this_thread::sleep_for(1ms);
        live = nullptr;
        s.reset();
    }
    void scan() {
        s->library().setRoots({(at / "music").generic_string()});
        const auto t = library::diskTree();
        CHECK(s->scan(*t, false, nullptr, {}).has_value());
    }
    int64_t id(const std::string& title) {
        for (const auto& x : s->library().songs(s->library().songIds({}))) if (x.title == title) return x.id;
        return 0;
    }
    std::string story() {
        std::lock_guard l(m);
        std::string o;
        for (const auto& x : heard) o += (o.empty() ? "" : ",") + x;
        return o;
    }
    bool until(const std::function<bool()>& f, std::chrono::milliseconds t = 15000ms) {
        const auto end = std::chrono::steady_clock::now() + t;
        while (!f()) {
            if (std::chrono::steady_clock::now() > end) return false;
            std::this_thread::sleep_for(2ms);
        }
        return true;
    }
    bool told(const std::string& want) {
        const bool ok = until([&] { return story() == want; });
        if (!ok) std::printf("  heard: %s\n", story().c_str());
        return ok;
    }
    void trio() {
        add("dc1.flac", "One", 1);
        add("dc2.flac", "Two", 2);
        add("dc3.flac", "Three", 3);
        open();
        scan();
        CHECK(s->library().songIds({}).empty());  // 3 seconds each: shorter than the standard setting
        s->setOption("lib.shortest", "0");
        scan();
        s->setRepeat(Repeat::ListThenStop);
    }
    ListRef album() { return {Kind::Album, s->library().groups(Kind::Album).at(0).key}; }
};
}  // namespace

TEST("session", "a list plays through, is counted, and the queue cuts in") {
    Room r;
    r.trio();
    CHECK(!r.s->playList({Kind::Genre, "nothing"}));
    r.hold = true;
    CHECK(r.s->playList(r.album()));
    const std::vector<int64_t> three{r.id("Three")};
    r.s->enqueue(three, false);
    r.hold = false;
    CHECK(r.told("One,Three,Two,Three,-"));
    CHECK(r.s->library().song(r.id("One"))->plays == 1);
    CHECK(r.s->library().song(r.id("Three"))->plays == 2);
    CHECK(r.s->library().song(r.id("Three"))->lastPlayed == 1000);
    CHECK(r.s->library().items(Library::kQueueId).empty());
    CHECK(r.s->now().sound.state == PlayState::Stopped);
}
TEST("session", "a broken song is stepped over and named, even while one song repeats") {
    Room r;
    r.trio();
    fs::resize_file(r.at / "music" / "Two.flac", 10);
    CHECK(r.s->playList(r.album()));
    CHECK(r.told("One,Three,-"));
    CHECK(r.problems.size() == 1 && r.problems[0].starts_with("Two: "));
    CHECK(r.s->playList(r.album(), r.id("Two")));
    CHECK(r.told("One,Three,-,Three,-"));
    r.s->setRepeat(Repeat::Song);
    r.s->playList(r.album(), r.id("Two"));
    CHECK(r.until([&] { return r.story().starts_with("One,Three,-,Three,-,Three,Three"); }));
}
TEST("session", "next, previous, and starting where it was left") {
    Room r;
    r.trio();
    r.hold = true;
    r.s->playList(r.album());
    r.s->next();
    CHECK(r.until([&] { return r.s->now().sound.trackId == r.id("Two"); }));
    r.s->previous();
    CHECK(r.until([&] { return r.s->now().sound.trackId == r.id("One"); }));
    r.s->next();
    CHECK(r.until([&] { return r.s->now().sound.trackId == r.id("Two"); }));
    r.s->seek(1000);
    CHECK(r.until([&] { return std::abs(r.s->now().sound.positionSec - 1) < .1; }));
    r.s->pause();
    CHECK(r.until([&] { return r.s->now().sound.state == PlayState::Paused; }));
    r.s->setShuffle(Shuffle::Songs);
    const auto two = r.id("Two");
    r.live = nullptr;
    r.s->save();
    r.s.reset();
    r.open();
    CHECK(r.s->now().song == two && r.s->now().shuffle == Shuffle::Songs && r.s->now().repeat == Repeat::ListThenStop);
    CHECK(r.until([&] { const auto n = r.s->now(); return n.sound.trackId == two && n.sound.state == PlayState::Paused; }));
    const double at = r.s->now().sound.positionSec;
    if (std::abs(at - 1) > .15) std::printf("  came back at %.3f\n", at);
    CHECK(std::abs(at - 1) <= .15);
    if (r.s->now().format() != "FLAC, 48 kHz, 24 bit") std::printf("  format: %s\n", r.s->now().format().c_str());
    CHECK(r.s->now().format() == "FLAC, 48 kHz, 24 bit");
    r.s->play();
    CHECK(r.until([&] { return r.s->now().sound.state == PlayState::Playing; }));
}
TEST("session", "sleep now, and sleep after this song") {
    Room r;
    r.trio();
    r.hold = true;
    r.s->playList(r.album());
    CHECK(r.until([&] { return r.s->now().sound.state == PlayState::Playing; }));
    r.s->sleep(1, true);
    CHECK(r.s->now().sleepSec == 1);
    CHECK(r.until([&] { return r.s->now().sleepAfterSong; }));
    r.hold = false;
    CHECK(r.told("One,-"));
    r.hold = true;
    r.s->playList(r.album());
    CHECK(r.until([&] { return r.s->now().sound.state == PlayState::Playing; }));
    r.s->sleep(1, false);
    CHECK(r.until([&] { return r.s->now().sound.state == PlayState::Paused; }));
    CHECK(r.s->now().sleepSec == -1);
}
TEST("session", "settings are checked, kept, and reach the player") {
    std::set<std::string> ids;
    for (const auto& o : options()) {
        CHECK(ids.insert(o.id).second);
        CHECK(o.clean(o.standard) == o.standard);
        CHECK(o.kind != Option::Kind::Choice || o.choices.size() > 1);
        CHECK(o.kind != Option::Kind::Number || (o.least < o.most && o.step > 0));
    }
    Room r;
    r.open();
    CHECK(!r.s->setOption("nonsense", "1"));
    CHECK(r.s->option("fade.cross") == "5000");
    CHECK(r.s->setOption("fade.cross", "999999") && r.s->option("fade.cross") == "15000");
    CHECK(r.s->setOption("fade.cross", "banana") && r.s->option("fade.cross") == "5000");
    CHECK(r.s->setOption("fade.auto", "2") && r.s->setOption("gain.preamp", "-3.5") && r.s->setOption("out.rate", "4"));
    const auto check = [&] {
        const auto p = r.s->player().settings();
        return p.fade.autoAdvance == playback::AutoFade::All && p.gain.preampDb == -3.5 && p.output.sampleRate == 96000;
    };
    CHECK(r.until(check));
    r.close();
    r.open();
    CHECK(check());
    // What a fresh start uses must be what the list says is standard.
    Room fresh;
    fresh.open();
    const auto a = fresh.s->player().settings();
    CHECK(a.fade.crossfadeMs == 5000 && a.fade.shortMs == 400 && a.resampler.cutoff == .97 && a.decoder.moduleGainDb == 3 && a.stream.bufferBytes == 1 << 20);
}
TEST("session", "where added songs go, and a queue that starts over") {
    Room r;
    r.trio();
    auto& l = r.s->library();
    const int64_t one = r.id("One"), two = r.id("Two"), three = r.id("Three");
    using V = std::vector<int64_t>;
    const auto list = *l.makePlaylist("Mine");
    r.s->addToPlaylist(list, {one, two});
    CHECK(l.items(list) == (V{one, two}));
    r.s->setOption("list.place", "1");
    r.s->addToPlaylist(list, {three, one});
    CHECK(l.items(list) == (V{three, one, one, two}));
    r.s->setOption("list.doubles", "1");
    r.s->addToPlaylist(list, {three});
    CHECK(l.items(list).size() == 4);
    r.hold = true;
    r.s->playList(r.album());
    r.s->setOption("queue.start", "0");
    r.s->enqueue({one, two}, false);
    CHECK(l.items(Library::kQueueId) == (V{one, two}) && r.until([&] { return r.s->now().queue; }));
    r.s->setOption("queue.fresh", "1");
    r.s->enqueue({three}, false);
    CHECK(l.items(Library::kQueueId) == V{three} && r.until([&] { return r.s->now().song == three; }));
    r.s->enqueue({two}, true);
    CHECK(l.items(Library::kQueueId) == (V{three, two}));
}
TEST("session", "what a search looks through changes at once") {
    Room r;
    r.trio();
    const auto album = r.s->library().groups(Kind::Album).at(0).title;
    const auto hits = [&](const std::string& w) { return r.s->library().songIds({Kind::AllSongs, "", w}).size(); };
    CHECK(hits(album) == 3 && hits("two") == 1);
    CHECK(r.s->setOption("search.titles", "1") && hits(album) == 0 && hits("two") == 1);
    CHECK(r.s->setOption("search.titles", "0") && hits(album) == 3);
}
TEST("session", "the equalizer is in the sound, and is remembered") {
    Room r;
    r.trio();
    r.s->setOption("out.rate", "1");
    r.s->turn(Knob::Preamp, -6.0206);
    r.s->playList(r.album());
    CHECK(r.told("One,Two,Three,-"));
    {
        // dc1 is a steady 0.25; with -6 dB it has to leave as 0.125.
        std::lock_guard l(r.m);
        const float v = r.out.at(44100 * 2 * 2);
        if (std::abs(v - .125f) > .001f) std::printf("  level %f\n", double(v));
        CHECK(std::abs(v - .125f) <= .001f);
    }
    r.s->turn(Knob::Parametric, 1);
    CHECK(r.s->addBand() == 0);
    r.s->turn(Knob::BandFreq, 1000, 0);
    r.s->turn(Knob::BandGain, 6, 0);
    const auto c = r.s->curve(301);
    CHECK(c.size() == 301 && *std::ranges::max_element(c) > 4 && std::abs(c[0]) < .5f);
    CHECK(r.s->savePreset("Mine") && !r.s->presetChanged());
    CHECK(!r.s->savePreset(r.s->presets()[0].name) && !r.s->savePreset(""));
    r.s->turn(Knob::BandGain, 900, 0);
    CHECK(r.s->knob(Knob::BandGain, 0) == 15 && r.s->presetChanged());
    r.s->turn(Knob::BandGain, NAN, 0);
    r.s->turn(Knob::BandGain, 3, 77);
    r.close();
    r.open();
    CHECK(r.s->preset() == "Mine" && r.s->presetChanged() && r.s->knob(Knob::Parametric) == 1);
    CHECK(r.s->loadPreset("Mine") && r.s->knob(Knob::BandGain, 0) == 6 && !r.s->presetChanged());
    CHECK(r.s->removePreset("Mine") && !r.s->loadPreset("Mine") && r.s->preset().empty());
    r.s->removeBand(0);
    CHECK(r.s->sound().parametricCount == 0);
    for (int i = 0; i < 64; ++i) CHECK(r.s->addBand() == i);
    for (int i = 0; i < 64; ++i)
        CHECK(r.s->knob(Knob::BandType, i) == 3 && r.s->knob(Knob::BandSide, i) == 0 && r.s->knob(Knob::BandOn, i) == 1 && r.s->knob(Knob::BandFreq, i) == 1000 && r.s->knob(Knob::BandGain, i) == 0 && r.s->knob(Knob::BandWidth, i) == 1.5);
    CHECK(r.s->addBand() == -1);
    // The picture of a preset is the curve it really gives, and looking does not load it.
    const auto was = r.s->preset();
    CHECK(r.s->presetCurve("no such preset", 50).empty());
    {
        const auto name = r.s->presets().at(1).name;
        const auto seen = r.s->presetCurve(name, 50);
        CHECK(seen.size() == 50 && r.s->preset() == was);
        const auto before = r.s->sound();
        CHECK(r.s->loadPreset(name));
        r.s->turn(Knob::Power, 1);
        const auto real = r.s->curve(50);
        double off = 0, most = 0;
        for (size_t i = 0; i < seen.size() && i < real.size(); ++i) { off = std::max(off, double(std::abs(seen[i] - real[i]))); most = std::max(most, double(std::abs(seen[i]))); }
        CHECK(off < .3 && most > .5);
        r.s->setSound(before);
    }
    // Changing the number of sliders keeps the shape.
    r.s->turn(Knob::Parametric, 0);
    for (int i = 0; i < 5; ++i) r.s->turn(Knob::SliderGain, 6, i);
    r.s->turn(Knob::Sliders, 31);
    CHECK(r.s->knob(Knob::Sliders) == 31 && std::abs(r.s->knob(Knob::SliderGain, 0) - 6) < .01 && std::abs(r.s->knob(Knob::SliderGain, 30)) < .01);
    CHECK(!r.s->spreadSliders(5, 16000) && !r.s->spreadSliders(100, 300) && !r.s->spreadSliders(100, NAN));
    CHECK(r.s->spreadSliders(40, 10000) && r.s->knob(Knob::Sliders) == 31);
    CHECK(r.s->knob(Knob::SliderFreq, 0) == 40 && r.s->knob(Knob::SliderFreq, 30) == 10000 && std::abs(r.s->knob(Knob::SliderFreq, 15) - std::sqrt(40 * 10000.)) < .1);
    CHECK(std::abs(r.s->knob(Knob::SliderGain, 0) - 6) < .01 && std::abs(r.s->knob(Knob::SliderGain, 30)) < .01);
    for (const auto& p : r.s->reverbs()) CHECK(r.s->loadReverb(p.name) && r.s->knob(Knob::ReverbOn) == 1);
}
TEST("session", "meters and the song shape show the real sound") {
    Room r;
    r.trio();
    CHECK(r.s->meters(32).bars.empty());
    r.s->playList(r.album());
    bool level = false;
    CHECK(r.until([&] {
        const auto x = r.s->meters(32);
        level = level || x.level.peakLeftDb > -20;
        return level && x.bars.size() == 32;
    }));
    const auto a = r.s->shape(r.id("One")), b = r.s->shape(r.id("One"));
    CHECK(a.size() == 400 && b.size() == 400);
    float worst = 0;
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) worst = std::max(worst, std::abs(a[i] - b[i]));
    CHECK(worst < .003f);
    CHECK(r.s->shape(99999).empty());
}
TEST("session", "a preset can go with a song, a device or a kind of output") {
    Room r;
    r.trio();
    const auto uri = [&](const char* t) { return r.s->library().song(r.id(t))->uri; };
    const auto gain = [&] { return r.s->knob(Knob::Preamp); };
    for (const auto& [n, db] : {std::pair{"Song", -3.0}, {"Device", -5.0}, {"Kind", -7.0}}) {
        r.s->turn(Knob::Preamp, db);
        CHECK(r.s->savePreset(n));
    }
    r.s->turn(Knob::Preamp, -1);
    CHECK(r.s->savePreset("Base"));
    r.s->assignPreset(Session::With::Song, uri("Two"), "Song");
    r.s->assignPreset(Session::With::Device, "dac", "Device");
    r.s->assignPreset(Session::With::Output, "3", "Kind");
    CHECK(gain() == -1);
    r.s->setDevice("other", dsp::OutputKind::Usb);
    CHECK(gain() == -7 && r.s->preset() == "Kind");
    r.s->setDevice("dac", dsp::OutputKind::Usb);
    CHECK(gain() == -5);
    r.s->setDevice("x", dsp::OutputKind::Speaker);
    CHECK(gain() == -1 && r.s->preset() == "Base");
    // The song's own preset beats the device, and the sound from before comes back after it.
    r.s->playList(r.album(), r.id("Two"));
    CHECK(r.until([&] { return r.s->now().song == r.id("Two") && gain() == -3; }));
    CHECK(r.until([&] { return r.s->now().song == r.id("Three") && gain() == -1; }));
    CHECK(r.s->preset() == "Base");
    CHECK(r.s->renamePreset("Song", "Louder") && !r.s->renamePreset("Louder", "Base") && !r.s->renamePreset("Flat", "x"));
    CHECK(r.s->assignedPreset(Session::With::Song, uri("Two")) == "Louder");
    r.close();
    r.open();
    CHECK(r.s->assignedPreset(Session::With::Song, uri("Two")) == "Louder" && r.s->assignedPreset(Session::With::Output, "3") == "Kind");
    // Files: out, and in again beside the old ones; and a headphone correction as text.
    const auto file = r.s->exportPresets();
    const auto n = r.s->presets().size();
    const auto got = r.s->importPresets("x", file);
    CHECK(got && got->size() == 4 && r.s->presets().size() == n + 4 && (*got)[1] == "Device 2");
    const auto hp = r.s->importPresets("My phones", "Preamp: -6.2 dB\nFilter 1: ON PK Fc 105 Hz Gain -2.5 dB Q 0.70\n");
    CHECK(hp && hp->at(0) == "My phones" && r.s->loadPreset("My phones") && std::abs(gain() + 6.2) < 1e-9 && r.s->sound().parametricCount == 1);
    CHECK(!r.s->importPresets("x", "just some words"));
    CHECK(r.s->removePreset("Louder") && r.s->assignedPreset(Session::With::Song, uri("Two")).empty());
}
TEST("session", "headphone corrections are found and used") {
    Room r;
    r.open();
    std::vector<dsp::HeadphoneRecord> all(2);
    all[0].name = "Maker One 500";
    all[0].source = "Lab";
    all[0].rig = "over-ear";
    all[0].bands.mode = dsp::EqMode::Parametric;
    all[0].bands.preampDb = -5;
    all[0].bands.parametricCount = 1;
    all[0].bands.parametric[0].freq = 100;
    all[0].bands.parametric[0].gain = 4;
    all[0].sliders.preampDb = -3;
    all[1] = all[0];
    all[1].name = "Maker Two";
    CHECK(r.s->loadHeadphones({}) == 0 && r.s->searchHeadphones("one").empty());
    CHECK(r.s->loadHeadphones(dsp::packHeadphones(all, "test")) == 2);
    const auto v = r.s->searchHeadphones("one maker");
    CHECK(v.size() == 1 && v[0].name == "Maker One 500" && v[0].source == "Lab");
    const auto n = r.s->useHeadphone(v.at(0).index, false);
    CHECK(n == "Maker One 500 (Lab)" && r.s->preset() == n && r.s->knob(Knob::Preamp) == -5 && r.s->sound().parametricCount == 1);
    CHECK(r.s->useHeadphone(v.at(0).index, false) == n && int(r.s->presets().size()) == r.s->builtIns() + 1);  // not twice
    CHECK(r.s->useHeadphone(v.at(0).index, true) != n && r.s->knob(Knob::Preamp) == -3);
    CHECK(r.s->useHeadphone(99, false).empty());
    // Tied to a pair of headphones: on while they are connected, and gone after that.
    r.s->turn(Knob::Preamp, -1);
    r.s->setDevice("mine", dsp::OutputKind::Bluetooth);
    r.s->assignPreset(Session::With::Device, "mine", r.s->useHeadphone(v.at(0).index, false, false));
    CHECK(r.s->knob(Knob::Preamp) == -5);
    r.s->setDevice("speaker", dsp::OutputKind::Speaker);
    CHECK(r.s->knob(Knob::Preamp) == -1);
}
TEST("session", "each kind of output can have its own settings") {
    Room r;
    r.trio();
    using O = dsp::OutputKind;
    const auto out = [&] { return r.s->player().settings().output; };
    const auto settle = [&](auto f) { return r.until(f); };
    CHECK(r.s->setOption("out.rate", "2") && r.s->setOption("out.rate@3", "6") && r.s->setOption("out.usbExact", "1"));
    r.s->setDevice("a", O::Wired);
    CHECK(settle([&] { return out().sampleRate == 48000 && !out().exactUsb && !out().followTrackRate; }));
    r.s->setDevice("b", O::Usb);
    CHECK(settle([&] { return out().sampleRate == 192000 && out().exactUsb && out().followTrackRate; }));
    CHECK(r.s->option("out.rate") == "2" && r.s->option("out.rate@3") == "6" && r.s->option("out.rate@0") == "2");
    CHECK(r.s->setOption("out.perfect@3", "1") && settle([&] { return out().perfect; }));
    r.s->setDevice("a", O::Wired);
    CHECK(settle([&] { return !out().perfect; }));
    r.s->setDevice("b", O::Usb);
    CHECK(r.s->setOption("out.rate@3", "") && settle([&] { return out().sampleRate == 48000; }));
    CHECK(!r.s->setOption("fade.auto@3", "1") && !r.s->setOption("out.rate@9", "1") && !r.s->setOption("out.rate@33", "1"));
    r.close();
    r.open();
    CHECK(r.s->option("out.rate@3") == "2" && r.s->option("out.perfect@3") == "1" && r.s->option("out.perfect") == "0");
}
TEST("session", "straight to a USB DAC only when one is there") {
    Room r;
    r.trio();
    using O = dsp::OutputKind;
    const auto out = [&] { return r.s->player().settings().output; };
    CHECK(r.s->setOption("out.driver", "3") && r.s->setOption("out.dsd@3", "2") && r.s->setOption("out.remaster@3", "2"));
    r.s->setDevice("a", O::Speaker);
    CHECK(r.until([&] { return out().driver == playback::Driver::Auto && !out().dsdDirect && !out().remasterDsdRate; }));
    r.s->setDevice("b", O::Usb);
    CHECK(r.until([&] { return out().driver == playback::Driver::Usb && out().followTrackRate && out().dsdDirect && out().format == playback::SampleFormat::DsdMsb8 && out().remasterDsdRate == playback::kDsd64 * 2; }));
    CHECK(!out().fullLevelOk && r.s->setOption("out.usbFull", "1") && r.until([&] { return out().fullLevelOk; }));
}
TEST("session", "a backup comes back while playing, and stays") {
    Room r;
    r.trio();
    const auto file = (r.at / "my.hembackup").string();
    r.s->setOption("fade.cross", "7000");
    r.s->turn(Knob::Preamp, -6);
    CHECK(r.s->savePreset("Mine"));
    r.s->save();
    NEED(r.s->library().backup(file, library::kEverything));
    r.s->setOption("fade.cross", "3000");
    r.s->turn(Knob::Preamp, 2);
    CHECK(r.s->removePreset("Mine"));
    r.s->playList(r.album());
    CHECK(r.until([&] { return r.s->now().sound.state == PlayState::Playing; }));
    const auto song = r.s->now().song;
    NEED(r.s->restore(file, library::kEverything));
    CHECK(r.s->option("fade.cross") == "7000");
    CHECK(r.until([&] { return r.s->player().settings().fade.crossfadeMs == 7000; }));
    NEAR(r.s->knob(Knob::Preamp), -6, 1e-6);
    CHECK(!r.s->savePreset("") && r.s->loadPreset("Mine") && r.s->now().song == song);
    r.close();
    r.open();
    CHECK(r.s->option("fade.cross") == "7000");
    NEAR(r.s->knob(Knob::Preamp), -6, 1e-6);
    CHECK(!r.s->restore((r.at / "music" / "One.flac").string(), library::kEverything));
}
TEST("session", "songs are measured, and the score gives its reasons") {
    Room r;
    r.trio();
    double last = 0;
    const auto a = r.s->analyze(r.id("One"), nullptr, [&](double p) { last = p; });
    CHECK(a && a->seconds > 1 && std::abs(a->peakDb[0] + 12.04) < .1 && last > .9);
    CHECK(!r.s->analyze(9999, nullptr, {}));
    CHECK(r.s->score().quality == 100 && r.s->score().lost.empty());
    r.s->setOption("out.rate", "1");
    r.s->playList(r.album());
    CHECK(r.until([&] { return r.s->now().sound.state == playback::PlayState::Playing && !r.s->now().sound.source.codec.empty(); }));
    r.s->setDevice("x", dsp::OutputKind::Bluetooth);
    r.s->turn(Knob::CompOn, 1);
    const auto x = r.s->score();
    int lost = 0, busy = 0;
    for (const auto& y : x.lost) lost += y.points;
    for (const auto& y : x.busy) busy += y.points;
    CHECK(x.quality == 100 - lost && lost >= 15 && x.work == busy && busy >= 3);
}

TEST("session", "the shortest length moves from 6 to 120 by itself, once, and a chosen one stays") {
    const auto was = [](const char* old, const char* want) {
        Room r;
        r.open();
        CHECK(r.s->option("lib.shortest") == "120" && r.s->option("lib.music") == "1");
        // As an older copy left it: no mark, and the old number only when it was ever touched.
        r.s->library().unset("lib.shortest.moved");
        if (old) r.s->library().set("o.lib.shortest", old);
        r.close();
        r.open();
        CHECK(r.s->option("lib.shortest") == want);
        r.s->setOption("lib.shortest", "6");
        r.close();
        r.open();
        CHECK(r.s->option("lib.shortest") == "6");  // chosen now, so it stays
        CHECK(r.s->setOption("lib.shortest", "9999") && r.s->option("lib.shortest") == "600");
    };
    was(nullptr, "120");
    was("6", "120");
    was("30", "30");
    was("0", "0");
}
TEST("session", "a short file from outside plays through while the lists leave it out") {
    Room r;
    r.trio();
    r.s->setOption("lib.shortest", "120");
    r.scan();
    CHECK(r.s->library().songIds({}).empty());
    CHECK(r.s->library().get("ui.scan.with") == "120|1|1" && r.s->library().get("ui.scan.left") == "3|0|0");
    r.s->setRepeat(Repeat::Advance);
    const auto t = library::diskTree();
    CHECK(r.s->playFile(*t, (r.at / "music" / "Two.flac").generic_string(), "Two.flac"));
    CHECK(r.told("Two,-"));
    r.s->setOption("lib.shortest", "0");
    r.scan();
    CHECK(r.s->library().songIds({}).size() == 3 && r.s->library().song(r.id("Two"))->plays == 1);
}
