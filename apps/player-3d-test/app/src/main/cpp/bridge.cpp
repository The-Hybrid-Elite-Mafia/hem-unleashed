// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// The test app's way from Kotlin to the player engine and the 3D scene.
#include <jni.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <android/asset_manager_jni.h>
#include <android/log.h>
#include <android/native_window_jni.h>

#include <hem/playback/player.h>
#include <hem/visualizer/visuals.h>

#include "beat.h"
#ifndef HEM_NO_3D
#include "window.h"
#endif

using namespace hem;
namespace {
struct File {  // the song the owner picked. Several readers may use it at once
    explicit File(int f) : fd(f) {}
    ~File() { close(fd); }
    const int fd;
};
class Part : public playback::ByteSource {
public:
    explicit Part(std::shared_ptr<File> f) : f_(std::move(f)) { struct stat s{}; size_ = fstat(f_->fd, &s) == 0 ? s.st_size : -1; }
    int64_t read(void* to, int64_t bytes) override { const auto n = pread(f_->fd, to, size_t(bytes), at_); if (n > 0) at_ += n; return n; }
    bool seek(int64_t to) override { if (to < 0) return false; at_ = to; return true; }
    int64_t size() const override { return size_; }
    bool seekable() const override { return size_ >= 0; }
private:
    std::shared_ptr<File> f_;
    int64_t at_ = 0, size_;
};
playback::Player* player;  // both live as long as the app
#ifndef HEM_NO_3D
rig::Window* window;
#endif
long long id = 0;
void play(std::function<playback::Result<playback::SourcePtr>()> open, std::string name) {
    playback::Track t; t.id = ++id; t.open = std::move(open); t.nameHint = std::move(name); t.followsPrevious = true;
    player->setNextTrack([t](const playback::Track&) { return std::optional(t); });  // the same song again, without a gap
    player->play(t);
}
}  // namespace

#define FN(R, name) extern "C" JNIEXPORT R JNICALL Java_com_hybridelitemafia_unleashed_truck3d_Native_##name
FN(void, start)(JNIEnv* e, jclass, jobject assets) {
    if (player) return;
    player = new playback::Player();
    playback::PlayerEvents ev; ev.trackFailed = [](const playback::Track&, const std::string& w) { __android_log_print(ANDROID_LOG_INFO, "HEM3D", "song failed: %s", w.c_str()); };
    player->setEvents(ev);
#ifndef HEM_NO_3D
    AAssetManager* a = AAssetManager_fromJava(e, e->NewGlobalRef(assets));
    auto files = [a](const std::string& name) {
        std::vector<unsigned char> b;
        if (AAsset* x = AAssetManager_open(a, ("scene/" + name).c_str(), AASSET_MODE_BUFFER)) { const auto* p = static_cast<const unsigned char*>(AAsset_getBuffer(x)); b.assign(p, p + AAsset_getLength64(x)); AAsset_close(x); }
        return b;
    };
    rig::Window::Song s;
    s.playing = [] { const auto x = player->status().state; return x == playback::PlayState::Playing; };
    s.gaps = [] { return (long long)player->status().underruns; };
    s.listen = [both = std::vector<float>(size_t(visuals::Ear::kWindow) * 2)](float* mono, int n, double& rate) mutable {
        rate = player->status().engineRate; if (rate <= 0 || !player->heard(both.data(), n)) return 0;
        for (int i = 0; i < n; ++i) mono[i] = .5f * (both[size_t(i) * 2] + both[size_t(i) * 2 + 1]);
        return n;
    };
    window = new rig::Window(files, std::move(s));
#else
    (void)e, (void)assets;
#endif
}
FN(void, surface)([[maybe_unused]] JNIEnv* e, jclass, [[maybe_unused]] jobject s) {
#ifndef HEM_NO_3D
    if (!s) return window->hide();
    if (ANativeWindow* w = ANativeWindow_fromSurface(e, s)) { window->show(w); ANativeWindow_release(w); }
#endif
}
FN(void, drag)(JNIEnv*, jclass, [[maybe_unused]] jfloat dx, [[maybe_unused]] jfloat dy) {
#ifndef HEM_NO_3D
    window->drag(dx, dy);
#endif
}
FN(void, pinch)(JNIEnv*, jclass, [[maybe_unused]] jfloat by) {
#ifndef HEM_NO_3D
    window->pinch(by);
#endif
}
FN(void, speed)(JNIEnv*, jclass, [[maybe_unused]] jboolean full, [[maybe_unused]] jboolean hot) {
#ifndef HEM_NO_3D
    window->full(full); window->hot(hot);
#endif
}
FN(void, beat)(JNIEnv*, jclass) {
    static const std::string b = rig::ourBeat(); play([] { return playback::openMemory(b); }, "beat.wav");
}
FN(void, song)(JNIEnv* e, jclass, jint fd, jstring name) {  // takes the descriptor
    const char* n = e->GetStringUTFChars(name, nullptr); std::string s = n; e->ReleaseStringUTFChars(name, n); auto f = std::make_shared<File>(fd);
    play([f]() -> playback::Result<playback::SourcePtr> { return std::make_shared<Part>(f); }, s);
}
FN(void, pause)(JNIEnv*, jclass) { player->pause(); }
FN(void, resume)(JNIEnv*, jclass) { player->resume(); }
// 0 state (0 nothing, 1 loading, 2 playing, 3 paused), 1 gaps, 2 pictures a second, 3 slowest ms, 4 chip ms, 5 drawn size, 6 width, 7 height, 8 level, 9 resting, 10 why it draws less, 11 the first pictures are there
FN(void, numbers)(JNIEnv* e, jclass, jfloatArray out) {
    const auto s = player->status(); jfloat v[12] = {float(int(s.state)), float(s.underruns)};
#ifndef HEM_NO_3D
    const auto n = window->numbers(); const jfloat w[] = {n.perSecond, n.slowestMs, n.chipMs, n.scale, float(n.width), float(n.height), float(n.level), float(n.resting), float(n.why), float(n.ready)}; std::copy(std::begin(w), std::end(w), v + 2);
#endif
    e->SetFloatArrayRegion(out, 0, 12, v);
}
FN(jstring, error)(JNIEnv* e, jclass) {
#ifndef HEM_NO_3D
    return e->NewStringUTF(window->error().c_str());
#else
    return e->NewStringUTF("");
#endif
}
