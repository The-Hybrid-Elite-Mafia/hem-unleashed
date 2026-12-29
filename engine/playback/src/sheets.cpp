// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>

#include "hem/playback/tags.h"

namespace hem::playback {
namespace {

void addUtf8(std::string& o, uint32_t c) {
    if (c < 0x80) o += char(c);
    else if (c < 0x800) (o += char(0xC0 | c >> 6)) += char(0x80 | (c & 63));
    else if (c < 0x10000) ((o += char(0xE0 | c >> 12)) += char(0x80 | (c >> 6 & 63))) += char(0x80 | (c & 63));
    else (((o += char(0xF0 | c >> 18)) += char(0x80 | (c >> 12 & 63))) += char(0x80 | (c >> 6 & 63))) += char(0x80 | (c & 63));
}
bool validUtf8(const std::string& s) {
    for (size_t i = 0; i < s.size();) {
        const auto c = uint8_t(s[i]);
        const int n = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : -1;
        if (n < 0 || i + size_t(n) >= s.size()) return false;
        for (int k = 1; k <= n; ++k)
            if ((uint8_t(s[i + size_t(k)]) & 0xC0) != 0x80) return false;
        i += size_t(n) + 1;
    }
    return true;
}
std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
std::string upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](char c) { return c >= 'a' && c <= 'z' ? char(c - 32) : c; });
    return s;
}
std::vector<std::string> lines(const std::string& t) {
    std::vector<std::string> v;
    std::string cur;
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i] == '\n' || t[i] == '\r') {
            if (t[i] == '\r' && i + 1 < t.size() && t[i + 1] == '\n') ++i;
            v.push_back(std::move(cur));
            cur.clear();
        } else cur += t[i];
    }
    v.push_back(std::move(cur));
    return v;
}
// Splits off the next word, or everything between quote marks.
std::string word(std::string& s) {
    s = trim(s);
    std::string w;
    if (!s.empty() && s[0] == '"') {
        const auto e = s.rfind('"');  // names may hold quote marks themselves
        if (e > 0) {
            w = s.substr(1, e - 1);
            s = s.substr(e + 1);
        } else {
            w = s.substr(1);
            s.clear();
        }
        return w;
    }
    const auto e = s.find_first_of(" \t");
    w = s.substr(0, e);
    s = e == std::string::npos ? std::string() : s.substr(e);
    return w;
}
std::optional<double> number(const std::string& in) {
    const auto s = trim(in);
    double v = 0;
    const char* a = s.c_str() + (s.starts_with('+') ? 1 : 0);
    char* end = nullptr;
    v = std::strtod(a, &end);
    if (end == a || !std::isfinite(v)) return {};
    return v;
}
}  // namespace

std::string toUtf8(const std::string& s) {
    auto at = [&](size_t i) { return uint32_t(uint8_t(s[i])); };
    std::string o;
    if (s.size() >= 3 && at(0) == 0xEF && at(1) == 0xBB && at(2) == 0xBF) return toUtf8(s.substr(3));
    if (s.size() >= 2 && ((at(0) == 0xFF && at(1) == 0xFE) || (at(0) == 0xFE && at(1) == 0xFF))) {
        const size_t lo = at(0) == 0xFF ? 0 : 1;
        for (size_t i = 2; i + 1 < s.size(); i += 2) {
            uint32_t c = at(i + lo) | at(i + 1 - lo) << 8;
            if (c >= 0xD800 && c < 0xDC00 && i + 3 < s.size()) {
                const uint32_t d = at(i + 2 + lo) | at(i + 3 - lo) << 8;
                if (d >= 0xDC00 && d < 0xE000) {
                    c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00);
                    i += 2;
                }
            }
            addUtf8(o, c >= 0xD800 && c < 0xE000 ? 0xFFFD : c);
        }
        return o;
    }
    if (validUtf8(s)) return s;
    static constexpr uint16_t high[32] = {0x20AC, 0x81,   0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
                                          0x2039, 0x0152, 0x8D,   0x017D, 0x8F,   0x90,   0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
                                          0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D,   0x017E, 0x0178};
    for (size_t i = 0; i < s.size(); ++i) {
        const auto c = at(i);
        addUtf8(o, c >= 0x80 && c < 0xA0 ? high[c - 0x80] : c);
    }
    return o;
}

