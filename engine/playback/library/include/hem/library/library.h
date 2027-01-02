// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// The song library both apps share: finding music, lists, search, playlists, the queue, likes,
// play counts, bookmarks, settings and backup. Everything lives in one database file.
// Any normal thread may call it. Never the audio thread.
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "hem/playback/byte_source.h"
#include "hem/playback/tags.h"

namespace hem::library {

using playback::Error;
using playback::Result;

// Where music files are. The PC uses plain folders; the phone supplies its own for picked folders.
class FileTree {
public:
    struct Entry {
        std::string uri, name;
        bool folder = false;
        int64_t size = 0, modified = 0;  // seconds since 1970
        bool notMusic = false;           // the phone itself says so: a ringtone, an alarm, a recording
    };
    virtual ~FileTree() = default;
    virtual Result<std::vector<Entry>> list(const std::string& folderUri) = 0;
    virtual Result<playback::Tags> tags(const Entry&) = 0;                       // several threads at once
    virtual Result<std::string> text(const std::string& uri, size_t most) = 0;   // whole small file
};
std::unique_ptr<FileTree> diskTree();

// The plain path behind a phone's address for a file, picked folders included. Empty when the address does not tell.
std::string phonePath(const std::string& uri);
// Is this file in one of the usual folders for ringtones, alarms, notification sounds, voice or call recordings?
bool inSoundFolder(const std::string& path);
// The separate parts of a song, as music makers export them: "10 Drums.wav", "3_FX.mp3". Gives the part's name, or nothing.
// `numbered` tells if a number stood before it. Without one it can just as well be a song's title.
std::string stemPart(const std::string& title, bool& numbered);

struct Song {
    int64_t id = 0;
    std::string uri, name, folder;  // file address, file name, folder address
    std::string title, artist, album, albumArtist, composer, genre;
    int year = 0, track = 0, disc = 0;
    int64_t lengthMs = 0;
    double startSec = 0, endSec = -1;  // CUE tracks
    int kbps = 0, sampleRate = 0, channels = 0;
    int64_t size = 0, modified = 0, added = 0, lastPlayed = 0;
    int plays = 0;
    int liked = 0;           // -1 dislike, 0 nothing, 1 like
    int stars = 0;           // 0 to 5
    int64_t resumeMs = 0;    // where a long song was left
    playback::ReplayGainInfo gain;
    std::string lyricsUri;   // .lrc file beside the song, empty = none
    std::string coverUri;    // picture in the song's folder, empty = none
    bool stream = false, missing = false;
    std::string type() const;  // "FLAC", "WAV"
};

enum class Kind : uint8_t {
    // plain lists
    AllSongs, MostPlayed, TopRated, LowRated, RecentlyPlayed, RecentlyAdded, Long, Queue, Bookmarks, Streams,
    // groups; `key` in ListRef says which one
    Folder, FolderTree, Album, Artist, AlbumArtist, Genre, Year, Composer, Playlist,
};
constexpr int kKinds = 19;
constexpr bool isGroup(Kind k) { return k >= Kind::Folder; }

enum class Sort : uint8_t {
    Natural,  // what suits the list: track order in an album, hand order in a playlist, newest first in history
    Title, FileName, Artist, Album, TrackNumber, Length, Year, Added, Modified, LastPlayed, Plays, Rating, FolderPath,
};

// Names one list of songs. Two equal ListRefs always give the same songs in the same order.
struct ListRef {
    Kind kind = Kind::AllSongs;
    std::string key = {};     // which group
    std::string search = {};  // every word must appear somewhere
    Sort sort = Sort::Natural;
    bool down = false;   // reversed
    bool operator==(const ListRef&) const = default;
    std::string text() const;
    static ListRef only(int64_t song) { return {Kind::AllSongs, std::to_string(song)}; }  // just this one, in the lists or not
    bool one() const { return kind == Kind::AllSongs && !key.empty(); }
    static std::optional<ListRef> parse(const std::string&);
};

struct GroupRow {
    std::string key, title, subtitle;
    int songs = 0, groups = 0;  // groups: folders inside, for the folder tree
    int64_t lengthMs = 0;
    int year = 0;
    int64_t coverSong = 0;      // a song whose picture stands for the group
};
enum class GroupSort : uint8_t { Title, Artist, Year, Songs, Length, Added };

struct Bookmark {
    int64_t id = 0, song = 0, positionMs = 0, made = 0;
    std::string note;
};

struct ScanOptions {
    int shortestMs = 0;           // leave out anything shorter. A file that does not tell its length stays
    bool noStems = false;         // leave out the separate parts of songs, and the whole song numbered 0 that lies with them
    bool musicOnly = false;       // leave out ringtones, alarms, notification sounds, voice and call recordings
    bool everything = false;      // read every file again, changed or not
    bool playlists = true, cueSheets = true;
    int threads = 4;
};
struct ScanProgress {
    int found = 0, read = 0;
    std::string now;
};
struct ScanReport {
    int songs = 0, added = 0, changed = 0, gone = 0, playlists = 0;
    int out = 0;                     // songs that were in the lists and were left out by this scan
    int tooShort = 0, notMusic = 0, stems = 0;  // everything left out as things are now, not only by this scan
    std::vector<std::string> unreadableRoots;                       // kept as they were
    std::vector<std::pair<std::string, std::string>> problems;      // file, reason
    bool canceled = false;
};

struct Limits {
    int listSize = 500;                 // most played, recently added and so on
    int64_t longMs = 45 * 60 * 1000;    // what counts as a long song
    bool joinAlbums = true;             // off: without an album artist, each artist gets an album of their own
    bool titlesOnly = false;            // a search for songs looks only at their titles
};

// How names in tags are read. Changing them works on the whole library at once, without reading files again.
struct NameRules {
    std::string splitArtists = ";", splitGenres = ";", splitComposers = ";";  // any of these letters parts two names
    std::vector<std::string> keepWhole = {};  // names that are never parted
    bool showWhole = false;     // also list the names as they were written together
    bool keepArticles = false;  // sort "The Beat" under T
    bool operator==(const NameRules&) const = default;
};

enum BackupPart : unsigned {
    kSettings = 1, kStats = 2, kPlaylists = 4, kQueue = 8, kStreams = 16, kBookmarks = 32, kFolders = 64, kEverything = 127
};

class Library {
public:
    static Result<std::unique_ptr<Library>> open(const std::string& utf8DatabasePath);
    ~Library();
    Library(const Library&) = delete;
    Library& operator=(const Library&) = delete;

