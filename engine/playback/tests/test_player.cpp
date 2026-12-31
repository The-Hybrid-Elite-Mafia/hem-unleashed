// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <fstream>
#include <mutex>
#include <thread>
#if defined(__linux__)
#include <sys/resource.h>
#endif

#include "hem/playback/dsd.h"
#include "hem/playback/player.h"
#include "test.h"

using namespace hem::playback;
using namespace std::chrono_literals;

namespace {
Track track(const std::string& n, int64_t id = 0) {
    Track t;
    t.location = fixture(n);
    t.id = id;
    return t;
}

// The real player with the "device" replaced by a recorder.
struct Rig {
    PlayerSettings s;
    std::vector<Track> list;
    std::vector<std::string> log;
    std::vector<double> l, r;     // everything the device was given
    std::vector<uint8_t> raw;
    std::vector<OutputInfo> opened;
    std::mutex m;
    std::condition_variable cv;
    bool over = false;
    std::atomic<int64_t> stopAfter = 1ll << 60;  // frames the device takes before it holds still
    std::atomic<int64_t> taken{0};
    // The recorder takes sound as fast as it comes. With this it takes it as slowly as a real device at 44.1 kHz.
    bool realSpeed = false;
    std::chrono::steady_clock::time_point begun = std::chrono::steady_clock::now();
    bool inTime() const { return !realSpeed || double(taken) < std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count() * 44100; }
    std::unique_ptr<Player> p;

    struct Watched : CaptureOutput {
        Watched(Rig& rig, Sink a, std::function<bool(int)> b) : CaptureOutput(std::move(a), std::move(b), 256), rig_(rig) {}
        Result<OutputInfo> open(const OutputRequest& q) override {
            if (rig_.noDsd && isDsd(q.format)) return fail("no DSD here");
            auto i = CaptureOutput::open(q);
            std::lock_guard g(rig_.m);
            rig_.opened.push_back(*i);
            rig_.format = q.format;
            return i;
        }
        Rig& rig_;
    };
    SampleFormat format = SampleFormat::F32;
    const bool noDsd;

    explicit Rig(PlayerSettings in = {}, bool refuseDsd = false) : s(std::move(in)), noDsd(refuseDsd) {
        s.output.driver = Driver::Capture;
        if (!s.output.sampleRate) s.output.sampleRate = 44100;
        p = std::make_unique<Player>(s, [this](Driver) {
            return std::make_unique<Watched>(
                *this,
                [this](const void* d, int n) {
                    std::lock_guard g(m);
                    const auto* b = static_cast<const uint8_t*>(d);
                    if (format == SampleFormat::F32)
                        for (int i = 0; i < n; ++i) {
                            float v[2];
                            std::memcpy(v, b + i * 8, 8);
                            l.push_back(v[0]);
                            r.push_back(v[1]);
                        }
                    else raw.insert(raw.end(), b, b + size_t(n) * 2 * size_t(bytesPerSample(format)));
                    taken += n;
                },
                [this](int n) { return p && taken < stopAfter && inTime() && p->readyFor(n); });
        });
        PlayerEvents e;
        auto say = [this](std::string x) {
            std::lock_guard g(m);
            log.push_back(std::move(x));
            cv.notify_all();
        };
        e.trackStarted = [say](const Track& t) { say("start " + std::to_string(t.id)); };
        e.trackLeft = [say](const Track& t, double sec, bool done) {
            char b[64];
            std::snprintf(b, sizeof b, "left %d %.1f %s", int(t.id), sec, done ? "done" : "cut");
            say(b);
        };
        e.trackFailed = [say](const Track& t, const std::string&) { say("failed " + std::to_string(t.id)); };
        e.outputFailed = [say](const std::string&) { say("no output"); };
        e.streamTitle = [say](const std::string& t) { say("title " + t); };
        e.queueFinished = [this] {
            std::lock_guard g(m);
            over = true;
            cv.notify_all();
        };
        p->setEvents(e);
        p->setNextTrack([this](const Track& t) -> std::optional<Track> {
            std::lock_guard g(m);
            for (size_t i = 0; i + 1 < list.size(); ++i)
                if (list[i].id == t.id) return list[i + 1];
            return {};
        });
    }
    void start(double from = 0) { p->play(list.front(), from); }
    bool finish(std::chrono::seconds t = 20s) {
        std::unique_lock g(m);
        const bool ok = cv.wait_for(g, t, [&] { return over; });
        CHECK(ok);
        return ok;
    }
    bool until(const std::function<bool()>& f, std::chrono::milliseconds t = 8000ms) {
        const auto end = std::chrono::steady_clock::now() + t;
        while (!f()) {
            if (std::chrono::steady_clock::now() > end) return false;
            std::this_thread::sleep_for(1ms);
        }
        return true;
    }
    bool said(const std::string& x) {
        std::lock_guard g(m);
        return std::find(log.begin(), log.end(), x) != log.end();
    }
    std::string story() {
        std::lock_guard g(m);
        std::string o;
        for (auto& x : log) o += x + "; ";
        return o;
    }
    double jump(size_t a = 0, size_t b = 0) const {  // biggest step between neighbours
        if (!b) b = l.size();
        double w = 0;
        for (size_t i = std::max<size_t>(a, 1); i < b; ++i) w = std::max(w, std::abs(l[i] - l[i - 1]));
        return w;
    }
};
constexpr double kStep441 = 0.5 * 2 * std::numbers::pi * 441 / 44100;  // steepest step of our 441 Hz tone

std::vector<double> file(const std::string& n, int channel) {
    auto d = openDecoder(fixture(n));
    std::vector<double> v, b(4096 * 2);
    if (!d) return v;
    for (int g; (g = (*d)->read(b.data(), 4096)) > 0;)
        for (int i = 0; i < g; ++i) v.push_back(b[size_t(i) * 2 + size_t(channel)]);
    return v;
}
std::vector<double> trimmed(std::vector<double> v, size_t n) {
    CHECK(v.size() >= n);
    v.resize(std::min(v.size(), n));
    return v;
}
}  // namespace

