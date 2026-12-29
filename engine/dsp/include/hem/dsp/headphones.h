// HEM Unleashed sound engine. GPL-3.0-or-later.
// Headphone corrections from the public AutoEq project, packed into one file by tools/pack_headphones.cpp.
// Not for the audio thread.
#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hem/dsp/presets.h"

namespace hem::dsp {

class HeadphoneList {
public:
    struct Item {
        std::string_view name;    // headphone model
        std::string_view source;  // who measured it
        std::string_view rig;     // how it was measured, for example "over-ear"
    };

    // Keeps its own copy of the file. False if the file is damaged.
    bool load(std::span<const std::uint8_t> file);

    std::size_t size() const { return items_.size(); }  // measurements
    std::size_t models() const { return models_; }      // different headphone names
    std::string_view version() const { return version_; }  // which AutoEq commit
    const Item& item(std::size_t i) const { return items_[i].info; }

    Preset bands(std::size_t i) const;    // parametric version
    Preset sliders(std::size_t i) const;  // 10 slider version

    // Every word of the query must appear in the name. Best match first.
    std::vector<std::size_t> search(std::string_view query, std::size_t most = 200) const;

    // For a device that just connected, by the name it gives itself. Empty when nothing really fits.
    std::vector<std::size_t> suggest(std::string_view deviceName, std::size_t most = 10) const;

private:
    struct Entry {
        Item info;
        std::size_t bands, sliders;  // where they start in data_
        std::vector<std::string> words;
        std::vector<bool> glued;  // written against the word before it
        int trust;
    };
    std::vector<std::uint8_t> data_;
    std::vector<Entry> items_;
    std::size_t models_ = 0;
    std::string version_;
};

// Used by the packing tool.
struct HeadphoneRecord {
    std::string name, source, rig;
    Settings bands, sliders;
};
std::vector<std::uint8_t> packHeadphones(std::span<const HeadphoneRecord> records, std::string_view version);

}  // namespace hem::dsp
