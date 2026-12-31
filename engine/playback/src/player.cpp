// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/playback/player.h"

#include <algorithm>
#include <chrono>
#include <climits>
#include <cmath>
#include <future>
#include <condition_variable>
#include <deque>
#include <list>
#include <mutex>
#include <numbers>
#include <thread>
#if defined(__linux__)
#include <sys/resource.h>
#endif

#include "hem/playback/tempo.h"

namespace hem::playback {
namespace {
// The device asks for sound by itself, but these threads have it ready in time. They go before screens and pictures:
// a busy phone must never keep the next song waiting. It is fine if the system says no.
void soundFirst([[maybe_unused]] int nice) {
#if defined(__linux__)
    setpriority(PRIO_PROCESS, 0, nice);  // on Linux this is the calling thread alone
#endif
}
}  // namespace

double replayGainDb(const ReplayGainInfo& g, const GainSettings& s) {
    if (s.mode == GainMode::Off) return 0;
    const bool album = s.source == GainSource::Album;
    auto db = album ? g.albumDb : g.trackDb;
    if (!db) db = album ? g.trackDb : g.albumDb;
    if (!db) return s.untaggedPreampDb;
    double v = *db + s.preampDb;
    if (s.mode == GainMode::ApplyNoClip) {
        auto peak = album ? g.albumPeak : g.trackPeak;
        if (!peak) peak = album ? g.trackPeak : g.albumPeak;
        if (peak && *peak > 0) v = std::min(v, -20 * std::log10(*peak));
        else v = std::min(v, 0.0);  // loudest point not known: never turn up
    }
    return std::clamp(v, -60.0, 24.0);
}

Result<std::vector<float>> songShape(Decoder& d, int points, const std::atomic<bool>* cancel) {
    points = std::clamp(points, 1, 100000);
    // Gather in small steps first: the true length is only known at the end.
    std::vector<float> fine;
    const int step = std::max(1, d.info().sampleRate / 100);
    std::vector<double> b(size_t(step) * 2);
    for (;;) {
        if (cancel && cancel->load()) return fail("Cancelled");
        const int n = d.read(b.data(), step);
        if (n <= 0) break;
        double e = 0;
        for (int i = 0; i < n * 2; ++i) e += b[size_t(i)] * b[size_t(i)];
        fine.push_back(float(std::sqrt(e / (n * 2))));
    }
    if (fine.empty()) return fail("No sound in this file");
    std::vector<float> out(static_cast<size_t>(points));
    float top = 0;
    for (size_t i = 0; i < out.size(); ++i) {
        const size_t a = i * fine.size() / out.size(), z = std::max(a + 1, (i + 1) * fine.size() / out.size());
        for (size_t k = a; k < z; ++k) out[i] = std::max(out[i], fine[k]);
        top = std::max(top, out[i]);
    }
    if (top > 0)
        for (auto& v : out) v /= top;
    return out;
}

namespace {
constexpr int kChunk = 512;
using Clock = std::chrono::steady_clock;

struct Song {  // one start of one song
    Track track;
    uint64_t serial = 0;
    StreamInfo info;
    std::shared_ptr<StreamSource> stream;
    double gainDb = 0;
    bool natural = false;  // came on by itself, not by a skip
};
using SongPtr = std::shared_ptr<Song>;

struct Loaded {
    Track track;
    DecoderPtr decoder;
    std::shared_ptr<StreamSource> stream;
    std::string error;
    double fromSec = 0;
};

// Sound of one song, or of several that run into each other without a gap.
class Voice {
public:
    struct Part {
        double at;  // where it starts, counted in frames going into the tempo stage
        double sec;
        SongPtr song;
    };
    std::vector<Part> parts;
    std::function<bool(Voice&)> onInputEnd;  // may splice the next song on; true = it did
    bool failed = false;

    Voice(DecoderPtr d, SongPtr s, double fromSec, int outRate, const ResamplerOptions& ro, double tempo, bool words)
        : dec_(std::move(d)), outRate_(outRate), ro_(ro), words_(words) {
        tempo_.prepare(outRate);
        tempo_.setTempo(words ? 1 : tempo);
        addPart(std::move(s), fromSec);
        chain();
    }
    const SongPtr& song() const { return parts.back().song; }
    int inputRate() const { return inRate_; }
    bool resampling() const { return rs_ != nullptr; }
    bool inputDone() const { return done_; }

    void splice(DecoderPtr d, SongPtr s) {
        dec_ = std::move(d);
        addPart(std::move(s), dec_->position());
    }
    void setTempo(double t) {
        if (!words_) tempo_.setTempo(t);
    }
    // Decodes ahead. False when there is nothing left to do.
    bool prefetch(int frames) {
        if (done_ || waiting() >= frames) return false;
        feed();
        return true;
    }
    int waiting() const { return int(pre_.size() / 2 - preAt_) + tempo_.available(); }

