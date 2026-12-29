// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <random>
#include <thread>

#include "hem/playback/dither.h"
#include "hem/playback/dsd.h"
#include "hem/playback/queue.h"
#include "hem/playback/renderer.h"
#include "hem/playback/resampler.h"
#include "hem/playback/tempo.h"
#include "test.h"

using namespace hem::playback;

namespace {
std::vector<double> stereoTone(double hz, double level, int rate, int frames) {
    std::vector<double> v(size_t(frames) * 2);
    for (int i = 0; i < frames; ++i) v[size_t(i) * 2] = v[size_t(i) * 2 + 1] = level * std::sin(2 * std::numbers::pi * hz * i / rate);
    return v;
}
std::vector<double> left(const std::vector<double>& s) {
    std::vector<double> v(s.size() / 2);
    for (size_t i = 0; i < v.size(); ++i) v[i] = s[i * 2];
    return v;
}
std::vector<double> resample(const std::vector<double>& in, int a, int b, const ResamplerOptions& o) {
    auto r = makeResampler(a, b, o);
    if (!r) return {};
    std::vector<double> out, t(65536 * 2);
    for (size_t i = 0; i < in.size() / 2; i += 1000) {
        const int n = (*r)->process(&in[i * 2], int(std::min<size_t>(1000, in.size() / 2 - i)), t.data(), 65536);
        out.insert(out.end(), t.begin(), t.begin() + n * 2);
    }
    for (int n; (n = (*r)->process(nullptr, 0, t.data(), 65536)) > 0;) out.insert(out.end(), t.begin(), t.begin() + n * 2);
    return out;
}
}  // namespace

TEST("sound", "both resamplers: level, length, alignment, cleanness") {
    for (auto kind : {ResamplerKind::Swr, ResamplerKind::Sox})
        for (bool p64 : {true, false})
            for (auto [a, b] : {std::pair{96000, 44100}, {44100, 48000}, {44100, 192000}, {352800, 48000}}) {
                ResamplerOptions o{kind, 0.97, p64};
                const auto y = left(resample(stereoTone(1000, 0.5, a, a), a, b, o));
                NEAR(y.size(), b, 2);
                if (y.size() < size_t(b) - 2) continue;
                double w = 0;
                for (int i = b / 4; i < b * 3 / 4; ++i) w = std::max(w, std::abs(y[size_t(i)] - 0.5 * std::sin(2 * std::numbers::pi * 1000.0 * i / b)));
                report(db(w) < (p64 ? -110 : -100), __FILE__, __LINE__,
                       std::string(kind == ResamplerKind::Swr ? "swr " : "sox ") + std::to_string(a) + ">" + std::to_string(b) + " error " + std::to_string(db(w)) + " dB");
            }
}

TEST("sound", "resampler cutoff is real and folding is kept out") {
    for (auto kind : {ResamplerKind::Swr, ResamplerKind::Sox}) {
        auto level = [&](double hz, double cut) {
            const auto y = left(resample(stereoTone(hz, 0.5, 96000, 96000), 96000, 44100, {kind, cut, true}));
            double e = 0;
            for (size_t i = 11025; i < 33075; ++i) e += y[i] * y[i];
            return db(std::sqrt(e / 22050) * std::numbers::sqrt2 / 0.5);
        };
        NEAR(level(20000, 0.97), 0, 0.2);
        CHECK(level(30000, 0.97) < -100);
        CHECK(level(20500, 0.99) - level(20500, 0.82) > 3);
    }
}

