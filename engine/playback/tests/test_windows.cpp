// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Runs on real or pretend Windows sound devices.
#include <windows.h>

#include <chrono>
#include <cstring>
#include <thread>

#include "hem/playback/output.h"
#include "hem/playback/player.h"
#include "test.h"
#ifdef HEM_ASIO
#include <iasiodrv.h>

#include "../src/win_asio.h"
#endif

using namespace hem::playback;

namespace {
struct Counter {
    std::atomic<long> frames{0};
    int rate = 48000;
};
void sine(void* u, void* out, int n) noexcept {
    auto& c = *static_cast<Counter*>(u);
    const long at = c.frames.fetch_add(n);
    auto* f = static_cast<float*>(out);
    for (int i = 0; i < n; ++i) f[i * 2] = f[i * 2 + 1] = float(0.2 * std::sin(2 * std::numbers::pi * 1000.0 * double(at + i) / c.rate));
}
}  // namespace

TEST("windows", "WASAPI shared opens, runs in real time, stops") {
    const auto l = listDevices(Driver::WasapiShared);
    if (l.empty()) {
        std::printf("     SKIPPED: this machine has no sound device\n");
        return;
    }
    for (auto& d : l) std::printf("     device: %s%s\n", d.name.c_str(), d.isDefault ? " (default)" : "");
    auto o = makeOutput(Driver::WasapiShared);
    OutputRequest q;
    auto i = o->open(q);
    NEED(i);
    Counter c;
    c.rate = i->sampleRate;
    NEED(o->start(sine, &c));
    // Measured once it is flowing: opening time differs from one machine to the next.
    for (int k = 0; k < 400 && !c.frames; ++k) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    const long from = c.frames;
    const auto t0 = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(2000));
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const long upto = c.frames;
    const double late = o->latencySec();
    o->stop();
    const long n = c.frames;
    NEAR(double(upto - from) / i->sampleRate / took, 1, 0.05);
    CHECK(late > 0 && late < 0.5);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    CHECK(c.frames == n);
    CHECK(o->start(sine, &c));
    o->close();
    auto x = makeOutput(Driver::WasapiExclusive);
    q.format = SampleFormat::S24;
    q.sampleRate = 44100;
    auto e = x->open(q);
    std::printf("     shared: %d Hz, %s, buffer %d frames, delay %.0f ms\n", i->sampleRate, name(i->format), i->bufferFrames, late * 1000);
    std::printf("     exclusive: %s\n", e ? (std::to_string(e->sampleRate) + " Hz, " + name(e->format)).c_str() : e.error().message.c_str());
    CHECK(!makeOutput(Driver::WasapiShared)->open({Driver::WasapiShared, "no such device"}));
}

