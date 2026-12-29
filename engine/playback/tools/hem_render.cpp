// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// File in, processed file out, through the very same engine the apps use.
//   hem-render song.flac [more songs] -o out.wav [--rate 48000] [--bits 16|24|32|f32] [--sox]
//     [--cutoff 0.97] [--dither none|rect|tri|hptri|soft|strong] [--tempo 1.0] [--crossfade ms]
//     [--gain album|track] [--perfect] [--info] [--device] [--driver name] [--seconds n]
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <vector>

#include "hem/playback/player.h"
#ifdef _WIN32
#include <windows.h>

#include <shellapi.h>
#endif

using namespace hem::playback;

namespace {
void put(std::ostream& o, uint32_t v, int n) {
    for (int i = 0; i < n; ++i) o.put(char(v >> (8 * i)));
}
void header(std::ostream& o, int rate, int bits, bool isFloat, uint32_t data) {
    o.write("RIFF", 4), put(o, 36 + data, 4), o.write("WAVEfmt ", 8), put(o, 16, 4), put(o, isFloat ? 3 : 1, 2), put(o, 2, 2);
    put(o, uint32_t(rate), 4), put(o, uint32_t(rate * 2 * bits / 8), 4), put(o, uint32_t(2 * bits / 8), 2), put(o, uint32_t(bits), 2);
    o.write("data", 4), put(o, data, 4);
}
int run(const std::vector<std::string>& a) {
    std::vector<std::string> songs;
    std::string outName;
    PlayerSettings s;
    s.output.driver = Driver::Capture;
    s.output.format = SampleFormat::S24;
    double tempo = 1, seconds = 0;
    bool info = false, device = false;
    for (size_t i = 0; i < a.size(); ++i) {
        auto val = [&] { return i + 1 < a.size() ? a[++i] : std::string(); };
        if (a[i] == "-o") outName = val();
        else if (a[i] == "--rate") s.output.sampleRate = std::atoi(val().c_str());
        else if (a[i] == "--bits") {
            const auto b = val();
            s.output.format = b == "16" ? SampleFormat::S16 : b == "32" ? SampleFormat::S32 : b == "f32" ? SampleFormat::F32 : SampleFormat::S24;
        } else if (a[i] == "--sox") s.resampler.kind = ResamplerKind::Sox;
        else if (a[i] == "--cutoff") s.resampler.cutoff = std::atof(val().c_str());
        else if (a[i] == "--dither") {
            const auto d = val();
            const char* names[] = {"none", "rect", "tri", "hptri", "soft", "strong"};
            for (int k = 0; k < 6; ++k)
                if (d == names[k]) s.output.dither = Dither(k);
        } else if (a[i] == "--tempo") tempo = std::atof(val().c_str());
        else if (a[i] == "--crossfade") s.fade.autoAdvance = AutoFade::All, s.fade.crossfadeMs = std::atoi(val().c_str());
        else if (a[i] == "--gain") s.gain = {GainMode::ApplyNoClip, val() == "track" ? GainSource::Track : GainSource::Album, 0, 0};
        else if (a[i] == "--perfect") s.output.perfect = true;
        else if (a[i] == "--info") info = true;
        else if (a[i] == "--device") device = true;
        else if (a[i] == "--seconds") seconds = std::atof(val().c_str());
        else if (a[i] == "--driver") {
            const auto d = val();
            for (auto x : availableDrivers())
                if (d == name(x)) s.output.driver = x;
            device = true;
        } else if (a[i] == "--id") s.output.deviceId = val();
        else songs.push_back(a[i]);
    }
    if (info) {
        for (auto d : availableDrivers())
            for (auto& x : listDevices(d)) std::printf("%s | %s | %s\n", name(d), x.id.c_str(), x.name.c_str());
        for (auto& f : songs) {
            auto d = openDecoder(f);
            if (!d) {
                std::printf("%s: %s\n", f.c_str(), d.error().message.c_str());
                continue;
            }
            const auto& i = (*d)->info();
            std::printf("%s: %s/%s %d Hz %d ch %d bit %lld b/s %.4f s%s\n", f.c_str(), i.container.c_str(), i.codec.c_str(), i.fileSampleRate,
                        i.channels, i.bits, static_cast<long long>(i.bitRate), i.durationSec, i.lossless ? " lossless" : "");
        }
        return 0;
    }
    if (songs.empty() || (outName.empty() && !device)) {
        std::fprintf(stderr, "Give songs and -o out.wav, or --device to play them.\n");
        return 2;
    }
    if (device && s.output.driver == Driver::Capture) s.output.driver = Driver::Auto;
    std::ofstream f;
    uint64_t bytes = 0;
    int rate = 0;
    Player* self = nullptr;
    std::mutex m;
    std::condition_variable cv;
    bool over = false, bad = false;
    std::function<std::unique_ptr<Output>(Driver)> mk;
    if (!device) {
        f.open(outName, std::ios::binary);
        header(f, 0, 0, false, 0);
        mk = [&](Driver) -> std::unique_ptr<Output> {
            return std::make_unique<CaptureOutput>(
                [&](const void* d, int n) {
                    const auto k = size_t(n) * 2 * size_t(bytesPerSample(s.output.format));
                    f.write(static_cast<const char*>(d), std::streamsize(k));
                    bytes += k;
                },
                [&](int n) { return self && self->readyFor(n); }, 256);
        };
    }
    Player p(s, mk);
    self = &p;
    auto track = [&](size_t i) {
        Track t;
        t.id = int64_t(i);
        t.location = songs[i];
        if (!isWebAddress(songs[i]))
            if (auto g = readTags(songs[i])) t.gain = g->gain;
        return t;
    };
    p.setNextTrack([&](const Track& t) -> std::optional<Track> {
        return size_t(t.id) + 1 < songs.size() ? std::optional(track(size_t(t.id) + 1)) : std::nullopt;
    });
    PlayerEvents e;
    auto end = [&] {
        std::lock_guard g(m);
        over = true;
        cv.notify_all();
    };
    e.queueFinished = end;
    e.trackStarted = [&](const Track& t) { std::fprintf(stderr, "Playing %s\n", t.location.c_str()); };
    e.streamTitle = [&](const std::string& t) { std::fprintf(stderr, "Station says: %s\n", t.c_str()); };
    e.trackFailed = [&](const Track& t, const std::string& w) {
        std::fprintf(stderr, "%s: %s\n", t.location.c_str(), w.c_str());
        bad = true;
        if (size_t(t.id) + 1 >= songs.size()) end();
    };
    e.outputFailed = [&](const std::string& w) {
        std::fprintf(stderr, "Output: %s\n", w.c_str());
        bad = true;
        end();
    };
    p.setEvents(e);
    p.setTempo(tempo);
    p.play(track(0));
    {
        std::unique_lock l(m);
        if (seconds > 0) cv.wait_for(l, std::chrono::duration<double>(seconds), [&] { return over; });
        else cv.wait(l, [&] { return over; });
    }
    const auto st = p.status();
    rate = st.output.sampleRate;
    std::fprintf(stderr, "Device: %s, %s, %d Hz, %s, delay %.1f ms, dropouts %lld\n", st.output.deviceName.c_str(), name(st.output.driver), rate,
                 name(st.output.format), st.latencySec * 1000, static_cast<long long>(st.underruns));
    if (!device) {
        p.stop();
        while (p.status().state != PlayState::Stopped) std::this_thread::yield();
        f.seekp(0);
        header(f, rate, bytesPerSample(s.output.format) * 8, s.output.format == SampleFormat::F32, uint32_t(bytes));
    }
    return bad ? 1 : 0;
}
}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> a;
#ifdef _WIN32
    int n = 0;
    auto** w = CommandLineToArgvW(GetCommandLineW(), &n);
    for (int i = 1; i < n; ++i) {
        std::string u(size_t(WideCharToMultiByte(CP_UTF8, 0, w[i], -1, nullptr, 0, nullptr, nullptr)), 0);
        WideCharToMultiByte(CP_UTF8, 0, w[i], -1, u.data(), int(u.size()), nullptr, nullptr);
        u.pop_back();
        a.push_back(u);
    }
    (void)argc, (void)argv;
#else
    a.assign(argv + 1, argv + argc);
#endif
    return run(a);
}