TEST("sound", "device formats and dither") {
    const double l[4] = {0.5, -1.0, 1.0, 0.25}, r[4] = {-0.5, 2.0, -2.0, std::nan("")};
    int16_t a[8];
    Quantizer q;
    q.prepare(SampleFormat::S16, Dither::None, 48000);
    q.process(l, r, a, 4);
    CHECK(a[0] == 16384 && a[1] == -16384 && a[2] == -32768 && a[3] == 32767 && a[4] == 32767 && a[5] == -32768 && a[7] == 0);
    int32_t b[8];
    q.prepare(SampleFormat::S24in32, Dither::None, 48000);
    q.process(l, r, b, 4);
    CHECK(b[0] == 0x40000000 && b[4] == 0x7FFFFF00);
    uint8_t c[24];
    q.prepare(SampleFormat::S24, Dither::None, 48000);
    q.process(l, r, c, 4);
    CHECK(c[0] == 0 && c[1] == 0 && c[2] == 0x40);
    q.prepare(SampleFormat::S32, Dither::None, 48000);
    q.process(l, r, b, 4);
    CHECK(b[0] == 0x40000000 && b[4] == 0x7FFFFFFF);

    // A tone a third of a 16-bit step tall vanishes without dither and survives with it.
    const int n = 65536;
    const auto x = left(stereoTone(1000, 0.33 / 32768, 48000, n));
    std::vector<int16_t> y(n * 2);
    auto play = [&](Dither d) {
        q.prepare(SampleFormat::S16, d, 48000);
        q.process(x.data(), x.data(), y.data(), n);
        std::vector<double> v(n);
        for (int i = 0; i < n; ++i) v[size_t(i)] = y[size_t(i) * 2];
        return v;
    };
    CHECK(tone(play(Dither::None), 1000, 48000) == 0);
    auto noise = [&](const std::vector<double>& v, double hz) {
        double e = 0;
        for (int k = 0; k < 40; ++k) e += std::pow(tone(v, hz + k * 7.3, 48000), 2);
        return db(std::sqrt(e / 40));
    };
    for (auto d : {Dither::Rectangular, Dither::Triangular, Dither::HighPassTriangular, Dither::ShapedSoft, Dither::ShapedStrong, Dither::Gaussian, Dither::ShapedSimple, Dither::ShapedDeep}) {
        const auto v = play(d);
        NEAR(tone(v, 1000, 48000), 0.33, 0.04);
        CHECK(*std::max_element(v.begin(), v.end()) < 40);
    }
    const auto flat = play(Dither::Triangular);
    CHECK(noise(play(Dither::ShapedSoft), 3400) < noise(flat, 3400) - 5);
    CHECK(noise(play(Dither::ShapedStrong), 3200) < noise(flat, 3200) - 10);
    CHECK(noise(play(Dither::ShapedDeep), 3700) < noise(flat, 3700) - 15);
    CHECK(noise(play(Dither::ShapedSimple), 600) < noise(flat, 600) - 15);
    NEAR(noise(play(Dither::Gaussian), 5000), noise(flat, 5000), 2);
    CHECK(noise(play(Dither::HighPassTriangular), 600) < noise(flat, 600) - 4);
}

TEST("sound", "tempo keeps the pitch and the length is right") {
    const int rate = 44100;
    const auto x = stereoTone(440, 0.5, rate, rate * 4);
    for (double t : {0.25, 0.5, 0.99, 1.0, 1.5, 2.79, 4.0}) {
        Tempo m;
        m.prepare(rate);
        m.setTempo(t);
        std::vector<double> y, b(512 * 2);
        for (size_t i = 0; i < x.size() / 2; i += 700) {
            m.push(&x[i * 2], int(std::min<size_t>(700, x.size() / 2 - i)));
            for (int n; (n = m.pull(b.data(), 512)) > 0;) y.insert(y.end(), b.begin(), b.begin() + n * 2);
        }
        m.finish();
        for (int n; (n = m.pull(b.data(), 512)) > 0;) y.insert(y.end(), b.begin(), b.begin() + n * 2);
        const double want = rate * 4 / t;
        NEAR(y.size() / 2, want, rate * 0.05 + 1);
        NEAR(m.inputPulled(), rate * 4, rate * 0.06 * std::max(1.0, t));
        if (t == 1.0) CHECK(y == x);
        const auto v = left(y);
        const size_t from = v.size() / 8, n = v.size() * 3 / 4;
        NEAR(db(tone(v, 440, rate, from, n) / 0.5), 0, 0.6);
        double top = 0;
        for (size_t i = from; i < from + n; ++i) top = std::max(top, std::abs(v[i] - v[i - 1]));
        CHECK(top < 0.5 * 2 * std::numbers::pi * 440 / rate * 1.3);  // no clicks
    }
}