    // Fewer than asked = this voice is over.
    int pull(double* out, int frames) {
        while (tempo_.available() < frames && !tempoDone_) {
            if (preAt_ * 2 >= pre_.size()) {
                if (!done_) {
                    feed();
                    continue;
                }
                tempo_.finish();
                tempoDone_ = true;
                break;
            }
            const int n = std::min(kChunk * 2, int(pre_.size() / 2 - preAt_));
            tempo_.push(&pre_[preAt_ * 2], n);
            preAt_ += size_t(n);
            if (preAt_ > 32768 || preAt_ * 2 == pre_.size()) {
                pre_.erase(pre_.begin(), pre_.begin() + ptrdiff_t(preAt_ * 2));
                preAt_ = 0;
            }
        }
        return tempo_.pull(out, frames);
    }
    double at() const { return tempo_.inputPulled(); }
    double secAt(double at, SongPtr* song = nullptr) const {
        size_t k = parts.size() - 1;
        while (k > 0 && parts[k].at > at + 1e-6) --k;
        if (song) *song = parts[k].song;
        return parts[k].sec + (at - parts[k].at) / outRate_;
    }
    // Output frames until the last song in here ends; below 0 = not known.
    double remaining() const {
        if (done_) return waiting() / tempo_.tempo();
        const auto& p = parts.back();
        if (p.song->info.durationSec < 0) return -1;
        const double end = p.at + (p.song->info.durationSec - p.sec) * outRate_;
        return std::max(0.0, end - at()) / tempo_.tempo();
    }
    double tempo() const { return tempo_.tempo(); }
    void interrupt() { dec_->interrupt(); }

private:
    void addPart(SongPtr s, double sec) {
        gain_ = s->gainDb == 0 ? 1 : std::pow(10, s->gainDb / 20);
        // Sound still inside the resampler belongs to the song before, so count what went in.
        parts.push_back({fed_, sec, std::move(s)});
    }
    void chain() {
        inRate_ = dec_->info().sampleRate;
        rs_.reset();
        if (inRate_ == outRate_ || words_) return;
        if (auto r = makeResampler(inRate_, outRate_, ro_)) rs_ = std::move(*r);
        else failed = done_ = true;
    }
    void push(const double* x, int n) { pre_.insert(pre_.end(), x, x + size_t(n) * 2); }
    void flush() {
        if (!rs_) return;
        for (int spin = 0; spin < 64; ++spin) {
            out_.resize(8192 * 2);
            const int n = rs_->process(nullptr, 0, out_.data(), 8192);
            if (n <= 0) break;
            push(out_.data(), n);
        }
    }
    void feed() {
        in_.resize(2048 * 2);
        const int n = dec_->read(in_.data(), 2048);
        if (n > 0) {
            if (gain_ != 1 && !words_)
                for (int i = 0; i < n * 2; ++i) in_[size_t(i)] *= gain_;
            if (rs_) {
                const auto room = int(int64_t(n) * outRate_ / inRate_) + 16384;
                out_.resize(size_t(room) * 2);
                push(out_.data(), rs_->process(in_.data(), n, out_.data(), room));
            } else push(in_.data(), n);
            fed_ += double(n) * outRate_ / inRate_;
        }
        if (n == 2048) return;
        if (n >= 0 && !dec_->ended()) {
            if (dec_->info().sampleRate != inRate_) {
                flush();
                chain();
            }
            return;
        }
        if (n < 0) failed = true;
        if (onInputEnd && onInputEnd(*this)) return;
        flush();
        done_ = true;
    }

    DecoderPtr dec_;
    std::unique_ptr<Resampler> rs_;
    Tempo tempo_;
    int outRate_, inRate_ = 0;
    ResamplerOptions ro_;
    bool words_, done_ = false, tempoDone_ = false;
    double gain_ = 1, fed_ = 0;
    std::vector<double> in_, out_, pre_;
    size_t preAt_ = 0;
};

struct Leaving {  // sound on its way out
    std::vector<double> held;  // already mixed sound taken back from the queue, played first
    size_t heldAt = 0;
    std::unique_ptr<Voice> voice;
    int wait = 0;              // frames before this one joins in
    int length = 1, at = 0;
    double gain = 1;           // it may leave before it had fully arrived
};

struct Shape {  // what the device has to be opened with
    Driver driver = Driver::Auto;
    std::string device;
    int rate = 0, engineRate = 0, bufferMs = 0, bufferCount = 2, remaster = 0;
    SampleFormat format = SampleFormat::F32;
    Dither dither = Dither::None;
    bool words = false, untouched = false, precision64 = true, exact = false, straight = false;
    void* window = nullptr;
    bool operator==(const Shape&) const = default;
};
}  // namespace

struct Player::Impl {
    explicit Impl(PlayerSettings s, std::function<std::unique_ptr<Output>(Driver)> mk)
        : settings(std::move(s)), makeOut(mk ? std::move(mk) : [](Driver d) { return makeOutput(d); }) {
        thread = std::thread([this] { run(); });
    }
    ~Impl() {
        {
            std::lock_guard g(m);
            quit = true;
        }
        wakeUp.notify_all();
        thread.join();
        for (auto& j : jobs) j.t.join();
    }

    // ---- shared, under m
    mutable std::mutex m;
    std::condition_variable wakeUp;
    std::deque<std::function<void()>> todo;
    PlayerSettings settings;
    bool quit = false;
    struct Mark {
        int64_t frame;
        SongPtr song;
        double sec, slope;
    };
    std::deque<Mark> marks;
    std::shared_ptr<SoundQueue> queue;
    Status st;
    int engineRate = 48000;

    // ---- any thread
    Renderer renderer;
    std::atomic<double> latency{0};
    std::atomic<bool> dry{true};  // nothing more is coming
    std::atomic<int> ratio{1};

    // ---- engine thread only
    std::thread thread;
    std::function<std::unique_ptr<Output>(Driver)> makeOut;
    PlayerEvents ev;
    NextTrack ask;
    std::shared_ptr<Processor> proc;
    std::unique_ptr<Output> out;
    OutputInfo outInfo;
    Shape shape;
    bool running = false, wantPlay = false;
    Clock::time_point stopAt{};
    std::unique_ptr<Voice> cur;
    int fadeInLen = 0, fadeInAt = 0, silenceLeft = 0;
    std::list<Leaving> leaving;
    enum class Next { Unasked, Loading, Ready, None };
    Next nextState = Next::Unasked;
    std::optional<Loaded> next;
    bool switchPending = false;
    int failures = 0;
    uint64_t serials = 0, token = 0, nextToken = 0;
    double tempo = 1;
    SongPtr heardSong;
    double heardSec = 0;
    std::string lastStreamTitle;
    PlayState state = PlayState::Stopped;
    struct Job {
        std::thread t;
        std::shared_ptr<std::atomic<bool>> finished;
    };
    std::list<Job> jobs;
    std::vector<double> mix, tmp, taken;

    void post(std::function<void()> f) {
        {
            std::lock_guard g(m);
            todo.push_back(std::move(f));
        }
        wakeUp.notify_all();
    }
    void wakeStarvedStream() {
        std::shared_ptr<StreamSource> s;
        {
            std::lock_guard g(m);
            if (!marks.empty()) s = marks.back().song->stream;
        }
        if (s && s->bufferedBytes() == 0) s->interrupt();
    }

