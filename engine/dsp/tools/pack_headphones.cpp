// HEM Unleashed sound engine. GPL-3.0-or-later.
// Usage: hem_pack_headphones <AutoEq results folder> <AutoEq commit> <output file>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "hem/dsp/headphones.h"

namespace fs = std::filesystem;
using namespace hem::dsp;

static std::string slurp(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
static std::string utf8(const fs::path& p) {
    const auto s = p.u8string();
    return {s.begin(), s.end()};
}

int main(int argc, char** argv) {
    if (argc != 4) return std::fprintf(stderr, "usage: hem_pack_headphones <results> <commit> <out>\n"), 2;
    std::vector<HeadphoneRecord> all;
    int skipped = 0;
    const fs::path root = argv[1];
    for (const auto& entry : fs::recursive_directory_iterator(root)) {
        const std::string file = utf8(entry.path().filename());
        constexpr std::string_view tail = " ParametricEQ.txt";
        if (!file.ends_with(tail)) continue;
        HeadphoneRecord r;
        r.name = file.substr(0, file.size() - tail.size());
        const fs::path inside = fs::relative(entry.path(), root);
        r.source = utf8(*inside.begin());
        r.rig = utf8(*std::next(inside.begin()));
        const fs::path fixedPath = entry.path().parent_path() / fs::path(std::u8string(r.name.begin(), r.name.end()) + u8" FixedBandEQ.txt");
        Settings fixed;
        std::string why;
        if (!readFilterText(slurp(entry.path()), r.bands, why) || !readFilterText(slurp(fixedPath), fixed, why) ||
            fixed.parametricCount != 10) {
            ++skipped;
            std::printf("skipped: %s (%s)\n", utf8(inside).c_str(), why.c_str());
            continue;
        }
        r.sliders.preampDb = fixed.preampDb;
        for (int i = 0; i < 10; ++i) r.sliders.graphicGain[i] = fixed.parametric[i].gain;
        all.push_back(std::move(r));
    }
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) {
        return std::tie(a.name, a.source, a.rig) < std::tie(b.name, b.source, b.rig);
    });
    if (all.empty() || all.size() > 65535) return std::fprintf(stderr, "nothing usable found\n"), 1;
    const auto bytes = packHeadphones(all, argv[2]);
    std::ofstream(argv[3], std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    HeadphoneList check;
    if (!check.load(bytes)) return std::fprintf(stderr, "the packed file does not read back\n"), 1;
    std::printf("%zu measurements, %zu models, %d skipped, %zu bytes\n", check.size(), check.models(), skipped, bytes.size());
}
