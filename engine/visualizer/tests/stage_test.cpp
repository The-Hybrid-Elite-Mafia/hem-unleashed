// HEM Unleashed visuals. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Runs the whole show without a window: changing by itself, votes, picking, photos, all kicked out, a lost context,
// a phone that can not tell when a shader is ready, broken looks, and finished shaders kept on disk.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>

#include "hem/visualizer/stage.h"
using namespace hem::visuals;
namespace fs = std::filesystem;

int bad = 0;
#define CHECK(ok) check(bool(ok), __LINE__, #ok)
void check(bool ok, int line, const char* what) { if (!ok) ++bad, std::printf("FAILED line %d: %s\n", line, what); }
std::string read(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::ostringstream o; o << f.rdbuf(); return o.str(); }

EGLDisplay dpy;
EGLConfig config;
const int kW = 90, kH = 160;
struct Context {
    EGLContext mine, second;
    unsigned tex = 0, view = 0;
    Context() {
        const int es3[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
        mine = eglCreateContext(dpy, config, EGL_NO_CONTEXT, es3), second = eglCreateContext(dpy, config, mine, es3);
        eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, mine);
        glGenTextures(1, &tex), glBindTexture(GL_TEXTURE_2D, tex), glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 400, 400, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glGenFramebuffers(1, &view), glBindFramebuffer(GL_FRAMEBUFFER, view), glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    }
    ~Context() { eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT), eglDestroyContext(dpy, second), eglDestroyContext(dpy, mine); }
    std::function<bool(bool)> attach() {
        return [this](bool on) {
            eglBindAPI(EGL_OPENGL_ES_API);
            const bool ok = eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, on ? second : EGL_NO_CONTEXT);
            if (!on) eglReleaseThread();
            return ok;
        };
    }
};
struct Runner {
    Context c;
    Stage& s;
    Ear ear;
    double t = 0;
    Runner(Stage& st, bool helper = false) : s(st) { s.begin(helper ? c.attach() : nullptr); }
    ~Runner() { s.end(false); }
    void frame(int w = kW, int h = kH, double dt = 1 / 60.) {
        std::vector<float> x(2048);
        for (int i = 0; i < 2048; ++i) x[size_t(i)] = float(.6 * std::sin(2 * M_PI * 60 * (t + i / 48000.)) * std::exp(-14 * std::fmod(t, .5)));
        t += dt;
        glBindFramebuffer(GL_FRAMEBUFFER, c.view), s.frame(ear.step(x.data(), 2048, 48000, dt), w, h, dt, 1 / 60.);
        CHECK(glGetError() == GL_NO_ERROR);
    }
    // until something is true, at most `most` seconds of real time
    bool until(const std::function<bool()>& f, double most = 60) {
        const auto t0 = std::chrono::steady_clock::now();
        while (!f()) {
            frame();
            if (std::chrono::steady_clock::now() - t0 > std::chrono::duration<double>(most)) return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return true;
    }
    double light() {
        std::vector<std::uint8_t> px(kW * kH * 4);
        glBindFramebuffer(GL_FRAMEBUFFER, c.view), glReadPixels(0, 0, kW, kH, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        double l = 0;
        for (size_t i = 0; i < px.size(); ++i) if (i % 4 != 3) l += px[i];
        return l / (kW * kH * 3 * 255.);
    }
};

int main(int argc, char** argv) {
    const fs::path here = argc > 1 ? argv[1] : "show";
    const fs::path keep = fs::temp_directory_path() / ("hem-stage-" + std::to_string(std::random_device{}()));
    dpy = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
    if (!eglInitialize(dpy, nullptr, nullptr)) return std::printf("no graphics here\n"), 1;
    eglBindAPI(EGL_OPENGL_ES_API);
    const int want[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, 0, EGL_NONE};
    int some = 0;
    eglChooseConfig(dpy, want, &config, 1, &some);
    const auto asset = [here](const std::string& n) { return read(here / n); };
    const Files files{asset, keep.string(), "test 1"};
    std::string had;

    {  // the lists, names and votes: no drawing yet
        Stage s(files, 1);
        CHECK(s.looks().size() == 51 && s.playing().left == 430 - [&] { int n = 0; const std::string t = asset("show.json"); for (size_t a = 0; (a = t.find("[\"photo-", a)) != t.npos; ++a) ++n; return n; }());
        CHECK(s.name("big-rig-7") == "My Big Rig 1" && s.name("glow-woods-4") == "Glow Woods 4" && s.name("glow-woods-1") == "Glow Woods" && s.name("planet-tunnel-1") == "Photo Tunnel");
        CHECK(s.liked().size() == 1 && s.liked()[0].first == "big-rig-7" && s.votes() == "big-rig-7|");
        s.vote("wax-1", 1), s.vote("wax-2", -1), s.vote("nothing-9", 1);
        CHECK(s.votes() == "big-rig-7 wax-1|wax-2" && s.out().size() == 1);
        s.vote("wax-1", 0), s.vote("big-rig-7", 0);
        CHECK(s.votes() == "|wax-2");
        s.votes("|");  // voted, and nothing left: not the same as never voted
        CHECK(s.liked().empty());
        s.votes("wax-1|wax-2 wax-3");
        CHECK(s.out().size() == 2);
        s.bringBack("wax-2");
        CHECK(s.out().size() == 1);
        s.bringBack("");
        CHECK(s.out().empty() && s.votes() == "wax-1|");
    }
    {  // the groove: each version's own, times the slider, a quarter without animations. One that is gone is skipped quietly
        Stage s(files, 11);
        Runner r(s);
        const auto on = [&](const char* id, Rules rule) { rule.seconds = 0; s.rules(rule); CHECK(s.start(id)); CHECK(r.until([&] { return s.playing().id == id && !s.busy(); })); return s.playing().shake; };
        const auto near = [](float a, double b) { return std::abs(a - b) < 1e-4; };
        CHECK(near(on("wild-bloom-1", {}), .75) && near(on("silk-riot-1", {}), 1));
        CHECK(near(on("wild-bloom-1", {.shake = 2}), 1.5) && near(on("wild-bloom-1", {.shake = 0}), 0) && near(on("silk-riot-1", {.calm = true, .shake = 2}), .5));
        CHECK(near(on("silk-riot-1", {.shake = NAN}), 1) && near(on("silk-riot-1", {.shake = 99}), 2));
        // the 3D shine: the version's own times the slider. His own truck stays plain, and looks without it say so
        const auto shine = [&](const char* id, float v) { on(id, {.shine = v}); return s.playing().shine; };
        CHECK(near(shine("wax-1", 1), 1) && s.playing().canShine && near(shine("wax-1", .25f), .25) && near(shine("wax-1", 0), 0) && s.playing().canShine);
        CHECK(near(shine("big-rig-7", 1), 0) && !s.playing().canShine && near(shine("wax-1", 7), 1) && near(shine("wax-1", NAN), 1));
        for (const char* id : {"rig-3d-1", "woods-3d-1", "drive-3d-1", "planet-3d-6", "shroom-3d-1", "wax-3d-1", "temple-3d-1", "rain-3d-1", "guitar-3d-1", "garden-3d-6", "shroom-trip-1"}) shine(id, 1), CHECK(!s.playing().canShine && r.light() > .003);
        CHECK(s.name("woods-3d-1") == "Glow Woods 3D" && s.name("rig-3d-2") == "Big Rig 3D 2" && s.name("shroom-3d-1") == "Mushroom Drone 3D");
        CHECK(!s.start("neon-city-4") && s.name("neon-city-5") == "Neon City 5");
        s.votes("neon-city-4|");
        CHECK(s.liked().empty());
        s.rules({.seconds = .2, .onlyLiked = true});  // the only like is gone: everything plays, not a black screen
        const auto was = s.playing().id;
        CHECK(r.until([&] { return s.playing().id != was; }) && r.light() > .003 && s.playing().leftOut.empty());
    }
    fs::remove_all(keep);

    for (const bool helper : {false, true}) {  // changing by itself, with one and with two threads that build
        fs::remove_all(keep);
        if (helper) setenv("HEM_VISUALS_NO_ASKING", "1", 1);
        Stage s(files, 2);
        s.rules({.seconds = 1});
        Runner r(s, helper);
        CHECK(r.until([&] { return s.playing().pictures > 0; }));
        CHECK(r.until([&] { return !s.busy(); }));
        CHECK(r.light() > .01);
        std::set<std::string> ids;
        std::string last;
        for (int i = 0; i < 6; ++i) {
            const auto now = s.playing();
            CHECK(ids.insert(now.id).second && now.look != last && !now.look.starts_with("photo-"));
            last = now.look;
            CHECK(r.until([&] { return s.playing().id != now.id; }));
        }
        std::printf("%s: %zu changes by itself, no trouble: %s\n", helper ? "second thread" : "driver tells", ids.size(), s.playing().leftOut.empty() ? "yes" : s.playing().leftOut[0].second.c_str());
        CHECK(s.playing().leftOut.empty());
        unsetenv("HEM_VISUALS_NO_ASKING");
    }
    int kept = 0;
    for (const auto& f : fs::recursive_directory_iterator(keep)) kept += f.is_regular_file();
    CHECK(kept >= 7);  // finished shaders, sizes, tries, turns
    had = read(keep / "turns");
    CHECK(std::ranges::count(had, ' ') >= 5);

    {  // the next start: from disk, and nobody of the last time comes again yet
        Stage s(files, 3);
        s.rules({.seconds = 0});
        Runner r(s);
        CHECK(r.until([&] { return s.playing().pictures > 0; }));
        const auto one = s.playing();
        CHECK((" " + had + " ").find(" " + one.id + " ") == std::string::npos);
        for (int i = 0; i < 700; ++i) r.frame();
        CHECK(s.playing().id == one.id);  // "stay on this one" stays
        // the same one goes on in another size, and after the graphics were lost
        for (int i = 0; i < 5; ++i) r.frame(200, 120);
        CHECK(s.playing().id == one.id);
        s.end(true), s.begin(nullptr);
        CHECK(r.until([&] { return !s.busy(); }));
        CHECK(s.playing().id == one.id && r.light() > .005);
        // Next, Nope, Like
        s.next();
        CHECK(s.busy() && s.playing().waiting);
        CHECK(r.until([&] { return s.playing().id != one.id; }));
        const auto two = s.playing();
        s.vote(two.id, 1);
        CHECK(s.playing().liked && s.playing().id == two.id);
        s.vote(two.id, -1);
        CHECK(r.until([&] { return s.playing().id != two.id; }));
        CHECK(!s.playing().liked && s.out().size() == 1);
        // picking one from the wall: a look, and one version
        CHECK(s.start("wax") && r.until([&] { return s.playing().id == "wax-1"; }));
        CHECK(s.start("big-rig-7") && r.until([&] { return s.playing().name == "My Big Rig 1"; }) && s.playing().liked);
        CHECK(!s.start("no such"));
        CHECK(s.start("wax") && s.start("knotwork") && r.until([&] { return s.playing().look == "knotwork"; }));
        // only likes: there is one, so it is that one again and again
        s.rules({.seconds = .5, .onlyLiked = true});
        CHECK(r.until([&] { return s.playing().id == "big-rig-7"; }));
        for (int i = 0; i < 100; ++i) r.frame();
        CHECK(s.playing().id == "big-rig-7" && s.playing().left == 1);
        // a photo: its looks join. A stand-in does not count
        s.rules({.seconds = 0});
        const int without = s.playing().left;
        s.picture(std::vector<std::uint8_t>(4 * 16, 200), 4, 4, false);
        CHECK(s.playing().left == without && s.busy());
        s.picture(std::vector<std::uint8_t>(4 * 16, 200), 4, 4, true);
        CHECK(s.playing().left > without);
        CHECK(s.start("photo-star") && r.until([&] { return s.playing().look == "photo-star" && !s.busy(); }) && r.light() > .01);
        // everything out: nothing plays and it says so. One back: it plays
        std::string all = "|";
        for (const auto& l : s.looks()) for (int n = 1; n < 40; ++n) all += l.id + "-" + std::to_string(n) + " ";
        s.votes(all), s.next();
        for (int i = 0; i < 5; ++i) r.frame();
        CHECK(s.playing().left == 0 && s.playing().id.empty() && r.light() == 0);
        s.bringBack("wax-3");
        CHECK(r.until([&] { return s.playing().id == "wax-3"; }));
        CHECK(s.playing().leftOut.empty());
    }
    {  // hot: half the size. Calm: slow, and no melting
        Stage s(files, 4);
        s.rules({.seconds = 0, .hot = true});
        Runner r(s);
        CHECK(r.until([&] { return s.playing().pictures > 30; }));
        CHECK(s.playing().scale <= .5f);
        s.rules({.seconds = 0, .calm = true}), s.next();
        CHECK(r.until([&] { return !s.busy(); }) && r.light() > .003);
    }
    {  // looks that do not build are left out and named, the show goes on; a file on disk that is junk does no harm
        for (const auto& f : fs::recursive_directory_iterator(keep)) if (f.is_regular_file() && f.path().filename() != "turns" && f.path().filename() != "tries" && f.path().filename() != "sizes") std::ofstream(f.path()) << "junk junk junk";
        for (const bool helper : {false, true}) {
            if (helper) setenv("HEM_VISUALS_NO_ASKING", "1", 1);
            Files broken = files;
            broken.read = [asset](const std::string& n) { return n == "looks/wax.frag" ? std::string("#version 300 es\nnonsense") : asset(n); };
            broken.keep = (keep / (helper ? "b" : "a")).string();
            Stage s(broken, 5);
            s.rules({.seconds = 0});
            Runner r(s, helper);
            CHECK(s.start("wax"));
            CHECK(r.until([&] { return s.playing().leftOut.size() == 1 && !s.playing().id.empty(); }));
            CHECK(s.playing().leftOut[0].first == "wax" && s.playing().look != "wax");
            unsetenv("HEM_VISUALS_NO_ASKING");
        }
        Stage s(files, 6);
        s.rules({.seconds = 0});
        Runner r(s);
        CHECK(s.start("wax") && r.until([&] { return s.playing().look == "wax" && !s.busy(); }));
        for (const auto& [l, why] : s.playing().leftOut) std::printf("left out: %s, %s\n", l.c_str(), why.c_str());
        CHECK(s.playing().leftOut.empty());
    }
    {  // one that took the whole app down twice is left alone, until asked to try again
        for (const auto& d : fs::directory_iterator(keep)) if (d.path().filename().string().starts_with("s")) std::ofstream(d.path() / "tries") << "wax 2\nknotwork 1\n";
        Stage s(files, 7);
        Runner r(s);
        r.frame();
        CHECK(s.playing().leftOut.size() == 1 && s.playing().leftOut[0].first == "wax");
        s.retry();
        CHECK(s.playing().leftOut.empty());
        CHECK(s.start("wax") && r.until([&] { return s.playing().look == "wax"; }));
    }
    {  // the screens poke at it while it draws
        Stage s(files, 8);
        s.rules({.seconds = .2});
        std::atomic<bool> stop = false;
        std::thread screens([&] {
            for (int i = 0; !stop; ++i) {
                const auto p = s.playing();
                if (i % 7 == 0) s.next();
                if (i % 11 == 0 && !p.id.empty()) s.vote(p.id, i % 3 - 1);
                if (i % 13 == 0) s.start("wax");
                if (i % 17 == 0) s.picture(std::vector<std::uint8_t>(4 * 16, 90), 4, 4, i % 2);
                if (i % 19 == 0) s.bringBack(""), s.votes(), s.out(), s.rules({.seconds = .2, .onlyLiked = i % 2 == 0});
                std::this_thread::sleep_for(std::chrono::milliseconds(3));
            }
        });
        Runner r(s);
        for (int i = 0; i < 400; ++i) r.frame(60 + i % 5 * 20, 100);
        stop = true, screens.join();
        CHECK(s.playing().pictures > 0 && s.playing().leftOut.empty());
    }
    fs::remove_all(keep);
    std::printf(bad ? "%d checks failed\n" : "all checks passed\n", bad);
    return bad != 0;
}
