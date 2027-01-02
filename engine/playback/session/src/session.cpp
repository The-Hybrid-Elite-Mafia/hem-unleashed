// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/session/session.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <random>
#include <sstream>
#include <thread>

#include "hem/dsp/engine.h"
#include "hem/dsp/filters.h"

namespace hem::session {
using namespace playback;
using library::Library;
using library::Pick;
using library::Song;
using Clock = std::chrono::steady_clock;

namespace {
uint64_t seed() {
    static std::mutex m;
    static std::mt19937_64 g{(uint64_t(std::random_device{}()) << 32) ^ uint64_t(Clock::now().time_since_epoch().count())};
    std::lock_guard l(m);
    return g();
}
// The Equalizer chat's engine, plugged into the player.
class Sound : public Processor {
public:
    void prepare(double rate, int most) override {
        std::lock_guard l(m);
        engine.prepare(rate);
        both.assign(size_t(most) * 2, 0);
        reader = std::make_unique<dsp::MeterReader>(engine.meterLog(), rate);
        spectrum = std::make_unique<dsp::Spectrum>(rate);
    }
    void process(double* l, double* r, int n) noexcept override {
        for (int i = 0; i < n; ++i) both[size_t(i) * 2] = l[i], both[size_t(i) * 2 + 1] = r[i];
        engine.process(both.data(), n);
        for (int i = 0; i < n; ++i) l[i] = both[size_t(i) * 2], r[i] = both[size_t(i) * 2 + 1];
    }
    int latencyFrames() const noexcept override { return engine.latencyFrames(); }
    dsp::Engine engine;
    std::vector<double> both;
    std::mutex m;  // prepare against the screen's meters. The audio thread never takes it
    std::unique_ptr<dsp::MeterReader> reader;
    std::unique_ptr<dsp::Spectrum> spectrum;
};
bool sameTone(const dsp::Settings& a, const dsp::Settings& b) {
    dsp::Settings x = a, y = a;
    dsp::Preset{"", b}.applyTo(y);
    dsp::Preset{"", a}.applyTo(x);
    return dsp::writeLibrary({{{"p", x}}, {}, {}, false, {}}) == dsp::writeLibrary({{{"p", y}}, {}, {}, false, {}});
}
}  // namespace

std::string Now::format() const {
    const auto& s = sound.source;
    if (!song || s.codec.empty()) return {};
    std::ostringstream o;
    std::string kind = s.container == "wav" || s.container == "aiff" ? s.container : s.codec;
    if (kind.starts_with("pcm")) kind = "pcm";
    std::ranges::transform(kind, kind.begin(), [](char c) { return char(c >= 'a' && c <= 'z' ? c - 32 : c); });
    o << kind;
    if (s.dsd) o << ", " << double(s.fileSampleRate) / 1e6 << " MHz";
    else if (s.fileSampleRate) o << ", " << double(s.fileSampleRate) / 1000 << " kHz";
    if (s.lossless && !s.dsd && s.bits) o << ", " << s.bits << " bit";
    else if (!s.lossless && s.bitRate > 0) o << ", " << (s.bitRate + 500) / 1000 << " kbps";
    return o.str();
}

struct Session::Impl {
    Host host;
    std::unique_ptr<Library> lib;
    std::unique_ptr<library::PlayOrder> order;
    std::shared_ptr<Sound> sound = std::make_shared<Sound>();

    mutable std::mutex m;  // guards everything below. Never held while calling the listener
    std::map<std::string, std::string> values;
    dsp::Library eq;       // the listener's own presets
    dsp::Settings tone;
    std::string presetName;
    dsp::HeadphoneList phones;
    std::vector<Headphone> listed(const std::vector<size_t>& v) const {
        std::vector<Headphone> o;
        for (const auto i : v) o.push_back({int(i), std::string(phones.item(i).name), std::string(phones.item(i).source), std::string(phones.item(i).rig)});
        return o;
    }
    // What is assigned to what, and the sound to return to when a song's own preset is done.
    std::string device;
    dsp::OutputKind kind = dsp::OutputKind::Other;
    std::string using_;  // the assigned preset in use, empty = none
    std::optional<std::pair<dsp::Settings, std::string>> before;
    // The player asks for songs before they are heard, sometimes several ahead. Each one carries a mark:
    // which of the listener's picks it belongs to, and how many steps after that pick it comes.
    static constexpr int kSteps = 24;
    uint64_t round = 0;    // goes up each time the listener picks a song: older answers no longer count
    uint64_t reached = 0;  // how many steps of this round the play order has taken
    int64_t heard = 0;
    bool heardQueue = false;
    bool soundDirty = false, stopAfterSong = false, quit = false;
    std::optional<Clock::time_point> sleepAt;
    bool sleepFinish = false;

    std::mutex sayM;
    std::function<void(Event, const std::string&)> listener;

    std::condition_variable cv;
    std::thread helper;
    std::unique_ptr<Player> player;  // last: its thread uses everything above

    void say(Event e, const std::string& t = {}) {
        std::lock_guard l(sayM);
        if (listener) listener(e, t);
    }
    // ---- settings
    std::string value(const std::string& id) const {  // m held
        if (const auto i = values.find(id); i != values.end()) return i->second;
        if (const size_t a = id.find('@'); a != std::string::npos) return value(id.substr(0, a));  // no value of its own
        const auto* o = findOption(id);
        return o ? o->standard : "";
    }
    double num(const char* id) const {
        const std::string s(id);
        return std::atof(value(s.starts_with("out.") ? s + "@" + char('0' + int(kind)) : s).c_str());
    }
    int whole(const char* id) const { return int(std::lround(num(id))); }
    bool on(const char* id) const { return num(id) == 1; }

