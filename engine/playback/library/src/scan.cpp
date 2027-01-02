// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Walks the music folders and keeps the database in step with them.
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
#include <thread>
#include <unordered_map>
#include <unordered_set>

#include "impl.h"

namespace hem::library {
namespace {

namespace fs = std::filesystem;
using Entry = FileTree::Entry;

const std::unordered_set<std::string> kSound = {
    "mp3", "mp2", "mp1", "flac", "wav", "wave", "w64", "rf64", "aif", "aiff", "aifc", "m4a", "m4b", "mp4", "alac", "aac", "ogg", "oga",
    "opus", "spx", "wma", "asf", "ape", "wv", "mpc", "mp+", "mpp", "tta", "tak", "ac3", "eac3", "dts", "dsf", "dff", "mka", "webm",
    "weba", "caf", "au", "snd", "amr", "awb", "3gp", "shn", "ofr", "voc", "mod", "xm", "s3m", "it", "mptm", "mtm", "umx", "stm", "669",
    "med", "okt", "ult", "far", "dbm", "psm", "ptm"};
const std::unordered_set<std::string> kPicture = {"jpg", "jpeg", "png", "webp"};

std::string ending(const std::string& name) {
    const size_t d = name.rfind('.');
    if (d == std::string::npos || d == 0) return {};
    std::string e = name.substr(d + 1);
    for (char& c : e) c = char(c >= 'A' && c <= 'Z' ? c + 32 : c);
    return e;
}
std::string stem(const std::string& name) {
    const size_t d = name.rfind('.');
    return d == std::string::npos || d == 0 ? name : name.substr(0, d);
}
int pictureRank(const std::string& name) {  // lower is better, 99 = not a cover
    if (!kPicture.contains(ending(name))) return 99;
    const std::string s = foldText(stem(name));
    int i = 0;
    for (const char* w : {"cover", "folder", "front", "album", "albumart", "artwork"}) {
        if (s == w) return i;
        ++i;
    }
    return s.contains("cover") || s.contains("front") ? 20 : s.contains("back") || s.contains("disc") || s.contains("inlay") ? 60 : 40;
}

struct Found {
    Entry file;
    int other = 0;  // not wanted, as in LeftOut::why less one: 1 not music, 2 a part of a song, 3 the whole song beside its parts
    std::string folder, lyrics, cue;
    std::string sign;  // changes when anything we read from changes
};
struct FolderSeen {
    std::string uri, parent, name, path, cover;
};
struct Read {
    bool part = false;  // its own title says it is a part of a song
    playback::Tags tags;
    std::string problem;
    std::vector<playback::CueTrack> cue;
    playback::CueSheet sheet;
};

std::string cap(std::string s, size_t n) {
    if (s.size() <= n) return s;
    while (n && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n;
    s.resize(n);
    return s;
}

class DiskTree final : public FileTree {
    static fs::path p(const std::string& s) { return fs::path(reinterpret_cast<const char8_t*>(s.c_str())); }
    static std::string u(const fs::path& x) {
        const auto s = x.generic_u8string();
        return {reinterpret_cast<const char*>(s.data()), s.size()};
    }

public:
    Result<std::vector<Entry>> list(const std::string& folder) override {
        std::error_code ec;
        fs::directory_iterator it(p(folder), ec);
        if (ec) return playback::fail(ec.message());
        std::vector<Entry> out;
        for (const fs::directory_iterator end; it != end; it.increment(ec)) {
            if (ec) return playback::fail(ec.message());
            Entry e;
            e.uri = u(it->path());
            e.name = u(it->path().filename());
            std::error_code a;
            // Links to folders are not followed: they can go round in circles.
            const bool link = it->is_symlink(a);
            e.folder = !link && it->is_directory(a);
            if (!e.folder) {
                if (!it->is_regular_file(a) || a) continue;
                e.size = int64_t(it->file_size(a));
                const auto t = it->last_write_time(a);
                e.modified = std::chrono::duration_cast<std::chrono::seconds>(fs::file_time_type::clock::to_sys(t).time_since_epoch()).count();
            }
            out.push_back(std::move(e));
        }
        return out;
    }
    Result<playback::Tags> tags(const Entry& e) override { return playback::readTags(e.uri); }
    Result<std::string> text(const std::string& uri, size_t most) override {
        std::ifstream f(p(uri), std::ios::binary);
        if (!f) return playback::fail("can not open " + uri);
        std::string s(most, 0);
        f.read(s.data(), std::streamsize(most));
        s.resize(size_t(f.gcount()));
        return s;
    }
};

}  // namespace

std::unique_ptr<FileTree> diskTree() { return std::make_unique<DiskTree>(); }

std::string phonePath(const std::string& uri) {
    std::string p = uri;
    if (uri.starts_with("content:")) {
        const size_t d = uri.rfind("/document/");
        if (d == std::string::npos) return {};
        p.clear();
        const auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; };
        for (size_t i = d + 10; i < uri.size(); ++i)
            if (uri[i] == '%' && i + 2 < uri.size() && hex(uri[i + 1]) >= 0 && hex(uri[i + 2]) >= 0) p += char(hex(uri[i + 1]) * 16 + hex(uri[i + 2])), i += 2;
            else p += uri[i];
        const size_t c = p.find(':');
        if (c == std::string::npos) return {};
        const std::string drive = p.substr(0, c), rest = p.substr(c + 1);
        if (drive == "raw") p = rest;
        else if (!uri.starts_with("content://com.android.externalstorage.documents/")) return {};
        else p = (drive == "primary" ? "/storage/emulated/0/" : drive == "home" ? "/storage/emulated/0/Documents/" : "/storage/" + drive + "/") + rest;
    }
    for (const std::string_view same : {"/sdcard/", "/storage/self/primary/", "/mnt/sdcard/"})
        if (p.starts_with(same)) return "/storage/emulated/0/" + p.substr(same.size());
    return p;
}
bool inSoundFolder(const std::string& path) {
    // Names that mean this wherever they are, and names that only do right at the top of a phone's storage:
    // a folder called Recordings somewhere inside Music can well be somebody's songs.
    static const std::unordered_set<std::string> anywhere = {
        "ringtones", "ringtone", "notifications", "notification sounds", "alarms", "voice recorder", "voice recordings", "voice recording", "voice memos", "voice notes",
        "whatsapp voice notes", "whatsapp business voice notes", "sound recorder", "sound_recorder", "soundrecorder", "voicerecorder", "call recordings", "call recording",
        "callrecordings", "callrecording", "call_rec", "callrecorder", "phonerecord"};
    static const std::unordered_set<std::string> atTop = {"recordings", "recording", "recorder", "call", "callrec", "record"};
    std::string rest = path;
    bool phone = false;
    if (path.starts_with("/storage/")) {
        size_t at = path.find('/', 9);
        if (path.starts_with("/storage/emulated/")) at = path.find('/', 18);
        if (at != std::string::npos) rest = path.substr(at + 1), phone = true;
    }
    size_t from = 0;
    for (int depth = 0;; ++depth) {
        const size_t to = rest.find_first_of("/\\", from);
        if (to == std::string::npos) return false;  // the last part is the file's own name
        const std::string n = foldText(rest.substr(from, to - from));
        if (anywhere.contains(n) || (phone && depth == 0 && atTop.contains(n))) return true;
        from = to + 1;
    }
}
std::string stemPart(const std::string& title, bool& numbered) {
    static const std::unordered_set<std::string> parts = {"woodwinds", "brass", "fx", "synth", "strings", "percussion", "keyboard", "guitar", "bass", "drums", "backing vocals", "vocals"};
    std::vector<std::string> w(1);
    for (const char c : searchText(title))
        if (std::string_view(" _-.()[]").contains(c)) { if (!w.back().empty()) w.emplace_back(); }
        else w.back() += c;
    if (w.back().empty()) w.pop_back();
    const auto number = [](const std::string& s) { return s.size() <= 2 && std::ranges::all_of(s, [](char c) { return c >= '0' && c <= '9'; }); };
    numbered = w.size() > 1 && number(w[0]) && std::stoi(w[0]) <= 12;
    if (numbered) w.erase(w.begin());
    if (w.size() > 1 && number(w.back())) w.pop_back();  // "Drums (1)": downloaded twice
    std::string s;
    for (const auto& x : w) s += (s.empty() ? "" : " ") + x;
    return parts.contains(s) ? s : std::string();
}

Result<ScanReport> Library::Impl::scan(FileTree& tree, const std::vector<std::string>& roots, const ScanOptions& o,
                                       const std::atomic<bool>* cancel, const std::function<void(const ScanProgress&)>& progress) {
    std::lock_guard once(scanning);
    ScanReport report;
    ScanProgress pr;
    const auto stopped = [&] { return cancel && cancel->load(); };
    const int64_t now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();

    // 1. Look at every folder.
    std::vector<Found> files;
    std::vector<FolderSeen> folders;
    std::vector<std::pair<Entry, std::string>> lists, sheets;  // playlist or CUE file, its folder
    std::unordered_set<std::string> visited, unreadable;
    struct Todo { std::string uri, parent, name, path; };
    std::vector<Todo> todo;
    {
        std::lock_guard l(m);
        for (const auto& r : roots) {
            auto q = db("SELECT parent,name,path FROM folders WHERE uri=?");
            if (q.with(r).next()) todo.push_back({r, q.text(0), q.text(1), q.text(2)});
            else todo.push_back({r, "", lastPart(r), lastPart(r)});
        }
    }
    const std::set<std::string> tops(roots.begin(), roots.end());
    while (!todo.empty()) {
        if (stopped()) { report.canceled = true; return report; }
        Todo t = std::move(todo.back());
        todo.pop_back();
        if (!visited.insert(t.uri).second) continue;
        pr.now = t.path;
        if (progress) progress(pr);
        auto got = tree.list(t.uri);
        if (!got) {
            unreadable.insert(t.uri);
            if (tops.contains(t.uri)) report.unreadableRoots.push_back(t.uri);
            else report.problems.emplace_back(t.path, got.error().message);
            continue;
        }
        if (std::ranges::any_of(*got, [](const Entry& e) { return e.name == ".nomedia"; })) continue;
        FolderSeen f{t.uri, t.parent, t.name, t.path, {}};
        int best = 99;
        std::unordered_map<std::string, const Entry*> lyric;
        for (const auto& e : *got)
            if (!e.folder) {
                if (ending(e.name) == "lrc") lyric[foldText(stem(e.name))] = &e;
                const int r = pictureRank(e.name);
                if (r < best) best = r, f.cover = e.uri;
            }
        // What lies together tells more than one name: a lone "Strings" is a song, beside "Drums" and "Bass" it is a part of one.
        std::set<std::string> partsHere;
        bool numberedHere = false;
        if (o.noStems)
            for (const auto& e : *got)
                if (!e.folder && kSound.contains(ending(e.name))) {
                    bool n = false;
                    if (auto p = stemPart(stem(e.name), n); !p.empty()) partsHere.insert(std::move(p)), numberedHere |= n;
                }
        const auto why = [&](const Entry& e) {
            if (o.musicOnly && (e.notMusic || inSoundFolder(phonePath(e.uri)))) return 1;
            if (!o.noStems) return 0;
            bool n = false;
            if (!stemPart(stem(e.name), n).empty()) return n || partsHere.size() >= 3 ? 2 : 0;
            return numberedHere && e.name.size() > 2 && e.name[0] == '0' && (e.name[1] == ' ' || e.name[1] == '_') ? 3 : 0;
        };
        for (auto& e : *got) {
            if (e.folder) {
                if (!e.name.starts_with('.')) todo.push_back({e.uri, t.uri, e.name, t.path + "/" + e.name});
                continue;
            }
            const std::string end = ending(e.name);
            if (e.name.starts_with("._")) continue;
            if (end == "cue") sheets.emplace_back(e, t.uri);
            else if (end == "m3u" || end == "m3u8" || end == "pls") lists.emplace_back(e, t.uri);
            else if (kSound.contains(end)) {
                Found x{e, why(e), t.uri, {}, {}, std::to_string(e.size) + ":" + std::to_string(e.modified)};
                if (const auto l = lyric.find(foldText(stem(e.name))); l != lyric.end()) x.lyrics = l->second->uri;
                files.push_back(std::move(x));
                ++pr.found;
            }
        }
        folders.push_back(std::move(f));
    }

    // 2. Tie each CUE sheet to its sound file.
    std::unordered_map<std::string, playback::CueSheet> cues;  // sound file address to its sheet
    if (o.cueSheets && !sheets.empty()) {
        std::unordered_map<std::string, Found*> byName, byStem;
        for (auto& f : files) {
            byName[f.folder + "\n" + foldText(f.file.name)] = &f;
            byStem[f.folder + "\n" + foldText(stem(f.file.name))] = &f;
        }
        for (const auto& [e, folder] : sheets) {
            auto text = tree.text(e.uri, 1 << 20);
            if (!text) { report.problems.emplace_back(e.name, text.error().message); continue; }
            auto sheet = playback::parseCue(playback::toUtf8(*text));
            if (!sheet) { report.problems.emplace_back(e.name, sheet.error().message); continue; }
            std::map<std::string, std::vector<playback::CueTrack>> perFile;
            for (const auto& t : sheet->tracks) perFile[t.file].push_back(t);
            for (auto& [name, tracks] : perFile) {
                const std::string n = lastPart(name);
                Found* f = nullptr;
                if (auto i = byName.find(folder + "\n" + foldText(n)); i != byName.end()) f = i->second;
                else if (auto j = byStem.find(folder + "\n" + foldText(stem(n))); j != byStem.end()) f = j->second;
                else if (auto k = byStem.find(folder + "\n" + foldText(stem(e.name))); k != byStem.end() && perFile.size() == 1) f = k->second;
                if (!f) { report.problems.emplace_back(e.name, "its sound file is missing: " + n); continue; }
                if (!f->cue.empty()) continue;
                // One file per song needs no cutting.
                if (tracks.size() == 1 && tracks[0].startSec <= 0 && perFile.size() > 1) continue;
                f->cue = e.uri;
                f->sign += "|" + std::to_string(e.size) + ":" + std::to_string(e.modified);
                playback::CueSheet part = *sheet;
                part.tracks = tracks;
                cues[f->file.uri] = std::move(part);
            }
        }
    }
    for (auto& f : files) f.sign += "|" + f.lyrics + (o.cueSheets ? "" : "|n") + "|" + std::to_string(o.shortestMs) + (f.other ? "|x" + std::to_string(f.other) : "") + (o.noStems ? "|s" : "");

    // 3. Compare with what we know.
    struct Known { std::string sign, folder, name; int64_t size; };
    std::unordered_map<std::string, Known> known;
    std::unordered_map<std::string, std::string> parentOf;
    {
        std::lock_guard l(m);
        for (auto q = db("SELECT uri,parent FROM folders"); q.next();) parentOf[q.text(0)] = q.text(1);
        for (auto q = db("SELECT uri,sign,folder,name,size FROM files"); q.next();)
            known[q.text(0)] = {q.text(1), q.text(2), q.text(3), q.num(4)};
    }
    std::vector<Found*> toRead;
    std::unordered_set<std::string> seen;
    for (auto& f : files) {
        seen.insert(f.file.uri);
        const auto k = known.find(f.file.uri);
        if (o.everything || k == known.end() || k->second.sign != f.sign) toRead.push_back(&f);
    }
    // Gone = was inside a folder we looked at and is not there now.
    std::vector<std::string> gone;
    for (const auto& [uri, k] : known) {
        if (seen.contains(uri)) continue;
        std::string at = k.folder;
        for (int depth = 0; depth < 200 && !at.empty(); ++depth) {
            if (unreadable.contains(at)) break;
            if (tops.contains(at)) { gone.push_back(uri); break; }
            const auto p = parentOf.find(at);
            at = p == parentOf.end() ? std::string() : p->second;
        }
    }
    // The same file in a new place keeps everything we know about it.
    std::unordered_map<std::string, std::string> moved;  // new address to old
    {
        std::unordered_map<std::string, std::string> lost;
        for (const auto& g : gone) lost[known[g].name + "\n" + std::to_string(known[g].size)] = g;
        for (const Found* f : toRead)
            if (!known.contains(f->file.uri))
                if (const auto i = lost.find(f->file.name + "\n" + std::to_string(f->file.size)); i != lost.end()) {
                    moved[f->file.uri] = i->second;
                    lost.erase(i);
                }
    }

    {
        std::lock_guard l(m);
        Transaction tx(db);
        for (const auto& f : folders)
            db("INSERT INTO folders(uri,parent,name,path,cover,nameKey) VALUES(?,?,?,?,?,?) ON CONFLICT(uri) DO UPDATE SET parent=excluded.parent,"
               "name=excluded.name,path=excluded.path,cover=excluded.cover,nameKey=excluded.nameKey")
                .with(f.uri, f.parent, f.name, f.path, f.cover, foldText(f.name)).run();
        tx.commit();
    }

    // 4. Read the new and changed files, a few at a time, and store each batch.
    constexpr size_t kBatch = 128;
    for (size_t from = 0; from < toRead.size(); from += kBatch) {
        if (stopped()) { report.canceled = true; return report; }
        const size_t n = std::min(kBatch, toRead.size() - from);
        std::vector<Read> got(n);
        std::atomic<size_t> at{0};
        const auto work = [&] {
            for (size_t i; (i = at++) < n;) {
                const Found& f = *toRead[from + i];
                Read& r = got[i];
                if (f.other) continue;
                if (auto t = tree.tags(f.file)) r.tags = std::move(*t);
                else { r.problem = t.error().message; continue; }
                if (bool numbered = false; o.noStems && !stemPart(r.tags.title, numbered).empty() && numbered) r.part = true;
                if (r.tags.durationMs <= 0 && r.tags.sampleRate <= 0) { r.problem = "there is no sound in this file"; continue; }
                if (const auto c = cues.find(f.file.uri); c != cues.end()) r.sheet = c->second, r.cue = c->second.tracks;
                else if (o.cueSheets && !r.tags.cueSheet.empty())
                    if (auto s = playback::parseCue(r.tags.cueSheet); s && s->tracks.size() > 1) r.sheet = *s, r.cue = s->tracks;
            }
        };
        {
            std::vector<std::jthread> crew;
            for (int i = 1; i < std::clamp(o.threads, 1, 16); ++i) crew.emplace_back(work);
            work();
        }
        std::lock_guard l(m);
        Transaction tx(db);
        for (size_t i = 0; i < n; ++i) {
            const Found& f = *toRead[from + i];
            const Read& r = got[i];
            const std::string& uri = f.file.uri;
            if (const auto mv = moved.find(uri); mv != moved.end()) {
                db("UPDATE songs SET uri=?,folder=? WHERE uri=?").with(uri, f.folder, mv->second).run();
                db("DELETE FROM files WHERE uri=?").with(mv->second).run();
            }
            db("INSERT INTO files(uri,folder,name,size,sign,other) VALUES(?,?,?,?,?,?) ON CONFLICT(uri) DO UPDATE SET "
               "folder=excluded.folder,name=excluded.name,size=excluded.size,sign=excluded.sign,other=excluded.other,short=0")
                .with(uri, f.folder, f.file.name, f.file.size, f.sign, f.other ? f.other : r.part ? 2 : 0).run();
            int was = 0, kept = 0, tooShort = 0;
            { auto q = db("SELECT count(*) FROM songs WHERE uri=? AND missing=0"); if (q.with(uri).next()) was = q.small(0); }
            if (!r.problem.empty()) {
                report.problems.emplace_back(uri, r.problem);
                db("UPDATE songs SET missing=1 WHERE uri=?").with(uri).run();
                continue;
            }
            // Left out only hides: stars, likes and counts wait for its return.
            db("UPDATE songs SET missing=1 WHERE uri=?").with(uri).run();
            if (f.other || r.part) { report.out += was; continue; }
            const auto& t = r.tags;
            const auto store = [&](int cue, const std::string& title, const std::string& artist, const std::string& composer, int track,
                                   double start, double end, int64_t len, const playback::ReplayGainInfo& g) {
                if (o.shortestMs > 0 && len > 0 && len < o.shortestMs) { ++tooShort; return; }
                ++kept;
                std::string name = title.empty() ? stem(f.file.name) : title;
                const std::string album = cue && !r.sheet.album.empty() ? r.sheet.album : t.album;
                const std::string by = cue && !r.sheet.artist.empty() ? r.sheet.artist : t.albumArtist;
                const std::string who = !artist.empty() ? artist : cue && !r.sheet.artist.empty() ? r.sheet.artist : t.artist;
                const std::string genre = cue && !r.sheet.genre.empty() ? r.sheet.genre : t.genre;
                const int year = cue && r.sheet.year ? r.sheet.year : t.year;
                const auto key = [&](const std::string& x) { return sortKey(cap(x, 500), rules.keepArticles); };
                bool isNew;
                { auto q = db("SELECT 1 FROM songs WHERE uri=? AND cue=?"); isNew = !q.with(uri, cue).next(); }
                if (isNew) {
                    // A song we knew somewhere else, or from a backup: same name, same length, and its old place is empty.
                    int64_t old = 0;
                    {
                        auto q = db("SELECT id FROM songs WHERE nameKey=? AND cue=? AND missing=1 AND stream=0 AND abs(lengthMs-?)<1500 "
                                    "AND uri NOT IN (SELECT uri FROM files) ORDER BY id LIMIT 1");
                        if (q.with(foldText(f.file.name), cue, len).next()) old = q.num(0);
                    }
                    if (old) db("UPDATE songs SET uri=? WHERE id=?").with(uri, old).run(), isNew = false;
                }
                db("INSERT INTO songs(uri,cue,name,folder,title,artist,album,albumArtist,composer,genre,year,track,disc,lengthMs,startSec,endSec,"
                   "kbps,sampleRate,channels,size,modified,added,trackDb,albumDb,trackPeak,albumPeak,lyricsUri,"
                   "titleKey,artistKey,albumKey,albumArtistKey,genreKey,composerKey,nameKey,find,missing) "
                   "VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,0) ON CONFLICT(uri,cue) DO UPDATE SET "
                   "name=excluded.name,folder=excluded.folder,title=excluded.title,artist=excluded.artist,album=excluded.album,"
                   "albumArtist=excluded.albumArtist,composer=excluded.composer,genre=excluded.genre,year=excluded.year,track=excluded.track,"
                   "disc=excluded.disc,lengthMs=excluded.lengthMs,startSec=excluded.startSec,endSec=excluded.endSec,kbps=excluded.kbps,"
                   "sampleRate=excluded.sampleRate,channels=excluded.channels,size=excluded.size,modified=excluded.modified,"
                   "trackDb=excluded.trackDb,albumDb=excluded.albumDb,trackPeak=excluded.trackPeak,albumPeak=excluded.albumPeak,"
                   "lyricsUri=excluded.lyricsUri,titleKey=excluded.titleKey,artistKey=excluded.artistKey,albumKey=excluded.albumKey,"
                   "albumArtistKey=excluded.albumArtistKey,genreKey=excluded.genreKey,composerKey=excluded.composerKey,"
                   "nameKey=excluded.nameKey,find=excluded.find,missing=0")
                    .with(uri, cue, f.file.name, f.folder, cap(name, 2000), cap(who, 2000), cap(album, 2000), cap(by, 2000), cap(composer, 2000),
                          cap(genre, 2000), year, track, t.disc, len, start, end, t.bitRateKbps, t.sampleRate, t.channels, f.file.size,
                          f.file.modified, now, g.trackDb, g.albumDb, g.trackPeak, g.albumPeak, f.lyrics, key(name),
                          key(who), key(album), key(by.empty() ? who : by), sortKey(cap(genre, 500)),
                          sortKey(cap(composer, 500)), foldText(f.file.name),
                          searchText(cap(name, 500) + "\n" + cap(who, 500) + "\n" + cap(album, 500) + "\n" + cap(by, 500) + "\n" + cap(composer, 500) +
                                   "\n" + f.file.name))
                    .run();
                int64_t id = 0;
                { auto q = db("SELECT id FROM songs WHERE uri=? AND cue=?"); if (q.with(uri, cue).next()) id = q.num(0); }
                nameSong(id, cap(who, 2000), cap(by, 2000), cap(genre, 2000), cap(composer, 2000));
                // A rating written in the file counts only until the listener rates the song.
                if (isNew && t.rating > 0) db("UPDATE songs SET stars=? WHERE uri=? AND cue=?").with(t.rating, uri, cue).run();
                ++(isNew ? report.added : report.changed);
            };
            if (r.cue.empty()) store(0, t.title, t.artist, t.composer, t.track, 0, -1, t.durationMs, t.gain);
            else
                for (const auto& c : r.cue) {
                    const int64_t end = c.endSec >= 0 ? int64_t(c.endSec * 1000) : int64_t(t.durationMs);
                    store(std::max(1, c.number), c.title.empty() ? stem(f.file.name) + " " + std::to_string(c.number) : c.title, c.artist, c.composer,
                          c.number, c.startSec, c.endSec, std::max<int64_t>(0, end - int64_t(c.startSec * 1000)), c.gain);
                }
            if (tooShort) db("UPDATE files SET short=? WHERE uri=?").with(tooShort, uri).run(), report.out += std::clamp(was - kept, 0, tooShort);
        }
        tx.commit();
        pr.read += int(n);
        pr.now = toRead[from + n - 1]->file.name;
        if (progress) progress(pr);
    }

    // 5. Tidy up.
    std::lock_guard l(m);
    Transaction tx(db);
    for (const auto& g : gone) {
        db("UPDATE songs SET missing=1 WHERE uri=?").with(g).run();
        db("DELETE FROM files WHERE uri=?").with(g).run();
    }
    report.gone = int(gone.size() - moved.size());
    db.run("DELETE FROM folders WHERE uri NOT IN (SELECT folder FROM files) AND uri NOT IN (SELECT parent FROM folders)"
           " AND uri NOT IN (SELECT folder FROM songs)");
    // Playlist files
    if (o.playlists)
        for (const auto& [e, folder] : lists) {
            const std::string sign = std::to_string(e.size) + ":" + std::to_string(e.modified);
            int64_t id = 0;
            std::string old;
            { auto q = db("SELECT id,sign FROM playlists WHERE uri=?"); if (q.with(e.uri).next()) id = q.num(0), old = q.text(1); }
            if (id && old == sign && !o.everything) continue;
            auto text = tree.text(e.uri, 8 << 20);
            if (!text) { report.problems.emplace_back(e.name, text.error().message); continue; }
            if (id) db("UPDATE playlists SET sign=? WHERE id=?").with(sign, id).run();
            else {
                db("INSERT INTO playlists(name,nameKey,uri,sign,folder) VALUES(?,?,?,?,?)").with(stem(e.name), sortKey(stem(e.name)), e.uri, sign, folder).run();
                id = db.lastId();
            }
            db("DELETE FROM items WHERE list=?").with(id).run();
            int64_t pos = 0;
            for (const auto& line : playback::parsePlaylist(playback::toUtf8(*text)))
                db("INSERT INTO items(list,pos,song,line) VALUES(?,?,0,?)").with(id, pos++, line.location).run();
            ++report.playlists;
        }
    {
        std::vector<int64_t> open;
        for (auto q = db("SELECT DISTINCT list FROM items WHERE song=0"); q.next();) open.push_back(q.num(0));
        for (const int64_t id : open) link(id);
    }
    { auto q = db("SELECT count(*) FROM songs WHERE missing=0 AND stream=0"); q.next(); report.songs = q.small(0); }
    { auto q = db("SELECT coalesce(sum(short),0),coalesce(sum(other=1),0),coalesce(sum(other>1),0) FROM files"); q.next(); report.stems = q.small(2); report.tooShort = q.small(0), report.notMusic = q.small(1); }
    tx.commit();
    return report;
}

}  // namespace hem::library
