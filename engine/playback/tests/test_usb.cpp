// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// The USB driver against a made-up DAC that has its own clock. No real DAC is touched here.
#include <algorithm>
#include <chrono>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <random>
#include <thread>

#include "hem/playback/dsd.h"
#include "hem/playback/usb_dac.h"
#include "test.h"
using namespace hem::playback;

namespace {
using Bytes = std::vector<uint8_t>;
Bytes operator+(Bytes a, const Bytes& b) { a.insert(a.end(), b.begin(), b.end()); return a; }
Bytes face(int n, int alt, int ends, int sub, int proto) { return {9, 4, uint8_t(n), uint8_t(alt), uint8_t(ends), 1, uint8_t(sub), uint8_t(proto), 0}; }
Bytes ending(int at, int attr, int size, int every) { return {7, 5, uint8_t(at), uint8_t(attr), uint8_t(size & 255), uint8_t(size >> 8), uint8_t(every)}; }
const Bytes kDevice{18, 1, 0, 2, 0xEF, 2, 1, 64, 0x34, 0x12, 0x78, 0x56, 0, 1, 1, 2, 3, 1}, kConfig{9, 2, 0, 0, 2, 1, 0, 0x80, 50};

// Version 2, high speed: 32 bit, 16 bit and raw DSD, a volume knob, a clock selector, its own clock.
Bytes modern(int every = 1) {
    const auto stream = [&](int alt, uint32_t kinds, int slot, int bits) {
        return face(1, alt, 2, 2, 0x20) + Bytes{16, 0x24, 1, 1, 0, 1, uint8_t(kinds), 0, 0, uint8_t(kinds >> 24), 2, 3, 0, 0, 0, 0} + Bytes{6, 0x24, 2, 1, uint8_t(slot), uint8_t(bits)} +
               ending(0x01, 0x05, 1024, every) + Bytes{8, 0x25, 1, 0, 0, 0, 0, 0} + ending(0x81, 0x11, 4, 4);
    };
    return kDevice + kConfig + Bytes{8, 11, 0, 2, 1, 0, 0x20, 0} + face(0, 0, 0, 1, 0x20) + Bytes{9, 0x24, 1, 0, 2, 8, 0, 0, 0} + Bytes{8, 0x24, 10, 41, 3, 7, 0, 0} + Bytes{8, 0x24, 10, 42, 3, 7, 0, 0} +
           Bytes{9, 0x24, 11, 40, 2, 41, 42, 1, 0} + Bytes{17, 0x24, 2, 1, 1, 1, 0, 40, 2, 3, 0, 0, 0, 0, 0, 0, 0} + Bytes{18, 0x24, 6, 2, 1, 0x0F, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0} +
           Bytes{12, 0x24, 3, 3, 2, 3, 0, 2, 40, 0, 0, 0} + face(1, 0, 0, 2, 0x20) + stream(1, 1, 4, 32) + stream(2, 1, 2, 16) + stream(3, 0x80000000u, 4, 32);
}
// Version 1, full speed: 24 bit in three bytes, no clock of its own.
Bytes old() {
    return kDevice + kConfig + face(0, 0, 0, 1, 0) + Bytes{9, 0x24, 1, 0, 1, 40, 0, 1, 1} + Bytes{12, 0x24, 2, 1, 1, 1, 0, 2, 3, 0, 0, 0} + Bytes{10, 0x24, 6, 2, 1, 1, 1, 2, 2, 0} + Bytes{9, 0x24, 3, 3, 2, 3, 0, 2, 0} +
           face(1, 0, 0, 2, 0) + face(1, 1, 1, 2, 0) + Bytes{7, 0x24, 1, 1, 1, 1, 0} + Bytes{17, 0x24, 2, 1, 2, 3, 24, 3, 0x44, 0xAC, 0, 0x80, 0xBB, 0, 0, 0x77, 1} + Bytes{9, 5, 0x03, 0x09, 0x46, 2, 1, 0, 0} +
           Bytes{7, 0x25, 1, 1, 0, 0, 0};
}

class FakeDac : public UsbPort {
public:
    int perSecond = 8000, every = 1, frameBytes = 8;
    double off = 1;                 // how far its clock is from true
    int rate = 48000;               // what the host set
    long stopAfter = 80000;         // packets, then nothing moves any more
    long unplugAfter = -1;
    bool refuse = false;
    int16_t volume[3] = {0, 0, 0};
    std::vector<uint8_t> heard;
    std::vector<int> sizes;
    double level = 0, lowest = 1e9, highest = -1e9;
    std::vector<int> alts, held;
    std::atomic<long> packetsGone{0};
    std::map<int, int> claims;