    PlayerSettings settings() const {  // m held
        PlayerSettings s;
        s.fade.autoAdvance = AutoFade(whole("fade.auto"));
        s.fade.manual = ManualFade(whole("fade.manual"));
        s.fade.crossfadeMs = whole("fade.cross");
        s.fade.shortMs = whole("fade.short");
        s.fade.fadePlayPause = on("fade.pause");
        s.fade.playPauseMs = whole("fade.pauseMs");
        s.fade.fadeSeek = on("fade.seek");
        s.fade.seekMs = whole("fade.seekMs");
        s.fade.silenceMs = whole("fade.silence");
        s.fade.preload = Preload(whole("fade.preload"));
        s.gain.mode = GainMode(whole("gain.mode"));
        s.gain.source = whole("gain.source") ? GainSource::Track : GainSource::Album;
        s.gain.preampDb = num("gain.preamp");
        s.gain.untaggedPreampDb = num("gain.untagged");
        constexpr int rates[] = {0, 44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000};
        s.output.sampleRate = rates[whole("out.rate")];
        constexpr Driver drivers[] = {Driver::Auto, Driver::AAudio, Driver::OpenSLES, Driver::Usb};
        s.output.driver = drivers[whole("out.driver")];
        if (s.output.driver == Driver::Usb && kind != dsp::OutputKind::Usb) s.output.driver = Driver::Auto;
        const bool usb = s.output.driver == Driver::Usb;
        s.output.exactUsb = kind == dsp::OutputKind::Usb && on("out.usbExact");
        s.output.followTrackRate = on("out.follow") || s.output.exactUsb || (usb && !s.output.sampleRate);
        constexpr SampleFormat formats[] = {SampleFormat::F32, SampleFormat::S16, SampleFormat::S24, SampleFormat::S32};
        s.output.format = formats[whole("out.format")];
        if (usb && whole("out.dsd")) {
            s.output.format = whole("out.dsd") == 1 ? SampleFormat::DoP : SampleFormat::DsdMsb8;
            s.output.dsdDirect = true;
            if (const int n = whole("out.remaster")) s.output.remasterDsdRate = playback::kDsd64 << (n - 1);
        }
        s.output.fullLevelOk = on("out.usbFull");
        s.output.bufferMs = whole("out.buffer");
        s.output.dither = Dither(whole("out.dither"));
        s.output.perfect = on("out.perfect");
        s.output.precision64 = on("out.fine");
        s.resampler.kind = whole("out.resampler") ? ResamplerKind::Sox : ResamplerKind::Swr;
        s.resampler.cutoff = num("out.cutoff") / 100;
        s.decoder.moduleGainDb = num("tracker.gain");
        s.decoder.moduleStereoPercent = whole("tracker.width");
        s.decoder.moduleInterpolation = ModuleInterpolation(whole("tracker.smooth"));
        s.stream.opener = host.web ? host.web : systemWebOpener();
        s.stream.timeoutMs = whole("web.timeout") * 1000;
        s.stream.bufferBytes = int(num("web.buffer") * (1 << 20));
        return s;
    }
    static constexpr const char* kMoved = "lib.shortest.moved";
    void readOptions() {
        // The normal shortest length went from 6 seconds to 120. A 6 from before was the app's number, not the listener's. Done once: a 6 chosen later stays.
        if (!lib->get(kMoved)) {
            if (lib->get("o.lib.shortest") == "6") lib->unset("o.lib.shortest");
            lib->set(kMoved, "1");
        }
        for (auto& [k, v] : lib->settings("o."))
            if (const auto* o = findOption(k.substr(2)); o && !(v.empty() && k.contains('@'))) values[k.substr(2)] = o->clean(v);
    }
    void readSound() {
        if (const auto t = lib->get("sound")) {
            std::string problem;
            if (dsp::readLibrary(*t, eq, problem) && eq.hasSettings) tone = eq.settings;
        }
        presetName = lib->get("sound.preset").value_or("");
    }
    void applyLibrary() {
        library::Limits l;
        library::NameRules n;
        int64_t skip;
        bool again;
        double fresh;
        {
            std::lock_guard g(m);
            l.listSize = whole("lib.listSize");
            l.titlesOnly = on("search.titles");
            l.longMs = int64_t(whole("play.long")) * 60000;
            l.joinAlbums = on("lib.join");
            n.splitArtists = value("lib.artists");
            n.splitGenres = value("lib.genres");
            n.splitComposers = value("lib.composers");
            n.showWhole = on("lib.showWhole");
            n.keepArticles = on("lib.articles");
            n.keepWhole.clear();
            std::istringstream names(value("lib.whole"));
            for (std::string x; std::getline(names, x, ',');) {
                const size_t a = x.find_first_not_of(' '), b = x.find_last_not_of(' ');
                if (a != std::string::npos) n.keepWhole.push_back(x.substr(a, b - a + 1));
            }
            skip = int64_t(whole("play.skipShort")) * 1000;
            again = whole("queue.end") == 1;
            fresh = whole("play.fresh");
        }
        lib->setLimits(l);
        lib->setNameRules(n);
        order->skipShorterThan(skip);
        order->repeatQueue(again);
        order->favorUnheard(fresh);
    }