TEST("player", "gapless even when the next song is slow to open") {
    PlayerSettings s;
    s.output.sampleRate = 48000;
    Rig g(s);
    auto slow = track("b.flac", 2);
    slow.open = [] {
        std::this_thread::sleep_for(700ms);
        return openFile(fixture("b.flac"));
    };
    slow.nameHint = "b.flac";
    g.list = {track("a.flac", 1), slow};
    g.start();
    g.finish();
    double w = 0;
    NEED(g.l.size() > 48000 * 4 - 3);
    for (size_t i = 4800; i < 48000 * 4 - 4800; ++i) w = std::max(w, std::abs(g.l[i] - 0.5 * std::sin(2 * std::numbers::pi * 441 * double(i) / 48000)));
    CHECK(w < 0.0002);
}

TEST("player", "one song, start to finish, untouched") {
    Rig g;
    g.list = {track("ref.wav", 1)};
    g.start();
    g.finish();
    CHECK(trimmed(g.l, 132300) == file("ref.wav", 0) && trimmed(g.r, 132300) == file("ref.wav", 1));
    CHECK(g.story() == "start 1; left 1 3.0 done; ");
    CHECK(g.p->status().state == PlayState::Stopped && g.p->status().underruns == 0);
}

TEST("player", "perfect mode sends the file's own numbers at the file's own rate") {
    PlayerSettings s;
    s.output.perfect = true;
    s.output.format = SampleFormat::S24;
    Rig g(s);
    g.p->setVolume(0.3f);
    g.p->setTempo(1.5);
    g.list = {track("hi.flac", 1)};
    g.start();
    g.finish();
    CHECK(g.opened.size() == 1 && g.opened[0].sampleRate == 96000);
    std::ifstream f(fixture("ref96.wav"), std::ios::binary);
    std::string w((std::istreambuf_iterator<char>(f)), {});
    const auto at = w.find("data") + 8;
    NEED(g.raw.size() >= w.size() - at);
    CHECK(std::memcmp(g.raw.data(), w.data() + at, w.size() - at) == 0);
}