    int control(int type, int request, int value, int index, void* data, int n) override {
        auto* b = static_cast<uint8_t*>(data);
        const auto put = [&](std::initializer_list<int32_t> v, int size) { int at = 0; for (const auto x : v) for (int i = 0; i < size && at < n; ++i) b[at++] = uint8_t(uint32_t(x) >> (8 * i)); return at; };
        const int unit = index >> 8, what = value >> 8, ch = value & 255;
        if (unit == 40 && type == 0xA1) { b[0] = 2; return 1; }  // the second clock is on
        if (unit == 42 && what == 1) {
            if (type == 0x21) { rate = refuse ? 48000 : b[0] | b[1] << 8 | b[2] << 16 | b[3] << 24; return 4; }
            if (request == 1) return put({rate}, 4);
            b[0] = 3; b[1] = 0;
            int at = 2;
            for (const int r : {44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000}) for (const int x : {r, r, 0}) for (int i = 0; i < 4; ++i) b[at++] = uint8_t(x >> (8 * i));
            b[0] = 8;
            return at;
        }
        if (unit == 2 && what == 2 && ch < 3) {
            if (type == 0x21) { volume[ch] = int16_t(b[0] | b[1] << 8); return 2; }
            if (request == 2) { b[0] = 1; b[1] = 0; const int16_t v[] = {-100 * 256, 0, 128}; std::memcpy(b + 2, v, 6); return 8; }
            const int16_t v = request == 0x82 ? int16_t(-60 * 256) : request == 0x83 ? int16_t(0) : volume[ch];
            std::memcpy(b, &v, 2);
            return 2;
        }
        if (type == 0x22 && what == 1) { rate = b[0] | b[1] << 8 | b[2] << 16; return 3; }
        return -32;
    }
    bool claim(int i) override { return ++claims[i] == 1; }
    void release(int i) override { --claims[i]; }
    bool select(int i, int alt) override { if (i == 1) alts.push_back(alt); return true; }
    int speed() override { return perSecond; }
    bool prepare(int s, int endpoint, int packets, int bytes) override {
        auto& x = slots[size_t(s)];
        x.in = endpoint & 0x80;
        x.mem.assign(size_t(packets * bytes), 0);
        x.p.assign(size_t(packets), {});
        heard.reserve(1 << 26);
        sizes.reserve(size_t(stopAfter) + 256);
        return true;
    }
    std::span<uint8_t> memory(int s) override { return slots[size_t(s)].mem; }
    std::span<Packet> packets(int s) override { return slots[size_t(s)].p; }
    bool submit(int s) override {
        if (unplugAfter >= 0 && packetsGone >= unplugAfter) return false;
        const auto& x = slots[size_t(s)];
        (x.in ? back : out)[size_t((x.in ? backN : outN)++) % 256] = s;
        return true;
    }
    int reap(int) override {
        if (unplugAfter >= 0 && packetsGone >= unplugAfter) return kGone;
        if (packetsGone >= stopAfter) { std::this_thread::sleep_for(std::chrono::milliseconds(1)); return kNothing; }
        if (backN > backAt && packetsGone >= nextWord) {
            nextWord = packetsGone + 8;
            const int s = back[size_t(backAt++) % 256];
            const auto v = uint32_t(rate * off / perSecond * 65536 + .5);
            std::memcpy(slots[size_t(s)].mem.data(), &v, 4);
            slots[size_t(s)].p[0].length = 4;
            return s;
        }
        if (outN == outAt) return kNothing;
        const int s = out[size_t(outAt++) % 256];
        size_t at = 0;
        for (const auto& k : slots[size_t(s)].p) {
            heard.insert(heard.end(), slots[size_t(s)].mem.begin() + ptrdiff_t(at), slots[size_t(s)].mem.begin() + ptrdiff_t(at) + k.length);
            at += size_t(k.length);
            sizes.push_back(k.length / frameBytes);
            level += k.length / frameBytes - rate * off * every / perSecond;
            if (packetsGone > 2000) lowest = std::min(lowest, level), highest = std::max(highest, level);
            ++packetsGone;
        }
        return s;
    }
    void cancelAll() override { outAt = outN; backAt = backN; }

private:
    struct Slot { Bytes mem; std::vector<Packet> p; bool in = false; };
    std::array<Slot, 128> slots;
    std::array<int, 256> out{}, back{};
    long outN = 0, outAt = 0, backN = 0, backAt = 0, nextWord = 0;
};

// Counts up, so a lost, doubled or changed sample shows at once.
struct Counter {
    SampleFormat f = SampleFormat::S32;
    uint32_t n = 0;
    long asked = 0;
    static void render(void* me, void* out, int frames) noexcept {
        auto& c = *static_cast<Counter*>(me);
        auto* p = static_cast<uint8_t*>(out);
        const int size = bytesPerSample(c.f);
        for (int i = 0; i < frames; ++i)
            for (int ch = 0; ch < 2; ++ch, ++c.n)
                for (int b = 0; b < size; ++b) *p++ = uint8_t(c.n >> (8 * b));
        c.asked += frames;
    }
};
bool wait(const std::function<bool()>& f) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (!f() && std::chrono::steady_clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    return f();
}
}  // namespace