    // ---- songs
    std::optional<Track> track(const Pick& p, uint64_t mk) const {
        const auto s = lib->song(p.song);
        if (!s) return {};
        Track t;
        t.id = s->id;
        t.location = s->uri;
        t.nameHint = s->stream ? "" : s->name;
        t.startSec = s->startSec;
        t.endSec = s->endSec;
        t.gain = s->gain;
        t.followsPrevious = p.followsPrevious;
        t.shuffled = p.shuffled;
        t.mark = mk;
        if (host.open && !isWebAddress(s->uri)) t.open = [open = host.open, uri = s->uri] { return open(uri); };
        return t;
    }
    // How far the play order is behind this song. Nothing when the song belongs to an older pick.
    std::optional<uint64_t> behind(const Track& t) const {
        std::lock_guard g(m);
        if (t.mark >> kSteps != round) return {};
        const uint64_t step = t.mark & ((1u << kSteps) - 1);
        return step > reached ? step - reached : 0;
    }
    void catchUp(const Track& t) {
        for (auto n = behind(t).value_or(0); n; --n) {
            order->advance();
            std::lock_guard g(m);
            ++reached;
        }
    }
    // The player asks what follows. A song that could not be opened comes back here as `after`.
    std::optional<Track> following(const Track& after) {
        const auto n = behind(after);
        uint64_t past;
        {
            std::lock_guard g(m);
            if (stopAfterSong || !n) return {};
            past = reached;  // above the song's own step when a broken one was stepped over
        }
        const uint64_t step = (after.mark & ((1u << kSteps) - 1)) + 1;
        const auto p = order->peek(int(step > past ? step - past : 0));
        return p ? track(*p, after.mark + 1) : std::nullopt;
    }
    bool start(const std::optional<Pick>& p, double from = -1, bool sounding = true) {
        if (!p) return false;
        auto t = track(*p, 0);
        if (!t) return false;
        {
            std::lock_guard g(m);
            t->mark = ++round << kSteps;
            reached = 0;
            stopAfterSong = false;
        }
        if (from < 0) {
            from = 0;
            std::lock_guard g(m);
            if (on("play.resume"))
                if (const auto s = lib->song(p->song); s && s->resumeMs > 0 && s->lengthMs >= int64_t(whole("play.long")) * 60000) from = double(s->resumeMs) / 1000;
        }
        player->play(std::move(*t), from, sounding);
        say(Event::Lists);
        return true;
    }
    void left(const Track& t, double sec, bool finished) {
        const auto s = lib->song(t.id);
        if (!s) return;
        const double len = double(s->lengthMs) / 1000;
        double need;
        bool remember;
        {
            std::lock_guard g(m);
            need = num("play.counted") / 100;
            remember = on("play.resume") && s->lengthMs >= int64_t(whole("play.long")) * 60000;
        }
        if (finished || (len > 0 && sec >= len * need && sec > 0)) lib->countPlay(t.id, host.now());
        if (remember) lib->setResume(t.id, finished || sec > len - 5 ? 0 : int64_t(sec * 1000));
        else if (s->resumeMs) lib->setResume(t.id, 0);
    }
    void events() {
        PlayerEvents e;
        // The library throws when the disk is full or gone. Music goes on.
        const auto safe = [this](auto f) {
            return [this, f](auto&&... a) {
                try { f(a...); } catch (const std::exception& x) { say(Event::Problem, x.what()); }
            };
        };
        e.trackStarted = safe([this](const Track& t) {
            catchUp(t);
            const auto c = order->current();
            {
                std::lock_guard g(m);
                heard = t.id;
                heardQueue = c && c->fromQueue;
            }
            follow();
            say(Event::Song);
        });
        e.trackLeft = safe([this](const Track& t, double sec, bool finished) { left(t, sec, finished); });
        e.trackFailed = safe([this](const Track& t, const std::string& why) {
            bool other;
            {
                std::lock_guard g(m);
                other = heard != t.id;
            }
            if (other && behind(t) && order->repeat() == Repeat::Song) {  // or it would be tried again for ever
                catchUp(t);
                order->next();
                std::lock_guard g(m);
                ++reached;
            }
            const auto s = lib->song(t.id);
            say(Event::Problem, (s ? s->title : t.nameHint) + ": " + why);
        });
        e.queueFinished = safe([this] {
            {
                std::lock_guard g(m);
                stopAfterSong = false;
                heard = 0;
            }
            say(Event::Song);
        });
        e.stateChanged = [this](PlayState) { say(Event::State); };
        e.outputFailed = [this](const std::string& why) { say(Event::Problem, why); };
        e.streamTitle = [this](const std::string&) { say(Event::Song); };
        player->setEvents(std::move(e));
        player->setNextTrack([this](const Track& t) -> std::optional<Track> {
            try { return following(t); } catch (const std::exception&) { return {}; }
        });
    }
    void saveNow() {
        const auto st = player->status();
        std::string o = order->save(), snd;
        int64_t at = 0;
        {
            std::lock_guard g(m);
            if (const auto c = order->current(); c && c->song == heard && st.trackId == heard) at = int64_t(st.positionSec * 1000);
            if (soundDirty) {
                dsp::Library w = eq;
                w.hasSettings = true;
                w.settings = tone;
                if (before) dsp::Preset{"", before->first}.applyTo(w.settings);
                snd = dsp::writeLibrary(w);
                soundDirty = false;
            }
        }
        lib->set("play.order", o);
        lib->set("play.at", std::to_string(at));
        if (!snd.empty()) {
            lib->set("sound", snd);
            std::unique_lock g(m);
            const auto n = before ? before->second : presetName;
            g.unlock();
            lib->set("sound.preset", n);
        }
    }
    void help() {
        std::unique_lock l(m);
        auto lastSave = Clock::now();
        while (!quit) {
            cv.wait_for(l, std::chrono::milliseconds(500));
            if (quit) break;
            const auto t = Clock::now();
            if (sleepAt && t >= *sleepAt) {
                sleepAt.reset();
                if (sleepFinish) stopAfterSong = true;
                const bool finish = sleepFinish;
                l.unlock();
                if (finish) player->nextTrackChanged();
                else player->pause();
                say(Event::State);
                l.lock();
            }
            const bool dirty = soundDirty;
            if (t - lastSave < (dirty ? std::chrono::seconds(1) : std::chrono::seconds(10))) continue;
            l.unlock();
            try {
                if (dirty || player->status().state == PlayState::Playing) saveNow();
            } catch (const std::exception&) {}  // tried again next time
            lastSave = Clock::now();
            l.lock();
        }
    }
    void setTone(const dsp::Settings& s) {
        // One at a time, so that what is heard is always the last change.
        static std::mutex one;
        std::lock_guard g1(one);
        sound->engine.setSettings(s);
        {
            std::lock_guard g(m);
            tone = sound->engine.settings();
            soundDirty = true;
        }
        say(Event::Sound);
    }
    // Looks up what belongs to the song and the device now, and switches when that is something else.
    void follow() {
        dsp::Settings s;
        {
            std::string uri;
            int64_t id;
            {
                std::lock_guard g(m);
                id = heard;
            }
            if (id) if (const auto x = lib->song(id)) uri = x->uri;
            std::lock_guard g(m);
            const auto* want = eq.assigned.find(uri, device, kind);
            const auto* p = want ? find(*want) : nullptr;
            if ((p ? p->name : "") == using_) return;
            s = tone;
            if (p) {
                if (!before) before.emplace(tone, presetName);
                p->applyTo(s);
                presetName = using_ = p->name;
            } else {
                if (!before) return void(using_.clear());
                dsp::Preset{"", before->first}.applyTo(s);
                presetName = before->second;
                before.reset();
                using_.clear();
            }
        }
        setTone(s);
    }
    const dsp::Preset* find(const std::string& n) const {  // m held
        for (const auto& p : dsp::builtInPresets()) if (p.name == n) return &p;
        for (const auto& p : eq.presets) if (p.name == n) return &p;
        return nullptr;
    }
};

Result<std::unique_ptr<Session>> Session::open(const std::string& path, Host h) {
    auto lib = Library::open(path);
    if (!lib) return std::unexpected(lib.error());
    try {
        auto p = std::make_unique<Impl>();
        p->host = std::move(h);
        if (!p->host.now) p->host.now = [] { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); };
        p->lib = std::move(*lib);
        p->readOptions();
        p->order = std::make_unique<library::PlayOrder>(*p->lib);
        p->applyLibrary();
        p->readSound();
        p->sound->engine.setSettings(p->tone);
        p->player = std::make_unique<Player>(p->settings(), p->host.makeOutput);
        p->player->setProcessor(p->sound);
        p->player->setTempo(p->num("play.tempo") / 100);
        p->events();
        if (const auto o = p->lib->get("play.order"); o && p->order->load(*o)) {
            // A file opened from another app may be out of reach by now: then back to what was on before it.
            if (const auto l = p->order->list(); l.one()) {
                const auto s = p->lib->song(std::atoll(l.key.c_str()));
                if (!s || !(p->host.open ? p->host.open(s->uri) : openFile(s->uri))) {
                    if (const auto b = p->lib->get("play.before")) p->order->load(*b);
                    p->lib->set("play.at", "0");
                }
            }
            p->start(p->order->current(), std::max(0.0, std::atof(p->lib->get("play.at").value_or("0").c_str()) / 1000), false);
        }
        p->helper = std::thread([q = p.get()] { q->help(); });
        return std::unique_ptr<Session>(new Session(std::move(p)));
    } catch (const std::exception& e) {
        return fail(e.what());
    }
}
Session::Session(std::unique_ptr<Impl> p) : p_(std::move(p)) {}
Session::~Session() {
    setListener({});
    {
        std::lock_guard g(p_->m);
        p_->quit = true;
    }
    p_->cv.notify_all();
    p_->helper.join();
    try { p_->saveNow(); } catch (const std::exception&) {}
    p_->player.reset();
}
void Session::setListener(std::function<void(Event, const std::string&)> f) {
    std::lock_guard g(p_->sayM);
    p_->listener = std::move(f);
}
Library& Session::library() { return *p_->lib; }
Player& Session::player() { return *p_->player; }

