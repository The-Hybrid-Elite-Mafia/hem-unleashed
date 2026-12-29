// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Song details inside music files, plus CUE, M3U, PLS and LRC text files.
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "types.h"

namespace hem::playback {

struct ReplayGainInfo {
    std::optional<double> trackDb, albumDb, trackPeak, albumPeak;
};
struct Picture {
    std::string mime, data;
};
struct Tags {
    std::string title, artist, album, albumArtist, composer, genre, comment, lyrics, cueSheet;
    int year = 0, track = 0, trackTotal = 0, disc = 0, discTotal = 0;
    int rating = -1;  // 0 to 5, -1 = none
    ReplayGainInfo gain;
    int durationMs = 0, bitRateKbps = 0, sampleRate = 0, channels = 0;
};
Result<Tags> readTags(const std::string& utf8Path);
Result<Tags> readTagsFd(int fd, const std::string& nameHint);
std::optional<Picture> readPicture(const std::string& utf8Path);
std::optional<Picture> readPictureFd(int fd, const std::string& nameHint);

// Only the filled-in fields are changed; an empty string clears a field.
struct TagEdit {
    std::optional<std::string> title, artist, album, albumArtist, composer, genre, comment, lyrics;
    std::optional<int> year, track, disc, rating;
    std::optional<Picture> picture;  // empty data removes the picture
};
Result<void> writeTags(const std::string& utf8Path, const TagEdit&);
Result<void> writeTagsFd(int readWriteFd, const std::string& nameHint, const TagEdit&);

struct CueTrack {
    std::string file, title, artist, composer;
    int number = 0;
    double startSec = 0, endSec = -1;  // -1 = to the end of the file
    ReplayGainInfo gain;
};
struct CueSheet {
    std::string album, artist, genre;
    int year = 0;
    std::vector<CueTrack> tracks;
};
Result<CueSheet> parseCue(const std::string& text);

struct ListEntry {
    std::string location, title;
    int seconds = -1;
};
std::vector<ListEntry> parsePlaylist(const std::string& text);  // M3U, M3U8 and PLS
std::string writeM3u8(const std::vector<ListEntry>&);

struct LyricLine {
    int64_t ms = -1;  // -1 = not timed
    std::string text;
};
struct Lyrics {
    bool synced = false;
    std::vector<LyricLine> lines;
    int lineAt(int64_t ms) const;  // -1 before the first line
};
Lyrics parseLyrics(const std::string& text);

std::string toUtf8(const std::string& bytes);  // UTF-8, UTF-16 with a mark, or old Windows text

}  // namespace hem::playback
