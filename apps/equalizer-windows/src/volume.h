// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// While sound goes through the cable, Windows' volume keys move the cable's volume, which does nothing by itself.
// This passes every move, and mute, on to the real speakers.
#pragma once
#include <memory>
#include <string>
namespace hem::win {
class VolumeLink {
public:
    VolumeLink(); ~VolumeLink();
    bool start(const std::wstring& cable, const std::wstring& speakers);  // the cable first takes over the speakers' volume, so nothing jumps
    void stop();
private:
    struct Impl; std::unique_ptr<Impl> impl_;
};
}