    // Finding music. Songs that vanish keep their likes, counts and playlist places and come back with them.
    // A folder that can not be opened at all (card pulled out, access lost) is left exactly as it was.
    std::vector<std::string> roots() const;
    void setRoots(const std::vector<std::string>& folderUris);
    Result<ScanReport> scan(FileTree&, const ScanOptions& = {}, const std::atomic<bool>* cancel = nullptr,
                            const std::function<void(const ScanProgress&)>& progress = {});
    Result<ScanReport> scanFolder(FileTree&, const std::string& folderUri, const ScanOptions& = {},
                                  const std::atomic<bool>* cancel = nullptr, const std::function<void(const ScanProgress&)>& progress = {});

    // Lists
    void setLimits(const Limits&);
    void setNameRules(const NameRules&);  // remembered
    NameRules nameRules() const;
    std::vector<int64_t> songIds(const ListRef&) const;
    // The first place in a list sorted by title whose title starts with this letter or a later one.
    int placeOf(const ListRef&, char letter) const;
    std::vector<Song> songs(std::span<const int64_t> ids) const;  // same order; unknown ids are left out
    std::optional<Song> song(int64_t id) const;
    std::optional<Song> songByUri(const std::string& uri) const;
    std::vector<GroupRow> groups(Kind, const std::string& search = {}, GroupSort = GroupSort::Title, bool down = false) const;
    std::vector<GroupRow> albumsOf(Kind, const std::string& key) const;  // the albums of an artist, genre, composer or year, oldest first
    std::vector<int> playCounts(std::span<const int64_t> songs) const;
    std::vector<GroupRow> foldersIn(const std::string& folderUri) const;  // empty = the top
    std::map<Kind, int> counts() const;  // songs in plain lists, groups in the others