TEST("sound", "tempo can be moved while playing without a click") {
    const int rate = 48000;
    Tempo m;
    m.prepare(rate);
    const auto x = stereoTone(300, 0.5, rate, rate * 6);
    std::vector<double> y, b(256 * 2);
    size_t at = 0;
    const double steps[] = {1, 1.3, 1, 0.8, 0.8, 2, 1, 1};
    for (int s = 0; s < 8; ++s) {
        m.setTempo(steps[s]);
        for (int k = 0; k < 80; ++k) {
            while (m.available() < 256 && at + 256 <= x.size() / 2) m.push(&x[at * 2], 256), at += 256;
            const int n = m.pull(b.data(), 256);
            y.insert(y.end(), b.begin(), b.begin() + n * 2);
        }
        NEAR(m.inputPulled(), double(at), rate * 0.25);
    }
    double top = 0;
    for (size_t i = 1; i < y.size() / 2; ++i) top = std::max(top, std::abs(y[i * 2] - y[i * 2 - 2]));
    CHECK(top < 0.5 * 2 * std::numbers::pi * 300 / rate * 1.5);
}

TEST("sound", "DSD remastering: right level, quiet, steady") {
    for (auto [in, dsd] : {std::pair{176400, kDsd64}, {176400, kDsd64 * 2}, {44100, kDsd64}, {176400, kDsd64 * 16}}) {
        DsdRemaster d;
        NEED(d.prepare(in, dsd, 1024));
        const int frames = in / 8, per = d.wordsPerFrame();
        std::vector<double> x(static_cast<size_t>(frames)), wl(size_t(frames) * size_t(per)), wr = wl;
        for (int i = 0; i < frames; ++i) x[size_t(i)] = 0.5 * std::sin(2 * std::numbers::pi * 1000.0 * i / in);
        for (int i = 0; i < frames; i += 1000) d.process(&x[size_t(i)], &x[size_t(i)], std::min(1000, frames - i), &wl[size_t(i) * size_t(per)], &wr[size_t(i) * size_t(per)]);
        CHECK(wl == wr);
        CHECK(d.overloads() == 0);
        // Back to normal sound: average the bits in steps down to about 88 kHz with a triangle window.
        const int down = dsd / 88200;
        std::vector<double> bits;
        for (double w : wl)
            for (int k = 15; k >= 0; --k) bits.push_back((unsigned(w) >> k & 1) ? 1.0 : -1.0);
        std::vector<double> y;
        for (size_t c = size_t(down) * 4; c + size_t(down) * 4 < bits.size(); c += size_t(down)) {
            double s = 0, ws = 0;
            const int half = down * 4 - 1;
            for (int k = -half; k <= half; ++k) {
                const double w = 0.5 + 0.5 * std::cos(std::numbers::pi * k / (half + 1));
                s += bits[size_t(int64_t(c) + k)] * w;
                ws += w;
            }
            y.push_back(s / ws);
        }
        const size_t from = y.size() / 4;
        NEAR(db(tone(y, 1000, 88200, from) / 0.25), 0, 0.1);  // half modulation = full level
        double worstNoise = -300;
        for (double hz : {300.0, 2000.0, 3000.0, 5000.0, 9000.0}) worstNoise = std::max(worstNoise, db(tone(y, hz, 88200, from) / 0.5));
        report(worstNoise < -95, __FILE__, __LINE__, std::to_string(dsd) + " noise or harmonics " + std::to_string(worstNoise) + " dB");
    }
    // Far too loud input must not lock the loop up for good.
    DsdRemaster d;
    NEED(d.prepare(176400, kDsd64, 1024));
    std::vector<double> loud(1024, 5.0), z(1024, 0.0), wl(1024), wr(1024);
    for (int i = 0; i < 50; ++i) d.process(loud.data(), loud.data(), 1024, wl.data(), wr.data());
    for (int i = 0; i < 10; ++i) d.process(z.data(), z.data(), 1024, wl.data(), wr.data());
    double sum = 0;
    for (double w : wl) sum += std::popcount(unsigned(w));
    NEAR(sum / 1024 / 16, 0.5, 0.01);
    CHECK(!d.prepare(48000, kDsd64, 64) && !d.prepare(0, kDsd64, 64));
}

TEST("sound", "DSD packing") {
    const double l[2] = {0x1234, 0xFF01}, r[2] = {0xABCD, 0x0080};
    uint32_t a[4];
    DsdPacker p;
    p.prepare(SampleFormat::DoP);
    p.process(l, r, a, 2);
    CHECK(a[0] == 0x05123400u && a[1] == 0x05ABCD00u && a[2] == 0xFAFF0100u && a[3] == 0xFA008000u);
    uint8_t b[8];
    p.prepare(SampleFormat::DsdMsb8);
    p.process(l, r, b, 2);
    CHECK(b[0] == 0x12 && b[1] == 0xAB && b[2] == 0x34 && b[3] == 0xCD);
    p.prepare(SampleFormat::DsdLsb8);
    p.process(l, r, b, 2);
    CHECK(b[0] == 0x48 && b[4] == 0xFF && b[5] == 0x00 && b[7] == 0x01);
}