TEST("player", "gapless: a tone cut in two plays as one") {
    for (int rate : {44100, 48000})
        for (std::string kind : {"flac", "mp3"}) {
            PlayerSettings s;
            s.output.sampleRate = rate;
            Rig g(s);
            g.list = {track("a." + kind, 1), track("b." + kind, 2)};
            g.start();
            g.finish();
            const size_t want = size_t(4) * size_t(rate);
            CHECK(g.l.size() >= want - 2 && g.l.size() < want + 2000);
            double w = 0;
            for (size_t i = size_t(rate) / 10; i < want - size_t(rate) / 10; ++i)
                w = std::max(w, std::abs(g.l[i] - 0.5 * std::sin(2 * std::numbers::pi * 441 * double(i) / rate)));
            // The MP3 coder itself is not perfect at the cut; bit-for-bit joining is checked below.
            report(w < (kind == "flac" ? 0.0002 : 0.08), __FILE__, __LINE__, kind + " at " + std::to_string(rate) + ": off by " + std::to_string(w));
            if (rate == 44100) {
                auto both = file("a." + kind, 0);
                const auto rest = file("b." + kind, 0);
                both.insert(both.end(), rest.begin(), rest.end());
                CHECK(trimmed(g.l, both.size()) == both);
            }
            report(g.story() == "start 1; left 1 1.8 done; start 2; left 2 2.2 done; ", __FILE__, __LINE__, g.story());
        }
}

TEST("player", "gap when asked for, and songs at different rates") {
    PlayerSettings s;
    s.fade.silenceMs = 500;
    Rig g(s);
    g.list = {track("dc1.flac", 1), track("dc2.flac", 2)};
    g.start();
    g.finish();
    size_t quiet = 0;
    for (double v : trimmed(g.l, size_t(44100 * 6.5))) quiet += std::abs(v) < 1e-4;
    NEAR(quiet, 22050, 60);

    PlayerSettings f;
    f.output.followTrackRate = true;
    Rig h(f);
    h.list = {track("dc1.flac", 1), track("dc2.flac", 2), track("hi.flac", 3)};
    h.start();
    h.finish();
    CHECK(h.opened.size() == 3 && h.opened[0].sampleRate == 44100 && h.opened[1].sampleRate == 48000 && h.opened[2].sampleRate == 96000);
    size_t a = 0, b = 0;
    for (double v : h.l) a += v == 0.25, b += v == -0.25;
    CHECK(a >= 132300 && b >= 144000);
}

TEST("player", "automatic crossfade: right length, right shape, right songs") {
    struct Case {
        AutoFade mode;
        bool follows, shuffled, expect;
    };
    for (auto c : {Case{AutoFade::All, true, false, true}, Case{AutoFade::NonGapless, true, false, false}, Case{AutoFade::NonGapless, false, false, true},
                   Case{AutoFade::Shuffled, false, false, false}, Case{AutoFade::Shuffled, false, true, true}, Case{AutoFade::None, false, true, false}}) {
        PlayerSettings s;
        s.fade.autoAdvance = c.mode;
        s.fade.crossfadeMs = 1000;
        Rig g(s);
        g.list = {track("dc1.flac", 1), track("dc3.flac", 2)};
        g.list[1].followsPrevious = c.follows;
        g.list[1].shuffled = c.shuffled;
        if (c.mode == AutoFade::All) {  // the fade keeps its full length even when the next song is slow to open
            g.list[1].nameHint = "dc3.flac";
            g.list[1].open = [] {
                std::this_thread::sleep_for(600ms);
                return openFile(fixture("dc3.flac"));
            };
        }
        g.start();
        g.finish();
        const double sec = double(g.l.size()) / 44100;
        NEAR(sec, c.expect ? 5 : 6, 0.05);
        if (c.expect && sec > 4.9) {
            const auto mid = size_t(44100 * 2.5);
            NEAR(g.l[mid], (0.25 + 0.5) * std::numbers::sqrt2 / 2, 0.005);
            NEAR(g.l[44100 * 2 - 600], 0.25, 1e-6);
            NEAR(g.l[44100 * 3 + 600], 0.5, 1e-6);
            CHECK(g.jump(1, 44100 * 5 - 300) < 0.001);
        }
        report(g.said("start 2") && g.said(c.expect ? "left 1 2.0 done" : "left 1 3.0 done"), __FILE__, __LINE__, g.story());
    }
}

