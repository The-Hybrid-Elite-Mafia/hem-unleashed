// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// USB through the kernel's own device files, as Android hands them to an app the listener gave permission.
#include <fcntl.h>
#include <linux/usbdevice_fs.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstdlib>
#include <cstring>

#include "hem/playback/usb_dac.h"

#ifndef USBDEVFS_GET_SPEED
#define USBDEVFS_GET_SPEED _IO('U', 31)
#endif

namespace hem::playback {
namespace {
class KernelPort : public UsbPort {
public:
    explicit KernelPort(int fd) : fd_(fd) {}
    ~KernelPort() override {
        cancelAll();
        for (auto& s : slots_) std::free(s.urb);
        ::close(fd_);
    }
    int control(int type, int request, int value, int index, void* data, int length) override {
        usbdevfs_ctrltransfer t{uint8_t(type), uint8_t(request), uint16_t(value), uint16_t(index), uint16_t(length), 1000, data};
        const int r = ioctl(fd_, USBDEVFS_CONTROL, &t);
        return r < 0 ? -errno : r;
    }
    bool claim(int i) override {
        usbdevfs_ioctl off{i, USBDEVFS_DISCONNECT, nullptr};
        ioctl(fd_, USBDEVFS_IOCTL, &off);  // fails when nobody had it, which is fine
        unsigned n = unsigned(i);
        return ioctl(fd_, USBDEVFS_CLAIMINTERFACE, &n) == 0;
    }
    void release(int i) override {
        unsigned n = unsigned(i);
        ioctl(fd_, USBDEVFS_RELEASEINTERFACE, &n);
        usbdevfs_ioctl on{i, USBDEVFS_CONNECT, nullptr};
        ioctl(fd_, USBDEVFS_IOCTL, &on);
    }
    bool select(int i, int alt) override {
        usbdevfs_setinterface s{unsigned(i), unsigned(alt)};
        return ioctl(fd_, USBDEVFS_SETINTERFACE, &s) == 0;
    }
    int speed() override {
        const int s = ioctl(fd_, USBDEVFS_GET_SPEED);  // 1 low, 2 full, 3 high, 5 and up super
        return s <= 0 ? 0 : s >= 3 ? 8000 : 1000;
    }
    bool prepare(int slot, int endpoint, int packets, int packetBytes) override {
        auto& s = slots_.at(size_t(slot));
        if (s.busy) return false;
        std::free(s.urb);
        s.urb = static_cast<usbdevfs_urb*>(std::calloc(1, sizeof(usbdevfs_urb) + size_t(packets) * sizeof(usbdevfs_iso_packet_desc)));
        if (!s.urb) return false;
        s.memory.assign(size_t(packets) * size_t(packetBytes), 0);
        s.packets.assign(size_t(packets), {});
        s.in = endpoint & 0x80;
        s.urb->type = USBDEVFS_URB_TYPE_ISO;
        s.urb->endpoint = uint8_t(endpoint);
        s.urb->flags = USBDEVFS_URB_ISO_ASAP;
        s.urb->buffer = s.memory.data();
        s.urb->number_of_packets = packets;
        s.urb->usercontext = &s;
        return true;
    }
    std::span<uint8_t> memory(int slot) override { return slots_[size_t(slot)].memory; }
    std::span<Packet> packets(int slot) override { return slots_[size_t(slot)].packets; }
    bool submit(int slot) override {
        auto& s = slots_[size_t(slot)];
        int all = 0;
        for (size_t i = 0; i < s.packets.size(); ++i) {
            auto& d = s.urb->iso_frame_desc[i];
            d.length = unsigned(s.packets[i].length);
            d.actual_length = d.status = 0;
            all += s.packets[i].length;
        }
        s.urb->buffer_length = all;
        s.urb->status = s.urb->actual_length = s.urb->error_count = 0;
        if (ioctl(fd_, USBDEVFS_SUBMITURB, s.urb) != 0) return false;
        s.busy = true;
        return true;
    }
    int reap(int timeoutMs) override {
        for (int tries = 0; tries < 2; ++tries) {
            usbdevfs_urb* u = nullptr;
            if (ioctl(fd_, USBDEVFS_REAPURBNDELAY, &u) == 0 && u) {
                auto& s = *static_cast<Slot*>(u->usercontext);
                s.busy = false;
                for (size_t i = 0; i < s.packets.size(); ++i) {
                    s.packets[i].ok = s.urb->iso_frame_desc[i].status == 0;
                    if (s.in) s.packets[i].length = int(s.urb->iso_frame_desc[i].actual_length);
                }
                return u->status == -ENODEV || u->status == -ESHUTDOWN ? kGone : int(&s - slots_.data());
            }
            if (errno == ENODEV) return kGone;
            if (tries) break;
            pollfd p{fd_, POLLOUT, 0};
            const int r = poll(&p, 1, timeoutMs);
            if (r > 0 && (p.revents & (POLLERR | POLLHUP)) && !(p.revents & POLLOUT)) return kGone;
            if (r <= 0) break;
        }
        return kNothing;
    }
    void cancelAll() override {
        for (auto& s : slots_)
            if (s.busy) ioctl(fd_, USBDEVFS_DISCARDURB, s.urb);
        for (int i = 0; i < 100; ++i) {
            bool any = false;
            for (const auto& s : slots_) any |= s.busy;
            if (!any) return;
            if (reap(20) == kGone) break;
        }
        // The device is gone. The kernel lets go of everything it held, so nothing writes here any more.
        for (auto& s : slots_) s.busy = false;
    }

private:
    struct Slot {
        usbdevfs_urb* urb = nullptr;
        std::vector<uint8_t> memory;
        std::vector<Packet> packets;
        bool busy = false, in = false;
    };
    int fd_;
    std::array<Slot, 128> slots_{};
};
}  // namespace

std::shared_ptr<UsbPort> openUsbPort(int fd) { return std::make_shared<KernelPort>(fd); }

}  // namespace hem::playback
