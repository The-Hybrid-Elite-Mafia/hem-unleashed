// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Straight to a USB DAC, past the system's own sound: what the device says it can do (USB Audio Class 1 and 2),
// its clock and volume, and an output that feeds it at the speed of its own clock.
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "output.h"

namespace hem::playback {

// The wire. The real one talks to the phone's USB system, tests put a made-up DAC in its place.
class UsbPort {
public:
    struct Packet {
        int length = 0;  // bytes; for reading, how many came
        bool ok = true;
    };
    virtual ~UsbPort() = default;
    virtual int control(int type, int request, int value, int index, void* data, int length) = 0;  // bytes moved, below 0 = refused
    virtual bool claim(int interface) = 0;       // takes it from the system's own driver
    virtual void release(int interface) = 0;     // and gives it back
    virtual bool select(int interface, int alt) = 0;
    virtual int speed() = 0;                     // 1000 = full speed, 8000 = high speed and up: packets each second. 0 = not known
    // Timed transfers. Slots are set up while stopped, submit and reap never allocate.
    virtual bool prepare(int slot, int endpoint, int packets, int packetBytes) = 0;
    virtual std::span<uint8_t> memory(int slot) = 0;
    virtual std::span<Packet> packets(int slot) = 0;
    virtual bool submit(int slot) = 0;           // packets lie one behind the other for sound going out, packetBytes apart coming in
    static constexpr int kNothing = -1, kGone = -2;
    virtual int reap(int timeoutMs) = 0;         // the next finished slot
    virtual void cancelAll() = 0;                // every slot is back when this returns
};

struct UsbFormat {
    int interface = 0, alt = 0, endpoint = 0, maxPacket = 0;
    int interval = 1;                            // packets come every so many (micro)frames
    int feedback = 0, feedbackInterval = 1, feedbackBytes = 0;  // 0 = the device follows us
    int channels = 0, slotBytes = 0, bits = 0;
    bool dsd = false;                            // takes raw DSD
    bool setsRate = false;                       // version 1: the endpoint has a rate control
    int terminal = 0, clock = 0;                 // version 2: the clock behind it
    std::vector<std::pair<int, int>> rates;      // lowest and highest, the same for a single rate
    bool takes(int rate) const {
        for (const auto& [a, b] : rates)
            if (rate >= a && rate <= b) return true;
        return false;
    }
};

class UsbDac {
public:
    // `descriptors`: the device's own bytes, device descriptor first.
    static Result<std::shared_ptr<UsbDac>> open(std::shared_ptr<UsbPort>, std::span<const uint8_t> descriptors, std::string name);
    ~UsbDac();

    const std::string& name() const { return name_; }
    int version() const { return version_; }
    const std::vector<UsbFormat>& formats() const { return formats_; }
    UsbPort& port() { return *port_; }
    int packetsPerSecond() const { return perSecond_; }

    // PCM: `rate` in samples a second. DSD: the DSD rate, and whether it goes raw or hidden in PCM.
    const UsbFormat* pick(int rate, SampleFormat) const;
    std::vector<int> pcmRates() const;
    int bestDsd(bool raw) const;                 // the highest DSD rate, 0 = none
    bool setRate(const UsbFormat&, int rate);    // after select() for version 1, before it for version 2

    bool here();                                 // false once it is unplugged

    // The DAC's own volume knob, when it has one the host may turn.
    bool hasVolume() const { return !volumeChannels_.empty(); }
    double quietestDb() const { return quietest_; }
    double loudestDb() const { return loudest_; }
    bool setVolume(double db);
    double volumeDb();

private:
    UsbDac() = default;
    Result<void> read(std::span<const uint8_t>);
    void askRates();
    void findVolume();
    int clockSource(int id, int depth = 0);
    struct Unit {
        int id = 0, kind = 0, type = 0, clock = 0;  // kind: the descriptor's own subtype
        std::vector<int> sources;
        std::vector<uint32_t> controls;             // per channel, the first is all of them
    };
    const Unit* unit(int id, bool clock) const;
    std::shared_ptr<UsbPort> port_;
    std::string name_;
    int version_ = 0, control_ = -1, perSecond_ = 0;
    std::vector<UsbFormat> formats_;
    std::vector<Unit> units_;
    std::vector<int> claimed_;
    int volumeUnit_ = 0;
    std::vector<int> volumeChannels_;
    double quietest_ = 0, loudest_ = 0;
};

// How many frames go into each packet, so that the DAC never runs dry or over.
class PacketPacer {
public:
    void prepare(int rate, int packetsPerSecond, int interval);
    void heard(uint32_t raw, int bytes) noexcept;  // what the feedback endpoint said
    int next() noexcept;
    double rate() const { return double(step_) * perSecond_ / 4294967296.0; }

private:
    uint64_t nominal_ = 0, step_ = 0, at_ = 0;     // frames per packet, 32 bits after the point
    double perSecond_ = 0;
    int interval_ = 1;
    int shift_ = 99;                               // the device's own number format, found once
};

std::unique_ptr<Output> makeUsb(std::shared_ptr<UsbDac>);
#if defined(__linux__)
std::shared_ptr<UsbPort> openUsbPort(int fd);      // takes the file over
#endif

}  // namespace hem::playback