    // ---- loading
    void load(Track t, double from, std::function<void(Loaded)> done) {
        std::erase_if(jobs, [](Job& j) {
            if (!j.finished->load()) return false;
            j.t.join();
            return true;
        });
        auto flag = std::make_shared<std::atomic<bool>>(false);
        auto s = settings;
        const int top = highestDsd;
        jobs.push_back({std::thread([this, flag, s, top, t = std::move(t), from, done = std::move(done)]() mutable {
                            soundFirst(-12);
                            auto l = std::make_shared<Loaded>(open(std::move(t), from, s, top));
                            post([l, done = std::move(done)] { done(std::move(*l)); });
                            flag->store(true);
                        }),
                        flag});
    }
    int highestDsd = INT_MAX;  // above this the device said no
    static Loaded open(Track t, double from, const PlayerSettings& s, int topDsd = INT_MAX) {
        Loaded l;
        l.fromSec = from;
        SourcePtr src;
        if (t.open) {
            if (auto r = t.open()) src = std::move(*r);
            else l.error = r.error().message;
        } else if (isWebAddress(t.location)) {
            if (auto r = openStream(t.location, s.stream)) src = l.stream = std::move(*r);
            else l.error = r.error().message;
        } else if (auto r = openFile(t.location)) src = std::move(*r);
        else l.error = r.error().message;
        if (src) {
            DecoderOptions o = s.decoder;
            o.startSec = t.startSec;
            o.endSec = t.endSec;
            o.rawDsd = s.output.dsdDirect && isDsd(s.output.format);
            std::string hint = t.nameHint;
            if (hint.empty()) {
                hint = t.location.substr(0, l.stream ? t.location.find('?') : std::string::npos);
                hint = hint.substr(hint.find_last_of("/\\") + 1);
            }
            if (auto d = openDecoder(src, hint, o)) {
                l.decoder = std::move(*d);
                if (l.decoder->info().rawDsd && l.decoder->info().fileSampleRate > topDsd) {
                    auto plain = s;
                    plain.output.dsdDirect = false;
                    return open(std::move(t), from, plain);
                }
                if (from > 0 && l.decoder->info().seekable) l.decoder->seek(from);
            } else l.error = d.error().message;
        }
        l.track = std::move(t);
        return l;
    }

    // ---- device
    Shape shapeFor(const StreamInfo& i) const {
        const auto& o = settings.output;
        Shape s;
        s.driver = o.driver;
        s.device = o.deviceId;
        s.bufferMs = o.bufferMs;
        s.bufferCount = o.bufferCount;
        s.dither = o.dither;
        s.untouched = o.perfect;
        s.straight = o.exactUsb;
        s.precision64 = o.precision64;
        s.window = o.window;
        s.format = o.format;
        if (i.rawDsd) {
            s.words = s.untouched = true;
            s.rate = i.fileSampleRate;
            s.engineRate = i.sampleRate;
        } else if (o.remasterDsdRate > 0 && isDsd(o.format) && !o.perfect) {
            s.remaster = s.rate = o.remasterDsdRate;
            s.engineRate = 176400;
        } else {
            if (isDsd(o.format)) s.format = SampleFormat::S24in32;  // a normal file on a DSD setup
            s.rate = o.followTrackRate || o.perfect ? i.sampleRate : o.sampleRate;
        }
        s.exact = isDsd(s.format);
        return s;
    }
    void halt() {
        if (running) out->stop();
        running = false;
    }
    // Lets what is playing fade away quickly before the device is touched.
    void hush(int ms) {
        if (!running) return;
        renderer.setPlaying(false, std::max(1, engineRate * ms / 1000));
        const auto until = Clock::now() + std::chrono::milliseconds(ms + 200);
        while (!renderer.silent() && !out->lost() && Clock::now() < until) std::this_thread::sleep_for(std::chrono::milliseconds(2));
        if (settings.output.driver != Driver::Capture)
            std::this_thread::sleep_for(std::chrono::milliseconds(std::min(100, int(latency.load() * 1000))));
        halt();
    }
    bool openDevice(const Shape& s, std::string& err) {
        halt();
        out.reset();
        shape = {};
        out = makeOut(s.driver);
        if (!out) {
            err = std::string("This output is not available here: ") + name(s.driver);
            return false;
        }
        OutputRequest q;
        q.driver = s.driver;
        q.deviceId = s.device;
        q.sampleRate = s.rate;
        q.format = s.format;
        q.exactRate = s.exact;
        q.straight = s.straight;
        q.fixedLevel = s.untouched;
        q.fullLevelOk = settings.output.fullLevelOk;
        q.bufferMs = s.bufferMs;
        q.bufferCount = s.bufferCount;
        q.window = s.window;
        auto r = out->open(q);
        if (!r) {
            err = r.error().message;
            out.reset();
            return false;
        }
        outInfo = *r;
        const bool dsd = isDsd(s.format);
        if (dsd && (outInfo.sampleRate != s.rate || outInfo.format != s.format)) {
            err = "This device does not take this DSD rate";
            out.reset();
            return false;
        }
        RenderSetup rs;
        rs.engineRate = dsd ? s.engineRate : outInfo.sampleRate;
        rs.format = outInfo.format;
        rs.dither = s.dither;
        rs.wordsAreDsd = s.words;
        rs.remasterDsdRate = s.remaster;
        rs.untouched = s.untouched;
        rs.precision64 = s.precision64;
        const int perFrame = s.remaster ? s.remaster / 16 / rs.engineRate : 1;
        const int need = outInfo.maxRenderFrames / std::max(1, perFrame) * 3 + kChunk * 4;
        auto q2 = std::make_shared<SoundQueue>(std::max(int(int64_t(rs.engineRate) * settings.queueMs / 1000), need));
        if (!renderer.prepare(rs, q2, proc)) {
            err = "This device does not take this DSD rate";
            out.reset();
            return false;
        }
        ratio = renderer.deviceFramesPerFrame();
        taken.resize(size_t(q2->capacity()) * 2);
        std::lock_guard g(m);
        queue = std::move(q2);
        engineRate = rs.engineRate;
        marks.clear();
        shape = s;
        return true;
    }