Result<CueSheet> parseCue(const std::string& raw) {
    CueSheet c;
    std::string file;
    std::vector<bool> started;
    ReplayGainInfo album;
    for (auto l : lines(toUtf8(raw))) {
        const auto key = upper(word(l));
        auto* t = c.tracks.empty() ? nullptr : &c.tracks.back();
        if (key == "FILE") {
            // The name can be in quotes, or bare with a type word after it.
            l = trim(l);
            if (l.starts_with('"')) file = word(l);
            else file = trim(l.substr(0, l.find_last_of(" \t")));
        } else if (key == "TRACK") {
            CueTrack n;
            n.number = int(number(word(l)).value_or(double(c.tracks.size() + 1)));
            n.file = file;
            const bool audio = upper(word(l)) == "AUDIO";
            c.tracks.push_back(n);
            started.push_back(false);
            if (!audio) c.tracks.back().number = -1;
        } else if (key == "TITLE") (t ? t->title : c.album) = word(l);
        else if (key == "PERFORMER") (t ? t->artist : c.artist) = word(l);
        else if (key == "SONGWRITER" && t) t->composer = word(l);
        else if (key == "INDEX" && t) {
            const int n = int(number(word(l)).value_or(-1));
            int m = 0, s = 0, f = 0;
            if (std::sscanf(trim(l).c_str(), "%d:%d:%d", &m, &s, &f) != 3 || m < 0 || s < 0 || f < 0) continue;
            if (n == 1 || (n > 1 && !started.back())) {
                t->file = file;
                t->startSec = m * 60 + s + f / 75.0;
                started.back() = true;
            }
        } else if (key == "REM") {
            const auto what = upper(word(l));
            const auto v = word(l);
            if (what == "GENRE") c.genre = v;
            else if (what == "DATE") c.year = int(number(v.substr(0, 4)).value_or(0));
            else if (what == "REPLAYGAIN_ALBUM_GAIN" || what == "REPLAYGAIN_ALBUM_PEAK") {
                (what.ends_with("GAIN") ? album.albumDb : album.albumPeak) = number(v);
            } else if (t && what == "REPLAYGAIN_TRACK_GAIN") t->gain.trackDb = number(v);
            else if (t && what == "REPLAYGAIN_TRACK_PEAK") t->gain.trackPeak = number(v);
        }
    }
    CueSheet out = c;
    out.tracks.clear();
    for (size_t i = 0; i < c.tracks.size(); ++i)
        if (started[i] && c.tracks[i].number >= 0 && !c.tracks[i].file.empty()) out.tracks.push_back(c.tracks[i]);
    for (size_t i = 0; i < out.tracks.size(); ++i) {
        auto& t = out.tracks[i];
        if (t.artist.empty()) t.artist = out.artist;
        t.gain.albumDb = album.albumDb;
        t.gain.albumPeak = album.albumPeak;
        if (i + 1 < out.tracks.size() && out.tracks[i + 1].file == t.file && out.tracks[i + 1].startSec > t.startSec)
            t.endSec = out.tracks[i + 1].startSec;
    }
    if (out.tracks.empty()) return fail("No tracks in this CUE sheet");
    return out;
}

std::vector<ListEntry> parsePlaylist(const std::string& raw) {
    std::vector<ListEntry> v;
    const auto ls = lines(toUtf8(raw));
    bool pls = false;
    for (auto& l : ls)
        if (const auto t = trim(l); !t.empty()) {
            pls = upper(t) == "[PLAYLIST]";
            break;
        }
    if (pls) {
        std::map<int, ListEntry> m;
        for (auto& l : ls) {
            const auto eq = l.find('=');
            if (eq == std::string::npos) continue;
            const auto k = upper(trim(l.substr(0, eq))), val = trim(l.substr(eq + 1));
            for (const char* w : {"FILE", "TITLE", "LENGTH"}) {
                const std::string kind = w;
                if (!k.starts_with(kind)) continue;
                const int n = int(number(k.substr(kind.size())).value_or(-1));
                if (n < 0) continue;
                if (kind == "FILE") m[n].location = val;
                else if (kind == "TITLE") m[n].title = val;
                else m[n].seconds = int(number(val).value_or(-1));
            }
        }
        for (auto& [n, e] : m)
            if (!e.location.empty()) v.push_back(e);
        return v;
    }
    ListEntry next;
    for (auto& l : ls) {
        const auto t = trim(l);
        if (t.empty()) continue;
        if (t[0] == '#') {
            if (upper(t).starts_with("#EXTINF:")) {
                // Length, maybe extra words, a comma, then the name.
                next.seconds = int(number(t.substr(8)).value_or(-1));
                const auto comma = t.find(',');
                next.title = comma == std::string::npos ? std::string() : trim(t.substr(comma + 1));
            }
            continue;
        }
        next.location = t;
        v.push_back(next);
        next = {};
    }
    return v;
}