// ---- playing
bool Session::playList(const ListRef& r, int64_t song) { return p_->start(p_->order->start(r, song, seed())); }
bool Session::playFile(library::FileTree& t, const std::string& uri, const std::string& name) {
    const int64_t id = p_->lib->openFile(t, uri, name);
    if (!p_->order->list().one()) p_->lib->set("play.before", p_->order->save());
    return playList(ListRef::only(id), id);
}
bool Session::playQueue(int place) { return p_->start(p_->order->startQueue(place)); }
void Session::play() {
    const auto s = p_->player->status().state;
    if (s == PlayState::Stopped) p_->start(p_->order->current());
    else p_->player->resume();
}
void Session::pause() {
    p_->player->pause();
    try { p_->saveNow(); } catch (const std::exception&) {}
}
void Session::playPause() {
    const auto s = p_->player->status().state;
    s == PlayState::Playing || s == PlayState::Loading ? pause() : play();
}
void Session::stop() {
    try { p_->saveNow(); } catch (const std::exception&) {}
    p_->player->stop();
}
void Session::next() { p_->start(p_->order->next()); }
void Session::previous() {
    bool again;
    {
        std::lock_guard g(p_->m);
        again = p_->on("play.back");
    }
    if (again && p_->player->status().positionSec > 3) return p_->player->seek(0);
    p_->start(p_->order->previous());
}
void Session::nextList() { p_->start(p_->order->nextList(seed())); }
void Session::previousList() { p_->start(p_->order->previousList(seed())); }
void Session::seek(int64_t ms) { p_->player->seek(double(std::max<int64_t>(0, ms)) / 1000); }
void Session::skip(int64_t ms) { p_->player->skip(double(ms) / 1000); }
void Session::setRepeat(Repeat r) {
    p_->order->setRepeat(r);
    p_->player->nextTrackChanged();
    p_->say(Event::Lists);
}
void Session::setShuffle(Shuffle s) {
    p_->order->setShuffle(s, seed());
    p_->player->nextTrackChanged();
    p_->say(Event::Lists);
}
void Session::sleep(int seconds, bool finishSong) {
    bool was;
    {
        std::lock_guard g(p_->m);
        was = p_->stopAfterSong;
        p_->stopAfterSong = false;
        p_->sleepFinish = finishSong;
        if (seconds > 0) p_->sleepAt = Clock::now() + std::chrono::seconds(seconds);
        else p_->sleepAt.reset();
    }
    if (was) p_->player->nextTrackChanged();
    p_->say(Event::State);
}
void Session::addToPlaylist(int64_t list, std::vector<int64_t> songs) {
    int place;
    bool once;
    {
        std::lock_guard g(p_->m);
        place = p_->whole("list.place");
        once = p_->on("list.doubles");
    }
    p_->lib->addTo(list, songs, place == 1 ? Library::Place::Start : place == 2 ? Library::Place::Shuffled : Library::Place::End, seed(), once);
    listsChanged();
}
void Session::enqueue(std::vector<int64_t> songs, bool playNext) {
    if (songs.empty()) return;
    int when;
    bool mix, afresh;
    {
        std::lock_guard g(p_->m);
        when = p_->whole("queue.start");
        mix = p_->on("queue.mix");
        afresh = p_->on("queue.fresh") && !playNext;
    }
    const auto place = playNext ? Library::Place::Start : mix ? Library::Place::Shuffled : Library::Place::End;
    const auto c = p_->order->current();
    if (afresh) p_->lib->setItems(Library::kQueueId, {});
    if (playNext && c && c->fromQueue) {  // right behind the song that is playing now
        auto items = p_->lib->items(Library::kQueueId);
        const auto i = std::ranges::find(items, c->song);
        items.insert(i == items.end() ? items.begin() : i + 1, songs.begin(), songs.end());
        p_->lib->setItems(Library::kQueueId, items);
    } else p_->lib->addTo(Library::kQueueId, songs, place, seed());
    if (playNext) p_->order->queueAdded(library::QueueStart::AfterSong);
    else if (when) p_->order->queueAdded(library::QueueStart(when));
    listsChanged();
    if (!playNext && ((!when && !(c && c->fromQueue)) || (afresh && c && c->fromQueue))) playQueue(0);
}
void Session::listsChanged() {
    p_->order->listsChanged();
    p_->player->nextTrackChanged();
    p_->say(Event::Lists);
}
Result<library::ScanReport> Session::scan(library::FileTree& t, bool everything, const std::atomic<bool>* cancel, const std::function<void(const library::ScanProgress&)>& progress) {
    library::ScanOptions o;
    {
        std::lock_guard g(p_->m);
        o.shortestMs = p_->whole("lib.shortest") * 1000;
        o.musicOnly = p_->on("lib.music");
        o.noStems = p_->on("lib.stems");
    }
    o.everything = everything;
    auto r = p_->lib->scan(t, o, cancel, progress);
    if (r && !r->canceled) {  // for the screens: what this scan went by, and what it left out
        p_->lib->set("ui.scan.with", std::to_string(o.shortestMs / 1000) + "|" + (o.musicOnly ? "1" : "0") + "|" + (o.noStems ? "1" : "0"));
        p_->lib->set("ui.scan.left", std::to_string(r->tooShort) + "|" + std::to_string(r->notMusic) + "|" + std::to_string(r->stems));
    }
    if (r && (r->added || r->changed || r->gone || r->playlists || r->out)) listsChanged();
    return r;
}
Now Session::now() const {
    Now n;
    n.sound = p_->player->status();
    n.list = p_->order->list();
    n.place = p_->order->place();
    n.count = p_->order->count();
    n.repeat = p_->order->repeat();
    n.shuffle = p_->order->shuffle();
    const auto c = p_->order->current();
    std::lock_guard g(p_->m);
    n.song = p_->heard ? p_->heard : c ? c->song : 0;
    n.queue = p_->heard ? p_->heardQueue : c && c->fromQueue;
    if (p_->sleepAt) n.sleepSec = std::max(0, int(std::chrono::duration_cast<std::chrono::seconds>(*p_->sleepAt - Clock::now()).count()) + 1);
    n.sleepAfterSong = p_->stopAfterSong;
    return n;
}
void Session::save() { p_->saveNow(); }