    // ---- starting a song
    void begin(Loaded l, int fadeMs, uint64_t keepSerial = 0) {
        nextToken = ++token;
        next.reset();
        nextState = Next::Unasked;
        switchPending = false;
        const Shape want = shapeFor(l.decoder->info());
        const bool sounding = running && !renderer.silent() && wantPlay;
        if (!out || out->lost() || want != shape) {
            if (sounding) hush(20);
            leaving.clear();
            cur.reset();
            std::string err;
            if (!openDevice(want, err)) {
                if (!want.words || isWebAddress(l.track.location)) return deviceFailed(err, &l);
                // The device does not take this DSD rate as it is. Play the song as normal sound instead.
                highestDsd = want.rate - 1;
                const auto mine = playToken = ++token;
                const double at = l.decoder->position();
                return load(std::move(l.track), at, [this, mine, fadeMs, keepSerial, err](Loaded again) {
                    if (mine != playToken) return;
                    if (again.decoder) return begin(std::move(again), fadeMs, keepSerial);
                    if (ev.trackFailed) ev.trackFailed(again.track, err);
                });
            }
            cur = voiceFor(std::move(l), keepSerial);
            fadeInLen = 0;
        } else {
            auto v = voiceFor(std::move(l), keepSerial);
            while (v->prefetch(engineRate / 20)) {}  // be ready before touching what plays
            if (sounding && !shape.words) crossTo(std::move(v), shape.untouched ? 0 : fadeMs);
            else {
                takeBack(sounding ? keepFrames() : 0);
                leaving.clear();
                cur = std::move(v);
                fadeInLen = 0;
            }
        }
        silenceLeft = 0;
        failures = 0;
        dry = false;
        renderer.setEnding(false);
        fill();
        if (wantPlay) startSound();
        else publishHeard();
    }
    std::unique_ptr<Voice> voiceFor(Loaded l, uint64_t keepSerial) {
        auto s = songFor(l, keepSerial);
        const double from = l.decoder->position();
        auto v = std::make_unique<Voice>(std::move(l.decoder), std::move(s), from, engineRate, settings.resampler,
                                         shape.untouched ? 1.0 : tempo, shape.words);
        v->onInputEnd = [this](Voice& x) { return spliceNext(x); };
        return v;
    }
    SongPtr songFor(Loaded& l, uint64_t keepSerial) {
        auto s = std::make_shared<Song>();
        s->info = l.decoder->info();
        s->stream = l.stream;
        s->gainDb = shape.untouched ? 0 : replayGainDb(l.track.gain, settings.gain);
        s->serial = keepSerial ? keepSerial : ++serials;
        s->track = std::move(l.track);
        return s;
    }
    int keepFrames() const {
        return std::max(engineRate / 100, outInfo.maxRenderFrames / std::max(1, ratio.load()) * 2);
    }
    int takeBack(int keep) {
        if (!queue) return 0;
        const int n = queue->takeBack(keep, taken.data());
        std::lock_guard g(m);
        while (!marks.empty() && marks.back().frame >= queue->written()) marks.pop_back();
        return n;
    }
    // The new voice comes in while everything that was playing goes out.
    void crossTo(std::unique_ptr<Voice> v, int fadeMs) {
        const int n = takeBack(keepFrames());
        const int len = std::max(1, int(int64_t(engineRate) * fadeMs / 1000));
        for (auto& x : leaving) x.wait += n;
        if (fadeMs > 0) {
            Leaving x;
            x.held.assign(taken.begin(), taken.begin() + ptrdiff_t(n) * 2);
            if (len > n) x.voice = std::move(cur);
            if (x.voice) x.voice->onInputEnd = {};
            if (fadeInAt < fadeInLen) x.gain = std::sin(fadeInAt * std::numbers::pi / 2 / fadeInLen);
            x.length = len;
            leaving.push_back(std::move(x));
        } else leaving.clear();
        cur = std::move(v);
        fadeInLen = fadeMs > 0 ? len : 0;
        fadeInAt = 0;
    }
    int declick(int ms) const { return std::max(8, ms); }

    void deviceFailed(const std::string& err, Loaded* keep) {
        halt();
        out.reset();
        shape = {};
        wantPlay = false;
        if (keep) {
            // Remember the song so that Play tries again.
            auto s = std::make_shared<Song>();
            s->track = keep->track;
            s->info = keep->decoder->info();
            s->serial = ++serials;
            parked = Mark{0, s, keep->decoder->position(), 0};
        } else if (heardSong) parked = Mark{0, heardSong, heardSec, 0};
        cur.reset();
        leaving.clear();
        setState(PlayState::Paused);
        if (ev.outputFailed) ev.outputFailed(err);
    }
    std::optional<Mark> parked;
    void rest() {
        if (!out || wantPlay) return;
        hush(5);
        const bool there = state == PlayState::Paused;
        halt();
        out.reset();
        shape = {};
        if (there && heardSong && !parked) parked = Mark{0, heardSong, heardSec, 0};
        cur.reset();
        leaving.clear();
    }

    void startSound(bool resuming = false) {
        if (!out || !queue) return;
        const auto& f = settings.fade;
        const bool fade = f.fadePlayPause && !shape.untouched;
        // A fresh song starts at full level at once; its first note is not ours to soften.
        renderer.setPlaying(true, fade && resuming ? engineRate * f.playPauseMs / 1000 : 1);
        if (!running) {
            running = out->start([](void* me, void* o, int n) noexcept { static_cast<Renderer*>(me)->render(o, n); }, &renderer);
            if (!running) return deviceFailed("The device did not start", nullptr);
        }
        setState(PlayState::Playing);
    }

