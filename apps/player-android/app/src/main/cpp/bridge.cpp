// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Joins the phone screens (Kotlin) to the shared player (C++). One entry point: a number that says what
// to do, a packed message in, a packed message out. Native.kt holds the other half, in the same order.
#include <android/asset_manager_jni.h>
#include <android/log.h>
#include <android/native_window_jni.h>
#include <jni.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <random>
#include <unordered_set>

#include "hem/playback/usb_dac.h"
#include "hem/session/session.h"
#include "hem/visualizer/window.h"

using namespace hem;
using namespace hem::session;
using library::Kind;
using library::Library;
using library::Sort;

namespace {
JavaVM* vm;
jclass host;  // Native.kt
jmethodID onEvent, listFolder, openFile, webOpen, webRead, webHeader, webClose, straight, usbOpen, usbHeld, notMusic;

// Java for threads that were started here. Lets go when the thread ends.
JNIEnv* env() {
    struct Held {
        JNIEnv* e = nullptr;
        bool mine = false;
        ~Held() { if (mine) vm->DetachCurrentThread(); }
    };
    thread_local Held h;
    if (!h.e && vm->GetEnv(reinterpret_cast<void**>(&h.e), JNI_VERSION_1_6) != JNI_OK) h.mine = vm->AttachCurrentThread(&h.e, nullptr) == JNI_OK;
    return h.e;
}
bool threw(JNIEnv* e) {
    if (!e->ExceptionCheck()) return false;
    e->ExceptionClear();
    return true;
}
// Text crosses as UTF-8 bytes: Java's own "modified" UTF-8 breaks on emoji.
jbyteArray bytes(JNIEnv* e, const std::string& s) {
    jbyteArray a = e->NewByteArray(jsize(s.size()));
    if (a) e->SetByteArrayRegion(a, 0, jsize(s.size()), reinterpret_cast<const jbyte*>(s.data()));
    return a;
}
std::string text(JNIEnv* e, jbyteArray a) {
    if (!a) return {};
    std::string s(size_t(e->GetArrayLength(a)), '\0');
    e->GetByteArrayRegion(a, 0, jsize(s.size()), reinterpret_cast<jbyte*>(s.data()));
    return s;
}
struct Frame {  // frees what a call left behind, on threads that never return to Java
    explicit Frame(JNIEnv* x) : e(x) { e->PushLocalFrame(16); }
    ~Frame() { e->PopLocalFrame(nullptr); }
    JNIEnv* e;
};

struct Out {
    std::string b;
    template <class T>
    Out& raw(T v) { b.append(reinterpret_cast<const char*>(&v), sizeof v); return *this; }
    Out& i(int64_t v) { return raw(int32_t(v)); }
    Out& l(int64_t v) { return raw(v); }
    Out& d(double v) { return raw(v); }
    Out& f(float v) { return raw(v); }
    Out& s(const std::string& v) { i(int64_t(v.size())); b += v; return *this; }
};
struct In {
    std::string b;
    size_t at = 0;
    template <class T>
    T raw() {
        T v{};
        if (b.size() - at < sizeof v) throw std::runtime_error("short message");
        std::memcpy(&v, b.data() + at, sizeof v);
        at += sizeof v;
        return v;
    }
    int i() { return raw<int32_t>(); }
    int64_t l() { return raw<int64_t>(); }
    double d() { return raw<double>(); }
    std::string s() {
        const auto n = size_t(i());
        if (b.size() - at < n) throw std::runtime_error("short message");
        at += n;
        return b.substr(at - n, n);
    }
    std::vector<int64_t> ls() { std::vector<int64_t> v(size_t(std::max(0, i()))); for (auto& x : v) x = l(); return v; }
    std::vector<int> is() { std::vector<int> v(size_t(std::max(0, i()))); for (auto& x : v) x = i(); return v; }
    ListRef list() {
        auto r = ListRef::parse(s());
        return r ? *r : ListRef{};
    }
};

bool document(const std::string& uri) { return uri.starts_with("content:"); }
int descriptor(const std::string& uri, const char* mode) {
    JNIEnv* e = env();
    if (!e) return -1;
    Frame f(e);
    const int fd = e->CallStaticIntMethod(host, openFile, bytes(e, uri), bytes(e, mode));
    return threw(e) ? -1 : fd;
}
playback::Result<playback::SourcePtr> openSource(const std::string& uri) {
    struct Slow {  // tells the phone's log when storage takes its time, without saying which song
        std::chrono::steady_clock::time_point from = std::chrono::steady_clock::now();
        ~Slow() {
            const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
            if (s > .3) __android_log_print(ANDROID_LOG_INFO, "HEM", "opening a song took %.1f s", s);
        }
    } slow;
    if (!document(uri)) return playback::openFile(uri);
    const int fd = descriptor(uri, "r");
    if (fd < 0) return playback::fail("the file is gone or the phone took back permission");
    auto r = playback::openFd(fd);
    ::close(fd);
    return r;
}

// Folders picked in the phone's own chooser, and plain folders.
class PhoneTree : public library::FileTree {
public:
    playback::Result<std::vector<Entry>> list(const std::string& uri) override {
        look();
        if (!document(uri)) {
            auto r = disk_->list(uri);
            if (r) for (auto& x : *r) mark(x);
            return r;
        }
        JNIEnv* e = env();
        if (!e) return playback::fail("no Java");
        Frame f(e);
        const auto a = static_cast<jbyteArray>(e->CallStaticObjectMethod(host, listFolder, bytes(e, uri)));
        if (threw(e) || !a) return playback::fail("the phone would not open this folder");
        In in{text(e, a)};
        std::vector<Entry> v(size_t(in.i()));
        for (auto& x : v) {
            x.uri = in.s();
            x.name = in.s();
            x.folder = in.i() != 0;
            x.size = in.l();
            x.modified = in.l();
            mark(x);
        }
        return v;
    }
    playback::Result<playback::Tags> tags(const Entry& x) override {
        if (!document(x.uri)) return disk_->tags(x);
        const int fd = descriptor(x.uri, "r");
        if (fd < 0) return playback::fail("the phone would not open this file");
        auto r = playback::readTagsFd(fd, x.name);
        ::close(fd);
        return r;
    }
    playback::Result<std::string> text(const std::string& uri, size_t most) override {
        if (!document(uri)) return disk_->text(uri, most);
        auto s = openSource(uri);
        if (!s) return std::unexpected(s.error());
        std::string o(most, '\0');
        size_t n = 0;
        while (n < most) {
            const auto got = (*s)->read(o.data() + n, int64_t(most - n));
            if (got < 0) return playback::fail("read error");
            if (!got) break;
            n += size_t(got);
        }
        o.resize(n);
        return o;
    }

private:
    // What the phone calls a ringtone, an alarm, a notification sound or a recording. Asked once for each scan.
    void look() {
        if (looked_) return;
        looked_ = true;
        JNIEnv* e = env();
        if (!e) return;
        Frame f(e);
        const auto a = static_cast<jbyteArray>(e->CallStaticObjectMethod(host, notMusic));
        if (threw(e) || !a) return;  // then the folders alone decide
        In in{text(e, a)};
        for (int n = in.i(); n > 0; --n) sounds_.insert(library::phonePath(in.s()));
    }
    void mark(Entry& x) const { x.notMusic = !x.folder && !sounds_.empty() && sounds_.contains(library::phonePath(x.uri)); }
    bool looked_ = false;
    std::unordered_set<std::string> sounds_;
    static std::string text(JNIEnv* e, jbyteArray a) { return ::text(e, a); }
    std::unique_ptr<FileTree> disk_ = library::diskTree();
};

// The phone's own web client, so that certificates are checked by the phone.
class Web : public playback::ByteSource {
public:
    explicit Web(jobject o) : o_(o) {}
    ~Web() override {
        interrupt();
        if (JNIEnv* e = env()) {
            if (buf_) e->DeleteGlobalRef(buf_);
            e->DeleteGlobalRef(o_);
        }
    }
    int64_t read(void* to, int64_t n) override {
        JNIEnv* e = env();
        if (!e) return -1;
        if (!buf_) {
            jbyteArray a = e->NewByteArray(kBlock);
            buf_ = static_cast<jbyteArray>(e->NewGlobalRef(a));
            e->DeleteLocalRef(a);
        }
        const jint got = e->CallStaticIntMethod(host, webRead, o_, buf_, jint(std::min<int64_t>(n, kBlock)));
        if (threw(e)) return -1;
        if (got > 0) e->GetByteArrayRegion(buf_, 0, got, static_cast<jbyte*>(to));
        return got;
    }
    std::string header(const std::string& name) const override {
        JNIEnv* e = env();
        if (!e) return {};
        Frame f(e);
        const auto a = static_cast<jbyteArray>(e->CallStaticObjectMethod(host, webHeader, o_, bytes(e, name)));
        return threw(e) ? std::string() : text(e, a);
    }
    int64_t size() const override {
        const auto n = header("content-length");
        return n.empty() ? -1 : std::atoll(n.c_str());
    }
    void interrupt() override {
        if (closed_.exchange(true)) return;
        if (JNIEnv* e = env()) {
            e->CallStaticVoidMethod(host, webClose, o_);
            threw(e);
        }
    }

private:
    static constexpr jint kBlock = 16384;
    jobject o_;
    jbyteArray buf_ = nullptr;
    std::atomic<bool> closed_{false};
};
playback::Result<playback::SourcePtr> openWeb(const playback::WebRequest& q) {
    JNIEnv* e = env();
    if (!e) return playback::fail("no Java");
    Frame f(e);
    jobject o = e->CallStaticObjectMethod(host, webOpen, bytes(e, q.url), jlong(q.offset), bytes(e, q.userAgent), jint(q.timeoutMs));
    if (threw(e) || !o) return playback::fail("the station did not answer");
    return std::make_shared<Web>(e->NewGlobalRef(o));
}

// Asks the phone for its unmixed way to a USB device first, when the listener wants that.
class PhoneOutput : public playback::Output {
public:
    explicit PhoneOutput(std::unique_ptr<Output> o) : o_(std::move(o)) {}
    playback::Result<playback::OutputInfo> open(const playback::OutputRequest& q) override {
        static std::atomic<bool> asked{false};
        int bits = 0;
        if (q.straight || asked) {
            asked = q.straight;
            if (JNIEnv* e = env()) {
                bits = e->CallStaticIntMethod(host, straight, jint(q.straight ? q.sampleRate : 0));
                if (threw(e)) bits = 0;
            }
        }
        if (!q.straight) return o_->open(q);
        if (bits) {
            auto x = q;
            x.format = bits == 16 ? playback::SampleFormat::S16 : bits == 24 ? playback::SampleFormat::S24 : playback::SampleFormat::S32;
            x.exactRate = true;
            auto r = o_->open(x);
            if (r && r->format == x.format) {
                r->note = "Exact USB sound";
                return r;
            }
        }
        auto r = o_->open(q);
        if (r) r->note = "The phone has no exact way for this device and song";
        return r;
    }
    bool start(playback::RenderFn f, void* u) override { return o_->start(f, u); }
    void stop() override { o_->stop(); }
    void close() override { o_->close(); }
    double latencySec() const override { return o_->latencySec(); }
    bool lost() const override { return o_->lost(); }

private:
    std::unique_ptr<Output> o_;
};

std::mutex openM;
std::unique_ptr<Session> live;

// The visuals: one show for the whole app, whichever screen it is on. Made when they are first turned on, and kept.
struct Pictures {
    visuals::Stage stage;
    visuals::Window window;
    Pictures(visuals::Files f, visuals::Heart h) : stage(std::move(f), std::random_device{}()), window(stage, std::move(h)) {}
};
std::mutex picturesM;
std::atomic<Pictures*> pictures;

// The USB DAC we took from the phone. Kept from song to song; given back when another output is used or on a pause.
std::mutex dacM;
std::shared_ptr<playback::UsbDac> dac;
void tellDac(const std::string& message) {  // empty = given back
    if (JNIEnv* e = env()) {
        Frame f(e);
        e->CallStaticVoidMethod(host, usbHeld, message.empty() ? nullptr : bytes(e, message));
        threw(e);
    }
}
void turnDac(double db) {  // 0 is the loudest
    if (!dac || !live) return;
    if (dac->hasVolume()) dac->setVolume(dac->loudestDb() + db);
    live->player().setVolume(dac->hasVolume() ? 1.0f : db <= -90 ? 0.0f : float(std::pow(10, db / 20)));
}
void dropDac() {
    std::lock_guard g(dacM);
    if (!dac || dac.use_count() > 1) return;  // still sounding
    dac.reset();
    if (live) live->player().setVolume(1);
    tellDac({});
}
class DacOutput : public playback::Output {
public:
    playback::Result<playback::OutputInfo> open(const playback::OutputRequest& q) override {
        auto r = hold();
        if (!r) return std::unexpected(r.error());
        o_ = playback::makeUsb(*r);
        return o_->open(q);
    }
    bool start(playback::RenderFn f, void* u) override { return o_ && o_->start(f, u); }
    void stop() override { if (o_) o_->stop(); }
    void close() override { if (o_) o_->close(); }
    double latencySec() const override { return o_ ? o_->latencySec() : 0; }
    bool lost() const override { return o_ && o_->lost(); }

private:
    static playback::Result<std::shared_ptr<playback::UsbDac>> hold() {
        std::lock_guard g(dacM);
        if (dac && dac->here()) return dac;
        if (dac) {
            dac.reset();
            tellDac({});
        }
        JNIEnv* e = env();
        if (!e) return playback::fail("no Java");
        Frame f(e);
        const auto a = static_cast<jbyteArray>(e->CallStaticObjectMethod(host, usbOpen));
        if (threw(e) || !a) return playback::fail("The phone would not open the USB DAC");
        In in{text(e, a)};
        const int fd = in.i();
        const auto said = in.s();  // the DAC's name, or why not
        if (fd < 0) return playback::fail(said);
        const auto parts = in.s();
        const double db = in.d();
        auto r = playback::UsbDac::open(playback::openUsbPort(fd), std::span(reinterpret_cast<const uint8_t*>(parts.data()), parts.size()), said);
        if (!r) return r;
        dac = std::move(*r);
        turnDac(db);  // before the first note
        Out o;
        o.s(said).i(dac->hasVolume());
        tellDac(o.b);
        return dac;
    }
    std::unique_ptr<Output> o_;
};

std::atomic<bool> cancelScan{false}, cancelAnalysis{false};
std::atomic<double> analyzed{0};
std::mutex analyzeM;
std::mutex scanM;
library::ScanProgress scanNow;

void putSong(Out& o, const library::Song& s) {
    o.l(s.id).s(s.title).s(s.artist).s(s.album).s(s.albumArtist).s(s.composer).s(s.genre).i(s.year).i(s.track).i(s.disc).l(s.lengthMs)
        .s(s.type()).i(s.liked).i(s.stars).i(s.plays).i(s.kbps).i(s.sampleRate).i(s.channels).l(s.size).l(s.added).l(s.lastPlayed)
        .s(s.uri).s(s.name).s(s.folder).s(s.coverUri).s(s.lyricsUri).i(s.stream);
}
void putGroups(Out& o, const std::vector<library::GroupRow>& v) {
    o.i(int64_t(v.size()));
    for (const auto& g : v) o.s(g.key).s(g.title).s(g.subtitle).i(g.songs).i(g.groups).l(g.lengthMs).i(g.year).l(g.coverSong);
}
template <class T>
void need(const playback::Result<T>& r) {
    if (!r) throw std::runtime_error(r.error().message);
}

// How many knobs there are. Named here because the message `kKnobs` below hides the count of the same name.
constexpr int kKnobCount = int(Knob::BandWidth) + 1;
enum Do {
    kOpen, kNow, kPlayList, kPlayQueue, kTransport, kSeek, kSkip, kRepeat, kShuffle, kSleep, kEnqueue, kSave,
    kIds, kSongs, kGroups, kFolders, kCounts, kLike, kStars, kResetStats, kForget, kBookmark, kBookmarks, kDropBookmark,
    kRoots, kSetRoots, kScan, kScanStop, kScanNow, kSongByUri,
    kNewPlaylist, kRenamePlaylist, kDropPlaylist, kAddTo, kItems, kMoveItems, kRemoveItems, kSortItems, kNoDoubles, kExport, kImport, kAddStream, kEditStream,
    kOptions, kOption, kSetOption, kGet, kSet,
    kKnobs, kTurn, kAddBand, kRemoveBand, kPresets, kLoadPreset, kSavePreset, kDropPreset, kReverbs, kLoadReverb, kCurve, kMeters,
    kShape, kCover, kLyrics, kDuck, kBackup, kRestore,
    kRenamePreset, kExportPresets, kImportPresets, kAssign, kAssigned, kDevice,
    kPhonesLoad, kPhonesFind, kPhonesSuggest, kPhonesUse, kTags, kWriteTags,
    kAnalyze, kAnalyzeStop, kAnalyzeNow, kScore, kDacVolume, kDacRest, kPlaceOf, kAlbumsOf, kSpread, kPresetCurve, kSession, kVisuals, kOpenFile, kLeftOut, kForgetFile,
};

void act(int what, In& in, Out& o) {
    if (what == kOpen) {
        std::lock_guard g(openM);
        if (live) return;
        Host h;
        h.open = openSource;
        h.web = openWeb;
        h.makeOutput = [](playback::Driver d) -> std::unique_ptr<playback::Output> {
            if (d == playback::Driver::Usb) return std::make_unique<DacOutput>();
            dropDac();
            auto o = playback::makeOutput(d);
            return o ? std::make_unique<PhoneOutput>(std::move(o)) : nullptr;
        };
        auto r = Session::open(in.s(), std::move(h));
        need(r);
        live = std::move(*r);
        live->setListener([](Event ev, const std::string& t) {
            if (JNIEnv* e = env()) {
                Frame f(e);
                e->CallStaticVoidMethod(host, onEvent, jint(ev), bytes(e, t));
                threw(e);
            }
        });
        return;
    }
    if (!live) throw std::runtime_error("the player is not open");
    Session& s = *live;
    Library& lib = s.library();
    switch (what) {
        case kNow: {
            const auto n = s.now();
            const auto& t = n.sound;
            o.l(n.song).i(int(t.state)).l(int64_t(t.positionSec * 1000)).l(t.durationSec < 0 ? -1 : int64_t(t.durationSec * 1000)).s(n.format())
                .s(n.list.text()).i(n.place).i(n.count).i(n.queue).i(int(n.repeat)).i(int(n.shuffle)).i(n.sleepSec).i(n.sleepAfterSong)
                .s(t.streamTitle).s(t.stationName).l(int64_t(t.trackSerial))
                .s(playback::name(t.output.driver)).s(t.output.deviceName).s(t.output.note).i(t.output.sampleRate).s(playback::name(t.output.format)).i(t.engineRate)
                .i(t.resampling).i(t.untouched).d(t.gainDb).d(t.latencySec).l(t.underruns).i(t.source.sampleRate).i(t.source.bits).i(t.source.channels)
                .s(t.source.codec).l(t.source.bitRate).i(t.output.bufferFrames).i(t.output.lowLatency).i(t.output.exclusive);
            return;
        }
        case kPlayList: { const auto r = in.list(); o.i(s.playList(r, in.l())); return; }
        case kPlayQueue: o.i(s.playQueue(in.i())); return;
        case kTransport:
            switch (in.i()) {
                case 0: return s.playPause();
                case 1: return s.play();
                case 2: return s.pause();
                case 3: return s.stop();
                case 4: return s.next();
                case 5: return s.previous();
                case 6: return s.nextList();
                case 7: return s.previousList();
            }
            return;
        case kSeek: return s.seek(in.l());
        case kSkip: return s.skip(in.l());
        case kRepeat: return s.setRepeat(Repeat(std::clamp(in.i(), 0, 5)));
        case kShuffle: return s.setShuffle(Shuffle(std::clamp(in.i(), 0, 4)));
        case kSleep: { const int sec = in.i(); return s.sleep(sec, in.i()); }
        case kEnqueue: { const auto v = in.ls(); return s.enqueue(v, in.i()); }
        case kSave: return s.save();

        case kIds: { const auto v = lib.songIds(in.list()); o.i(int64_t(v.size())); for (const auto x : v) o.l(x); return; }
        case kSongs: { const auto v = lib.songs(in.ls()); o.i(int64_t(v.size())); for (const auto& x : v) putSong(o, x); return; }
        case kGroups: { const auto k = Kind(in.i()); const auto q = in.s(); const auto by = library::GroupSort(in.i()); return putGroups(o, lib.groups(k, q, by, in.i())); }
        case kFolders: return putGroups(o, lib.foldersIn(in.s()));
        case kCounts: { const auto c = lib.counts(); o.i(library::kKinds); for (int i = 0; i < library::kKinds; ++i) o.i(c.contains(Kind(i)) ? c.at(Kind(i)) : 0); return; }
        case kLike: { const auto id = in.l(); lib.like(id, in.i()); return; }
        case kStars: { const auto id = in.l(); lib.setStars(id, in.i()); return; }
        case kResetStats: lib.resetStats(); return s.listsChanged();
        case kForget: lib.forget(in.l()); return s.listsChanged();
        case kBookmark: { const auto id = in.l(), at = in.l(); const auto note = in.s(); lib.addBookmark(id, at, note, in.l()); return; }
        case kBookmarks: { const auto v = lib.bookmarks(); o.i(int64_t(v.size())); for (const auto& b : v) o.l(b.id).l(b.song).l(b.positionMs).l(b.made).s(b.note); return; }
        case kDropBookmark: lib.removeBookmark(in.l()); return;

        case kRoots: { const auto v = lib.roots(); o.i(int64_t(v.size())); for (const auto& x : v) o.s(x); return; }
        case kSetRoots: { std::vector<std::string> v(size_t(in.i())); for (auto& x : v) x = in.s(); return lib.setRoots(v); }
        case kScan: {
            cancelScan = false;
            PhoneTree tree;
            auto r = s.scan(tree, in.i(), &cancelScan, [](const library::ScanProgress& p) { std::lock_guard g(scanM); scanNow = p; });
            need(r);
            o.i(r->songs).i(r->added).i(r->changed).i(r->gone).i(int64_t(r->unreadableRoots.size())).i(int64_t(r->problems.size())).i(r->canceled).i(r->out).i(r->tooShort).i(r->notMusic).i(r->stems);
            for (const auto& [f, why] : r->problems) o.s(f).s(why);
            return;
        }
        case kScanStop: cancelScan = true; return;
        case kScanNow: { std::lock_guard g(scanM); o.i(scanNow.found).i(scanNow.read).s(scanNow.now); return; }
        case kLeftOut: {
            const auto v = lib.leftOut();
            o.i(int64_t(v.size()));
            for (const auto& x : v) o.s(x.uri).s(x.name).s(x.path).l(x.size).i(x.why);
            return;
        }
        case kForgetFile: lib.forgetFile(in.s()); return;
        case kOpenFile: { PhoneTree tree; const auto uri = in.s(); o.i(s.playFile(tree, uri, in.s())); return; }
        case kSongByUri: { const auto x = lib.songByUri(in.s()); o.l(x ? x->id : 0); return; }

        case kNewPlaylist: { auto r = lib.makePlaylist(in.s()); need(r); o.l(*r); return; }
        case kRenamePlaylist: { const auto id = in.l(); need(lib.renamePlaylist(id, in.s())); return; }
        case kDropPlaylist: lib.removePlaylist(in.l()); return s.listsChanged();
        case kAddTo: { const auto id = in.l(); const auto v = in.ls(); return s.addToPlaylist(id, v); }
        case kItems: { const auto v = lib.items(in.l()); o.i(int64_t(v.size())); for (const auto x : v) o.l(x); return; }
        case kMoveItems: { const auto id = in.l(); const auto v = in.is(); lib.moveItems(id, v, in.i()); return s.listsChanged(); }
        case kRemoveItems: { const auto id = in.l(); lib.removeItems(id, in.is()); return s.listsChanged(); }
        case kSortItems: { const auto id = in.l(); const auto by = Sort(in.i()); lib.sortItems(id, by, in.i()); return s.listsChanged(); }
        case kNoDoubles: o.i(lib.removeDoubles(in.l())); return s.listsChanged();
        case kExport: o.s(lib.exportPlaylist(in.l())); return;
        case kImport: { const auto name = in.s(); auto r = lib.importPlaylist(name, playback::toUtf8(in.s())); need(r); o.l(r->playlist).i(r->found).i(int64_t(r->notFound.size())); return; }
        case kAddStream: { const auto url = in.s(); auto r = lib.addStream(url, in.s()); need(r); o.l(*r); return; }
        case kEditStream: { const auto id = in.l(); const auto url = in.s(); lib.editStream(id, url, in.s()); return; }

        case kOptions: {
            const int kind = in.i();  // below 0: all of them. Else only what one kind of output can have for itself
            const auto shown = [&](const auto& x) { return x.who != Option::For::Pc && (kind < 0 || std::string_view(x.id).starts_with("out.")); };
            o.i(std::ranges::count_if(options(), shown));
            for (const auto& x : options()) {
                if (!shown(x)) continue;
                const auto id = kind < 0 ? std::string(x.id) : x.id + std::string("@") + char('0' + kind);
                o.s(id).s(x.page).s(x.title).s(x.help).i(int(x.kind)).s(x.standard).s(s.option(id)).i(int64_t(x.choices.size()));
                for (const auto* c : x.choices) o.s(c);
                o.d(x.least).d(x.most).d(x.step).s(x.unit);
            }
            return;
        }
        case kOption: o.s(s.option(in.s())); return;
        case kSetOption: { const auto id = in.s(); o.i(s.setOption(id, in.s())); return; }
        case kGet: o.s(lib.get("ui." + in.s()).value_or("")); return;
        case kSet: { const auto k = in.s(); lib.set("ui." + k, in.s()); return; }

        case kKnobs: {
            const int sliders = int(s.knob(Knob::Sliders)), bands = s.sound().parametricCount;
            o.s(s.preset()).i(s.presetChanged()).i(sliders).i(bands).i(int(Knob::SliderFreq));
            for (int k = 0; k < int(Knob::SliderFreq); ++k) o.d(s.knob(Knob(k)));
            for (int i = 0; i < sliders; ++i) o.d(s.knob(Knob::SliderFreq, i)).d(s.knob(Knob::SliderGain, i));
            for (int i = 0; i < bands; ++i) for (int k = int(Knob::BandType); k < kKnobCount; ++k) o.d(s.knob(Knob(k), i));
            return;
        }
        case kTurn: { const int k = in.i(); const double v = in.d(); if (k >= 0 && k < kKnobCount) s.turn(Knob(k), v, in.i()); return; }
        case kAddBand: o.i(s.addBand()); return;
        case kRemoveBand: return s.removeBand(in.i());
        case kPresets: { const auto v = s.presets(); o.i(s.builtIns()).i(int64_t(v.size())); for (const auto& p : v) o.s(p.name); return; }
        case kLoadPreset: o.i(s.loadPreset(in.s())); return;
        case kSavePreset: o.i(s.savePreset(in.s())); return;
        case kDropPreset: o.i(s.removePreset(in.s())); return;
        case kReverbs: { const auto v = s.reverbs(); o.i(int64_t(v.size())); for (const auto& p : v) o.s(p.name); return; }
        case kLoadReverb: o.i(s.loadReverb(in.s())); return;
        case kCurve: { const auto v = s.curve(in.i()); o.i(int64_t(v.size())); for (const float x : v) o.f(x); return; }
        case kMeters: {
            const auto m = s.meters(in.i());
            o.f(m.level.peakLeftDb).f(m.level.peakRightDb).f(m.level.limiterDb).f(m.level.compressorDb).i(m.level.limitLight).i(int64_t(m.bars.size()));
            for (const float x : m.bars) o.f(x);
            return;
        }
        case kShape: { const auto v = s.shape(in.l()); o.i(int64_t(v.size())); for (const float x : v) o.f(x); return; }
        case kCover: {  // picture inside the file, or else the one in its folder
            const auto x = lib.song(in.l());
            if (!x || x->stream) return void(o.s(""));
            std::optional<playback::Picture> p;
            if (!document(x->uri)) p = playback::readPicture(x->uri);
            else if (const int fd = descriptor(x->uri, "r"); fd >= 0) {
                p = playback::readPictureFd(fd, x->name);
                ::close(fd);
            }
            if (p && !p->data.empty()) return void(o.s(p->data));
            if (x->coverUri.empty()) return void(o.s(""));
            auto t = PhoneTree().text(x->coverUri, 20 << 20);
            o.s(t ? *t : "");
            return;
        }
        case kLyrics: {
            const auto x = lib.song(in.l());
            std::string t;
            if (x && !x->lyricsUri.empty()) if (auto r = PhoneTree().text(x->lyricsUri, 2 << 20)) t = playback::toUtf8(*r);
            if (x && t.empty() && !x->stream) if (auto r = PhoneTree().tags({x->uri, x->name})) t = r->lyrics;
            const auto y = playback::parseLyrics(t);
            o.i(y.synced).i(int64_t(y.lines.size()));
            for (const auto& z : y.lines) o.l(z.ms).s(z.text);
            return;
        }
        case kDuck: { const double v = in.d(); s.player().setDuck(float(v)); return; }
        case kBackup: { const auto path = in.s(); s.save(); need(lib.backup(path, unsigned(in.i()))); return; }
        case kRestore: { const auto path = in.s(); auto r = s.restore(path, unsigned(in.i())); need(r); o.i(*r); return; }
        case kPresetCurve: { const auto name = in.s(); const auto v = s.presetCurve(name, in.i()); o.i(int64_t(v.size())); for (const float x : v) o.f(x); return; }
        case kVisuals: {
            auto* p = pictures.load();
            if (!p) throw std::runtime_error("the visuals are not open");
            auto& v = p->stage;
            const auto list = [&](const auto& l) { o.i(int64_t(l.size())); for (const auto& [a, b] : l) o.s(a).s(b); };
            enum { kNowShowing, kRules, kVotes, kNext, kVote, kStart, kPicture, kLiked, kOut, kLooks, kBringBack, kRetry };
            switch (in.i()) {
                case kNowShowing: {
                    const auto n = v.playing();
                    o.s(n.id).s(n.look).s(n.name).i(n.liked).i(n.waiting).i(n.left).l(n.pictures).f(n.scale).d(n.perSecond).f(n.shake).f(n.shine).i(n.canShine);
                    return list(n.leftOut);
                }
                case kRules: {
                    visuals::Rules r;
                    r.seconds = in.i(), r.onlyLiked = in.i(), r.calm = in.i(), r.hot = in.i(), r.shake = float(in.i()) / 100, r.shine = float(in.i()) / 100;
                    v.rules(r);
                    break;
                }
                case kVotes: {  // a kept text goes in ("" = nobody voted yet), or only the one now comes out
                    if (in.i()) v.votes(in.s());
                    o.s(v.votes());
                    break;
                }
                case kNext: v.next(); break;
                case kVote: { const auto id = in.s(); v.vote(id, in.i()); o.s(v.votes()); break; }
                case kStart: o.i(v.start(in.s())); break;
                case kPicture: {
                    const int w = in.i(), h = in.i(), real = in.i();
                    const auto s = in.s();
                    v.picture({s.begin(), s.end()}, w, h, real);
                    break;
                }
                case kLiked: return list(v.liked());
                case kOut: return list(v.out());
                case kLooks: {
                    const auto l = v.looks();
                    o.i(int64_t(l.size()));
                    for (const auto& x : l) o.s(x.id).s(x.name);
                    return;
                }
                case kBringBack: v.bringBack(in.s()); o.s(v.votes()); break;
                case kRetry: v.retry(); break;
            }
            p->window.wake();
            return;
        }
        case kSession: { const int id = in.i(); if (id > 0) playback::setPhoneSession(id); o.i(playback::phoneSession()); return; }
        case kSpread: { const double low = in.d(); o.i(s.spreadSliders(low, in.d())); return; }
        case kAlbumsOf: { const auto k = Kind(in.i()); return putGroups(o, lib.albumsOf(k, in.s())); }
        case kPlaceOf: { const auto l = in.list(); o.i(lib.placeOf(l, char(in.i()))); return; }
        case kRenamePreset: { const auto from = in.s(); o.i(s.renamePreset(from, in.s())); return; }
        case kExportPresets: o.s(s.exportPresets(in.s())); return;
        case kImportPresets: { const auto name = in.s(); auto r = s.importPresets(name, playback::toUtf8(in.s())); need(r); o.i(int64_t(r->size())); for (const auto& n : *r) o.s(n); return; }
        case kAssign: { const auto w = Session::With(std::clamp(in.i(), 0, 2)); const auto key = in.s(); return s.assignPreset(w, key, in.s()); }
        case kAssigned: { const auto w = Session::With(std::clamp(in.i(), 0, 2)); o.s(s.assignedPreset(w, in.s())); return; }
        case kDevice: { const auto id = in.s(); return s.setDevice(id, dsp::OutputKind(std::clamp(in.i(), 0, dsp::kOutputKinds - 1))); }
        case kPhonesLoad: { const auto f = in.s(); o.i(s.loadHeadphones({reinterpret_cast<const uint8_t*>(f.data()), f.size()})); return; }
        case kPhonesFind:
        case kPhonesSuggest: {
            const auto v = what == kPhonesFind ? s.searchHeadphones(in.s()) : s.suggestHeadphones(in.s());
            o.i(int64_t(v.size()));
            for (const auto& x : v) o.i(x.index).s(x.name).s(x.source).s(x.rig);
            return;
        }
        case kPhonesUse: { const int i = in.i(); const bool sliders = in.i(); o.s(s.useHeadphone(i, sliders, in.i())); return; }
        case kTags: {
            const auto x = lib.song(in.l());
            if (!x || x->stream) throw std::runtime_error("this song has no file");
            auto t = PhoneTree().tags({x->uri, x->name});
            need(t);
            o.s(t->title).s(t->artist).s(t->album).s(t->albumArtist).s(t->composer).s(t->genre).i(t->year).i(t->track).i(t->disc).s(t->comment).s(t->lyrics);
            return;
        }
        case kWriteTags: {  // where to write, the file's name, then only the fields to change: number and text
            const auto uri = in.s(), name = in.s();
            playback::TagEdit t;
            for (int n = in.i(); n > 0; --n) {
                const int field = in.i();
                auto v = in.s();
                std::optional<std::string>* texts[] = {&t.title, &t.artist, &t.album, &t.albumArtist, &t.composer, &t.genre, nullptr, nullptr, nullptr, &t.comment, &t.lyrics};
                std::optional<int>* numbers[] = {&t.year, &t.track, &t.disc};
                if (field == 11) t.picture = playback::Picture{v.starts_with("\x89PNG") ? "image/png" : "image/jpeg", v};
                else if (field >= 6 && field <= 8) *numbers[field - 6] = std::max(0, std::atoi(v.c_str()));
                else if (field >= 0 && field < 11) *texts[field] = std::move(v);
            }
            if (!document(uri)) return need(playback::writeTags(uri, t));
            const int fd = descriptor(uri, "rw");
            if (fd < 0) throw std::runtime_error("the phone does not allow changes to this file");
            auto r = playback::writeTagsFd(fd, name, t);
            ::close(fd);
            return need(r);
        }
        case kAnalyze: {
            cancelAnalysis = true;  // only the newest one counts
            std::lock_guard g(analyzeM);
            cancelAnalysis = false;
            analyzed = 0;
            auto r = s.analyze(in.l(), &cancelAnalysis, [](double p) { analyzed = p; });
            need(r);
            const auto& a = *r;
            o.d(a.seconds).i(a.file.sampleRate).i(a.file.bits).i(a.file.channels).i(a.file.lossless).d(a.lufs).d(a.range).d(a.momentaryMax).d(a.momentaryAt).d(a.shortMax).d(a.shortAt).d(a.gainDb);
            for (const auto& v : {a.peakDb, a.truePeakDb, a.rmsDb, a.dc}) o.d(v[0]).d(v[1]);
            o.d(a.crestDb).d(a.plr).i(a.dr).l(a.clips).d(a.clipAt).d(a.silenceStart).d(a.silenceEnd).d(a.longestGap).d(a.longestGapAt).i(a.gaps)
                .d(a.correlation).d(a.correlationMin).d(a.midDb).d(a.sideDb).d(a.monoLossDb);
            for (const double b : a.bands) o.d(b);
            o.d(a.cutoffHz).i(a.usedBits).i(a.looksLossy).i(a.looksUpsampled).i(a.padded).i(int64_t(a.loudness.size()));
            for (const float x : a.loudness) o.f(x);
            o.i(a.columns).i(playback::Analysis::kRows).s(std::string(a.picture.begin(), a.picture.end()));
            return;
        }
        case kAnalyzeStop: cancelAnalysis = true; return;
        case kAnalyzeNow: o.d(analyzed); return;
        case kScore: {
            const auto r = s.score();
            o.i(r.quality).i(r.work);
            for (const auto* v : {&r.lost, &r.busy}) {
                o.i(int64_t(v->size()));
                for (const auto& x : *v) o.i(x.points).s(x.why);
            }
            return;
        }
        case kDacVolume: {
            std::lock_guard g(dacM);
            turnDac(in.d());
            return;
        }
        case kDacRest:  // paused: the phone and other apps can have it
            s.player().rest();
            dropDac();
            return;
        default: throw std::runtime_error("unknown request");
    }
}
}  // namespace