TEST("usb", "reads what a modern DAC can do") {
    auto port = std::make_shared<FakeDac>();
    {
        auto d = UsbDac::open(port, modern(), "Test DAC");
        NEED(d);
        auto& u = **d;
        CHECK(u.version() == 2 && u.formats().size() == 3 && u.packetsPerSecond() == 8000);
        CHECK((u.pcmRates() == std::vector{44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000}));
        const auto* f = u.pick(384000, SampleFormat::S32);
        NEED(f);
        CHECK(f->bits == 32 && f->alt == 1 && f->feedback == 0x81 && f->clock == 42);
        CHECK(!u.pick(768000, SampleFormat::S32));
        CHECK(u.bestDsd(true) == kDsd64 * 4 && u.bestDsd(false) == kDsd64 * 2);
        CHECK(u.hasVolume());
        NEAR(u.quietestDb(), -100, .01);
        NEAR(u.loudestDb(), 0, .01);
        CHECK(u.setVolume(-20.5));
        NEAR(u.volumeDb(), -20.5, .01);
        CHECK(u.setVolume(50));  // never above what the DAC allows
        NEAR(u.volumeDb(), 0, .01);
        CHECK(port->claims[0] == 1 && port->claims[1] == 1);
    }
    CHECK(port->claims[0] == 0 && port->claims[1] == 0);  // given back to the phone
}