    // ---- what comes next
    void askNext() {
        if (nextState != Next::Unasked || !cur) return;
        if (!ask) {
            nextState = Next::None;
            return;
        }
        requestAfter(cur->song()->track);
    }
    void requestAfter(const Track& t) {
        auto n = ask ? ask(t) : std::nullopt;
        if (!n) {
            nextState = Next::None;
            return;
        }
        nextState = Next::Loading;
        const auto mine = nextToken = ++token;
        load(std::move(*n), 0, [this, mine](Loaded l) {
            if (mine != nextToken || nextState != Next::Loading) return;
            if (!l.decoder) {
                if (ev.trackFailed) ev.trackFailed(l.track, l.error);
                if (++failures > 50) nextState = Next::None;  // a whole list of missing files
                else requestAfter(l.track);
                return;
            }
            next = std::move(l);
            nextState = Next::Ready;
        });
    }
    bool wantsCross(const Track& n) const {
        if (shape.words || shape.untouched) return false;
        switch (settings.fade.autoAdvance) {
            case AutoFade::None: return false;
            case AutoFade::NonGapless: return !n.followsPrevious;
            case AutoFade::All: return true;
            case AutoFade::Shuffled: return n.shuffled;
        }
        return false;
    }
    // Length of the coming automatic crossfade in frames, 0 = none.
    double crossLength() const {
        if (nextState != Next::Ready || !cur || !wantsCross(next->track)) return 0;
        const auto& i = next->decoder->info();
        if (i.durationSec < 0 || shapeFor(i) != shape) return 0;
        const double now = cur->song()->info.durationSec;
        if (now < 0) return 0;
        const double sec = std::min({settings.fade.crossfadeMs / 1000.0, now / 2, i.durationSec / 2});
        return sec * engineRate;
    }
    // The file being decoded just ended: if the next one can follow without a seam, carry straight on.
    bool spliceNext(Voice& v) {
        if (&v != cur.get() || nextState != Next::Ready || settings.fade.silenceMs > 0 || wantsCross(next->track)) return false;
        const auto& i = next->decoder->info();
        if (shapeFor(i) != shape || i.sampleRate != v.inputRate()) return false;
        auto s = songFor(*next, 0);
        s->natural = true;
        v.splice(std::move(next->decoder), std::move(s));
        next.reset();
        nextState = Next::Unasked;
        failures = 0;
        return true;
    }

    // ---- making sound
    void mark(int64_t frame, const Voice& v, double at0, int got) {
        std::lock_guard g(m);
        const double t = v.tempo(), slope = t / engineRate;
        SongPtr s;
        const double sec = v.secAt(at0, &s);
        marks.push_back({frame, s, sec, slope});
        for (const auto& p : v.parts)
            if (p.at > at0 + 1e-6 && p.at < at0 + got * t)
                marks.push_back({frame + int64_t(std::llround((p.at - at0) / t)), p.song, p.sec, slope});
    }
    int produce(int n) {
        mix.assign(size_t(n) * 2, shape.words ? DsdPacker::kSilence : 0.0);
        tmp.resize(size_t(n) * 2);
        const int64_t base = queue->written();
        int done = 0;
        while (done < n) {
            if (silenceLeft > 0) {
                const int k = std::min(silenceLeft, n - done);
                silenceLeft -= k;
                done += k;
                continue;
            }
            if (!cur) break;
            int want = n - done;
            if (const double x = crossLength(); x > 0) {
                const double rem = cur->remaining();
                if (rem >= 0 && rem <= x) {
                    Leaving o;
                    o.length = std::max(1, int(rem));
                    o.voice = std::move(cur);
                    o.voice->onInputEnd = {};
                    o.wait = done;
                    if (fadeInAt < fadeInLen) o.gain = std::sin(fadeInAt * std::numbers::pi / 2 / fadeInLen);
                    leaving.push_back(std::move(o));
                    takeNext();
                    fadeInLen = leaving.back().length;
                    fadeInAt = 0;
                    continue;
                }
                want = std::min(want, std::max(1, int(rem - x)));
            }
            const double at0 = cur->at();
            const int got = cur->pull(tmp.data(), want);
            if (got > 0) mark(base + done, *cur, at0, got);
            for (int i = 0; i < got; ++i) {
                double g = 1;
                if (fadeInAt < fadeInLen) g = std::sin((++fadeInAt) * std::numbers::pi / 2 / fadeInLen);
                for (int c = 0; c < 2; ++c) {
                    auto& o = mix[size_t(done + i) * 2 + size_t(c)];
                    o = shape.words ? tmp[size_t(i) * 2 + size_t(c)] : o + tmp[size_t(i) * 2 + size_t(c)] * g;
                }
            }
            done += got;
            if (got < want && !songOver()) break;
        }
        if (!shape.words) mixLeaving(n, done);
        return done;
    }
    void mixLeaving(int n, int& done) {
        for (auto it = leaving.begin(); it != leaving.end();) {
            auto& o = *it;
            const int skip = std::min(o.wait, n);
            // With no new song under it, the old sound sets the pace; else it must not run ahead.
            const int end = cur || nextState == Next::Loading ? done : n;
            o.wait -= std::min(o.wait, end);
            int i = skip;
            bool over = false;
            while (i < end && !over) {
                int k = std::min(end - i, o.length - o.at);
                if (k <= 0) {
                    over = true;
                    break;
                }
                const double* s = nullptr;
                double level = 1;
                if (o.heldAt * 2 < o.held.size()) {
                    k = std::min(k, int(o.held.size() / 2 - o.heldAt));
                    s = &o.held[o.heldAt * 2];
                    o.heldAt += size_t(k);
                } else if (o.voice) {
                    const int g = o.voice->pull(tmp.data(), k);
                    if (g < k) o.length = o.at + g;
                    k = g;
                    s = tmp.data();
                    level = o.gain;
                } else {
                    over = true;
                    break;
                }
                for (int j = 0; j < k; ++j) {
                    const double g = std::cos((o.at++) * std::numbers::pi / 2 / o.length) * level;
                    mix[size_t(i + j) * 2] += s[j * 2] * g;
                    mix[size_t(i + j) * 2 + 1] += s[j * 2 + 1] * g;
                }
                i += k;
            }
            if (!cur && nextState != Next::Loading) done = std::max(done, i);
            it = over || o.at >= o.length ? leaving.erase(it) : std::next(it);
        }
    }
    // The current voice has nothing left. True = another one took over.
    bool songOver() {
        if (cur->failed && ev.trackFailed) ev.trackFailed(cur->song()->track, "Stopped early: the file is damaged or the connection was lost");
        cur->failed = false;
        if (nextState == Next::Unasked) askNext();
        if (nextState == Next::Ready) {
            if (shapeFor(next->decoder->info()) != shape) {
                cur.reset();
                switchPending = true;
                return false;
            }
            silenceLeft = int(int64_t(engineRate) * settings.fade.silenceMs / 1000);
            takeNext();
            return true;
        }
        if (nextState == Next::Loading) return false;  // cur stays, empty, until the next one is here
        cur.reset();
        return false;
    }
    void takeNext() {
        cur = voiceFor(std::move(*next), 0);
        cur->song()->natural = true;
        next.reset();
        nextState = Next::Unasked;
        fadeInLen = 0;
        failures = 0;
    }
    // The end of this song is close and the next one is still opening: hold the last bit back as long as
    // there is sound in hand, so the two can still be joined without a seam. File rendering can always wait.
    bool holdForNext() {
        if (!cur || settings.fade.preload == Preload::None) return false;
        const double rem = cur->remaining();
        const double fade = settings.fade.autoAdvance == AutoFade::None ? 0 : settings.fade.crossfadeMs / 1000.0;
        if (rem < 0 || rem > engineRate * (fade + 0.25) || cur->inputDone()) return false;
        if (nextState == Next::Unasked) askNext();
        return nextState == Next::Loading && (shape.driver == Driver::Capture || queue->queued() > keepFrames() * 2);
    }
    bool fill() {
        if (!queue) return false;
        bool worked = false;
        while (cur || !leaving.empty() || silenceLeft > 0) {
            if (queue->space() < kChunk || holdForNext()) break;
            const int n = produce(kChunk);
            if (n <= 0) break;
            queue->write(mix.data(), n);
            worked = true;
        }
        const bool end = !cur && leaving.empty() && silenceLeft <= 0;
        dry = end;
        renderer.setEnding(end || (cur && cur->inputDone() && nextState == Next::Loading));
        return worked;
    }

