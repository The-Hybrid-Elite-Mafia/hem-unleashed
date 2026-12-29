// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include <array>

#include "hem/library/library.h"

namespace hem::library {
namespace {

// Plain letters for U+00C0 to U+017F, one entry per character.
constexpr std::array<const char*, 192> kLatin = {
    "a","a","a","a","a","a","ae","c","e","e","e","e","i","i","i","i","d","n","o","o","o","o","o","x","o","u","u","u","u","y","th","ss",
    "a","a","a","a","a","a","ae","c","e","e","e","e","i","i","i","i","d","n","o","o","o","o","o","/","o","u","u","u","u","y","th","y",
    "a","a","a","a","a","a","c","c","c","c","c","c","c","c","d","d","d","d","e","e","e","e","e","e","e","e","e","e","g","g","g","g",
    "g","g","g","g","h","h","h","h","i","i","i","i","i","i","i","i","i","i","ij","ij","j","j","k","k","k","l","l","l","l","l","l","l",
    "l","l","l","n","n","n","n","n","n","n","n","n","o","o","o","o","o","o","oe","oe","r","r","r","r","r","r","s","s","s","s","s","s",
    "s","s","t","t","t","t","t","t","u","u","u","u","u","u","u","u","u","u","u","u","w","w","y","y","y","z","z","z","z","z","z","s"};

void put(std::string& o, char32_t c) {
    if (c < 0x80) o += char(c);
    else if (c < 0x800) o += char(0xC0 | c >> 6), o += char(0x80 | (c & 63));
    else if (c < 0x10000) o += char(0xE0 | c >> 12), o += char(0x80 | (c >> 6 & 63)), o += char(0x80 | (c & 63));
    else o += char(0xF0 | c >> 18), o += char(0x80 | (c >> 12 & 63)), o += char(0x80 | (c >> 6 & 63)), o += char(0x80 | (c & 63));
}

}  // namespace

static std::string fold(const std::string& s, bool pad) {
    std::string o;
    o.reserve(s.size() + 16);
    for (size_t i = 0; i < s.size();) {
        const auto b = static_cast<unsigned char>(s[i]);
        char32_t c = b;
        int more = b < 0x80 ? 0 : b >= 0xF0 ? 3 : b >= 0xE0 ? 2 : b >= 0xC0 ? 1 : -1;
        if (more > 0 && i + size_t(more) >= s.size()) more = -1;
        for (int k = 1; k <= more; ++k)
            if ((static_cast<unsigned char>(s[i + size_t(k)]) & 0xC0) != 0x80) more = -1;
        if (more < 0) { ++i; continue; }
        if (more) c = b & (0x3F >> more);
        for (int k = 1; k <= more; ++k) c = c << 6 | (static_cast<unsigned char>(s[i + size_t(k)]) & 63);
        i += size_t(more) + 1;
        if (c >= '0' && c <= '9') {
            size_t n = 1;
            while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++n, ++i;
            size_t from = i - n;
            while (pad && n > 1 && s[from] == '0') ++from, --n;
            if (pad && n < 10) o.append(10 - n, '0');
            o.append(s, from, n);
        } else if (c >= 'A' && c <= 'Z') o += char(c + 32);
        else if (c >= 0xC0 && c < 0x180) o += kLatin[c - 0xC0];
        else if (c >= 0x300 && c < 0x370) continue;                            // loose accents
        else if (c == 0x2018 || c == 0x2019) o += '\'';
        else if (c == 0x201C || c == 0x201D) o += '"';
        else if (c == 0x2013 || c == 0x2014) o += '-';
        else if (c == 0xA0) o += ' ';
        else if (c >= 0x391 && c <= 0x3A9) put(o, c + 32);                      // Greek
        else if (c >= 0x410 && c <= 0x42F) put(o, c + 32);                      // Cyrillic
        else if (c >= 0x400 && c <= 0x40F) put(o, c + 80);
        else if (c >= 0xFF21 && c <= 0xFF3A) o += char(c - 0xFF21 + 'a');       // wide Latin
        else put(o, c);
    }
    return o;
}

std::string foldText(const std::string& s) { return fold(s, true); }
std::string searchText(const std::string& s) { return fold(s, false); }

std::string sortKey(const std::string& s, bool keepArticles) {
    std::string k = foldText(s);
    k.erase(0, k.find_first_not_of(" \t\"'([.") == std::string::npos ? 0 : k.find_first_not_of(" \t\"'([."));
    if (keepArticles) return k;
    for (const char* a : {"the ", "a ", "an "}) {
        const std::string w = a;
        if (k.size() > w.size() && k.starts_with(w)) return k.substr(w.size());
    }
    return k;
}

}  // namespace hem::library
