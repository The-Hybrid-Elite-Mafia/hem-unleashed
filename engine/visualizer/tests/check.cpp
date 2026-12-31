// HEM Unleashed visuals. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Draws every look without a window and checks it. Linux: g++ -std=c++23 -O2 cpp/check.cpp cpp/visuals.cpp -lEGL -lGLESv2 -o check && ./check .
// check <this folder> [folder for pictures]
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <sstream>

#include "hem/visualizer/visuals.h"
using namespace hem::visuals;
namespace fs = std::filesystem;

int bad = 0;
void check(bool ok, const std::string& what) { if (!ok) ++bad, std::printf("FAILED: %s\n", what.c_str()); }
std::string read(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::ostringstream o; o << f.rdbuf(); return o.str(); }

int main(int argc, char** argv) {
    const fs::path here = argc > 1 ? argv[1] : ".", out = argc > 2 ? argv[2] : "";
    // the list
    std::vector<Item> all;
    const std::string text = read(here / "show.json");
    const std::regex row(R"re(\["([a-z0-9-]+)",(\d+)((?:,-?[0-9.]+){9,11})\])re");
    for (std::sregex_iterator i(text.begin(), text.end(), row), e; i != e; ++i) {
        Item it{(*i)[1], std::stoi((*i)[2]), {}};
        std::istringstream n((*i)[3].str());
        for (float* v : {&it.mix.hue, &it.mix.spread, &it.mix.drift, &it.mix.mirror, &it.mix.twist, &it.mix.spin, &it.mix.zoom, &it.mix.speed, &it.mix.punch}) n.ignore(), n >> *v;
        if (float v; n.ignore() && n >> v) it.mix.shake = v;
        if (float v; n.ignore() && n >> v) it.mix.shine = v;
        all.push_back(it);
    }
    std::set<std::string> looks, photo, ids;
    for (const auto& f : fs::directory_iterator(here / "looks")) if (f.path().extension() == ".frag") looks.insert(f.path().stem().string());
    for (const auto& l : looks) {
        if (read(here / "looks" / (l + ".frag")).find("uniform sampler2D u_image;") != std::string::npos && l.starts_with("photo-")) photo.insert(l);
        check(fs::exists(here / "thumbs" / (l + ".jpg")), l + " has no picture for the menu");
    }
    for (const auto& i : all) check(looks.contains(i.look), i.look + " is in the show but has no file"), check(ids.insert(i.id()).second, i.id() + " is in the show twice");
    std::printf("%zu looks, %zu in the show\n", looks.size(), all.size());

    // the show
    {
        Show s(all, photo, 7);
        const int n = s.count();
        std::map<std::string, int> seen;
        std::string last;
        for (int i = 0; i < n; ++i) {
            const auto* p = s.peek();
            const auto id = p->id();
            const auto* x = s.next();
            check(x->id() == id, "peek and next differ");
            check(x->look != last, "the same look twice in a row");
            check(!photo.contains(x->look), "a photo look without a photo");
            last = x->look, ++seen[id];
        }
        check(int(seen.size()) == n, "something repeated before the rest had a turn");
        const auto gone = s.next()->id();
        s.nope(gone);
        check(s.count() == n - 1, "nope did not take it out");
        for (int i = 0; i < 3 * n; ++i) check(s.next()->id() != gone, "it came back after nope");
        s.setOnlyLiked(true);
        check(s.next() != nullptr, "no likes yet must play everything");
        const auto keep = s.next()->id();
        s.like(keep), s.setOnlyLiked(false), s.setOnlyLiked(true);
        for (int i = 0; i < 5; ++i) check(s.next()->id() == keep, "only likes played something else");
        s.setOnlyLiked(false), s.bringBack();
        check(s.count() == n, "bring back did not");
        s.setPhoto(true);
        check(s.count() > n, "the photo looks did not join");
        for (const auto& i : all) s.nope(i.id());
        check(s.peek() == nullptr, "everything out must say so");
    }

    // hearing: a 60 Hz kick twice a second over a high tone
    const auto song = [](double t) { const double k = std::fmod(t, .5); return float(.8 * std::sin(2 * M_PI * 60 * t) * std::exp(-k * 14) + .1 * std::sin(2 * M_PI * 6000 * t)); };
    std::vector<Heard> heard;
    {
        for (const auto& [rate, count] : {std::pair{48000., 2048}, {44100., 2048}, {96000., 2048}, {48000., 1024}}) {
            Ear ear;
            int beats = 0;
            float was = 0;
            std::vector<float> x(size_t(count), 0.f);
            for (int f = 0; f < 360; ++f) {
                for (int i = 0; i < count; ++i) x[size_t(i)] = song(3 + f / 60. - (count - 1 - i) / rate);
                const auto& h = ear.step(x.data(), count, rate, 1 / 60.);
                if (h.beat == 1 && was < 1 && f > 60) ++beats;
                was = h.beat;
                check(h.bass >= 0 && h.bass <= 1 && h.level <= 1 && h.treble > 0, "levels out of range");
                if (rate == 48000 && count == 2048 && f % 6 == 0 && f >= 60) heard.push_back(h);
            }
            std::printf("%.0f Hz, %d samples: %d beats in 5 s\n", rate, count, beats);
            check(beats >= 9 && beats <= 11, "beats are missed or doubled");
        }
        // hits: the bass alone must leave it still, a snare and a held note over that bass must not
        const auto low = [](double t) { return .3 * std::sin(2 * M_PI * 55 * t); };
        const auto snare = [&](double t) { const double k = std::fmod(t, .5); return low(t) + .3 * std::sin(2 * M_PI * 210 * t) * std::exp(-k * 16) + .25 * std::sin(2 * M_PI * 1730 * t + 40 * std::sin(2 * M_PI * 437 * t)) * std::exp(-k * 14); };
        const auto guitar = [&](double t) { const double k = std::fmod(t, .5); double s = low(t); for (int n = 1; n < 9; ++n) s += .2 / n * std::sin(2 * M_PI * 294 * n * t) * std::min(1., k / .004) * std::exp(-k * 5); return s; };
        const auto hits = [&](auto&& what, double rate, int count) {
            Ear e;
            int found = 0, since = 99;
            std::vector<float> x(size_t(count), 0.f);
            float was = 0;
            for (int f = 0; f < 360; ++f) {
                for (int i = 0; i < count; ++i) x[size_t(i)] = float(what(3 + f / 60. - (count - 1 - i) / rate));
                const float now = e.step(x.data(), count, rate, 1 / 60.).hit;
                check(now >= 0 && now <= 1, "a hit out of range");
                if (++since > 6 && now > was + .15f && f > 60) ++found, since = 0;
                was = now;
            }
            return found;
        };
        for (const auto& [rate, count] : {std::pair{48000., 2048}, {44100., 2048}, {96000., 2048}, {48000., 1024}}) {
            const int b = hits(low, rate, count), s = hits(snare, rate, count), g = hits(guitar, rate, count);
            std::printf("%.0f Hz, %d samples: hits in 5 s: bass alone %d, snare %d, guitar %d\n", rate, count, b, s, g);
            check(b == 0, "the bass alone shakes it"), check(s >= 9 && s <= 11, "snares are missed or doubled"), check(g >= 9 && g <= 11, "guitar notes are missed or doubled");
        }
        // the groove never jerks: the spin only goes one way, nothing jumps between two pictures, and each sound does its own job
        const auto kick = [](double t) { const double k = std::fmod(t, .5); return .8 * std::sin(2 * M_PI * 60 * t) * std::exp(-k * 14); };
        const auto feel = [&](auto&& what, const char* name, double rate, int count) {
            Ear e;
            std::vector<float> x(size_t(count), 0.f);
            std::array<float, 4> was{}, most{};
            float jump = 0;
            for (int f = 0; f < 480; ++f) {
                const bool pause = f >= 400;  // the music stops: it must settle, not snap
                for (int i = 0; i < count; ++i) x[size_t(i)] = float(what(3 + f / 60. - (count - 1 - i) / rate));
                const auto& h = pause ? e.silence() : e.step(x.data(), count, rate, 1 / 60.);
                check(h.move[0] >= was[0], "the spin went backwards");
                if (f > 60) for (size_t k = 0; k < 4; ++k) jump = std::max(jump, std::abs(h.move[k] - was[k])), most[k] = std::max(most[k], k ? std::abs(h.move[k]) : 60 * (h.move[k] - was[k]));
                was = h.move;
            }
            std::printf("%s: fastest spin %.2f a second, swirl %.2f, pulse %.2f, voice %.2f, biggest step %.3f\n", name, most[0], most[1], most[2], most[3], jump);
            check(jump < .25f, std::string(name) + " makes it jump");
            return most;
        };
        const auto b = feel(kick, "bass drum", 48000, 2048), n = feel(snare, "snare", 48000, 2048), g = feel(guitar, "guitar", 48000, 1024);
        check(b[2] > .6f, "bass does not pulse"), check(n[0] > .4f && g[0] > .4f, "drums and guitar do not push the spin"), check(g[1] > .1f, "a held note does not swirl");
        Ear ear;
        std::vector<float> junk(2048, NAN);
        check(std::isfinite(ear.step(junk.data(), 2048, 48000, 1 / 60.).bass), "broken samples got through");
    }

    // drawing
    const auto dpy = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
    if (!eglInitialize(dpy, nullptr, nullptr)) return std::printf("no graphics here\n"), 1;
    eglBindAPI(EGL_OPENGL_ES_API);
    const int want[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, 0, EGL_NONE}, es3[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    EGLConfig config;
    int some = 0;
    eglChooseConfig(dpy, want, &config, 1, &some);
    const auto context = eglCreateContext(dpy, config, EGL_NO_CONTEXT, es3);
    eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, context);
    std::printf("%s\n%s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    const int w = 180, h = 390;
    unsigned tex, view;
    glGenTextures(1, &tex), glBindTexture(GL_TEXTURE_2D, tex), glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glGenFramebuffers(1, &view), glBindFramebuffer(GL_FRAMEBUFFER, view), glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    std::vector<std::uint8_t> px(w * h * 4), before, pic(64 * 64 * 4);
    for (int y = 0; y < 64; ++y) for (int x = 0; x < 64; ++x) for (int k = 0; k < 4; ++k) pic[size_t((y * 64 + x) * 4 + k)] = std::uint8_t(k == 3 ? 255 : k == 0 ? x * 4 : k == 1 ? y * 4 : (x / 8 + y / 8) % 2 * 200);
    const auto grab = [&] { glBindFramebuffer(GL_FRAMEBUFFER, view), glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); };
    if (!out.empty()) {
        fs::create_directories(out);
        std::ofstream j(out / "heard.json");
        j << "[";
        for (size_t i = 0; i < heard.size(); ++i) {
            const auto& e = heard[i];
            j << (i ? ",\n" : "") << "{\"bass\":" << e.bass << ",\"mid\":" << e.mid << ",\"treble\":" << e.treble << ",\"level\":" << e.level << ",\"beat\":" << e.beat << ",\"tex\":[";
            for (int k = 0; k < 1024; ++k) j << (k ? "," : "") << int(e.picture[size_t(k)]);
            j << "]}";
        }
        j << "]";
    }
    for (const auto& l : looks) {
        Painter p;
        p.setSelfScaling(false), p.setScale(1), p.screen(w, h);
        p.warm(l, read(here / "looks" / (l + ".frag")));
        const auto why = p.use(l);
        check(why.empty(), l + ": " + why);
        p.photo(pic.data(), 64, 64);
        for (int f = 0; f < 40; ++f) {
            glBindFramebuffer(GL_FRAMEBUFFER, view);
            p.draw(heard[size_t(f)], Mix{}, .1);
            if (f == 38) grab(), before = px;
        }
        grab();
        double light = 0, moved = 0;
        for (size_t i = 0; i < px.size(); ++i) if (i % 4 != 3) light += px[i], moved += std::abs(px[i] - before[i]);
        light /= w * h * 3. * 255, moved /= w * h * 3. * 255;
        check(light > .03 && light < .97, l + " is black or white"), check(moved > .001, l + " does not move"), check(glGetError() == GL_NO_ERROR, l + ": graphics error");
        if (!out.empty()) {
            std::ofstream o(out / (l + ".ppm"), std::ios::binary);
            o << "P6\n" << w << " " << h << "\n255\n";
            for (int y = h - 1; y >= 0; --y) for (int x = 0; x < w; ++x) o.write(reinterpret_cast<char*>(&px[size_t((y * w + x) * 4)]), 3);
        }
        std::vector<std::uint8_t> kept;
        if (p.save(l, kept)) {
            Painter q;
            check(q.restore(l, kept) && q.use(l).empty(), l + " does not come back from disk");
        }
    }
    // the groove: it moves the picture, a mix without it does not
    for (const char* l : {"big-rig", "silk-riot"}) {
        const auto one = [&](float hit, float shake) {
            Painter p;
            p.setSelfScaling(false), p.setScale(1), p.screen(w, h);
            p.warm(l, read(here / "looks" / (std::string(l) + ".frag"))), p.use(l);
            Heard e = heard[3];
            Mix m;
            m.shake = shake;
            for (int f = 0; f < 12; ++f) e.move = {hit * .6f, hit * .5f, hit * .8f, hit * .7f}, e.rush = hit * .5f, glBindFramebuffer(GL_FRAMEBUFFER, view), p.draw(e, m, 1 / 60.);
            grab();
            return px;
        };
        const auto still = one(0, 1), hit = one(1, 1), off = one(1, 0);
        double d = 0;
        for (size_t i = 0; i < still.size(); ++i) d += std::abs(still[i] - hit[i]);
        std::printf("%s: the groove changes the picture by %.3f\n", l, d / (w * h * 3. * 255));
        check(d / (w * h * 3. * 255) > .01, std::string(l) + " does not move with the groove"), check(still == off, std::string(l) + " moves with the groove off");
    }
    // the 3D shine: it shows on the looks that have it, and does nothing on the ones that do not
    int shiny = 0;
    for (const auto& l : looks) {
        const auto text = read(here / "looks" / (l + ".frag"));
        const bool has = text.find("H_shine") != std::string::npos;
        shiny += has;
        const auto one = [&](float shine) {
            Painter p;
            p.setSelfScaling(false), p.setScale(1), p.screen(w, h);
            p.warm(l, text), p.use(l), p.photo(pic.data(), 64, 64);
            Mix m;
            m.shine = shine;
            for (int f = 0; f < 6; ++f) glBindFramebuffer(GL_FRAMEBUFFER, view), p.draw(heard[3], m, 1 / 60.);
            grab();
            return px;
        };
        const auto plain = one(0), full = one(1);
        double d = 0;
        for (size_t i = 0; i < plain.size(); ++i) d += std::abs(plain[i] - full[i]);
        d /= w * h * 3. * 255;
        check(has ? d > .002 : d == 0, l + (has ? " does not shine" : " changes with a slider it does not have") + " " + std::to_string(d));
    }
    std::printf("%d looks have the 3D shine\n", shiny);
    check(shiny == 33, "33 looks should have the 3D shine");
    // changing looks: melts, no jump, and the size can change on the way
    {
        Painter p;
        p.setSelfScaling(false), p.setScale(.5), p.screen(w, h);
        for (const char* l : {"glow-woods", "big-rig"}) p.warm(l, read(here / "looks" / (std::string(l) + ".frag")));
        p.use("glow-woods");
        for (int f = 0; f < 10; ++f) glBindFramebuffer(GL_FRAMEBUFFER, view), p.draw(heard[size_t(f)], Mix{}, 1 / 60.);
        grab(), before = px;
        p.use("big-rig"), p.setScale(.8);
        double jump = 0;
        for (int f = 0; f < 40; ++f) {  // the sound stands still, so a kick is not taken for a jump
            glBindFramebuffer(GL_FRAMEBUFFER, view), p.draw(heard[9], Mix{}, 1 / 60.), grab();
            double d = 0;
            for (size_t i = 0; i < px.size(); ++i) d += std::abs(px[i] - before[i]);
            jump = std::max(jump, d / (w * h * 3. * 255)), before = px;
        }
        std::printf("biggest step while melting: %.3f\n", jump);
        check(jump < .06, "the change of look jumps"), check(glGetError() == GL_NO_ERROR, "graphics error while changing");
        check(!p.use("nothing").empty(), "an unknown look must say so");
        p.warm("broken", "#version 300 es\nnonsense");
        check(!p.use("broken").empty(), "a broken shader must say so");
        glBindFramebuffer(GL_FRAMEBUFFER, view), p.draw(heard[0], Mix{}, 1 / 60.);
        check(glGetError() == GL_NO_ERROR, "it must go on after a broken shader");
    }
    std::printf(bad ? "%d checks failed\n" : "all checks passed\n", bad);
    return bad != 0;
}
