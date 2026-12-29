// HEM Unleashed sound engine. GPL-3.0-or-later.
// Number and text helpers that read and write the same in every country's settings.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>

namespace hem::dsp {

inline std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}

// Takes everything up to `stop` off the front.
inline std::string_view cut(std::string_view& s, char stop) {
    const auto at = s.find(stop);
    const auto piece = s.substr(0, at);
    s = at == std::string_view::npos ? std::string_view{} : s.substr(at + 1);
    return trim(piece);
}

inline bool number(std::string_view s, double& out) {
    s = trim(s);
    bool minus = false, digits = false, point = false;
    if (!s.empty() && (s[0] == '-' || s[0] == '+')) minus = s[0] == '-', s.remove_prefix(1);
    if (s.empty() || s.size() > 24) return false;
    double v = 0, scale = 1;
    for (char c : s) {
        if (c == '.' && !point) {
            point = true;
        } else if (c >= '0' && c <= '9') {
            digits = true;
            v = v * 10 + (c - '0');
            if (point) scale *= 10;
        } else {
            return false;
        }
    }
    if (!digits) return false;
    out = (minus ? -v : v) / scale;
    return true;
}

inline std::string text(double v) {  // up to six decimals
    const bool minus = v < 0;
    auto n = std::uint64_t(std::llround(std::abs(v) * 1e6));
    if (n == 0) return "0";
    std::string s = std::to_string(n / 1000000);
    if (n %= 1000000) {
        std::string d = std::to_string(1000000 + n).substr(1);
        while (d.back() == '0') d.pop_back();
        s += '.' + d;
    }
    return minus ? '-' + s : s;
}

}  // namespace hem::dsp