TEST("player", "skip by hand: cut, short fade and long fade, no clicks") {
    for (auto [mode, ms] : {std::pair{ManualFade::None, 8}, {ManualFade::Short, 400}, {ManualFade::Full, 1500}}) {
        PlayerSettings s;
        s.fade.manual = mode;
        s.fade.crossfadeMs = 1500;
        Rig g(s);
        g.stopAfter = 44100;
        g.list = {track("dc1.flac", 1)};
        g.start();
        CHECK(g.until([&] { return g.taken >= 44100; }));
        g.p->play(track("dc3.flac", 2));
        std::this_thread::sleep_for(1000ms);  // the device stands still; slow phones need this long to open the file
        g.stopAfter = 1ll << 60;
        g.finish();
        const auto from = size_t(44100), end = g.l.size() - 1000;
        size_t first = 0, last = 0;
        for (size_t i = from; i < end; ++i) {
            if (!first && std::abs(g.l[i] - 0.25) > 0.002) first = i;
            if (std::abs(g.l[i] - 0.5) > 0.002) last = i;
        }
        NEAR(double(first - from) / 44.1, 12, 14);  // heard at once, not after the 300 ms queue
        NEAR(double(last - first) / 44.1, ms, ms * 0.12 + 1);
        CHECK(g.jump(from, end) < 0.35 / (ms * 44.1) * 4);
        report(g.said("start 2"), __FILE__, __LINE__, g.story());
    }
}

TEST("player", "seek is exact, quick and click-free") {
    PlayerSettings s;
    Rig g(s);
    g.stopAfter = 44100;
    g.list = {track("whole.wav", 1)};
    g.start();
    CHECK(g.until([&] { return g.taken >= 44100; }));
    g.p->seek(3.0);
    std::this_thread::sleep_for(1000ms);  // the device stands still; slow phones need this long to open the file
    g.stopAfter = 1ll << 60;
    g.finish();
    CHECK(g.jump(1, g.l.size() - 300) < kStep441 * 1.5);
    NEAR(double(g.l.size()) / 44100, 2.0, 0.05);
    CHECK(g.story() == "start 1; left 1 4.0 done; ");
    // Past the end and before the start must behave too.
    Rig h;
    h.list = {track("whole.wav", 1)};
    h.stopAfter = 1000;
    h.start();
    CHECK(h.until([&] { return h.taken >= 1000; }));
    h.p->seek(-5);
    h.p->seek(500);
    h.stopAfter = 1ll << 60;
    h.finish();
}

#if defined(__linux__)
TEST("player", "the threads that get the sound ready go before the screens") {
    // Only where this process may ask for it: phones allow it, a plain Linux account does not.
    bool allowed = false;
    std::thread([&] { allowed = setpriority(PRIO_PROCESS, 0, -16) == 0; }).join();
    Rig g;
    Track a = track("a.flac", 1), b = track("ref.wav", 2);
    std::atomic<int> opening{99}, feeding{99};
    b.nameHint = "ref.wav";
    b.open = [&, f = b.location] {
        opening = getpriority(PRIO_PROCESS, 0);
        return openFile(f);
    };
    g.p->setNextTrack([&](const Track& t) -> std::optional<Track> {
        feeding = getpriority(PRIO_PROCESS, 0);
        if (t.id == 1) return b;
        return {};
    });
    g.p->play(a, 0);
    g.finish();
    CHECK(opening != 99 && feeding != 99);
    if (allowed) CHECK(opening == -12 && feeding == -16);
    CHECK(getpriority(PRIO_PROCESS, 0) == 0);  // nobody else was moved
}
#endif

TEST("player", "a jump, a new setting or a pause while the song is still opening") {
    Rig g;
    Track a = track("a.flac", 1), b = track("ref.wav", 2);
    std::atomic<bool> hold{true};
    b.nameHint = "ref.wav";
    b.open = [&, f = b.location] {
        while (hold) std::this_thread::sleep_for(1ms);
        return openFile(f);
    };
    g.realSpeed = true;  // or the song could be over before we look
    // Nothing plays yet.
    g.p->play(b, 0);
    g.p->seek(1);
    std::this_thread::sleep_for(50ms);
    hold = false;
    CHECK(g.until([&] { return g.p->status().state == PlayState::Playing; }));
    CHECK(g.p->status().positionSec >= 1);
    // Another song plays.
    g.p->play(a, 0);
    CHECK(g.until([&] { return g.said("start 1"); }));
    hold = true;
    {
        std::lock_guard l(g.m);
        g.log.clear();
    }
    g.p->play(b, 0);
    g.p->seek(.5);
    g.p->skip(.5);
    auto n = g.p->settings();
    n.gain.preampDb = -3;
    g.p->setSettings(n);
    std::this_thread::sleep_for(50ms);
    hold = false;
    CHECK(g.until([&] { return g.said("start 2"); }));
    CHECK(!g.said("start 1"));
    CHECK(g.p->status().positionSec >= 1);
    // Pause and play again before the first sound.
    g.p->stop();
    hold = true;
    g.p->play(b, 0);
    g.p->pause();
    g.p->resume();
    std::this_thread::sleep_for(50ms);
    hold = false;
    CHECK(g.until([&] { return g.p->status().state == PlayState::Playing; }));
}
TEST("player", "pause and resume lose nothing") {
    PlayerSettings s;
    s.fade.playPauseMs = 50;
    Rig g(s);
    g.list = {track("dc1.flac", 1)};
    g.stopAfter = 30000;
    g.start();
    CHECK(g.until([&] { return g.taken >= 30000; }));
    g.p->pause();
    CHECK(g.until([&] { return g.p->status().state == PlayState::Paused; }));
    g.stopAfter = 1ll << 60;
    std::this_thread::sleep_for(400ms);
    const auto held = g.taken.load();
    std::this_thread::sleep_for(100ms);
    CHECK(g.taken == held);  // the device really rests
    const double at = g.p->status().positionSec;
    g.p->resume();
    g.finish();
    size_t full = 0, part = 0;
    for (double v : g.l) full += v == 0.25, part += v > 0 && v < 0.25;
    NEAR(full + part, 132300, 300);
    NEAR(part, 2 * 50 * 44.1, 300);
    NEAR(at, 30000 / 44100.0, 0.1);
    CHECK(g.jump(1, g.l.size() - 1000) < 0.001);
}