#ifdef HEM_ASIO
namespace {
// A pretend ASIO driver that behaves like the rule book says.
struct Fake : IASIO {
    static inline Fake* last = nullptr;
    static inline ASIOSampleType pcm = ASIOSTInt32LSB, dsd = ASIOSTDSDInt8MSB1;
    static inline int alive = 0;
    ULONG refs = 1;
    ASIOCallbacks cb{};
    std::vector<uint8_t> mem[2][2];
    std::vector<uint8_t> heard[2];
    double rate = 48000;
    int size = 512;
    bool dsdMode = false;
    std::atomic<bool> on{false};
    std::thread t;
    Fake() { last = this, ++alive; }
    virtual ~Fake() { --alive; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto n = --refs;
        if (!n) delete this;
        return n;
    }
    ASIOBool init(void* w) override { return w ? ASIOTrue : ASIOFalse; }
    void getDriverName(char* n) override { std::strcpy(n, "Pretend ASIO"); }
    ASIOInt32 getDriverVersion() override { return 1; }
    void getErrorMessage(char* n) override { std::strcpy(n, "none"); }
    ASIOError start() override {
        on = true;
        t = std::thread([this] {
            for (int k = 0; on; ++k) {
                cb.bufferSwitch(k & 1, ASIOTrue);
                for (int c = 0; c < 2; ++c) heard[c].insert(heard[c].end(), mem[c][k & 1].begin(), mem[c][k & 1].end());
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        });
        return ASE_OK;
    }
    ASIOError stop() override {
        on = false;
        if (t.joinable()) t.join();
        return ASE_OK;
    }
    ASIOError getChannels(ASIOInt32* i, ASIOInt32* o) override { return *i = 0, *o = 2, ASE_OK; }
    ASIOError getLatencies(ASIOInt32* i, ASIOInt32* o) override { return *i = 0, *o = 1024, ASE_OK; }
    ASIOError getBufferSize(ASIOInt32* a, ASIOInt32* b, ASIOInt32* p, ASIOInt32* g) override { return *a = 64, *b = 4096, *p = 512, *g = -1, ASE_OK; }
    ASIOError canSampleRate(ASIOSampleRate r) override {
        if (dsdMode) return r == 2822400 ? ASE_OK : ASE_NoClock;
        return r == 44100 || r == 48000 || r == 96000 || r == 176400 ? ASE_OK : ASE_NoClock;
    }
    ASIOError getSampleRate(ASIOSampleRate* r) override { return *r = rate, ASE_OK; }
    ASIOError setSampleRate(ASIOSampleRate r) override { return rate = r, ASE_OK; }
    ASIOError getClockSources(ASIOClockSource*, ASIOInt32* n) override { return *n = 0, ASE_OK; }
    ASIOError setClockSource(ASIOInt32) override { return ASE_OK; }
    ASIOError getSamplePosition(ASIOSamples*, ASIOTimeStamp*) override { return ASE_NotPresent; }
    ASIOError getChannelInfo(ASIOChannelInfo* i) override { return i->type = dsdMode ? dsd : pcm, ASE_OK; }
    ASIOError createBuffers(ASIOBufferInfo* b, ASIOInt32 n, ASIOInt32 s, ASIOCallbacks* c) override {
        cb = *c;
        size = int(s);
        const int one = pcm == ASIOSTInt16LSB ? 2 : pcm == ASIOSTInt24LSB ? 3 : pcm == ASIOSTFloat64LSB ? 8 : 4;
        for (int i = 0; i < n; ++i)
            for (int h = 0; h < 2; ++h) {
                mem[i][h].assign(size_t(dsdMode ? size / 8 : size * one), 0xEE);
                b[i].buffers[h] = mem[i][h].data();
            }
        return ASE_OK;
    }
    ASIOError disposeBuffers() override { return ASE_OK; }
    ASIOError controlPanel() override { return ASE_NotPresent; }
    ASIOError future(ASIOInt32 s, void* p) override {
        if (s != kAsioSetIoFormat) return ASE_InvalidParameter;
        dsdMode = static_cast<ASIOIoFormat*>(p)->FormatType == kASIODSDFormat;
        return ASE_SUCCESS;
    }
    ASIOError outputReady() override { return ASE_OK; }
};
}  // namespace

TEST("windows", "ASIO: every number format, DSD, rates, clean shutdown") {
    asioStandIn = []() -> IUnknown* { return new Fake; };
    struct Case {
        ASIOSampleType t;
        SampleFormat want;
    };
    for (auto c : {Case{ASIOSTInt16LSB, SampleFormat::S16}, Case{ASIOSTInt24LSB, SampleFormat::S24}, Case{ASIOSTInt32LSB, SampleFormat::S32},
                   Case{ASIOSTInt32LSB24, SampleFormat::S24in32}, Case{ASIOSTFloat32LSB, SampleFormat::F32}, Case{ASIOSTFloat64LSB, SampleFormat::F32}}) {
        Fake::pcm = c.t;
        std::atomic<bool> over{false};
        PlayerSettings s;
        s.output.driver = Driver::Asio;
        s.output.sampleRate = 44100;
        Player p(s);
        PlayerEvents e;
        e.outputFailed = [&](const std::string& w) { std::printf("     %s\n", w.c_str()), over = true; };
        p.setEvents(e);
        Track t;
        t.location = fixture("dc3.flac");
        p.play(t);
        for (int i = 0; i < 400 && !over && (!Fake::alive || p.status().positionSec < 0.5); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        const auto st = p.status();
        CHECK(st.output.format == c.want && st.output.sampleRate == 44100 && st.output.deviceName == "Pretend ASIO");
        p.pause();
        for (int i = 0; i < 300 && Fake::last->on; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        CHECK(!Fake::last->on);
        const auto& h = Fake::last->heard[1];
        const size_t at = 512 * 20;  // 20 buffers in
        double v = 0;
        auto get = [&](auto x, double scale) {
            NEED(h.size() > (at + 1) * sizeof x);
            std::memcpy(&x, &h[at * sizeof x], sizeof x);
            v = double(x) / scale;
        };
        if (c.t == ASIOSTInt16LSB) get(int16_t(0), 32768);
        else if (c.t == ASIOSTInt32LSB) get(int32_t(0), 2147483648.0);
        else if (c.t == ASIOSTInt32LSB24) get(int32_t(0), 8388608);
        else if (c.t == ASIOSTFloat32LSB) get(0.0f, 1);
        else if (c.t == ASIOSTFloat64LSB) get(0.0, 1);
        else v = double(int8_t(h[at * 3 + 2])) / 128;
        NEAR(v, 0.5, 0.0001);
    }
    CHECK(Fake::alive == 0);
    for (auto type : {ASIOSTDSDInt8MSB1, ASIOSTDSDInt8LSB1}) {
        Fake::dsd = ASIOSampleType(type);
        auto o = makeOutput(Driver::Asio);
        OutputRequest q;
        q.format = SampleFormat::DsdMsb8;
        q.sampleRate = 2822400;
        q.exactRate = true;
        auto i = o->open(q);
        NEED(i);
        CHECK(i->sampleRate == 2822400 && i->format == SampleFormat::DsdMsb8);
        CHECK(o->start([](void*, void* d, int n) noexcept {
            for (int k = 0; k < n; ++k) std::memcpy(static_cast<char*>(d) + k * 4, "\x01\x02\x03\x04", 4);
        }, nullptr));
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        o->stop();
        const auto& a = Fake::last->heard[0];
        NEED(a.size() > 200);
        CHECK(type == ASIOSTDSDInt8MSB1 ? a[100] == 1 && a[101] == 3 : a[100] == 0x80 && a[101] == 0xC0);
        auto second = makeOutput(Driver::Asio);
        CHECK(!second->open(q));  // one ASIO device at a time
        Fake::last->cb.asioMessage(kAsioResetRequest, 0, nullptr, nullptr);
        q.sampleRate = 12345;
        CHECK(!o->open(q));
    }
    CHECK(Fake::alive == 0);
    asioStandIn = nullptr;
    listDevices(Driver::Asio);
}
#endif