TEST("usb", "every bit arrives, at the DAC's own speed") {
    for (const double off : {1.0, 1.0008, .9992})
        for (const int rate : {44100, 192000}) {
            auto port = std::make_shared<FakeDac>();
            port->off = off;
            auto d = UsbDac::open(port, modern(), "Test DAC");
            NEED(d);
            auto o = makeUsb(*d);
            OutputRequest q;
            q.sampleRate = rate;
            const auto i = o->open(q);
            NEED(i);
            CHECK(i->sampleRate == rate && i->format == SampleFormat::S32 && i->exclusive && port->rate == rate);
            Counter c;
            NEED(o->start(&Counter::render, &c));
            CHECK(wait([&] { return port->packetsGone >= port->stopAfter; }));  // ten seconds of sound
            o->stop();
            const long asked = c.asked;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            CHECK(asked == c.asked);  // nothing runs after stop
            bool same = port->heard.size() > size_t(rate) * 8 * 9;
            for (size_t k = 0; same && k + 4 <= port->heard.size(); k += 4) {
                uint32_t v;
                std::memcpy(&v, &port->heard[k], 4);
                same = v == uint32_t(k / 4);
            }
            CHECK(same);
            // What waits inside the DAC may swing by a few frames, but never walks away.
            CHECK(port->highest - port->lowest < rate / 1000.0 * 2);
            NEAR(double(port->heard.size()) / 8 / 10, rate * off, rate * .0003);
            CHECK(!o->lost());
        }
}

TEST("usb", "an old full speed DAC, 24 bit in three bytes") {
    auto port = std::make_shared<FakeDac>();
    port->perSecond = 1000;
    port->frameBytes = 6;
    port->stopAfter = 10000;
    auto d = UsbDac::open(port, old(), "Old DAC");
    NEED(d);
    CHECK((*d)->version() == 1 && (*d)->hasVolume());
    NEAR((*d)->quietestDb(), -60, .01);
    CHECK((*d)->setVolume(-10) && port->volume[1] == -2560 && port->volume[2] == -2560);
    CHECK(((*d)->pcmRates() == std::vector{44100, 48000, 96000}));
    auto o = makeUsb(*d);
    OutputRequest q;
    q.sampleRate = 192000;
    auto i = o->open(q);
    NEED(i);
    CHECK(i->sampleRate == 96000);  // the nearest it has
    q.exactRate = true;
    CHECK(!o->open(q));
    q.sampleRate = 44100;
    i = o->open(q);
    NEED(i);
    CHECK(i->format == SampleFormat::S24 && port->rate == 44100 && port->alts.back() == 1);
    Counter c{SampleFormat::S24};
    NEED(o->start(&Counter::render, &c));
    CHECK(wait([&] { return port->packetsGone >= port->stopAfter; }));
    o->stop();
    bool right = !port->sizes.empty();
    long all = 0;
    for (const int n : port->sizes) right = right && (n == 44 || n == 45), all += n;
    CHECK(right);
    NEAR(double(all) / double(port->sizes.size()), 44.1, .001);
    bool same = true;
    for (size_t k = 0; same && k + 3 <= port->heard.size(); k += 3) same = uint32_t(port->heard[k] | port->heard[k + 1] << 8 | port->heard[k + 2] << 16) == (k / 3 & 0xFFFFFF);
    CHECK(same);
    o->close();
    CHECK(port->alts.back() == 0);
}

TEST("usb", "DSD, raw and hidden in PCM") {
    for (const bool raw : {true, false}) {
        auto port = std::make_shared<FakeDac>();
        port->stopAfter = 4000;
        auto d = UsbDac::open(port, modern(), "Test DAC");
        NEED(d);
        auto o = makeUsb(*d);
        OutputRequest q;
        q.format = raw ? SampleFormat::DsdMsb8 : SampleFormat::DoP;
        q.sampleRate = kDsd64;
        const auto i = o->open(q);
        NEED(i);
        CHECK(i->sampleRate == kDsd64 && i->format == q.format && port->rate == (raw ? 88200 : 176400) && port->alts.back() == (raw ? 3 : 1));
        Counter c{q.format};
        NEED(o->start(&Counter::render, &c));
        CHECK(wait([&] { return port->packetsGone >= port->stopAfter; }));
        o->stop();
        // Raw: the engine gives bytes L R L R, the wire has four of L, then four of R.
        Bytes want(size_t(c.asked) * 2 * size_t(bytesPerSample(q.format)));
        Counter again{q.format};
        Counter::render(&again, want.data(), int(c.asked));
        bool same = port->heard.size() > 1000;
        for (size_t k = 0; same && k + 8 <= port->heard.size(); k += 8)
            for (size_t b = 0; b < 4; ++b) same = same && port->heard[k + b] == want[raw ? k + b * 2 : k + b] && port->heard[k + 4 + b] == want[raw ? k + b * 2 + 1 : k + 4 + b];
        CHECK(same);
        q.sampleRate = kDsd64 * 16;
        CHECK(!o->open(q));
    }
}