TEST("player", "volume glides, ReplayGain and clip prevention") {
    PlayerSettings s;
    s.gain = {GainMode::Apply, GainSource::Track, 0, -3};
    Rig g(s);
    g.list = {track("dc1.flac", 1), track("dc3.flac", 2)};
    g.list[0].gain.trackDb = 6.0206;
    g.start();
    g.finish();
    NEAR(g.l[50000], 0.5, 1e-4);
    NEAR(g.l[132300 + 50000], 0.5 * std::pow(10, -3 / 20.0), 1e-4);
    ReplayGainInfo i;
    i.albumDb = 8;
    i.albumPeak = 0.5;
    NEAR(replayGainDb(i, {GainMode::ApplyNoClip, GainSource::Track, 2, 0}), 6.0206, 1e-3);
    NEAR(replayGainDb(i, {GainMode::Apply, GainSource::Album, 2, 0}), 10, 1e-9);
    CHECK(replayGainDb(i, {}) == 0);
    Rig h;
    h.p->setVolume(0.5f);
    h.list = {track("dc1.flac", 1)};
    h.stopAfter = 44100;
    h.start();
    CHECK(h.until([&] { return h.taken >= 44100; }));
    h.p->setVolume(1.0f);
    h.stopAfter = 1ll << 60;
    h.finish();
    NEAR(h.l[40000], 0.125, 1e-6);
    CHECK(h.l[100000] == 0.25 && h.jump(1, h.l.size() - 1000) < 0.002);
}

TEST("player", "equalizer slot, tempo and look-back") {
    struct Half : Processor {
        void prepare(double r, int) override { rate = r; }
        void process(double* l, double* r, int n) noexcept override {
            for (int i = 0; i < n; ++i) l[i] *= 0.5, r[i] = 0;
        }
        double rate = 0;
    };
    auto x = std::make_shared<Half>();
    PlayerSettings s;
    s.output.sampleRate = 48000;
    Rig g(s);
    g.p->setProcessor(x);
    g.p->setTempo(2);
    g.list = {track("whole.wav", 1)};
    g.start();
    std::vector<float> seen(1000);
    CHECK(g.until([&] { return g.p->heard(seen.data(), 500); }));
    g.finish();
    CHECK(x->rate == 48000);
    NEAR(double(g.l.size()) / 48000, 2, 0.05);
    NEAR(tone(g.l, 441, 48000, 20000, 48000), 0.25, 0.01);
    CHECK(*std::max_element(g.r.begin(), g.r.end()) == 0);
    NEAR(g.p->status().tempo, 2, 0);
}

TEST("player", "missing and damaged songs are passed over") {
    Rig g;
    g.list = {track("gone.flac", 1), track("dc1.flac", 2), track("empty.flac", 3), track("text.wav", 4), track("dc3.flac", 5)};
    g.start();
    g.finish();
    report(g.story() == "failed 1; start 2; failed 3; failed 4; left 2 3.0 done; start 5; left 5 3.0 done; ", __FILE__, __LINE__, g.story());
}

