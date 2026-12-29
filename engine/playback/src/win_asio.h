// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
#include <unknwn.h>
namespace hem::playback {
// Tests put a pretend driver here (an IASIO object with one reference to give away).
extern IUnknown* (*asioStandIn)();
}  // namespace hem::playback