extern "C" JNIEXPORT jbyteArray JNICALL Java_com_hybridelitemafia_unleashed_player_Native_call(JNIEnv* e, jclass, jint what, jbyteArray message) {
    Out o;
    o.i(0);
    try {
        In in{text(e, message)};
        act(what, in, o);
    } catch (const std::exception& x) {
        o = {};
        o.i(1).s(x.what());
    }
    return bytes(e, o.b);
}

// What it needs: the pictures packed in the app, a folder to keep finished shaders in, and the app's version.
extern "C" JNIEXPORT void JNICALL Java_com_hybridelitemafia_unleashed_player_Native_visualsOpen(JNIEnv* e, jclass, jobject assets, jbyteArray folder, jbyteArray version) {
    std::lock_guard g(picturesM);
    if (pictures.load() || !live) return;
    AAssetManager* a = AAssetManager_fromJava(e, e->NewGlobalRef(assets));  // for as long as the app lives
    visuals::Files f;
    f.keep = text(e, folder), f.version = text(e, version);
    f.read = [a](const std::string& name) {
        std::string s;
        if (AAsset* x = AAssetManager_open(a, ("visuals/" + name).c_str(), AASSET_MODE_BUFFER)) {
            s.assign(static_cast<const char*>(AAsset_getBuffer(x)), size_t(AAsset_getLength64(x)));
            AAsset_close(x);
        }
        return s;
    };
    visuals::Heart h;
    h.state = [] {
        const auto s = live->player().status().state;
        return s == playback::PlayState::Stopped ? visuals::Sound::Nothing : s == playback::PlayState::Paused ? visuals::Sound::Paused : visuals::Sound::Playing;
    };
    h.listen = [both = std::vector<float>(size_t(visuals::Ear::kWindow) * 2)](float* mono, int n, double& rate) mutable {
        rate = live->player().status().engineRate;
        n = std::min(n, visuals::Ear::kWindow);
        if (rate <= 0 || !live->player().heard(both.data(), n)) return 0;
        for (int i = 0; i < n; ++i) mono[i] = .5f * (both[size_t(i) * 2] + both[size_t(i) * 2 + 1]);
        return n;
    };
    pictures = new Pictures(std::move(f), std::move(h));  // never taken apart: the app ends as a whole
}
extern "C" JNIEXPORT void JNICALL Java_com_hybridelitemafia_unleashed_player_Native_visualsShow(JNIEnv* e, jclass, jobject surface, jboolean on) {
    auto* p = pictures.load();
    ANativeWindow* w = p && surface ? ANativeWindow_fromSurface(e, surface) : nullptr;
    if (!w) return;
    if (on) p->window.show(w);
    else p->window.hide(w);
    ANativeWindow_release(w);
}

extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* v, void*) {
    vm = v;
    JNIEnv* e;
    if (v->GetEnv(reinterpret_cast<void**>(&e), JNI_VERSION_1_6) != JNI_OK) return JNI_ERR;
    jclass c = e->FindClass("com/hybridelitemafia/unleashed/player/Native");
    if (!c) return JNI_ERR;
    host = static_cast<jclass>(e->NewGlobalRef(c));
    onEvent = e->GetStaticMethodID(c, "onEvent", "(I[B)V");
    listFolder = e->GetStaticMethodID(c, "listFolder", "([B)[B");
    openFile = e->GetStaticMethodID(c, "openFile", "([B[B)I");
    webOpen = e->GetStaticMethodID(c, "webOpen", "([BJ[BI)Ljava/lang/Object;");
    webRead = e->GetStaticMethodID(c, "webRead", "(Ljava/lang/Object;[BI)I");
    webHeader = e->GetStaticMethodID(c, "webHeader", "(Ljava/lang/Object;[B)[B");
    webClose = e->GetStaticMethodID(c, "webClose", "(Ljava/lang/Object;)V");
    straight = e->GetStaticMethodID(c, "straight", "(I)I");
    usbOpen = e->GetStaticMethodID(c, "usbOpen", "()[B");
    usbHeld = e->GetStaticMethodID(c, "usbHeld", "([B)V");
    notMusic = e->GetStaticMethodID(c, "notMusic", "()[B");
    return e->ExceptionCheck() ? JNI_ERR : JNI_VERSION_1_6;
}