    // ---- where are we
    bool heardAt(Mark& o, double& sec) const {  // needs m
        if (!queue || marks.empty()) return false;
        const auto lag = int64_t((latency.load()) * engineRate);
        const int64_t f = queue->played() - lag;
        const Mark* best = &marks.front();
        for (const auto& k : marks) {
            if (k.frame > f) break;
            best = &k;
        }
        o = *best;
        sec = best->sec + std::max<double>(0, double(f - best->frame)) * best->slope;
        if (best->song->info.durationSec >= 0) sec = std::min(sec, best->song->info.durationSec);
        return true;
    }
    void publishHeard() {
        Mark k;
        double sec = 0;
        bool have;
        {
            std::lock_guard g(m);
            have = heardAt(k, sec);
            if (have) {
                // A song that just ended was heard up to where the next one begins.
                if (heardSong && heardSong->serial != k.song->serial)
                    for (size_t i = 0; i + 1 < marks.size() && marks[i].frame < k.frame; ++i)
                        if (marks[i].song->serial == heardSong->serial && marks[i + 1].song->serial != heardSong->serial)
                            heardSec = marks[i].sec + double(marks[i + 1].frame - marks[i].frame) * marks[i].slope;
                // Drop marks that are well behind.
                while (marks.size() > 2 && marks[1].frame < queue->played() - int64_t((latency.load() + 0.5) * engineRate)) marks.pop_front();
            }
        }
        if (!have) return;
        if (!heardSong || heardSong->serial != k.song->serial) {
            const auto old = heardSong;
            const double oldSec = heardSec;
            heardSong = k.song;
            heardSec = sec;
            if (old && ev.trackLeft) ev.trackLeft(old->track, old->info.durationSec >= 0 ? std::min(oldSec, old->info.durationSec) : oldSec, k.song->natural);
            if (ev.trackStarted) ev.trackStarted(heardSong->track);
            lastStreamTitle.clear();
        }
        heardSong = k.song;
        heardSec = sec;
        if (k.song->stream)
            if (auto t = k.song->stream->title(); t != lastStreamTitle) {
                lastStreamTitle = t;
                if (ev.streamTitle) ev.streamTitle(t);
            }
    }
    void setState(PlayState s) {
        if (s == state) return;
        state = s;
        {
            std::lock_guard g(m);
            st.state = s;
        }
        if (ev.stateChanged) ev.stateChanged(s);
    }
    void publish() {
        if (out) latency = running ? out->latencySec() + (proc && !shape.untouched ? double(proc->latencyFrames()) / engineRate : 0) : 0;
        std::lock_guard g(m);
        st.tempo = shape.untouched ? 1 : tempo;
        st.output = outInfo;
        st.engineRate = engineRate;
        st.resampling = cur && cur->resampling();
        st.untouched = shape.untouched;
        st.dsdOut = isDsd(shape.format) && out;
        st.remastering = shape.remaster > 0;
    }

    // Everything the listener hears starts over from the spot being heard, with current settings.
    void restartHere(int fadeMs, std::optional<double> toSec = {}) {
        if (coming) {  // the asked for song is still opening: open that one again, not the old one
            Coming c = std::move(*coming);
            return play(std::move(c.track), toSec.value_or(c.from), wantPlay);
        }
        SongPtr s = heardSong;
        double sec = heardSec;
        if (parked) {
            s = parked->song;
            sec = parked->sec;
        }
        if (!s) return;
        const bool live = s->info.durationSec < 0 && !s->info.seekable;
        if (live && toSec) return;  // a station has no other place to go to
        if (toSec) sec = std::max(0.0, *toSec);
        if (s->info.durationSec >= 0) sec = std::min(sec, s->info.durationSec);
        auto keep = s->serial;
        const auto mine = ++token;
        nextToken = mine;
        nextState = Next::Unasked;
        next.reset();
        playToken = mine;
        load(s->track, live ? 0 : sec, [this, mine, fadeMs, keep](Loaded l) {
            if (mine != playToken) return;
            if (!l.decoder) {
                if (ev.trackFailed) ev.trackFailed(l.track, l.error);
                return;
            }
            parked.reset();
            begin(std::move(l), fadeMs, keep);
        });
    }
    uint64_t playToken = 0;
    struct Coming {
        Track track;
        double from;
    };
    std::optional<Coming> coming;  // asked for by play(), still opening