TEST("usb", "pulled out, refused, and slow packets") {
    auto port = std::make_shared<FakeDac>();
    port->unplugAfter = 5000;
    auto d = UsbDac::open(port, modern(), "Test DAC");
    NEED(d);
    auto o = makeUsb(*d);
    NEED(o->open({}));
    Counter c;
    NEED(o->start(&Counter::render, &c));
    CHECK(wait([&] { return o->lost(); }));
    o->close();

    auto stuck = std::make_shared<FakeDac>();
    stuck->refuse = true;  // says yes, stays at 48 kHz
    auto e = UsbDac::open(stuck, modern(), "Stuck DAC");
    NEED(e);
    OutputRequest q;
    q.sampleRate = 96000;
    CHECK(!makeUsb(*e)->open(q));

    auto slow = std::make_shared<FakeDac>();  // one packet every eighth of a millisecond times four
    slow->every = 4;
    slow->off = 1.0005;
    slow->stopAfter = 20000;
    auto g = UsbDac::open(slow, modern(3), "Slow DAC");
    NEED(g);
    auto p = makeUsb(*g);
    q.sampleRate = 48000;
    NEED(p->open(q));
    Counter k;
    NEED(p->start(&Counter::render, &k));
    CHECK(wait([&] { return slow->packetsGone >= slow->stopAfter; }));
    p->stop();
    CHECK(slow->highest - slow->lowest < 100);
}

TEST("usb", "feedback in the wrong number format, and nonsense") {
    PacketPacer p;
    const auto average = [&](uint32_t raw, int bytes, int perSecond) {
        p.prepare(48000, perSecond, 1);
        p.heard(raw, bytes);
        return p.rate();
    };
    NEAR(average(uint32_t(48.02 * 16384), 3, 1000), 48020, 1);       // 10.14, as written down
    NEAR(average(uint32_t(48.02 * 65536), 4, 1000), 48020, 1);       // 16.16 at full speed
    NEAR(average(uint32_t(6.0025 * 65536), 4, 8000), 48020, 1);      // 16.16, as written down
    NEAR(average(uint32_t(6.0025 * 16384), 4, 8000), 48020, 4);      // 10.14 at high speed
    NEAR(average(0, 4, 8000), 48000, .01);
    NEAR(average(0xFFFFFFFF, 4, 8000), 48000, .01);
    NEAR(average(12345, 4, 8000), 48000, .01);
}

TEST("usb", "broken descriptions do no harm") {
    std::mt19937 r(7);
    for (const auto& good : {modern(), old()}) {
        for (size_t n = 0; n < good.size(); ++n) (void)UsbDac::open(std::make_shared<FakeDac>(), std::span(good).first(n), "");
        for (int i = 0; i < 4000; ++i) {
            auto b = good;
            for (int k = 0; k < 1 + i % 4; ++k) b[r() % b.size()] = uint8_t(r());
            auto d = UsbDac::open(std::make_shared<FakeDac>(), b, "");
            if (d) (void)makeUsb(*d)->open({});
        }
    }
    CHECK(!UsbDac::open(std::make_shared<FakeDac>(), kDevice + kConfig, "")); // not a sound device
}
