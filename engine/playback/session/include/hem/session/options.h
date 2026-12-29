// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Every setting the shared player understands, once, for both apps: the settings screens are drawn from this list.
#include <span>
#include <string>
#include <vector>

namespace hem::session {

struct Option {
    enum class Kind { Switch, Choice, Number, Text };
    const char* id;
    const char* page;
    const char* title;
    const char* help;
    Kind kind;
    std::string standard;                    // Switch: 0 or 1. Choice: place in `choices`, from 0
    std::vector<const char*> choices = {};
    double least = 0, most = 0, step = 1;    // Number
    const char* unit = "";
    enum class For { Both, Phone, Pc } who = For::Both;
    // Any text turned into an allowed value.
    std::string clean(const std::string& value) const;
};
std::span<const Option> options();
const Option* findOption(const std::string& id);

}  // namespace hem::session
