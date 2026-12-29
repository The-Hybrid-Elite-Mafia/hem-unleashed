// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Written from the public USB Audio Class 1.0 and 2.0 documents.
#include "hem/playback/usb_dac.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <thread>
#if defined(__linux__)
#include <sys/resource.h>
#endif

namespace hem::playback {
namespace {
int le(std::span<const uint8_t> d, size_t at, int bytes) {
    uint32_t v = 0;
    for (int i = 0; i < bytes && at + size_t(i) < d.size(); ++i) v |= uint32_t(d[at + size_t(i)]) << (8 * i);
    return int(v);
}
enum { kInput = 2, kOutput = 3, kMixer = 4, kSelector = 5, kFeature = 6, kClockSource = 10, kClockSelector = 11, kClockMultiplier = 12 };
constexpr int kKnownRates[] = {44100, 48000, 88200, 96000, 176400, 192000, 352800, 384000, 705600, 768000, 1411200, 1536000};
bool isClock(int kind) { return kind >= kClockSource; }
}  // namespace

Result<std::shared_ptr<UsbDac>> UsbDac::open(std::shared_ptr<UsbPort> port, std::span<const uint8_t> bytes, std::string name) {
    std::shared_ptr<UsbDac> d(new UsbDac);
    d->port_ = std::move(port);
    d->name_ = std::move(name);
    if (auto r = d->read(bytes); !r) return std::unexpected(r.error());
    d->perSecond_ = d->port_->speed();
    if (d->perSecond_ <= 0) d->perSecond_ = d->version_ == 2 ? 8000 : 1000;
    std::vector<int> want{d->control_};
    for (const auto& f : d->formats_)
        if (std::ranges::find(want, f.interface) == want.end()) want.push_back(f.interface);
    for (const int i : want) {
        if (!d->port_->claim(i)) return fail("The phone did not hand over the USB device");
        d->claimed_.push_back(i);
    }
    d->askRates();
    std::erase_if(d->formats_, [](const UsbFormat& f) { return f.rates.empty(); });
    if (d->formats_.empty()) return fail("This USB device did not tell which sample rates it takes");
    d->findVolume();
    return d;
}
UsbDac::~UsbDac() {
    for (const int i : claimed_) port_->release(i);
}

Result<void> UsbDac::read(std::span<const uint8_t> all) {
    int face = -1, alt = 0, part = 0;  // part: 1 control, 2 streaming
    UsbFormat f;
    bool pcm = false;
    const auto done = [&] {
        if (part == 2 && f.endpoint && f.channels >= 2 && f.slotBytes >= 2 && f.slotBytes <= 4 && (pcm || f.dsd)) formats_.push_back(f);
        f = {};
        pcm = false;
    };
    for (size_t at = 0; at + 2 <= all.size();) {
        const size_t n = all[at];
        if (n < 2 || at + n > all.size()) break;  // broken from here on
        const auto d = all.subspan(at, n);
        at += n;
        const int type = d[1];
        if (type == 4 && n >= 9) {
            done();
            face = d[2];
            alt = d[3];
            part = d[5] == 1 ? d[6] : 0;
            if (part && d[7] == 0x30) return fail("This USB device only speaks a newer kind of USB sound (version 3)");
            if (part == 1 && control_ < 0) {
                control_ = face;
                version_ = d[7] == 0x20 ? 2 : 1;
            }
            f.interface = face;
            f.alt = alt;
        } else if (type == 0x24 && part == 1 && face == control_ && n >= 5) {
            Unit u;
            u.id = d[3];
            u.kind = d[2];
            const bool two = version_ == 2;
            switch (u.kind) {
                case kInput:
                    u.type = le(d, 4, 2);
                    if (two && n > 7) u.clock = d[7];
                    break;
                case kOutput:
                    u.type = le(d, 4, 2);
                    if (n > 7) u.sources = {d[7]};
                    if (two && n > 8) u.clock = d[8];
                    break;
                case kMixer:
                case kSelector:
                case kClockSelector:
                    for (int i = 0; i < d[4] && 5 + size_t(i) < n; ++i) u.sources.push_back(d[5 + size_t(i)]);
                    break;
                case kFeature: {
                    u.sources = {d[4]};
                    const size_t size = two ? 4 : n > 5 ? d[5] : 0, from = two ? 5 : 6;
                    for (size_t i = from; size && i + size < n; i += size) u.controls.push_back(uint32_t(le(d, i, int(size))));
                    break;
                }
                case kClockMultiplier: u.sources = {d[4]}; break;
                case kClockSource: break;
                default: continue;
            }
            units_.push_back(std::move(u));
        } else if (type == 0x24 && part == 2) {
            if (d[2] == 1 && version_ == 1 && n >= 7) {
                f.terminal = d[3];
                pcm = le(d, 5, 2) == 1;
            } else if (d[2] == 1 && n >= 11) {
                f.terminal = d[3];
                const auto kinds = uint32_t(le(d, 6, 4));
                pcm = d[5] == 1 && (kinds & 1);
                f.dsd = d[5] == 1 && (kinds >> 31);
                f.channels = d[10];
            } else if (d[2] == 2 && version_ == 1 && n >= 8 && d[3] == 1) {
                f.channels = d[4];
                f.slotBytes = d[5];
                f.bits = d[6];
                if (d[7] == 0) f.rates.emplace_back(le(d, 8, 3), le(d, 11, 3));
                else for (int i = 0; i < d[7] && 10 + size_t(i) * 3 < n; ++i) { const int r = le(d, 8 + size_t(i) * 3, 3); f.rates.emplace_back(r, r); }
            } else if (d[2] == 2 && version_ == 2 && n >= 6 && d[3] == 1) {
                f.slotBytes = d[4];
                f.bits = d[5];
            }
        } else if (type == 5 && part == 2 && n >= 7) {
            const int size = le(d, 4, 2), bytes = (size & 0x7FF) * (1 + ((size >> 11) & 3));
            const int every = 1 << (std::clamp<int>(d[6], 1, 16) - 1);
            if ((d[3] & 3) != 1) continue;
            if (!(d[2] & 0x80)) {
                f.endpoint = d[2];
                f.maxPacket = bytes;
                f.interval = every;
            } else if (f.endpoint && !f.feedback && bytes >= 3 && (d[3] & 0x30) != 0x20) {
                f.feedback = d[2];
                f.feedbackBytes = bytes;
                f.feedbackInterval = version_ == 1 && n >= 9 && d[7] > 0 ? 1 << std::min<int>(d[7], 9) : every;
            }
        } else if (type == 0x25 && part == 2 && version_ == 1 && n >= 4 && d[2] == 1) f.setsRate = d[3] & 1;
    }
    done();
    if (control_ < 0) return fail("This USB device is not a sound device");
    if (formats_.empty()) return fail("This USB device takes no sound this app can send");
    return {};
}

const UsbDac::Unit* UsbDac::unit(int id, bool clock) const {
    for (const auto& u : units_)
        if (u.id == id && isClock(u.kind) == clock) return &u;
    return nullptr;
}
// From a terminal's clock back to the source that really ticks.
int UsbDac::clockSource(int id, int depth) {
    const Unit* u = unit(id, true);
    if (!u || depth > 8) return 0;
    if (u->kind == kClockSource) return id;
    if (u->sources.empty()) return 0;
    size_t pin = 0;
    if (u->kind == kClockSelector) {
        uint8_t now = 1;
        port_->control(0xA1, 1, 0x100, id << 8 | control_, &now, 1);
        pin = now >= 1 && now <= u->sources.size() ? size_t(now - 1) : 0;
    }
    return clockSource(u->sources[pin], depth + 1);
}
void UsbDac::askRates() {
    if (version_ != 2) return;
    for (auto& f : formats_) {
        const Unit* t = unit(f.terminal, false);
        f.clock = t ? clockSource(t->clock) : 0;
        if (!f.clock)  // some devices forget to say it: with one clock there is no doubt
            for (const auto& u : units_)
                if (u.kind == kClockSource) f.clock = u.id;
        for (const auto& o : formats_)
            if (&o != &f && o.clock == f.clock && !o.rates.empty()) f.rates = o.rates;
        if (!f.clock || !f.rates.empty()) continue;
        uint8_t b[2 + 12 * 64] = {};
        const int got = port_->control(0xA1, 2, 0x100, f.clock << 8 | control_, b, sizeof b);
        const int n = got >= 2 ? le(b, 0, 2) : 0;
        for (int i = 0; i < n && 2 + 12 * (i + 1) <= got; ++i) f.rates.emplace_back(le(b, size_t(2 + 12 * i), 4), le(b, size_t(6 + 12 * i), 4));
        if (f.rates.empty() && port_->control(0xA1, 1, 0x100, f.clock << 8 | control_, b, 4) == 4) f.rates.emplace_back(le(b, 0, 4), le(b, 0, 4));  // a clock that never changes
    }
}
void UsbDac::findVolume() {
    // Walk back from what leaves the device to the sound we send in, and note the volume on the way.
    for (const auto& o : units_) {
        if (o.kind != kOutput || o.type == 0x101) continue;
        const Unit* seen = nullptr;
        const Unit* u = &o;
        for (int hops = 0; u && hops < 16; ++hops) {
            if (u->kind == kFeature && !seen) seen = u;
            if (u->kind == kInput) break;
            u = u->sources.empty() ? nullptr : unit(u->sources[0], false);
        }
        if (!u || u->type != 0x101 || !seen) continue;
        for (size_t c = 0; c < seen->controls.size() && c < 3; ++c) {
            const bool can = version_ == 2 ? (seen->controls[c] >> 2 & 3) == 3 : (seen->controls[c] >> 1 & 1);
            if (can) volumeChannels_.push_back(int(c));
            if (can && c == 0) break;  // one knob for all
        }
        if (volumeChannels_.empty()) continue;
        volumeUnit_ = seen->id;
        const int ch = volumeChannels_[0], at = volumeUnit_ << 8 | control_;
        int16_t low = 0, high = 0;
        bool ok;
        if (version_ == 2) {
            uint8_t b[2 + 6 * 8] = {};
            const int got = port_->control(0xA1, 2, 0x200 | ch, at, b, sizeof b), n = got >= 8 ? le(b, 0, 2) : 0;
            ok = n > 0;
            if (ok) {
                low = int16_t(le(b, 2, 2));
                high = int16_t(le(b, size_t(2 + 6 * (std::min(n, (got - 2) / 6) - 1) + 2), 2));
            }
        } else {
            uint8_t a[2] = {}, b[2] = {};
            ok = port_->control(0xA1, 0x82, 0x200 | ch, at, a, 2) == 2 && port_->control(0xA1, 0x83, 0x200 | ch, at, b, 2) == 2;
            low = int16_t(le(a, 0, 2));
            high = int16_t(le(b, 0, 2));
        }
        if (ok && high > low) {
            quietest_ = low == -32768 ? -127 : low / 256.0;
            loudest_ = high / 256.0;
            return;
        }
        volumeChannels_.clear();
    }
}
bool UsbDac::here() {
    uint8_t b[2] = {};
    return port_->control(0x80, 0, 0, 0, b, 2) != -19;  // "no such device"
}
bool UsbDac::setVolume(double db) {
    const auto v = int16_t(std::lround(std::clamp(db, quietest_, loudest_) * 256));
    bool ok = hasVolume();
    for (const int c : volumeChannels_) {
        uint8_t b[2] = {uint8_t(v & 255), uint8_t(uint16_t(v) >> 8)};
        ok = port_->control(0x21, 1, 0x200 | c, volumeUnit_ << 8 | control_, b, 2) == 2 && ok;
    }
    return ok;
}
double UsbDac::volumeDb() {
    uint8_t b[2] = {};
    if (!hasVolume() || port_->control(0xA1, version_ == 2 ? 1 : 0x81, 0x200 | volumeChannels_[0], volumeUnit_ << 8 | control_, b, 2) != 2) return loudest_;
    return int16_t(le(b, 0, 2)) / 256.0;
}

// ---- choosing
namespace {
int frameRate(const UsbFormat& f, int rate, SampleFormat s) {  // what the DAC's clock must run at
    if (s == SampleFormat::DoP) return rate / 16;
    return isDsd(s) ? rate / (8 * f.slotBytes) : rate;
}
bool fits(const UsbFormat& f, int rate, int perSecond) { return (int64_t(rate) * f.interval / perSecond + 1) * f.channels * f.slotBytes <= f.maxPacket; }
}  // namespace
const UsbFormat* UsbDac::pick(int rate, SampleFormat s) const {
    const UsbFormat* best = nullptr;
    const bool raw = s == SampleFormat::DsdMsb8 || s == SampleFormat::DsdLsb8;
    for (const auto& f : formats_) {
        if (f.dsd != raw || (raw && f.slotBytes == 3) || (s == SampleFormat::DoP && (f.slotBytes < 3 || f.bits < 24))) continue;
        const int r = frameRate(f, rate, s);
        if (!f.takes(r) || !fits(f, r, perSecond_)) continue;
        // Two channels first, then the most bits.
        if (!best || std::pair(-f.channels, f.bits) > std::pair(-best->channels, best->bits)) best = &f;
    }
    return best;
}
std::vector<int> UsbDac::pcmRates() const {
    std::vector<int> v;
    for (const int r : kKnownRates)
        if (pick(r, SampleFormat::S32)) v.push_back(r);
    return v;
}
int UsbDac::bestDsd(bool raw) const {
    int best = 0;
    for (int r = kDsd64; r <= kDsd64 * 16; r *= 2)
        if (pick(r, raw ? SampleFormat::DsdMsb8 : SampleFormat::DoP)) best = r;
    return best;
}
bool UsbDac::setRate(const UsbFormat& f, int rate) {
    uint8_t b[4] = {uint8_t(rate), uint8_t(rate >> 8), uint8_t(rate >> 16), uint8_t(rate >> 24)};
    if (version_ == 1) {
        if (!f.setsRate) return true;  // only one rate, nothing to set
        return port_->control(0x22, 1, 0x100, f.endpoint, b, 3) == 3;
    }
    const int at = f.clock << 8 | control_;
    const bool sent = port_->control(0x21, 1, 0x100, at, b, 4) == 4;
    // Some clocks need a moment. What counts is the rate the device says it has.
    for (int i = 0; i < 20; ++i) {
        uint8_t now[4] = {};
        if (port_->control(0xA1, 1, 0x100, at, now, 4) == 4 && std::abs(le(now, 0, 4) - rate) <= rate / 1000) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return sent && version_ == 1;
}

// ---- pacing
void PacketPacer::prepare(int rate, int packetsPerSecond, int interval) {
    interval_ = interval;
    perSecond_ = double(packetsPerSecond) / interval;
    nominal_ = step_ = uint64_t(std::llround(rate / perSecond_ * 4294967296.0));
    at_ = 0;
    shift_ = 99;
}
void PacketPacer::heard(uint32_t raw, int bytes) noexcept {
    if (bytes == 3) raw &= 0xFFFFFF;
    if (!raw) return;
    // Frames per (micro)frame. The documents say 10.14 in three bytes and 16.16 in four, but devices mix them up,
    // so the first sensible answer decides which way this one counts.
    const auto as = [&](int shift) { return uint64_t(std::ldexp(double(raw) * interval_, shift)); };
    const auto near = [&](uint64_t v) { return v > nominal_ - nominal_ / 8 && v < nominal_ + nominal_ / 8; };
    if (shift_ == 99) {
        const int first = bytes == 3 ? 18 : 16;
        for (const int s : {first, 16, 18, 15, 17, 19, 13, 14, 20})
            if (near(as(s))) {
                shift_ = s;
                break;
            }
        if (shift_ == 99) return;
    }
    if (const auto v = as(shift_); near(v)) step_ = v;
}
int PacketPacer::next() noexcept {
    at_ += step_;
    const int n = int(at_ >> 32);
    at_ &= 0xFFFFFFFF;
    return n;
}

// ---- the output
namespace {
class UsbOut : public Output {
public:
    explicit UsbOut(std::shared_ptr<UsbDac> d) : dac_(std::move(d)) {}
    ~UsbOut() override { close(); }

    Result<OutputInfo> open(const OutputRequest& q) override {
        close();
        if (q.fixedLevel && !q.fullLevelOk && !dac_->hasVolume())
            return fail("This DAC has no volume of its own, so untouched sound would play at full level. Allow it under Sound output if your amp has a knob");
        int rate = q.sampleRate ? q.sampleRate : 48000;
        const bool dsd = isDsd(q.format);
        const UsbFormat* f = dac_->pick(rate, dsd ? q.format : SampleFormat::S32);
        if (!f && dsd) return fail("This DAC does not take this DSD rate");
        if (!f) {
            if (q.exactRate) return fail("This DAC does not take this sample rate");
            // The nearest one it has: a multiple of the song's rate first, else the first above it, else the highest.
            int best = 0, score = -1;
            for (const int r : dac_->pcmRates()) {
                const int s = r > rate && r % rate == 0 ? 3 : rate % r == 0 ? 2 : r > rate ? 1 : 0;
                if (s > score || (s == score && (s == 3 || s == 1 ? r < best : r > best))) best = r, score = s;
            }
            if (!best || !(f = dac_->pick(best, SampleFormat::S32))) return fail("This DAC has no sample rate this app can use");
            rate = best;
        }
        f_ = *f;
        format_ = dsd ? q.format : f_.slotBytes == 2 ? SampleFormat::S16 : f_.slotBytes == 3 ? SampleFormat::S24 : f_.bits > 24 ? SampleFormat::S32 : SampleFormat::S24in32;
        clock_ = frameRate(f_, rate, format_);
        perFrame_ = dsd && format_ != SampleFormat::DoP ? f_.slotBytes / 2 : 1;
        const int perSecond = dac_->packetsPerSecond() / f_.interval;
        perSlot_ = std::clamp(perSecond / 250, 1, 128);  // four milliseconds in one go
        const int ms = std::clamp(q.bufferMs > 0 ? q.bufferMs : 48, 16, 500);
        slots_ = std::clamp(ms * perSecond / 1000 / perSlot_, 4, 126);
        mostPerPacket_ = f_.maxPacket / (f_.channels * f_.slotBytes);
        mostFrames_ = std::min(mostPerPacket_, clock_ / perSecond + clock_ / perSecond / 8 + 2) * perSlot_;
        buf_.assign(size_t(mostFrames_) * size_t(perFrame_) * 2 * size_t(bytesPerSample(format_)), 0);
        auto& p = dac_->port();
        // Version 2 wants its clock set while nothing plays, version 1 after the format is chosen.
        const bool ready = p.select(f_.interface, 0) && (dac_->version() != 2 || dac_->setRate(f_, clock_)) && p.select(f_.interface, f_.alt) && (dac_->version() == 2 || dac_->setRate(f_, clock_));
        open_ = true;
        if (!ready) {
            close();
            return fail("The DAC did not accept this sample rate");
        }
        OutputInfo i;
        i.driver = Driver::Usb;
        i.deviceName = dac_->name();
        i.sampleRate = rate;
        i.format = format_;
        i.maxRenderFrames = mostFrames_ * perFrame_;
        i.bufferFrames = int(int64_t(clock_) * perSlot_ / perSecond) * perFrame_;
        i.buffers = slots_;
        i.exclusive = true;
        i.note = "Straight to the DAC, " + std::to_string(f_.bits) + " bit" + (f_.feedback ? ", on the DAC's own clock" : "");
        delay_ = double(slots_ * perSlot_) / perSecond;
        return i;
    }
    bool start(RenderFn fn, void* user) override {
        if (!open_ || on_ || lost_) return false;
        auto& p = dac_->port();
        pace_.prepare(clock_, dac_->packetsPerSecond(), f_.interval);
        for (int s = 0; s < slots_; ++s)
            if (!p.prepare(s, f_.endpoint, perSlot_, f_.maxPacket)) return false;
        if (f_.feedback)
            for (int s = 0; s < 2; ++s)
                if (!p.prepare(kBack + s, f_.feedback, 1, f_.feedbackBytes)) return false;
        fn_ = fn;
        user_ = user;
        on_ = true;
        t_ = std::thread([this] { feed(); });
        return true;
    }
    void stop() override {
        on_ = false;
        if (t_.joinable()) t_.join();
    }
    void close() override {
        stop();
        if (open_) dac_->port().select(f_.interface, 0);
        open_ = false;
        lost_ = false;
    }
    double latencySec() const override { return delay_; }

private:
    static constexpr int kBack = 126;

    void feed() {
#if defined(__linux__)
        setpriority(PRIO_PROCESS, 0, -19);  // sound first; it is fine if the phone says no
#endif
        auto& p = dac_->port();
        bool ok = true;
        if (f_.feedback)
            for (int s = 0; s < 2 && ok; ++s) {
                p.packets(kBack + s)[0].length = f_.feedbackBytes;
                ok = p.submit(kBack + s);
            }
        for (int s = 0; s < slots_ && ok; ++s) ok = fill(s);
        while (on_ && ok) {
            const int s = p.reap(100);
            if (s == UsbPort::kNothing) continue;
            if (s < 0) ok = false;
            else if (s >= kBack) {
                auto& k = p.packets(s)[0];
                if (k.ok && k.length >= 3) {
                    uint32_t v = 0;
                    std::memcpy(&v, p.memory(s).data(), size_t(std::min(4, k.length)));
                    pace_.heard(v, k.length);
                }
                k.length = f_.feedbackBytes;
                ok = p.submit(s);
            } else ok = fill(s);
        }
        p.cancelAll();
        if (!ok) lost_ = true;
    }
    bool fill(int slot) noexcept {
        auto& p = dac_->port();
        const auto packets = p.packets(slot);
        const int frameBytes = f_.channels * f_.slotBytes;
        int frames = 0;
        for (auto& k : packets) {
            const int n = std::min({pace_.next(), mostPerPacket_, mostFrames_ - frames});
            frames += n;
            k.length = n * frameBytes;
        }
        fn_(user_, buf_.data(), frames * perFrame_);
        put(p.memory(slot).data(), frames);
        return p.submit(slot);
    }
    // From the engine's left-right order to what goes over the wire.
    void put(uint8_t* to, int frames) const noexcept {
        const auto slot = size_t(f_.slotBytes), frame = slot * size_t(f_.channels);
        const uint8_t* from = buf_.data();
        if (perFrame_ > 0 && isDsd(format_) && format_ != SampleFormat::DoP) {
            // Bytes come as L R L R; the wire wants a whole slot of L, then a whole slot of R.
            for (int i = 0; i < frames; ++i, to += frame, from += slot * 2) {
                if (frame > slot * 2) std::memset(to, 0x69, frame);
                for (size_t b = 0; b < slot; ++b) {
                    to[b] = from[b * 2];
                    to[slot + b] = from[b * 2 + 1];
                }
            }
            return;
        }
        const size_t size = size_t(bytesPerSample(format_)), skip = size - slot;  // DoP in three bytes: the lowest one holds nothing
        if (!skip && f_.channels == 2) {
            std::memcpy(to, from, size_t(frames) * frame);
            return;
        }
        for (int i = 0; i < frames; ++i, to += frame, from += size * 2) {
            if (frame > slot * 2) std::memset(to, 0, frame);
            std::memcpy(to, from + skip, slot);
            std::memcpy(to + slot, from + size + skip, slot);
        }
    }

    std::shared_ptr<UsbDac> dac_;
    UsbFormat f_;
    SampleFormat format_ = SampleFormat::S32;
    int clock_ = 48000, perFrame_ = 1, perSlot_ = 1, slots_ = 0, mostPerPacket_ = 0, mostFrames_ = 0;
    double delay_ = 0;
    std::vector<uint8_t> buf_;
    PacketPacer pace_;
    RenderFn fn_ = nullptr;
    void* user_ = nullptr;
    bool open_ = false;
    std::atomic<bool> on_{false};
    std::thread t_;
};
}  // namespace

std::unique_ptr<Output> makeUsb(std::shared_ptr<UsbDac> d) { return d ? std::make_unique<UsbOut>(std::move(d)) : nullptr; }

}  // namespace hem::playback