TEST("queue", "nothing lost, doubled or torn while sound is taken back") {
    SoundQueue q(4096);
    std::atomic<bool> stop{false};
    long wrong = 0, blocks = 0;
    int64_t got = 0;
    // Every frame carries its own position and how many times that spot was rewritten.
    std::thread audio([&] {
        std::vector<double> l(256), r(256);
        std::mt19937 g(1);
        std::vector<double> seen;
        AllocWatch w;
        while (!stop) {
            const int n = q.read(l.data(), r.data(), 1 + int(g() % 256));
            for (int i = 0; i < n; ++i) {
                if (l[size_t(i)] != double(got + i)) ++wrong;
                if (r[size_t(i)] < 0) ++wrong;
            }
            got += n;
            ++blocks;
        }
    });
    std::mt19937 g(2);
    std::vector<double> b(512 * 2), taken(size_t(q.capacity()) * 2);
    double turn = 0;
    long backs = 0;
    for (int k = 0; k < 400000; ++k) {
        const int n = std::min(q.space(), 1 + int(g() % 512));
        const int64_t w = q.written();
        for (int i = 0; i < n; ++i) b[size_t(i) * 2] = double(w + i), b[size_t(i) * 2 + 1] = turn;
        q.write(b.data(), n);
        if (g() % 7 == 0) {
            const int64_t before = q.written();
            const int t = q.takeBack(int(g() % 300), taken.data());
            ++backs;
            turn += 1;
            if (q.written() + t != before) ++wrong;
            if (t > 0 && (taken[0] != double(q.written()) || taken[size_t(t) * 2 - 2] != double(before - 1))) ++wrong;
        }
    }
    while (q.queued() > 0) std::this_thread::yield();
    stop = true;
    audio.join();
    CHECK(wrong == 0);
    CHECK(got == q.written() && blocks > 1000 && backs > 1000);
    CHECK(AllocWatch::count() == 0);
}

TEST("queue", "look-back copy") {
    SoundTap t(4096);
    std::vector<double> l(100), r(100);
    float o[200];
    CHECK(!t.read(o, 10, 0));
    for (int k = 0; k < 100; ++k) {
        for (int i = 0; i < 100; ++i) l[size_t(i)] = k * 100 + i, r[size_t(i)] = -l[size_t(i)];
        t.write(l.data(), r.data(), 100);
    }
    CHECK(t.read(o, 100, 50) && o[0] == 9850 && o[1] == -9850 && o[198] == 9949);
    CHECK(!t.read(o, 100, 5000) && !t.read(o, 100, -1));
}

TEST("sound", "audio thread never asks for memory, in any mode") {
    struct Eq : Processor {
        double z = 0;
        void prepare(double, int) override {}
        void process(double* l, double*, int n) noexcept override {
            for (int i = 0; i < n; ++i) z += 0.1 * (l[i] - z);
        }
    };
    for (auto f : {SampleFormat::S16, SampleFormat::S24, SampleFormat::S24in32, SampleFormat::S32, SampleFormat::F32, SampleFormat::DoP, SampleFormat::DsdMsb8})
        for (auto d : {Dither::None, Dither::ShapedStrong})
            for (bool p64 : {true, false}) {
                RenderSetup s;
                s.format = f;
                s.dither = d;
                s.precision64 = p64;
                s.engineRate = isDsd(f) ? 176400 : 48000;
                s.remasterDsdRate = isDsd(f) ? kDsd64 * 2 : 0;
                auto q = std::make_shared<SoundQueue>(16384);
                Renderer r;
                NEED(r.prepare(s, q, std::make_shared<Eq>()));
                std::vector<double> x(16384 * 2, 0.1);
                q->write(x.data(), 16384);
                std::vector<uint8_t> out(4000 * 8);
                r.setPlaying(true, 480);
                {
                    AllocWatch w;
                    for (int k = 0; k < 6; ++k) {
                        if (k == 3) r.setPlaying(false, 480), r.setVolume(0.5f);
                        for (int n : {1, 7, 480, 4000, 333}) r.render(out.data(), n);
                    }
                }
                CHECK(AllocWatch::count() == 0);
                CHECK(r.silent());
            }
}