std::vector<float> Session::shape(int64_t id, const std::atomic<bool>* cancel) {
    constexpr int kPoints = 400;
    const auto s = p_->lib->song(id);
    if (!s || s->stream) return {};
    std::vector<float> v;
    if (const auto b = p_->lib->shape(id); b && b->size() == kPoints) {
        for (const char c : *b) v.push_back(float(uint8_t(c)) / 255);
        return v;
    }
    auto src = p_->host.open ? p_->host.open(s->uri) : openFile(s->uri);
    if (!src) return {};
    DecoderOptions o;
    o.startSec = s->startSec;
    o.endSec = s->endSec;
    auto d = openDecoder(*src, s->name, o);
    if (!d) return {};
    auto r = songShape(**d, kPoints, cancel);
    if (!r || r->size() != kPoints || (cancel && *cancel)) return {};
    std::string b;
    for (const float x : *r) b.push_back(char(uint8_t(std::lround(std::clamp(x, 0.f, 1.f) * 255))));
    p_->lib->saveShape(id, b);
    return *r;
}

Result<Analysis> Session::analyze(int64_t id, const std::atomic<bool>* cancel, const std::function<void(double)>& progress) {
    const auto s = p_->lib->song(id);
    if (!s || s->stream) return fail("only songs with a file can be measured");
    auto src = p_->host.open ? p_->host.open(s->uri) : openFile(s->uri);
    if (!src) return std::unexpected(src.error());
    DecoderOptions o;
    o.startSec = s->startSec;
    o.endSec = s->endSec;
    auto d = openDecoder(*src, s->name, o);
    if (!d) return std::unexpected(d.error());
    return playback::analyze(**d, cancel, progress);
}
Session::Score Session::score() const {
    Score r;
    const auto st = p_->player->status();
    const auto& in = st.source;
    const auto& out = st.output;
    if (st.state == PlayState::Stopped || in.codec.empty()) return r;
    const auto lose = [&](int n, std::string why) { r.quality -= n; r.lost.push_back({n, std::move(why)}); };
    const auto busy = [&](int n, std::string why) { r.work += n; r.busy.push_back({n, std::move(why)}); };
    dsp::Settings t;
    dsp::OutputKind kind;
    PlayerSettings ps;
    {
        std::lock_guard g(p_->m);
        t = p_->tone;
        kind = p_->kind;
        ps = p_->settings();
    }
    if (!in.lossless) {
        const auto k = in.bitRate / 1000;
        lose(k <= 0 ? 20 : k < 100 ? 35 : k < 160 ? 28 : k < 250 ? 18 : 10, "The file left out part of the sound to be smaller" + (k > 0 ? " (" + std::to_string(k) + " kbps)" : std::string()));
    }
    if (!in.dsd && out.sampleRate > 0) {
        if (out.sampleRate < in.sampleRate) lose(12, "The device plays fewer samples a second than the file has");
        if (st.resampling) {
            const bool family = (in.sampleRate % 11025 == 0) == (out.sampleRate % 11025 == 0);
            if (family) lose(2, "The sample rate is changed, inside the same family");
            else lose(6, "The sample rate is changed between the 44.1 and 48 families");
        }
        const int have = bitsOf(out.format);
        if (in.lossless && in.bits > have) lose(ps.output.dither == Dither::None ? 8 : 4, "The device takes " + std::to_string(have) + " bits of the file's " + std::to_string(in.bits));
    } else if (in.dsd && !st.dsdOut) lose(5, "DSD is turned into normal samples");
    if (kind == dsp::OutputKind::Bluetooth) lose(15, "Bluetooth makes the sound smaller once more");
    if (kind == dsp::OutputKind::Speaker) lose(10, "The phone's own speaker");
    if (st.underruns > 0) lose(5, "The sound ran dry " + std::to_string(st.underruns) + " times");
    r.quality = std::max(0, r.quality);
    if (st.untouched) return r;
    if (t.processing) {
        int bands = 0;
        if (t.eqOn && t.mode == dsp::EqMode::Graphic) for (int i = 0; i < t.graphicCount; ++i) bands += t.graphicGain[size_t(i)] != 0;
        if (t.eqOn && t.mode == dsp::EqMode::Parametric) for (int i = 0; i < t.parametricCount; ++i) bands += t.parametric[size_t(i)].on;
        if (bands) busy(std::max(1, bands / 2), std::to_string(bands) + (bands == 1 ? " equalizer band" : " equalizer bands"));
        if (t.toneOn && (t.bassDb != 0 || t.trebleDb != 0)) busy(1, "Bass and treble");
        if (t.compOn) busy(3, "Compressor");
        if (t.reverbOn) busy(8, "Reverb");
        if (t.stereoExpand > 0) busy(1, "Widen");
        if (t.limiterOn) busy(3, "Limiter");
    }
    if (st.resampling) busy(ps.resampler.kind == ResamplerKind::Sox ? 5 : 3, "Rate converter");
    if (st.gainDb != 0) busy(1, "Even loudness");
    if (st.tempo != 1) busy(4, "Speed");
    if (st.remastering) busy(10, "Turning the sound into DSD");
    if (ps.output.dither != Dither::None) busy(1, "Dither");
    if (ps.output.precision64) busy(1, "64 bit sound engine");
    return r;
}