std::string writeM3u8(const std::vector<ListEntry>& v) {
    std::string o = "#EXTM3U\n";
    auto clean = [](std::string s) {
        std::replace_if(s.begin(), s.end(), [](char c) { return c == '\n' || c == '\r'; }, ' ');
        return s;
    };
    for (auto& e : v) {
        if (!e.title.empty() || e.seconds >= 0) o += "#EXTINF:" + std::to_string(e.seconds) + "," + clean(e.title) + "\n";
        o += clean(e.location) + "\n";
    }
    return o;
}

Lyrics parseLyrics(const std::string& raw) {
    Lyrics y;
    int64_t shift = 0;
    // "mm:ss", "mm:ss.xx" or "hh:mm:ss.xx"; -1 when it is something else.
    auto stamp = [](const std::string& s) -> int64_t {
        double total = 0;
        int parts = 0;
        for (size_t a = 0; a <= s.size();) {
            auto b = s.find(':', a);
            if (b == std::string::npos) b = s.size();
            const auto p = s.substr(a, b - a);
            if (p.empty() || p.find_first_not_of("0123456789.") != std::string::npos) return -1;
            total = total * 60 + number(p).value_or(0);
            ++parts;
            a = b + 1;
        }
        return parts >= 2 && parts <= 3 ? std::llround(total * 1000) : -1;
    };
    for (auto l : lines(toUtf8(raw))) {
        std::vector<int64_t> at;
        std::string s = trim(l);
        bool info = false;
        while (s.starts_with('[')) {
            const auto e = s.find(']');
            if (e == std::string::npos) break;
            const auto in = s.substr(1, e - 1);
            if (const auto ms = stamp(in); ms >= 0) at.push_back(ms);
            else if (const auto c = in.find(':'); c != std::string::npos && at.empty() && trim(s.substr(e + 1)).empty()) {
                if (upper(trim(in.substr(0, c))) == "OFFSET") shift = int64_t(number(in.substr(c + 1)).value_or(0));
                info = true;
            } else break;
            s = trim(s.substr(e + 1));
        }
        if (info) continue;
        // Per-word times inside a line are not shown.
        for (size_t a = s.find('<'); a != std::string::npos; a = s.find('<', a)) {
            const auto e = s.find('>', a);
            if (e == std::string::npos) break;
            if (stamp(s.substr(a + 1, e - a - 1)) >= 0) s.erase(a, e - a + 1);
            else ++a;
        }
        s = trim(s);
        if (at.empty()) y.lines.push_back({-1, s});
        for (auto ms : at) {
            y.lines.push_back({ms, s});
            y.synced = true;
        }
    }
    if (y.synced) {
        std::erase_if(y.lines, [](const LyricLine& l) { return l.ms < 0; });
        for (auto& l : y.lines) l.ms = std::max<int64_t>(0, l.ms - shift);
        std::stable_sort(y.lines.begin(), y.lines.end(), [](auto& a, auto& b) { return a.ms < b.ms; });
    } else {
        while (!y.lines.empty() && y.lines.back().text.empty()) y.lines.pop_back();
    }
    return y;
}

int Lyrics::lineAt(int64_t ms) const {
    if (!synced) return -1;
    const auto i = std::upper_bound(lines.begin(), lines.end(), ms, [](int64_t t, const LyricLine& l) { return t < l.ms; });
    return int(i - lines.begin()) - 1;
}

}  // namespace hem::playback