    // ---- commands
    void play(Track t, double from, bool start) {
        wantPlay = start;
        parked.reset();
        const auto mine = playToken = ++token;
        if (state == PlayState::Stopped) setState(PlayState::Loading);
        coming = Coming{t, from};
        load(std::move(t), from, [this, mine](Loaded l) {
            if (mine != playToken) return;
            coming.reset();
            if (!l.decoder) {
                if (ev.trackFailed) ev.trackFailed(l.track, l.error);
                if (++failures <= 50 && ask)
                    if (auto n = ask(l.track)) return play(std::move(*n), 0, wantPlay);
                failures = 0;
                if (!cur) setState(PlayState::Stopped);
                return;
            }
            const auto& f = settings.fade;
            const int ms = f.manual == ManualFade::Full ? f.crossfadeMs : f.manual == ManualFade::Short ? f.shortMs : 0;
            const bool sound = wantPlay;
            begin(std::move(l), declick(ms));
            if (!sound && out) setState(PlayState::Paused);
        });
    }
    void pause() {
        if (!wantPlay && state != PlayState::Loading) return;
        wantPlay = false;
        const auto& f = settings.fade;
        renderer.setPlaying(false, f.fadePlayPause ? std::max(1, engineRate * f.playPauseMs / 1000) : engineRate / 200);
        stopAt = {};
        if (state != PlayState::Stopped) setState(PlayState::Paused);
    }
    void resume() {
        if (wantPlay) return;
        if (coming && !cur) {  // paused before the first sound
            wantPlay = true;
            return setState(PlayState::Loading);
        }
        if (parked || (out && out->lost())) {
            wantPlay = true;
            return restartHere(0);
        }
        if (!cur && !queue) return;
        if (state == PlayState::Stopped) return;
        wantPlay = true;
        if (cur || (queue && queue->queued())) startSound(true);
    }
    void stop() {
        ++token;
        playToken = nextToken = token;
        coming.reset();
        next.reset();
        nextState = Next::Unasked;
        switchPending = false;
        wantPlay = false;
        hush(settings.fade.fadePlayPause && !shape.untouched ? settings.fade.playPauseMs : 5);
        cur.reset();
        leaving.clear();
        silenceLeft = 0;
        parked.reset();
        const auto old = heardSong;
        heardSong.reset();
        {
            std::lock_guard g(m);
            marks.clear();
        }
        takeBack(0);
        dry = true;
        out.reset();
        shape = {};
        if (old && ev.trackLeft) ev.trackLeft(old->track, heardSec, false);
        setState(PlayState::Stopped);
    }
    void seek(double sec) {
        if (state == PlayState::Stopped) return;
        const auto& f = settings.fade;
        const bool other = coming.has_value();
        restartHere(declick(f.fadeSeek ? f.seekMs : 0), sec);
        if (!other) heardSec = std::max(0.0, sec);
    }
    void skip(double by) { seek(std::max(0.0, (coming ? coming->from : parked ? parked->sec : heardSec) + by)); }
    void apply(PlayerSettings n) {
        const auto old = settings;
        {
            std::lock_guard g(m);
            settings = std::move(n);
        }
        if (state == PlayState::Stopped || ((!out || !cur) && !coming)) return;
        const auto& a = old.output;
        const auto& b = settings.output;
        const bool device = a.driver != b.driver || a.deviceId != b.deviceId || a.sampleRate != b.sampleRate || a.format != b.format ||
                            a.bufferMs != b.bufferMs || a.bufferCount != b.bufferCount || a.dither != b.dither ||
                            a.followTrackRate != b.followTrackRate || a.precision64 != b.precision64 || a.perfect != b.perfect || a.exactUsb != b.exactUsb || a.fullLevelOk != b.fullLevelOk ||
                            a.dsdDirect != b.dsdDirect || a.remasterDsdRate != b.remasterDsdRate || a.window != b.window;
        if (device) highestDsd = INT_MAX;
        const auto &c = old.gain, &d = settings.gain;
        const auto &e = old.resampler, &h = settings.resampler;
        const auto &i = old.decoder, &j = settings.decoder;
        const bool sound = c.mode != d.mode || c.source != d.source || c.preampDb != d.preampDb || c.untaggedPreampDb != d.untaggedPreampDb ||
                           e.kind != h.kind || e.cutoff != h.cutoff || e.precision64 != h.precision64 || i.moduleGainDb != j.moduleGainDb ||
                           i.moduleStereoPercent != j.moduleStereoPercent || i.moduleInterpolation != j.moduleInterpolation;
        if (device || sound) restartHere(30);
    }