// ---- settings
std::string Session::option(const std::string& id) const {
    std::lock_guard g(p_->m);
    return p_->value(id);
}
bool Session::setOption(const std::string& id, const std::string& value) {
    const auto* o = findOption(id);
    if (!o) return false;
    const bool drop = value.empty() && id.find('@') != std::string::npos;  // back to what every output uses
    const auto v = drop ? value : o->clean(value);
    p_->lib->set("o." + id, v);
    PlayerSettings s;
    {
        std::lock_guard g(p_->m);
        if (drop) p_->values.erase(id);
        else p_->values[id] = v;
        s = p_->settings();
    }
    if (id == "play.tempo") p_->player->setTempo(std::atof(v.c_str()) / 100);
    else if (id.starts_with("play.") || id.starts_with("queue.") || id.starts_with("lib.") || id.starts_with("search.")) {
        p_->applyLibrary();
        listsChanged();
    } else if (o->who == Option::For::Both || id.starts_with("out.")) p_->player->setSettings(std::move(s));
    return true;
}

playback::Result<unsigned> Session::restore(const std::string& path, unsigned parts) {
    p_->lib->unset(Impl::kMoved);  // a backup from before that change has none
    auto r = p_->lib->restore(path, parts);
    if (!r || !(*r & library::kSettings)) p_->lib->set(Impl::kMoved, "1");
    if (!r) return r;
    if (*r & library::kSettings) {
        PlayerSettings s;
        dsp::Settings tone;
        {
            std::lock_guard g(p_->m);
            p_->values.clear();
            p_->eq = {};
            p_->before.reset();
            p_->soundDirty = false;
            p_->readOptions();
            p_->readSound();
            s = p_->settings();
            tone = p_->tone;
        }
        p_->sound->engine.setSettings(tone);
        p_->player->setSettings(std::move(s));
        p_->player->setTempo(p_->num("play.tempo") / 100);
        p_->applyLibrary();
        p_->follow();
        p_->say(Event::Sound);
    }
    save();  // the place in the song is this phone's own
    listsChanged();
    return r;
}

// ---- sound
dsp::Settings Session::sound() const {
    std::lock_guard g(p_->m);
    return p_->tone;
}
void Session::setSound(const dsp::Settings& s) { p_->setTone(s); }

namespace {
// The sliders of `s` take the place of the old curve as closely as they can.
void keepShape(const dsp::Settings& old, dsp::Settings& s) {
    for (size_t i = 0; i < size_t(s.graphicCount); ++i) {
        const double x = std::log2(s.graphicFreq[i]);
        size_t j = 0;
        while (j + 2 < size_t(old.graphicCount) && std::log2(old.graphicFreq[j + 1]) < x) ++j;
        const double a = std::log2(old.graphicFreq[j]), c = std::log2(old.graphicFreq[j + 1]);
        s.graphicGain[i] = std::lerp(old.graphicGain[j], old.graphicGain[j + 1], std::clamp((x - a) / (c - a), 0.0, 1.0));
    }
}
// Reads or writes one control. `set` null = read.
double touch(dsp::Settings& s, Knob k, int at, const double* set) {
    const auto num = [&](double& x) { if (set) x = *set; return x; };
    const auto flag = [&](bool& x) { if (set) x = *set != 0; return x ? 1.0 : 0.0; };
    const auto pick = [&](auto& x, int most) {
        if (set) x = static_cast<std::remove_reference_t<decltype(x)>>(int(std::clamp(std::isfinite(*set) ? *set : 0.0, 0.0, double(most))));
        return double(int(x));
    };
    const bool slider = at >= 0 && at < s.graphicCount, band = at >= 0 && at < s.parametricCount;
    const auto b = size_t(band || slider ? at : 0);
    switch (k) {
        case Knob::Power: return flag(s.processing);
        case Knob::EqOn: return flag(s.eqOn);
        case Knob::Parametric: return pick(s.mode, 1);
        case Knob::Preamp: return num(s.preampDb);
        case Knob::ToneOn: return flag(s.toneOn);
        case Knob::Bass: return num(s.bassDb);
        case Knob::BassFreq: return num(s.bassFreq);
        case Knob::BassWidth: return num(s.bassQ);
        case Knob::Treble: return num(s.trebleDb);
        case Knob::TrebleFreq: return num(s.trebleFreq);
        case Knob::TrebleWidth: return num(s.trebleQ);
        case Knob::CompOn: return flag(s.compOn);
        case Knob::CompThreshold: return num(s.compThresholdDb);
        case Knob::CompRatio: return num(s.compRatio);
        case Knob::CompAttack: return num(s.compAttackMs);
        case Knob::CompRelease: return num(s.compReleaseMs);
        case Knob::CompFreq: return num(s.compFreq);
        case Knob::CompGain: return num(s.compGainDb);
        case Knob::CompKnee: return num(s.compKneeDb);
        case Knob::Balance: return num(s.balance);
        case Knob::Expand: return num(s.stereoExpand);
        case Knob::Mono: return flag(s.mono);
        case Knob::ReverbOn: return flag(s.reverbOn);
        case Knob::Damp: return num(s.reverbDamp);
        case Knob::Filter: return num(s.reverbFilter);
        case Knob::Fade: return num(s.reverbFade);
        case Knob::PreDelay: return num(s.reverbPreDelay);
        case Knob::PreDelayMix: return num(s.reverbPreDelayMix);
        case Knob::Size: return num(s.reverbSize);
        case Knob::Mix: return num(s.reverbMix);
        case Knob::Limiter: return flag(s.limiterOn);
        case Knob::SliderOverlap: return pick(s.graphicOverlap, 1);
        case Knob::BandOverlap: return pick(s.parametricOverlap, 1);
        case Knob::SmoothEq: return flag(s.smoothEqGains);
        case Knob::SmoothTone: return flag(s.smoothToneGains);
        case Knob::Accurate: return flag(s.increasedAccuracy);
        case Knob::Block: return pick(s.blockSize, 16384);
        case Knob::HiResBlock: return pick(s.hiResBlockSize, 16384);
        case Knob::Sliders:
            if (set && std::isfinite(*set) && int(*set) != s.graphicCount) {
                const dsp::Settings old = s;
                dsp::setGraphicLayout(s, std::clamp(int(*set), dsp::kMinGraphicBands, dsp::kMaxGraphicBands));
                keepShape(old, s);
            }
            return s.graphicCount;
        case Knob::SliderFreq: return slider ? num(s.graphicFreq[b]) : 0;
        case Knob::SliderGain: return slider ? num(s.graphicGain[b]) : 0;
        case Knob::BandType: return band ? pick(s.parametric[b].type, 5) : 0;
        case Knob::BandSide: return band ? pick(s.parametric[b].side, 2) : 0;
        case Knob::BandOn: return band ? flag(s.parametric[b].on) : 0;
        case Knob::BandFreq: return band ? num(s.parametric[b].freq) : 0;
        case Knob::BandGain: return band ? num(s.parametric[b].gain) : 0;
        case Knob::BandWidth: return band ? num(s.parametric[b].q) : 0;
    }
    return 0;
}
}  // namespace

