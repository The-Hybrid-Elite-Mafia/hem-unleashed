// HEM Unleashed sound engine. GPL-3.0-or-later.
#include "hem/dsp/headphones.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace hem::dsp {
namespace {

constexpr std::string_view kMagic = "HEMPHONES1";
constexpr int kSliders = 10;

struct Reader {
    std::span<const std::uint8_t> d;
    std::size_t at = 0;
    bool ok = true;
    bool need(std::size_t n) { return ok = ok && n <= d.size() - at; }
    int u8() { return need(1) ? d[at++] : 0; }
    int u16() {
        if (!need(2)) return 0;
        at += 2;
        return d[at - 2] | d[at - 1] << 8;
    }
    int i16() { return std::int16_t(u16()); }
    std::string_view str() {
        const std::size_t n = u8();
        if (!need(n)) return {};
        at += n;
        return {reinterpret_cast<const char*>(d.data()) + at - n, n};
    }
};

// "Sony WH-1000XM5" -> sony, wh, 1000, xm, 5. Letters and digits split, so spelling differences matter less.
std::vector<std::string> words(std::string_view s, std::vector<bool>* glued = nullptr) {
    std::vector<std::string> out;
    int last = 0;  // 1 letters, 2 digits
    for (unsigned char c : s) {
        const int kind = c >= '0' && c <= '9' ? 2 : (c | 32) >= 'a' && (c | 32) <= 'z' ? 1 : c >= 128 || c == '+' ? 3 : 0;
        if (kind == 0) {
            last = 0;
            continue;
        }
        if (kind != last) {
            if (glued) glued->push_back(last != 0);
            out.emplace_back();
        }
        out.back() += kind == 1 ? char(c | 32) : char(c);
        last = kind;
    }
    return out;
}

// Which measurement to offer first when several people measured the same model.
int trust(std::string_view source) {
    constexpr std::string_view order[] = {"oratory1990", "crinacle", "Rtings", "Innerfidelity", "Super Review"};
    for (int i = 0; i < int(std::size(order)); ++i)
        if (source == order[i]) return i;
    return int(std::size(order));
}

void readBands(Reader& r, Settings* s) {
    const double preamp = r.i16() / 100.0;
    const int n = r.u8();
    if (n > kMaxParametricBands) r.ok = false;
    if (s) s->mode = EqMode::Parametric, s->preampDb = preamp, s->parametricCount = n;
    for (int i = 0; i < n && r.ok; ++i) {
        Band b;
        const int type = r.u8();
        if (type > int(FilterType::HighShelf)) r.ok = false;
        b.type = FilterType(type);
        b.freq = r.u16() / 100.0;
        b.freq += r.u8() * 655.36;
        b.gain = r.i16() / 100.0;
        b.q = r.u16() / 1000.0;
        if (s) s->parametric[i] = b;
    }
}

void readSliders(Reader& r, Settings* s) {
    const double preamp = r.i16() / 100.0;
    if (s) s->mode = EqMode::Graphic, s->preampDb = preamp, setGraphicLayout(*s, kSliders);
    for (int i = 0; i < kSliders; ++i) {
        const double g = r.i16() / 100.0;
        if (s) s->graphicGain[i] = g;
    }
}

}  // namespace

bool HeadphoneList::load(std::span<const std::uint8_t> file) {
    std::vector<std::uint8_t> data(file.begin(), file.end());
    Reader r{data};
    if (data.size() < kMagic.size() || !std::equal(kMagic.begin(), kMagic.end(), data.begin())) return false;
    r.at = kMagic.size();
    const std::string version{r.str()};
    const int count = r.u16();
    std::vector<Entry> items;
    std::set<std::string_view> names;
    for (int i = 0; i < count && r.ok; ++i) {
        Entry e;
        e.info.name = r.str();
        e.info.source = r.str();
        e.info.rig = r.str();
        e.bands = r.at;
        readBands(r, nullptr);
        e.sliders = r.at;
        readSliders(r, nullptr);
        e.words = words(e.info.name, &e.glued);
        e.trust = trust(e.info.source);
        names.insert(e.info.name);
        items.push_back(std::move(e));
    }
    if (!r.ok || r.at != data.size()) return false;
    models_ = names.size();
    items_ = std::move(items);
    data_ = std::move(data);  // the names point into this memory, which does not move with it
    version_ = version;
    return true;
}

Preset HeadphoneList::bands(std::size_t i) const {
    Preset p{std::string(items_[i].info.name), {}};
    Reader r{data_, items_[i].bands};
    readBands(r, &p.sound);
    sanitize(p.sound);
    return p;
}

