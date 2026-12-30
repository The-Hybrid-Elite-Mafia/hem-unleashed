// HEM Unleashed. GPL-3.0-or-later. The part of the app that runs without a window.
#pragma once
#include <functional>
#include "sound_path.h"
namespace hem::win {
inline constexpr wchar_t kRunning[] = L"Local\\HEM Unleashed EQ running", kQuit[] = L"Local\\HEM Unleashed EQ quit", kReady[] = L"Local\\HEM Unleashed EQ ready";
int guard(unsigned long pid);   // a second, tiny copy of the app: waits until the first is gone, however that happened, and gives the speakers back
int run(const dsp::Settings& s, bool exit, const std::function<void(const SoundPath&)>& report);
}