    // What the listener did
    void like(int64_t song, int value);
    void setStars(int64_t song, int stars);
    void countPlay(int64_t song, int64_t when);
    void setResume(int64_t song, int64_t ms);
    void resetStats();
    // After the tag editor: read one file again.
    Result<void> reread(FileTree&, int64_t song);
    void forget(int64_t song);  // the file was deleted on purpose
    struct LeftOut {
        std::string uri, name, path;  // path: its folder, to read
        int64_t size = 0;
        int why = 0;  // 1 too short, 2 not music, 3 a part of a song, 4 the whole song that lies with its parts
    };
    std::vector<LeftOut> leftOut() const;       // files of which nothing is in the lists
    void forgetFile(const std::string& uri);    // one of those, deleted on purpose
    // A file the listener opened by hand, whatever its length or folder. It gets a number to be played by, and stays out of the lists
    // unless a scan put it there. Play it with ListRef::only().
    int64_t openFile(FileTree&, const std::string& uri, const std::string& name);

    // Playlists. The queue is a list too: kQueueId.
    static constexpr int64_t kQueueId = 1;
    Result<int64_t> makePlaylist(const std::string& name);
    Result<void> renamePlaylist(int64_t, const std::string& name);
    void removePlaylist(int64_t);
    enum class Place { End, Start, Shuffled };
    void addTo(int64_t playlist, std::span<const int64_t> songs, Place = Place::End, uint64_t seed = 0, bool skipDoubles = false);
    int removeDoubles(int64_t playlist);  // keeps the first of each song, says how many went
    void setItems(int64_t playlist, std::span<const int64_t> songs);
    // Moves the picked places as one block so that the block starts before place `to` (places counted before the move).
    void moveItems(int64_t playlist, std::vector<int> places, int to);
    void removeItems(int64_t playlist, std::vector<int> places);
    void sortItems(int64_t playlist, Sort, bool down);
    std::vector<int64_t> items(int64_t playlist) const;  // hidden songs left out
    std::string exportPlaylist(int64_t playlist) const;  // M3U8 text
    struct Imported {
        int64_t playlist = 0;
        int found = 0;
        std::vector<std::string> notFound;
    };
    Result<Imported> importPlaylist(const std::string& name, const std::string& text, const std::string& nextToFolder = {});

    // Internet stations
    Result<int64_t> addStream(const std::string& url, const std::string& name);
    void editStream(int64_t song, const std::string& url, const std::string& name);

    int64_t addBookmark(int64_t song, int64_t positionMs, const std::string& note, int64_t when);
    void removeBookmark(int64_t id);
    std::vector<Bookmark> bookmarks() const;

    // Settings: any text under any name
    std::optional<std::string> get(const std::string& name) const;
    void set(const std::string& name, const std::string& value);
    void unset(const std::string& name);
    std::map<std::string, std::string> settings(const std::string& startingWith = {}) const;

    std::optional<std::string> shape(int64_t song) const;  // saved song shape
    void saveShape(int64_t song, const std::string& bytes);

    // Backup to one file, and back. `skipSettings`: names starting with these are never written (logins).
    Result<void> backup(const std::string& utf8Path, unsigned parts, const std::vector<std::string>& skipSettings = {}) const;
    Result<unsigned> restore(const std::string& utf8Path, unsigned parts);  // which parts were in it

private:
    struct Impl;
    explicit Library(std::unique_ptr<Impl>);
    std::unique_ptr<Impl> p_;
};

std::string searchText(const std::string& utf8);  // small letters, accents dropped
std::string foldText(const std::string& utf8);    // the same, with numbers padded so that 2 comes before 10
std::string sortKey(const std::string& utf8, bool keepArticles = false);  // the same, without a leading "The", "A" or "An"

}  // namespace hem::library