double Session::knob(Knob k, int at) const {
    std::lock_guard g(p_->m);
    return touch(p_->tone, k, at, nullptr);
}
void Session::turn(Knob k, double v, int at) {
    auto s = sound();
    touch(s, k, at, &v);
    p_->setTone(s);
}
bool Session::spreadSliders(double low, double high) {
    if (!std::isfinite(low) || !std::isfinite(high) || low < 10 || high > 24000 || high < low * 4) return false;
    auto s = sound();
    const dsp::Settings old = s;
    const int n = s.graphicCount;
    for (int i = 0; i < n; ++i) s.graphicFreq[size_t(i)] = i == n - 1 ? high : low * std::pow(high / low, double(i) / (n - 1));
    keepShape(old, s);
    p_->setTone(s);
    return true;
}
int Session::addBand() {
    auto s = sound();
    if (s.parametricCount >= dsp::kMaxParametricBands) return -1;
    s.parametric[size_t(s.parametricCount)] = {};
    p_->setTone((++s.parametricCount, s));
    return s.parametricCount - 1;
}
void Session::removeBand(int i) {
    auto s = sound();
    if (i < 0 || i >= s.parametricCount) return;
    std::move(s.parametric.begin() + i + 1, s.parametric.begin() + s.parametricCount, s.parametric.begin() + i);
    --s.parametricCount;
    p_->setTone(s);
}
std::vector<dsp::Preset> Session::presets() const {
    const auto b = dsp::builtInPresets();
    std::vector<dsp::Preset> v(b.begin(), b.end());
    std::lock_guard g(p_->m);
    v.insert(v.end(), p_->eq.presets.begin(), p_->eq.presets.end());
    return v;
}
int Session::builtIns() const { return int(dsp::builtInPresets().size()); }
std::string Session::preset() const {
    std::lock_guard g(p_->m);
    return p_->presetName;
}
bool Session::presetChanged() const {
    std::lock_guard g(p_->m);
    const auto* p = p_->find(p_->presetName);
    return p && !sameTone(p_->tone, p->sound);
}
bool Session::loadPreset(const std::string& n) {
    dsp::Settings s;
    {
        std::lock_guard g(p_->m);
        const auto* p = p_->find(n);
        if (!p) return false;
        s = p_->tone;
        p->applyTo(s);
        p_->presetName = n;
        p_->before.reset();  // picked by hand: this is the sound to keep
    }
    p_->setTone(s);
    return true;
}
bool Session::savePreset(const std::string& n) {
    {
        std::lock_guard g(p_->m);
        if (n.empty() || n.size() > 200 || std::ranges::any_of(dsp::builtInPresets(), [&](const auto& p) { return p.name == n; })) return false;
        const auto i = std::ranges::find(p_->eq.presets, n, &dsp::Preset::name);
        if (i != p_->eq.presets.end()) i->sound = p_->tone;
        else p_->eq.presets.push_back({n, p_->tone});
        p_->presetName = n;
        p_->soundDirty = true;
    }
    p_->say(Event::Sound);
    return true;
}
bool Session::removePreset(const std::string& n) {
    {
        std::lock_guard g(p_->m);
        if (!std::erase_if(p_->eq.presets, [&](const auto& p) { return p.name == n; })) return false;
        p_->eq.assigned.removed(n);
        if (p_->using_ == n) p_->using_.clear();
        if (p_->presetName == n) p_->presetName.clear();
        p_->soundDirty = true;
    }
    p_->say(Event::Sound);
    return true;
}
bool Session::renamePreset(const std::string& a, const std::string& b) {
    {
        std::lock_guard g(p_->m);
        const auto i = std::ranges::find(p_->eq.presets, a, &dsp::Preset::name);
        if (i == p_->eq.presets.end() || b.empty() || b.size() > 200 || (a != b && p_->find(b))) return false;
        i->name = b;
        p_->eq.assigned.renamed(a, b);
        if (p_->presetName == a) p_->presetName = b;
        if (p_->using_ == a) p_->using_ = b;
        p_->soundDirty = true;
    }
    p_->say(Event::Sound);
    return true;
}
std::string Session::exportPresets(const std::string& name) const {
    dsp::Library l;
    std::lock_guard g(p_->m);
    if (name.empty()) l.presets = p_->eq.presets, l.reverbs = p_->eq.reverbs;
    else if (const auto* p = p_->find(name)) l.presets = {*p};
    return dsp::writeLibrary(l);
}
Result<std::vector<std::string>> Session::importPresets(const std::string& name, const std::string& text) {
    dsp::Library l;
    std::string problem, other;
    if (!dsp::readLibrary(text, l, problem) || (l.presets.empty() && l.reverbs.empty())) {
        dsp::Preset p{name.empty() ? "Preset" : name, {}};
        if (!dsp::readFilterText(text, p.sound, other)) return fail("This file holds no presets");
        l = {};
        l.presets.push_back(std::move(p));
    }
    std::vector<std::string> names;
    {
        std::lock_guard g(p_->m);
        for (auto& p : l.presets) {
            // Nothing of the listener's is written over: a taken name gets a number.
            const auto base = p.name.substr(0, 190);
            for (int n = 2; p_->find(p.name); ++n) p.name = base + " " + std::to_string(n);
            names.push_back(p.name);
            p_->eq.presets.push_back(std::move(p));
        }
        for (auto& r : l.reverbs)
            if (!std::ranges::any_of(p_->eq.reverbs, [&](const auto& x) { return x.name == r.name; })) p_->eq.reverbs.push_back(std::move(r));
        p_->soundDirty = true;
    }
    p_->say(Event::Sound);
    return names;
}
int Session::loadHeadphones(std::span<const uint8_t> file) {
    std::lock_guard g(p_->m);
    return p_->phones.load(file) ? int(p_->phones.models()) : 0;
}
std::vector<Session::Headphone> Session::searchHeadphones(const std::string& words) const {
    std::lock_guard g(p_->m);
    return p_->listed(p_->phones.search(words));
}
std::vector<Session::Headphone> Session::suggestHeadphones(const std::string& name) const {
    std::lock_guard g(p_->m);
    return p_->listed(p_->phones.suggest(name));
}
std::string Session::useHeadphone(int index, bool sliders, bool load) {
    std::string name;
    {
        std::lock_guard g(p_->m);
        if (index < 0 || size_t(index) >= p_->phones.size()) return {};
        auto x = sliders ? p_->phones.sliders(size_t(index)) : p_->phones.bands(size_t(index));
        name = std::string(p_->phones.item(size_t(index)).name) + " (" + std::string(p_->phones.item(size_t(index)).source) + (sliders ? ", sliders)" : ")");
        x.name = name;
        const auto i = std::ranges::find(p_->eq.presets, name, &dsp::Preset::name);
        if (i == p_->eq.presets.end()) p_->eq.presets.push_back(std::move(x));
        else *i = std::move(x);
        p_->soundDirty = true;
    }
    if (load) loadPreset(name);
    else p_->say(Event::Sound);
    return name;
}
void Session::assignPreset(With w, const std::string& key, const std::string& preset) {
    {
        std::lock_guard g(p_->m);
        auto& a = p_->eq.assigned;
        if (w == With::Output) {
            const int k = std::atoi(key.c_str());
            if (k < 0 || k >= dsp::kOutputKinds) return;
            a.outputs[size_t(k)] = preset;
        } else {
            auto& to = w == With::Song ? a.songs : a.devices;
            if (key.empty()) return;
            if (preset.empty()) to.erase(key);
            else to[key] = preset;
        }
        p_->soundDirty = true;
    }
    p_->follow();
    p_->say(Event::Sound);
}
std::string Session::assignedPreset(With w, const std::string& key) const {
    std::lock_guard g(p_->m);
    const auto& a = p_->eq.assigned;
    if (w == With::Output) {
        const int k = std::atoi(key.c_str());
        return k >= 0 && k < dsp::kOutputKinds ? a.outputs[size_t(k)] : "";
    }
    const auto& from = w == With::Song ? a.songs : a.devices;
    const auto i = from.find(key);
    return i == from.end() ? "" : i->second;
}
void Session::setDevice(const std::string& id, dsp::OutputKind k) {
    PlayerSettings s;
    {
        std::lock_guard g(p_->m);
        p_->device = id;
        p_->kind = k;
        s = p_->settings();
    }
    p_->player->setSettings(std::move(s));  // each kind of output can have its own
    p_->follow();
}
std::vector<dsp::ReverbPreset> Session::reverbs() const {
    const auto b = dsp::builtInReverbs();
    std::vector<dsp::ReverbPreset> v(b.begin(), b.end());
    std::lock_guard g(p_->m);
    v.insert(v.end(), p_->eq.reverbs.begin(), p_->eq.reverbs.end());
    return v;
}
bool Session::loadReverb(const std::string& n) {
    for (const auto& r : reverbs())
        if (r.name == n) {
            auto s = sound();
            r.applyTo(s);
            s.reverbOn = true;
            p_->setTone(s);
            return true;
        }
    return false;
}