TEST("player", "changing the list and the settings while playing") {
    Rig g;
    g.list = {track("dc1.flac", 1), track("dc2.flac", 2)};
    g.stopAfter = 110000;
    g.start();
    CHECK(g.until([&] { return g.taken >= 110000; }));  // next song is already joined on by now
    std::this_thread::sleep_for(100ms);
    {
        std::lock_guard k(g.m);
        g.list[1] = track("dc3.flac", 3);
    }
    g.p->nextTrackChanged();
    std::this_thread::sleep_for(150ms);
    auto s = g.s;
    s.resampler.kind = ResamplerKind::Sox;
    s.output.sampleRate = 48000;
    g.stopAfter = 1ll << 60;
    g.p->setSettings(s);
    g.finish();
    report(g.said("start 3") && !g.said("start 2") && g.said("left 1 3.0 done"), __FILE__, __LINE__, g.story());
    CHECK(g.opened.size() == 2 && g.opened[1].sampleRate == 48000);
    CHECK(*std::min_element(g.l.begin(), g.l.end()) > -0.01);
}

TEST("player", "a pulled-out device pauses, and Play brings it back") {
    struct Frail : CaptureOutput {
        using CaptureOutput::CaptureOutput;
        void breakNow() { lost_ = true; }
    };
    std::atomic<Frail*> dev{nullptr};
    std::atomic<int> opens{0}, failed{0};
    std::atomic<int64_t> n{0};
    Player* me = nullptr;
    PlayerSettings s;
    s.output.driver = Driver::Capture;
    Player p(s, [&](Driver) {
        auto d = std::make_unique<Frail>([&](const void*, int k) { n += k; }, [&](int k) { return me && n < 40000 && me->readyFor(k); });
        dev = d.get();
        ++opens;
        return d;
    });
    me = &p;
    PlayerEvents e;
    e.outputFailed = [&](const std::string&) { ++failed; };
    p.setEvents(e);
    p.play(track("whole.wav", 1));
    auto wait = [&](auto f) {
        for (int i = 0; i < 3000 && !f(); ++i) std::this_thread::sleep_for(1ms);
        CHECK(f());
    };
    wait([&] { return n >= 40000; });
    dev.load()->breakNow();
    wait([&] { return failed == 1 && p.status().state == PlayState::Paused; });
    n = 0;
    p.resume();
    wait([&] { return opens == 2 && n > 30000 && p.status().state == PlayState::Playing; });
    CHECK(p.status().positionSec > 1.2);
    p.stop();
    wait([&] { return p.status().state == PlayState::Stopped; });
}

TEST("player", "DSD out: remastered sound and untouched DSD files") {
    PlayerSettings s;
    s.output.format = SampleFormat::DsdMsb8;
    s.output.remasterDsdRate = kDsd64;
    Rig g(s);
    g.list = {track("whole.wav", 1)};
    g.start();
    g.finish();
    CHECK(g.opened.size() == 1 && g.opened[0].sampleRate == kDsd64);
    NEAR(double(g.raw.size()) / (kDsd64 / 8 * 2), 4, 0.05);
    // Wrap those very bits into a DSF file and play that straight through.
    const size_t blocks = g.raw.size() / 2 / 4096;
    std::string f = "DSD ";
    auto num = [&](uint64_t v, int n) {
        for (int i = 0; i < n; ++i) f += char(v >> (8 * i));
    };
    const uint64_t body = blocks * 8192;
    num(28, 8), num(28 + 52 + 12 + body, 8), num(0, 8);
    f += "fmt ", num(52, 8), num(1, 4), num(0, 4), num(2, 4), num(2, 4), num(kDsd64, 4), num(1, 4), num(blocks * 4096 * 8, 8), num(4096, 4), num(0, 4);
    f += "data", num(12 + body, 8);
    auto flip = [](uint8_t b) {
        uint8_t o = 0;
        for (int i = 0; i < 8; ++i) o = uint8_t(o << 1 | (b >> i & 1));
        return char(o);
    };
    for (size_t b = 0; b < blocks; ++b)
        for (size_t c = 0; c < 2; ++c)
            for (size_t i = 0; i < 4096; ++i) f += flip(g.raw[(b * 4096 + i) * 2 + c]);
    Track t;
    t.id = 5;
    t.nameHint = "x.dsf";
    t.open = [f] { return openMemory(f); };
    PlayerSettings d;
    d.output.format = SampleFormat::DsdMsb8;
    d.output.dsdDirect = true;
    Rig h(d);
    h.list = {t};
    h.start();
    h.finish();
    CHECK(h.opened.size() == 1 && h.opened[0].sampleRate == kDsd64);
    NEED(h.raw.size() >= blocks * 8192);
    CHECK(std::memcmp(h.raw.data(), g.raw.data(), blocks * 8192) == 0);
    // A device that says no to it plays the same song as normal sound.
    Rig no(d, true);
    no.list = {t};
    no.start();
    no.finish();
    CHECK(no.opened.size() == 1 && !isDsd(no.opened[0].format) && !no.raw.empty());
    CHECK(no.p->status().state == PlayState::Stopped);
    // And as normal sound.
    PlayerSettings n;
    n.output.sampleRate = 48000;
    Rig k(n);
    k.list = {t};
    k.start();
    k.finish();
    NEAR(tone(k.l, 441, 48000, 24000, 96000), 0.25, 0.01);
    CHECK(tone(k.l, 5000, 48000, 24000, 96000) < 1e-5);
}

