// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Runs on a phone or the Android emulator.
#include <chrono>
#include <thread>

#include "hem/playback/output.h"
#include "test.h"

using namespace hem::playback;

namespace {
struct Count {
    std::atomic<long> frames{0}, biggest{0};
    size_t bytes = 8;
};
}  // namespace

TEST("android", "AAudio and OpenSL ES open, run in real time, stop") {
    for (auto d : {Driver::AAudio, Driver::OpenSLES})
        for (auto f : {SampleFormat::F32, SampleFormat::S16, SampleFormat::S24, SampleFormat::S32})
            for (int rate : {44100, 48000}) {
                auto o = makeOutput(d);
                NEED(o);
                OutputRequest q;
                q.driver = d;
                q.format = f;
                q.sampleRate = rate;
                auto i = o->open(q);
                NEED(i);
                Count c;
                c.bytes = 2 * size_t(bytesPerSample(i->format));
                const auto fn = [](void* u, void* out, int n) noexcept {
                    auto& k = *static_cast<Count*>(u);
                    std::memset(out, 0, size_t(n) * k.bytes);
                    k.frames += n;
                    if (n > k.biggest) k.biggest = n;
                };
                NEED(o->start(fn, &c));
                std::this_thread::sleep_for(std::chrono::milliseconds(700));
                const long from = c.frames;
                const auto t0 = std::chrono::steady_clock::now();
                std::this_thread::sleep_for(std::chrono::milliseconds(1500));
                const long upto = c.frames;
                const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), late = o->latencySec();
                std::printf("     %s %s %d Hz: speed %.3f, delay %.0f ms, block %ld of %d\n", name(d), name(i->format), i->sampleRate,
                            double(upto - from) / i->sampleRate / took, late * 1000, c.biggest.load(), i->maxRenderFrames);
                NEAR(double(upto - from) / i->sampleRate / took, 1, 0.12);
                CHECK(i->sampleRate == rate && c.biggest <= i->maxRenderFrames && late > 0 && late < 2);
                o->stop();
                const long n = c.frames;
                std::this_thread::sleep_for(std::chrono::milliseconds(60));
                CHECK(c.frames == n);
                CHECK(o->start(fn, &c));
                o->close();
            }
}