Preset HeadphoneList::sliders(std::size_t i) const {
    Preset p{std::string(items_[i].info.name), {}};
    Reader r{data_, items_[i].sliders};
    readSliders(r, &p.sound);
    sanitize(p.sound);
    return p;
}

std::vector<std::size_t> HeadphoneList::search(std::string_view query, std::size_t most) const {
    const auto want = words(query);
    struct Hit {
        std::size_t index;
        std::size_t extra;
    };
    std::vector<Hit> hits;
    for (std::size_t i = 0; i < items_.size(); ++i) {
        const auto& have = items_[i].words;
        const bool all = std::all_of(want.begin(), want.end(), [&](const std::string& w) {
            return std::any_of(have.begin(), have.end(), [&](const std::string& h) { return h.starts_with(w); });
        });
        if (all) hits.push_back({i, have.size() - std::min(have.size(), want.size())});
    }
    std::stable_sort(hits.begin(), hits.end(), [&](const Hit& a, const Hit& b) {
        if (!want.empty() && a.extra != b.extra) return a.extra < b.extra;
        const Entry &x = items_[a.index], &y = items_[b.index];
        if (x.info.name != y.info.name) return x.info.name < y.info.name;
        return x.trust < y.trust;
    });
    std::vector<std::size_t> out;
    for (const Hit& h : hits) {
        if (out.size() == most) break;
        out.push_back(h.index);
    }
    return out;
}

std::vector<std::size_t> HeadphoneList::suggest(std::string_view device, std::size_t most) const {
    // Words that say nothing about the model.
    static const std::set<std::string, std::less<>> noise = {"le", "bt", "bluetooth", "wireless", "headphones", "headphone",
                                                             "headset", "earbuds", "stereo", "audio", "usb", "the", "my", "s"};
    // Some devices add a code in brackets, like "(4F2A)".
    if (const auto open = device.rfind(" ("); device.ends_with(')') && open != std::string_view::npos && device.size() - open == 7)
        device = device.substr(0, open);
    std::vector<std::string> want;
    for (auto& w : words(device))
        if (!noise.contains(w)) want.push_back(w);
    // One lone word, such as a brand, is not a match.
    if (want.size() < 2) return {};
    struct Hit {
        std::size_t index, extra;
    };
    std::vector<Hit> hits;
    for (std::size_t i = 0; i < items_.size(); ++i) {
        const auto& have = items_[i].words;
        // The device words must appear whole, together and in order.
        const auto at = std::search(have.begin(), have.end(), want.begin(), want.end());
        if (at == have.end()) continue;
        const auto end = std::size_t(at - have.begin()) + want.size();
        if (end < have.size() && items_[i].glued[end]) continue;  // "XM" is not "XM5"
        hits.push_back({i, have.size() - want.size()});
    }
    if (hits.empty()) return {};
    std::stable_sort(hits.begin(), hits.end(), [&](const Hit& a, const Hit& b) {
        if (a.extra != b.extra) return a.extra < b.extra;
        return items_[a.index].trust < items_[b.index].trust;
    });
    std::vector<std::size_t> out;
    for (const Hit& h : hits) {
        if (out.size() == most) break;
        out.push_back(h.index);
    }
    return out;
}

std::vector<std::uint8_t> packHeadphones(std::span<const HeadphoneRecord> records, std::string_view version) {
    std::vector<std::uint8_t> o(kMagic.begin(), kMagic.end());
    auto u8 = [&](int v) { o.push_back(std::uint8_t(v)); };
    auto u16 = [&](long v) { u8(int(v & 255)), u8(int(v >> 8 & 255)); };
    auto str = [&](std::string_view s) {
        s = s.substr(0, 255);
        u8(int(s.size()));
        o.insert(o.end(), s.begin(), s.end());
    };
    auto centi = [](double v) { return std::lround(v * 100); };
    str(version);
    u16(long(records.size()));
    for (const auto& r : records) {
        str(r.name), str(r.source), str(r.rig);
        u16(centi(r.bands.preampDb));
        u8(r.bands.parametricCount);
        for (int i = 0; i < r.bands.parametricCount; ++i) {
            const Band& b = r.bands.parametric[i];
            const long hz = centi(b.freq);  // hundredths of a Hz in three bytes
            u8(int(b.type)), u16(hz), u8(int(hz >> 16)), u16(centi(b.gain)), u16(std::lround(b.q * 1000));
        }
        u16(centi(r.sliders.preampDb));
        for (int i = 0; i < kSliders; ++i) u16(centi(r.sliders.graphicGain[i]));
    }
    return o;
}

}  // namespace hem::dsp