static std::vector<float> curveOf(const dsp::Settings& s, double rate, int points) {
    std::vector<float> v(size_t(std::max(points, 0)), 0.f);
    if (!s.processing || points < 2) return v;
    const dsp::EqCurve eq(s, rate);
    for (int i = 0; i < points; ++i) {
        const double hz = 20 * std::pow(1000.0, double(i) / (points - 1));
        double d = 0;
        if (s.eqOn) d += (eq.db(hz, dsp::Side::Left) + eq.db(hz, dsp::Side::Right)) / 2;
        if (s.toneOn) d += dsp::toneResponseDb(s, rate, hz);
        v[size_t(i)] = float(d);
    }
    return v;
}
std::vector<float> Session::curve(int points) const { return curveOf(sound(), std::max(p_->player->status().engineRate, 44100), points); }
std::vector<float> Session::presetCurve(const std::string& name, int points) const {
    dsp::Settings s;
    {
        std::lock_guard g(p_->m);
        const auto* p = p_->find(name);
        if (!p) return {};
        p->applyTo(s);
    }
    s.processing = true;
    return curveOf(s, 48000, points);
}
Session::Meters Session::meters(int bars) {
    Meters r;
    const auto st = p_->player->status();
    if (st.state != PlayState::Playing || st.untouched || st.engineRate <= 0) return r;
    std::lock_guard g(p_->sound->m);
    if (!p_->sound->reader) return r;
    const uint64_t out = p_->sound->engine.framesOut(), late = uint64_t(std::max(0.0, st.latencySec * st.engineRate - p_->sound->engine.latencyFrames()));  // the tap already holds finished sound
    const uint64_t heard = out > late ? out - late : 0;
    r.level = p_->sound->reader->update(heard);
    r.bars.assign(size_t(std::clamp(bars, 0, 512)), -120.f);
    if (bars < 1 || !p_->sound->spectrum->read(p_->sound->engine.soundTap(), heard, r.bars.data(), int(r.bars.size()))) r.bars.clear();
    return r;
}

}  // namespace hem::session
