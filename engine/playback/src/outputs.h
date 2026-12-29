// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
#include "hem/playback/output.h"

namespace hem::playback {
#if defined(_WIN32)
std::unique_ptr<Output> makeWasapi(bool exclusive);
std::vector<DeviceInfo> listWasapi(Driver);
#ifdef HEM_ASIO
std::unique_ptr<Output> makeAsio();
std::vector<DeviceInfo> listAsio();
#endif
#elif defined(__ANDROID__)
std::unique_ptr<Output> makeAAudio();
std::unique_ptr<Output> makeOpenSl();
#endif
}  // namespace hem::playback