TEST("player", "lets go of the device while paused, and carries on from the same spot") {
    Rig g;
    g.list = {track("whole.wav", 1)};
    g.stopAfter = 44100 * 2;
    g.start();
    const auto wait = [&](auto f) {
        for (int i = 0; i < 3000 && !f(); ++i) std::this_thread::sleep_for(1ms);
        CHECK(f());
    };
    wait([&] { return g.taken >= 44100; });
    g.p->rest();  // playing: nothing happens
    CHECK(g.p->status().state == PlayState::Playing);
    g.p->pause();
    wait([&] { return g.p->status().state == PlayState::Paused; });
    g.p->rest();
    const double at = g.p->status().positionSec;
    CHECK(at > .5 && g.p->status().state == PlayState::Paused && g.opened.size() == 1);
    g.stopAfter = 1ll << 60;
    g.p->resume();
    g.finish();
    CHECK(g.opened.size() == 2);
}

TEST("player", "hammering every control") {
    auto g = std::make_unique<Rig>();
    g->s.fade.manual = ManualFade::Short;
    g->list = {track("a.flac", 1), track("b.mp3", 2), track("t.opus", 3), track("dc1.flac", 4), track("hi.flac", 5)};
    g->start();
    unsigned x = 12345;
    for (int i = 0; i < 1500; ++i) {
        x = x * 1664525 + 1013904223;
        auto& p = *g->p;
        switch ((x >> 16) % 11) {
            case 0: p.pause(); break;
            case 1:
            case 2: p.resume(); break;
            case 3: p.seek((x >> 8 & 0xFF) / 64.0); break;
            case 4: p.play(g->list[(x >> 24) % 5]); break;
            case 5: p.setTempo(0.5 + (x >> 8 & 0xFF) / 100.0); break;
            case 6: p.nextTrackChanged(); break;
            case 7: {
                auto s = g->s;
                s.output.sampleRate = (x >> 25) & 1 ? 48000 : 44100;
                s.output.followTrackRate = (x >> 26) & 1;
                s.fade.autoAdvance = AutoFade((x >> 27) & 3);
                p.setSettings(s);
                break;
            }
            case 8: p.setVolume(float(x >> 24) / 255); break;
            case 9: (void)p.status(); break;
            default:
                if (i % 5 == 0) p.stop();
        }
        if (i % 3 == 0) std::this_thread::sleep_for(std::chrono::microseconds(x >> 22));
    }
    g->p->play(track("dc1.flac", 9));
    CHECK(g->until([&] { return g->said("start 9"); }));
    g->p->stop();
    CHECK(g->until([&] { return g->p->status().state == PlayState::Stopped; }));
    g->p.reset();
}

