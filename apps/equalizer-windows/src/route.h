// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Sends Windows' sound into the cable, and always gives the speakers back.
#pragma once
#include <string>
#include <vector>

namespace hem::win {

struct Device { std::wstring id, name; };

std::vector<Device> outputs();                  // sound outputs that are plugged in
Device cableIn();                               // the cable's entrance (an output). Empty id: not installed
std::wstring cableOut();                        // the cable's exit (an input)
bool isCable(const Device& d);
std::wstring defaultOutput(int role);           // 0 everyday sounds, 1 music, 2 calls
bool setDefault(const std::wstring& id, int role);

// Writes down which speakers were in use, asks Windows to undo us at the next sign-in, and only then switches to the cable.
// Returns the speakers our sound should go to, or an empty id when there are none.
Device sendToCable();
// Gives the speakers back if the cable is still chosen. A choice the user made in the meantime is left alone. Safe to call any number of times.
bool giveBack();
bool owing();                                   // true while the speakers still have to be given back
std::wstring notePath();

}  // namespace hem::win