    void run() {
        soundFirst(-16);
        for (;;) {
            std::deque<std::function<void()>> work;
            {
                std::unique_lock l(m);
                if (quit) break;
                work.swap(todo);
            }
            for (auto& f : work) f();
            bool busy = !work.empty();

            if (out && out->lost() && state != PlayState::Stopped) {
                publishHeard();
                deviceFailed("The sound device was removed", nullptr);
            }
            if (fill()) busy = true;
            publish();
            publishHeard();

            if (cur) {
                const auto pre = settings.fade.preload;
                const double rem = cur->remaining();
                const double ahead = (pre == Preload::More ? 40.0 : 12.0) + settings.fade.crossfadeMs / 1000.0;
                if (nextState == Next::Unasked && pre != Preload::None && rem >= 0 && rem < ahead * engineRate) askNext();
                // Read ahead a little, but never past the end before the next song is there to join on.
                const bool hold = nextState == Next::Loading && rem >= 0 && rem < engineRate * 2.0;
                if (!hold && cur->prefetch(engineRate)) busy = true;
            }
            if (queue && queue->queued() == 0 && state == PlayState::Playing) {
                if (switchPending && nextState == Next::Ready) {
                    // The next song needs the device set up another way.
                    waitOut();
                    publishHeard();
                    Loaded l = std::move(*next);
                    begin(std::move(l), 0);
                    if (cur) cur->song()->natural = true;
                    busy = true;
                } else if (dry && !cur && nextState != Next::Loading && !switchPending) {
                    waitOut();
                    finished();
                }
            }
            // Paused and faded out: give the device a moment to play what it holds, then rest it.
            if (running && !wantPlay && renderer.silent()) {
                const auto now = Clock::now();
                if (stopAt == Clock::time_point{}) stopAt = now + std::chrono::milliseconds(50 + int(latency.load() * 1000));
                else if (now >= stopAt) {
                    halt();
                    stopAt = {};
                }
            } else stopAt = {};

            if (busy) continue;
            std::unique_lock l(m);
            const bool idle = !running && !cur;
            wakeUp.wait_for(l, std::chrono::milliseconds(idle ? 250 : 5), [this] { return quit || !todo.empty(); });
        }
        hush(20);
        out.reset();
        cur.reset();
        next.reset();
    }
    void waitOut() {
        if (!running || settings.output.driver == Driver::Capture) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(std::min(2000, int(latency.load() * 1000))));
    }
    void finished() {
        halt();
        wantPlay = false;
        const auto old = heardSong;
        heardSong.reset();
        {
            std::lock_guard g(m);
            marks.clear();
        }
        nextState = Next::Unasked;
        setState(PlayState::Stopped);
        if (old && ev.trackLeft) ev.trackLeft(old->track, old->info.durationSec >= 0 ? old->info.durationSec : heardSec, true);
        if (ev.queueFinished) ev.queueFinished();
    }
};

Player::Player(PlayerSettings s, std::function<std::unique_ptr<Output>(Driver)> mk) : p_(new Impl(std::move(s), std::move(mk))) {}
Player::~Player() = default;

void Player::setEvents(PlayerEvents e) {
    p_->post([p = p_.get(), e = std::move(e)] { p->ev = e; });
}
void Player::setNextTrack(NextTrack n) {
    p_->post([p = p_.get(), n = std::move(n)] { p->ask = n; });
}
void Player::nextTrackChanged() {
    p_->post([p = p_.get()] {
        p->next.reset();
        p->nextToken = ++p->token;
        p->nextState = Impl::Next::Unasked;
        // The old choice may already be joined on, just not heard yet: undo that.
        if (p->cur && p->heardSong && p->cur->song()->serial != p->heardSong->serial && p->leaving.empty()) p->restartHere(8);
    });
}
void Player::setProcessor(std::shared_ptr<Processor> x) {
    p_->post([p = p_.get(), x = std::move(x)] {
        p->proc = x;
        if (p->out) {
            p->hush(20);
            p->shape = {};  // makes the next start prepare everything again
            p->restartHere(0);
        }
    });
}
void Player::play(Track t, double from, bool start) {
    p_->wakeStarvedStream();
    p_->post([p = p_.get(), t = std::move(t), from, start]() mutable { p->play(std::move(t), from, start); });
}
void Player::resume() {
    p_->post([p = p_.get()] { p->resume(); });
}
void Player::pause() {
    p_->post([p = p_.get()] { p->pause(); });
}
void Player::stop() {
    p_->wakeStarvedStream();
    p_->post([p = p_.get()] { p->stop(); });
}
void Player::seek(double s) {
    p_->post([p = p_.get(), s] { p->seek(s); });
}
void Player::skip(double s) {
    p_->post([p = p_.get(), s] { p->skip(s); });
}
void Player::setTempo(double t) {
    p_->post([p = p_.get(), t] {
        p->tempo = std::clamp(t, Tempo::kMin, Tempo::kMax);
        if (p->cur && !p->shape.untouched) p->cur->setTempo(p->tempo);
    });
}
void Player::rest() {
    auto done = std::make_shared<std::promise<void>>();
    auto f = done->get_future();
    p_->post([p = p_.get(), done] { p->rest(); done->set_value(); });
    f.wait_for(std::chrono::seconds(3));
}
void Player::setVolume(float v) { p_->renderer.setVolume(std::isfinite(v) ? std::max(0.0f, v) : 0.0f); }
void Player::setDuck(float v) { p_->renderer.setDuck(std::isfinite(v) ? std::clamp(v, 0.0f, 1.0f) : 1.0f); }
void Player::setSettings(PlayerSettings s) {
    p_->post([p = p_.get(), s = std::move(s)] { p->apply(s); });
}
PlayerSettings Player::settings() const {
    std::lock_guard g(p_->m);
    return p_->settings;
}

Status Player::status() const {
    std::lock_guard g(p_->m);
    Status s = p_->st;
    s.latencySec = p_->latency.load();
    s.underruns = p_->renderer.underruns();
    Impl::Mark k;
    double sec = 0;
    if (p_->heardAt(k, sec)) {
        s.trackId = k.song->track.id;
        s.trackSerial = k.song->serial;
        s.positionSec = sec;
        s.source = k.song->info;
        s.durationSec = k.song->info.durationSec;
        s.gainDb = k.song->gainDb;
        if (k.song->stream) {
            s.streamTitle = k.song->stream->title();
            s.stationName = k.song->stream->stationName();
            s.streamBufferedBytes = k.song->stream->bufferedBytes();
        }
    }
    return s;
}
bool Player::heard(float* lr, int frames, double extra) const {
    int rate = 0;
    {
        std::lock_guard g(p_->m);
        rate = p_->engineRate;
    }
    return p_->renderer.tap().read(lr, frames, int64_t(std::max(0.0, p_->latency.load() + extra) * rate));
}
bool Player::readyFor(int deviceFrames) const {
    std::lock_guard g(p_->m);
    if (!p_->queue) return false;
    const int need = deviceFrames / std::max(1, p_->ratio.load()) + 1;
    return p_->queue->queued() >= need || (p_->dry && p_->queue->queued() > 0);
}

}  // namespace hem::playback