namespace {
// A pretend web server: hands out `body`, mixes in song names, and hangs up when told to.
struct Station {
    std::string body;
    int meta = 0;
    bool endless = false;
    int64_t hangUpAfter = -1;
    int refuse = 0;
    std::atomic<int> visits{0};
    struct Line : ByteSource {
        Station& s;
        int64_t at, sent = 0;
        int untilMeta;
        std::string pending;
        std::atomic<bool> cut{false};
        Line(Station& st, int64_t from) : s(st), at(from), untilMeta(st.meta) {}
        int64_t read(void* d, int64_t n) override {
            if (cut || (s.hangUpAfter >= 0 && sent >= s.hangUpAfter)) return -1;
            if (s.meta && !untilMeta && pending.empty()) {
                std::string t = "StreamTitle='Song " + std::to_string(at / 100000) + "';StreamUrl='';";
                t.resize((t.size() + 15) / 16 * 16);
                pending = char(t.size() / 16) + t;
                untilMeta = s.meta;
            }
            if (!pending.empty()) {
                n = std::min<int64_t>(n, int64_t(pending.size()));
                std::memcpy(d, pending.data(), size_t(n));
                pending.erase(0, size_t(n));
                return n;
            }
            if (at >= int64_t(s.body.size())) return 0;
            n = std::min({n, int64_t(s.body.size()) - at, int64_t(1111)});
            if (s.meta) n = std::min<int64_t>(n, untilMeta);
            std::memcpy(d, s.body.data() + at, size_t(n));
            at += n;
            sent += n;
            if (s.meta) untilMeta -= int(n);
            return n;
        }
        int64_t size() const override { return s.endless ? -1 : int64_t(s.body.size()); }
        std::string header(const std::string& k) const override {
            return k == "icy-metaint" && s.meta ? std::to_string(s.meta) : k == "icy-name" ? "Bench FM" : "";
        }
        void interrupt() override { cut = true; }
    };
    WebOpener opener() {
        return [this](const WebRequest& q) -> Result<SourcePtr> {
            const int v = ++visits;
            if (v > 1 && v <= 1 + refuse) return fail("busy");
            return std::make_shared<Line>(*this, endless ? (v == 1 ? 0 : 60000) : q.offset);
        };
    }
};
std::string slurp(const std::string& n) {
    std::ifstream f(fixture(n), std::ios::binary);
    return {(std::istreambuf_iterator<char>(f)), {}};
}
}  // namespace

TEST("stream", "a web file survives dropped lines and can be searched") {
    Station st;
    st.body = slurp("t.flac");
    st.hangUpAfter = 20000;
    st.refuse = 2;
    StreamOptions o;
    o.opener = st.opener();
    o.reconnectDelayMs = 5;
    o.bufferBytes = 40000;
    auto s = openStream("http://x/t.flac", o);
    NEED(s);
    CHECK((*s)->seekable() && (*s)->size() == int64_t(st.body.size()));
    std::string got;
    char b[777];
    for (int64_t n; (n = (*s)->read(b, sizeof b)) > 0;) got.append(b, size_t(n));
    CHECK(got == st.body);
    CHECK((*s)->reconnectCount() > 1);
    CHECK((*s)->seek(12345) && (*s)->read(b, 100) > 0 && b[0] == st.body[12345]);

    Station t2;
    t2.body = st.body;
    PlayerSettings p;
    p.stream.opener = t2.opener();
    Rig g(p);
    Track t;
    t.id = 1;
    t.location = "https://x/t.flac?key=1";
    g.list = {t};
    g.start();
    g.finish();
    CHECK(trimmed(g.l, 132300) == file("ref.wav", 0));
}

TEST("stream", "radio: song names, station name, reconnect, stop") {
    Station st;
    st.body = slurp("cbr.mp3");
    for (int i = 0; i < 3; ++i) st.body += st.body;
    st.meta = 8192;
    st.endless = true;
    st.hangUpAfter = 150000;
    PlayerSettings p;
    p.stream.opener = st.opener();
    p.stream.reconnectDelayMs = 5;
    p.stream.bufferBytes = 65536;
    Rig g(p);
    Track t;
    t.id = 1;
    t.location = "http://radio/live";
    g.list = {t};
    g.start();
    CHECK(g.until([&] { return g.said("title Song 1"); }));
    CHECK(g.p->status().stationName == "Bench FM");
    CHECK(g.p->status().durationSec < 0);
    CHECK(g.until([&] { return st.visits >= 3; }));
    g.p->stop();
    CHECK(g.until([&] { return g.p->status().state == PlayState::Stopped; }));
    NEAR(tone(g.r, 1000, 44100, 50000, 30000), 0.4, 0.05);
    CHECK(!openStream("http://x", {}));
    StreamOptions no;
    no.opener = [](const WebRequest&) -> Result<SourcePtr> { return fail("down"); };
    CHECK(!openStream("http://x", no));
    CHECK(isWebAddress("HTTPS://a") && !isWebAddress("/music/http.mp3"));
}
