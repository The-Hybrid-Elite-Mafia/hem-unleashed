// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Draws the scene without a window and saves pictures: preview <assets folder> <out.ppm> <width> <height> <yaw> <pitch> <far> <seconds> [still]
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <cmath>
#include <chrono>

#include <filament/Engine.h>
#include <filament/Renderer.h>
#include <filament/SwapChain.h>
#include <filament/Texture.h>
#include <filament/Viewport.h>
#include <backend/PixelBufferDescriptor.h>

#include "../scene/scene.h"
using namespace filament;
int main(int n, char** a) {
    if (n < 9) return 2;
    const std::string dir = a[1]; const uint32_t w = uint32_t(atoi(a[3])), h = uint32_t(atoi(a[4])); const bool still = n > 9;
    Engine* e = Engine::Builder().backend(Engine::Backend::OPENGL).build(); if (!e) return 3;
    SwapChain* s = e->createSwapChain(w, h, SwapChain::CONFIG_READABLE); Renderer* r = e->createRenderer(); std::vector<uint8_t> px(size_t(w) * h * 4);
    {
        hem::rig::Scene scene(*e, [&](const std::string& f) { std::ifstream i(dir + "/" + f, std::ios::binary); return std::vector<unsigned char>(std::istreambuf_iterator<char>(i), {}); });
        scene.quality(3); scene.resize(int(w), int(h)); scene.look(float(atof(a[5])), float(atof(a[6])), float(atof(a[7]))); hem::visuals::Ear ear; std::vector<float> mono(2048); const double rate = 48000, seconds = atof(a[8]);
        auto song = [&](double t) { double b = std::fmod(t, .5), v = .5 * std::sin(2 * M_PI * (48 + 90 * std::exp(-b * 30)) * b) * std::exp(-b * 7); for (double f : {220., 277.2, 329.6, 660., 1320., 3000.}) v += .06 * std::sin(2 * M_PI * f * t) * (.6 + .4 * std::sin(t * 1.7 + f)); return float(v); };
        const int all = int(seconds * 60); const hem::visuals::Heard* heard = &ear.silence();
        for (int k = 0; k <= all; k++) { double t = k / 60.; if (!still) { for (int i = 0; i < 2048; i++) mono[size_t(i)] = song(std::max(0., t + (i - 2048) / rate)); heard = &ear.step(mono.data(), 2048, rate, 1 / 60.); } else heard = &ear.silence(1 / 60.); if (k < all) { scene.step(*heard, !still, 1 / 60.); scene.look(float(atof(a[5])), float(atof(a[6])), float(atof(a[7]))); } }
        std::printf("bass %.2f voice %.2f level %.2f rush %.2f\n", heard->move[2], heard->move[3], heard->level, heard->rush);
        for (int k = 0; k < 4; k++) {
            auto t0 = std::chrono::steady_clock::now(); scene.step(*heard, !still, k ? 0 : 1 / 60.); while (!r->beginFrame(s)) e->flushAndWait(); scene.draw(*r);
            if (k == 3) r->readPixels(0, 0, w, h, backend::PixelBufferDescriptor(px.data(), px.size(), backend::PixelDataFormat::RGBA, backend::PixelDataType::UBYTE));
            r->endFrame(); e->flushAndWait(); std::printf("picture %d: %lld ms\n", k, (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        }
    }
    std::ofstream o(a[2], std::ios::binary); o << "P6\n" << w << " " << h << "\n255\n"; for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) o.write(reinterpret_cast<char*>(&px[(size_t(y) * w + x) * 4]), 3);
    e->destroy(r); e->destroy(s); Engine::destroy(&e); return 0;
}
