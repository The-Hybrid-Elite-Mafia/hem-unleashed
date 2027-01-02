// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/library/library.h"

#include <algorithm>
#include <random>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

#include "impl.h"

namespace hem::library {
namespace {

constexpr int kVersion = 1;
const char* kTables = R"(
CREATE TABLE folders(uri TEXT PRIMARY KEY, parent TEXT NOT NULL, name TEXT NOT NULL, path TEXT NOT NULL, cover TEXT NOT NULL, nameKey TEXT NOT NULL) WITHOUT ROWID;
CREATE TABLE files(uri TEXT PRIMARY KEY, folder TEXT NOT NULL, name TEXT NOT NULL, size INTEGER NOT NULL, sign TEXT NOT NULL) WITHOUT ROWID;
CREATE TABLE songs(id INTEGER PRIMARY KEY AUTOINCREMENT, uri TEXT NOT NULL, cue INTEGER NOT NULL DEFAULT 0,
  name TEXT NOT NULL DEFAULT '', folder TEXT NOT NULL DEFAULT '', title TEXT NOT NULL DEFAULT '', artist TEXT NOT NULL DEFAULT '',
  album TEXT NOT NULL DEFAULT '', albumArtist TEXT NOT NULL DEFAULT '', composer TEXT NOT NULL DEFAULT '', genre TEXT NOT NULL DEFAULT '',
  year INTEGER NOT NULL DEFAULT 0, track INTEGER NOT NULL DEFAULT 0, disc INTEGER NOT NULL DEFAULT 0, lengthMs INTEGER NOT NULL DEFAULT 0,
  startSec REAL NOT NULL DEFAULT 0, endSec REAL NOT NULL DEFAULT -1, kbps INTEGER NOT NULL DEFAULT 0, sampleRate INTEGER NOT NULL DEFAULT 0,
  channels INTEGER NOT NULL DEFAULT 0, size INTEGER NOT NULL DEFAULT 0, modified INTEGER NOT NULL DEFAULT 0, added INTEGER NOT NULL DEFAULT 0,
  trackDb REAL, albumDb REAL, trackPeak REAL, albumPeak REAL, lyricsUri TEXT NOT NULL DEFAULT '',
  titleKey TEXT NOT NULL DEFAULT '', artistKey TEXT NOT NULL DEFAULT '', albumKey TEXT NOT NULL DEFAULT '', albumArtistKey TEXT NOT NULL DEFAULT '',
  genreKey TEXT NOT NULL DEFAULT '', composerKey TEXT NOT NULL DEFAULT '', nameKey TEXT NOT NULL DEFAULT '', find TEXT NOT NULL DEFAULT '',
  stream INTEGER NOT NULL DEFAULT 0, missing INTEGER NOT NULL DEFAULT 0, plays INTEGER NOT NULL DEFAULT 0, lastPlayed INTEGER NOT NULL DEFAULT 0,
  liked INTEGER NOT NULL DEFAULT 0, stars INTEGER NOT NULL DEFAULT 0, resumeMs INTEGER NOT NULL DEFAULT 0, UNIQUE(uri,cue));
CREATE INDEX songFolder ON songs(folder);
CREATE INDEX songName ON songs(nameKey,missing);
CREATE TABLE names(kind INTEGER NOT NULL, key TEXT NOT NULL, song INTEGER NOT NULL, name TEXT NOT NULL, PRIMARY KEY(kind,key,song)) WITHOUT ROWID;
CREATE INDEX nameSong ON names(song);
CREATE TABLE playlists(id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL, nameKey TEXT NOT NULL, uri TEXT NOT NULL DEFAULT '',
  sign TEXT NOT NULL DEFAULT '', folder TEXT NOT NULL DEFAULT '');
CREATE TABLE items(list INTEGER NOT NULL, pos INTEGER NOT NULL, song INTEGER NOT NULL, line TEXT NOT NULL DEFAULT '', PRIMARY KEY(list,pos)) WITHOUT ROWID;
CREATE INDEX itemSong ON items(song);
CREATE TABLE bookmarks(id INTEGER PRIMARY KEY AUTOINCREMENT, song INTEGER NOT NULL, positionMs INTEGER NOT NULL, note TEXT NOT NULL, made INTEGER NOT NULL);
CREATE TABLE settings(name TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID;
CREATE TABLE shapes(song INTEGER PRIMARY KEY, data BLOB NOT NULL);
INSERT INTO playlists(id,name,nameKey) VALUES(1,'Queue','queue');
)";

const char* kSong =
    "s.id,s.uri,s.name,s.folder,s.title,s.artist,s.album,s.albumArtist,s.composer,s.genre,s.year,s.track,s.disc,s.lengthMs,s.startSec,s.endSec,"
    "s.kbps,s.sampleRate,s.channels,s.size,s.modified,s.added,s.lastPlayed,s.plays,s.liked,s.stars,s.resumeMs,s.trackDb,s.albumDb,s.trackPeak,"
    "s.albumPeak,s.lyricsUri,s.stream,s.missing,coalesce(f.cover,'') FROM songs s LEFT JOIN folders f ON f.uri=s.folder ";

Song readSong(const Statement& q) {
    Song s;
    int c = 0;
    s.id = q.num(c++);
    for (auto* t : {&s.uri, &s.name, &s.folder, &s.title, &s.artist, &s.album, &s.albumArtist, &s.composer, &s.genre}) *t = q.text(c++);
    for (auto* n : {&s.year, &s.track, &s.disc}) *n = q.small(c++);
    s.lengthMs = q.num(c++);
    s.startSec = q.real(c++);
    s.endSec = q.real(c++);
    for (auto* n : {&s.kbps, &s.sampleRate, &s.channels}) *n = q.small(c++);
    for (auto* n : {&s.size, &s.modified, &s.added, &s.lastPlayed}) *n = q.num(c++);
    for (auto* n : {&s.plays, &s.liked, &s.stars}) *n = q.small(c++);
    s.resumeMs = q.num(c++);
    for (auto* g : {&s.gain.trackDb, &s.gain.albumDb, &s.gain.trackPeak, &s.gain.albumPeak}) {
        if (!q.null(c)) *g = q.real(c);
        ++c;
    }
    s.lyricsUri = q.text(c++);
    s.stream = q.small(c++) != 0;
    s.missing = q.small(c++) != 0;
    s.coverUri = q.text(c++);
    return s;
}

// How each kind of group is told apart, and what to show for it.
struct GroupBy {
    const char *key, *title, *sub, *sort;
};
GroupBy groupBy(Kind k, bool joinAlbums = true) {
    switch (k) {
        case Kind::Album:
            return {joinAlbums ? "(s.albumKey||char(31)||CASE WHEN s.albumArtist='' THEN '' ELSE s.albumArtistKey END)" : "(s.albumKey||char(31)||s.albumArtistKey)", "s.album",
                    "CASE WHEN min(s.artist)=max(s.artist) THEN s.artist WHEN s.albumArtist<>'' THEN s.albumArtist ELSE 'Various artists' END", "s.albumKey"};
        case Kind::Artist:
        case Kind::AlbumArtist:
        case Kind::Genre:
        case Kind::Composer: return {"n.key", "n.name", "''", "n.key"};
        case Kind::Year: return {"CAST(s.year AS TEXT)", "CASE WHEN s.year=0 THEN '' ELSE CAST(s.year AS TEXT) END", "''", "s.year"};
        default: return {"s.folder", "f.name", "f.path", "f.nameKey"};
    }
}
// One song can have several artists, genres and composers: those are looked up in their own table.
bool byName(Kind k) { return k == Kind::Artist || k == Kind::AlbumArtist || k == Kind::Genre || k == Kind::Composer; }
std::string songsOf(Kind k) { return byName(k) ? "names n JOIN songs s ON s.id=n.song AND n.kind=" + std::to_string(int(k)) : "songs s"; }
std::vector<std::string> part(const std::string& text, const std::string& at, const NameRules& r) {
    if (at.empty() || text.find_first_of(at) == std::string::npos) return {text};
    // Names that must stay whole are hidden behind a mark while the rest is cut.
    std::string t = text;
    std::vector<std::string> kept;
    for (const auto& w : r.keepWhole)
        for (size_t p; !w.empty() && kept.size() < 30 && (p = t.find(w)) != std::string::npos;) t.replace(p, w.size(), std::string{'\1', char(kept.size() + 1 + 64)}), kept.push_back(w);
    std::vector<std::string> out;
    const auto add = [&](std::string x) {
        for (size_t p; (p = x.find('\1')) != std::string::npos && p + 1 < x.size();) x.replace(p, 2, kept[size_t(x[p + 1] - 65)]);
        const size_t a = x.find_first_not_of(" \t"), b = x.find_last_not_of(" \t");
        if (a != std::string::npos && std::ranges::find(out, x.substr(a, b - a + 1)) == out.end()) out.push_back(x.substr(a, b - a + 1));
    };
    size_t from = 0;
    for (size_t p; (p = t.find_first_of(at, from)) != std::string::npos; from = p + 1) add(t.substr(from, p - from));
    add(t.substr(from));
    if (out.empty()) return {text};
    if (r.showWhole && out.size() > 1) out.push_back(text);
    return out;
}
const char* kThere = "s.missing=0 AND s.stream=0";

// Words to look for, ready for LIKE.
std::vector<std::string> words(const std::string& search) {
    std::vector<std::string> out;
    std::istringstream in(searchText(search));
    for (std::string w; in >> w && out.size() < 12;) {
        std::string e = "%";
        for (const char c : w) {
            if (c == '%' || c == '_' || c == '\\') e += '\\';
            e += c;
        }
        out.push_back(e + "%");
    }
    return out;
}
std::string matches(size_t n, const char* column) {
    std::string s;
    for (size_t i = 0; i < n; ++i) s += std::string(" AND ") + column + " LIKE ? ESCAPE '\\'";
    return s;
}
void bindAll(Statement& q, const std::vector<std::string>& w) {
    for (const auto& x : w) q.with(x);
}
std::string escape(const std::string& s) {
    std::string o;
    for (const char c : s) {
        if (c == '\\' || c == '\n' || c == '\t') o += '\\', o += c == '\n' ? 'n' : c == '\t' ? 't' : '\\';
        else o += c;
    }
    return o;
}
std::string unescape(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] == '\\' && i + 1 < s.size()) ++i, o += s[i] == 'n' ? '\n' : s[i] == 't' ? '\t' : s[i];
        else o += s[i];
    return o;
}

}  // namespace

std::string lastPart(const std::string& path) {
    const size_t e = path.find_last_not_of("/\\");
    if (e == std::string::npos) return path;
    const size_t b = path.find_last_of("/\\", e);
    return path.substr(b == std::string::npos ? 0 : b + 1, e - (b == std::string::npos ? size_t(-1) : b));
}

std::string Song::type() const {
    if (stream) return "Stream";
    const size_t d = name.rfind('.');
    std::string t = d == std::string::npos ? "" : name.substr(d + 1);
    for (char& c : t) c = char(c >= 'a' && c <= 'z' ? c - 32 : c);
    return t;
}

std::string ListRef::text() const {
    return std::to_string(int(kind)) + "\t" + std::to_string(int(sort)) + "\t" + (down ? "1" : "0") + "\t" + escape(key) + "\t" + escape(search);
}
std::optional<ListRef> ListRef::parse(const std::string& s) {
    std::vector<std::string> p(1);
    for (const char c : s) c == '\t' ? p.emplace_back() : (p.back() += c, p.back());
    if (p.size() != 5) return {};
    const int k = std::atoi(p[0].c_str()), o = std::atoi(p[1].c_str());
    if (k < 0 || k >= kKinds || o < 0 || o > int(Sort::FolderPath)) return {};
    return ListRef{Kind(k), unescape(p[3]), unescape(p[4]), Sort(o), p[2] == "1"};
}

Library::Library(std::unique_ptr<Impl> p) : p_(std::move(p)) {}
Library::~Library() = default;

Result<std::unique_ptr<Library>> Library::open(const std::string& path) {
    try {
        auto p = std::make_unique<Impl>(path);
        p->db.run("PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL; PRAGMA case_sensitive_like=ON;");
        int version;
        { auto q = p->db("PRAGMA user_version"); q.next(); version = q.small(0); }
        if (version > kVersion) return playback::fail("This library was made by a newer version of the app.");
        if (version == 0) {
            Transaction tx(p->db);
            p->db.run(kTables);
            p->db.run(("PRAGMA user_version=" + std::to_string(kVersion)).c_str());
            tx.commit();
        }
        // Later additions. The version stays, so that an older copy of the app can still open the library.
        std::unordered_set<std::string> have;
        for (auto q = p->db("SELECT name FROM pragma_table_info('files')"); q.next();) have.insert(q.text(0));
        for (const char* c : {"short", "other"})  // how many songs in this file are left out, and why
            if (!have.contains(c)) p->db.run((std::string("ALTER TABLE files ADD COLUMN ") + c + " INTEGER NOT NULL DEFAULT 0").c_str());
        auto lib = std::unique_ptr<Library>(new Library(std::move(p)));
        if (const auto t = lib->get("library.names")) {
            std::vector<std::string> v;
            std::istringstream in(*t);
            for (std::string x; std::getline(in, x);) v.push_back(unescape(x));
            if (v.size() >= 4 && v[3].size() == 2) lib->p_->rules = {v[0], v[1], v[2], {v.begin() + 4, v.end()}, v[3][0] == '1', v[3][1] == '1'};
        }
        return lib;
    } catch (const DbError& e) {
        return playback::fail(e.what());
    }
}

// --- finding music

std::vector<std::string> Library::roots() const {
    std::vector<std::string> out;
    std::istringstream in(get("music.folders").value_or(""));
    for (std::string l; std::getline(in, l);)
        if (!l.empty()) out.push_back(l);
    return out;
}
void Library::setRoots(const std::vector<std::string>& r) {
    std::string t;
    for (const auto& x : r) t += x + "\n";
    std::lock_guard l(p_->m);
    set("music.folders", t);
    // Songs outside every chosen folder leave the lists, and keep their likes for later.
    std::string all = "WITH RECURSIVE t(uri) AS (SELECT value FROM json_each(?) UNION SELECT f.uri FROM folders f JOIN t ON f.parent=t.uri) ";
    std::string json = "[";
    for (const auto& x : r) {
        json += json.size() > 1 ? ",\"" : "\"";
        for (const char c : x) {
            if (c == '"' || c == '\\') json += '\\';
            json += c;
        }
        json += "\"";
    }
    json += "]";
    Transaction tx(p_->db);
    p_->db(all + "UPDATE songs SET missing=1 WHERE stream=0 AND folder NOT IN t").with(json).run();
    p_->db(all + "DELETE FROM files WHERE folder NOT IN t").with(json).run();
    tx.commit();
}
Result<ScanReport> Library::scan(FileTree& t, const ScanOptions& o, const std::atomic<bool>* c, const std::function<void(const ScanProgress&)>& f) {
    try {
        return p_->scan(t, roots(), o, c, f);
    } catch (const DbError& e) {
        return playback::fail(e.what());
    }
}
Result<ScanReport> Library::scanFolder(FileTree& t, const std::string& folder, const ScanOptions& o, const std::atomic<bool>* c,
                                       const std::function<void(const ScanProgress&)>& f) {
    try {
        return p_->scan(t, {folder}, o, c, f);
    } catch (const DbError& e) {
        return playback::fail(e.what());
    }
}
Result<void> Library::reread(FileTree& t, int64_t id) {
    const auto s = song(id);
    if (!s) return playback::fail("That song is not in the library.");
    {
        std::lock_guard l(p_->m);
        p_->db("UPDATE files SET sign='' WHERE uri=?").with(s->uri).run();
    }
    ScanOptions o;
    o.playlists = false;
    o.threads = 1;
    // Only its own folder is looked at, not the folders inside.
    struct Flat final : FileTree {
        FileTree& t;
        std::string at;
        Flat(FileTree& x, std::string a) : t(x), at(std::move(a)) {}
        Result<std::vector<Entry>> list(const std::string& u) override { return u == at ? t.list(u) : playback::fail("not now"); }
        Result<playback::Tags> tags(const Entry& e) override { return t.tags(e); }
        Result<std::string> text(const std::string& u, size_t n) override { return t.text(u, n); }
    } flat(t, s->folder);
    if (auto r = scanFolder(flat, s->folder, o); !r) return playback::fail(r.error().message);
    return {};
}
void Library::forget(int64_t id) {
    std::lock_guard l(p_->m);
    Transaction tx(p_->db);
    p_->db("DELETE FROM files WHERE uri=(SELECT uri FROM songs WHERE id=?)").with(id).run();
    for (const char* t : {"DELETE FROM items WHERE song=?", "DELETE FROM bookmarks WHERE song=?", "DELETE FROM shapes WHERE song=?", "DELETE FROM names WHERE song=?", "DELETE FROM songs WHERE id=?"})
        p_->db(t).with(id).run();
    tx.commit();
}

std::vector<Library::LeftOut> Library::leftOut() const {
    std::lock_guard l(p_->m);
    std::vector<LeftOut> v;
    for (auto q = p_->db("SELECT f.uri,f.name,coalesce(d.path,''),f.size,CASE f.other WHEN 0 THEN 1 ELSE f.other+1 END FROM files f LEFT JOIN folders d ON d.uri=f.folder "
                         "WHERE (f.other>0 OR f.short>0) AND NOT EXISTS(SELECT 1 FROM songs s WHERE s.uri=f.uri AND s.missing=0) ORDER BY d.path,f.name");
         q.next();)
        v.push_back({q.text(0), q.text(1), q.text(2), q.num(3), q.small(4)});
    return v;
}
void Library::forgetFile(const std::string& uri) {
    std::vector<int64_t> all;
    {
        std::lock_guard l(p_->m);
        auto q = p_->db("SELECT id FROM songs WHERE uri=?");
        for (q.with(uri); q.next();) all.push_back(q.num(0));
        p_->db("DELETE FROM files WHERE uri=?").with(uri).run();
    }
    for (const auto id : all) forget(id);
}

int64_t Library::openFile(FileTree& t, const std::string& given, const std::string& name) {
    std::string uri = given;
    const auto find = [&]() -> int64_t {
        auto q = p_->db("SELECT id FROM songs WHERE uri=? AND cue=0");
        return q.with(uri).next() ? q.num(0) : 0;
    };
    {
        std::lock_guard l(p_->m);
        // The library may know the same file by its other address, as part of a picked folder.
        if (const std::string at = phonePath(given); !at.empty())
            for (auto q = p_->db("SELECT uri FROM files WHERE name=?", name); q.next();)
                if (phonePath(q.text(0)) == at) uri = q.text(0);
        // A song from the library, or one a scan left out: its stars, likes and counts are its own.
        auto q = p_->db("SELECT id FROM songs WHERE uri=? AND cue=0 AND uri IN (SELECT uri FROM files)");
        if (q.with(uri).next()) return q.num(0);
    }
    const auto tags = t.tags({uri, name});  // may take a while, so nobody waits for it
    const playback::Tags g = tags ? *tags : playback::Tags{};
    const std::string title = g.title.empty() ? name.substr(0, name.rfind('.') == 0 ? std::string::npos : name.rfind('.')) : g.title;
    std::lock_guard l(p_->m);
    Transaction tx(p_->db);
    int64_t id = find();
    if (!id) {
        p_->db("INSERT INTO songs(uri,missing) VALUES(?,1)").with(uri).run();
        id = p_->db.lastId();
    }
    p_->db("UPDATE songs SET name=?,title=?,titleKey=?,artist=?,album=?,albumArtist=?,genre=?,year=?,lengthMs=?,kbps=?,sampleRate=?,channels=? WHERE id=?")
        .with(name, title, sortKey(title), g.artist, g.album, g.albumArtist, g.genre, g.year, int64_t(g.durationMs), g.bitRateKbps, g.sampleRate, g.channels, id).run();
    // Files opened before, with nothing worth keeping, make room.
    p_->db("DELETE FROM shapes WHERE song=?").with(id).run();  // the same address can hold another file by now
    p_->db("DELETE FROM shapes WHERE song IN (SELECT id FROM songs WHERE missing=1 AND stream=0 AND folder='' AND nameKey='')").run();
    p_->db("DELETE FROM songs WHERE missing=1 AND stream=0 AND folder='' AND nameKey='' AND liked=0 AND stars=0 AND (plays=0 OR uri LIKE 'content:%') AND id<>? AND id NOT IN (SELECT song FROM items) "
           "AND id NOT IN (SELECT song FROM bookmarks)").with(id).run();
    tx.commit();
    return id;
}

// --- lists

void Library::Impl::nameSong(int64_t id, const std::string& artist, const std::string& albumArtist, const std::string& genre, const std::string& composer) {
    db("DELETE FROM names WHERE song=?").with(id).run();
    const auto put = [&](Kind k, const std::string& text, const std::string& at) {
        for (const auto& n : part(text, at, rules))
            db("INSERT OR IGNORE INTO names(kind,key,song,name) VALUES(?,?,?,?)").with(int(k), sortKey(n, rules.keepArticles), id, n).run();
    };
    put(Kind::Artist, artist, rules.splitArtists);
    put(Kind::AlbumArtist, albumArtist.empty() ? artist : albumArtist, rules.splitArtists);
    put(Kind::Genre, genre, rules.splitGenres);
    put(Kind::Composer, composer, rules.splitComposers);
}
NameRules Library::nameRules() const { std::lock_guard l(p_->m); return p_->rules; }
void Library::setNameRules(const NameRules& r) {
    std::lock_guard l(p_->m);
    if (r == p_->rules) return;
    const NameRules old = p_->rules;
    p_->rules = r;
    try {
        Transaction tx(p_->db);
        std::string text;
        for (const auto* x : {&r.splitArtists, &r.splitGenres, &r.splitComposers}) text += escape(*x) + "\n";
        text += std::string(r.showWhole ? "1" : "0") + (r.keepArticles ? "1" : "0");
        for (const auto& w : r.keepWhole) text += "\n" + escape(w);
        set("library.names", text);
        for (auto q = p_->db("SELECT id,title,artist,album,albumArtist,genre,composer FROM songs WHERE stream=0"); q.next();) {
            const std::string by = q.text(4).empty() ? q.text(2) : q.text(4);
            p_->nameSong(q.num(0), q.text(2), q.text(4), q.text(5), q.text(6));
            if (r.keepArticles != old.keepArticles)
                p_->db("UPDATE songs SET titleKey=?,artistKey=?,albumKey=?,albumArtistKey=? WHERE id=?")
                    .with(sortKey(q.text(1), r.keepArticles), sortKey(q.text(2), r.keepArticles), sortKey(q.text(3), r.keepArticles), sortKey(by, r.keepArticles), q.num(0)).run();
        }
        tx.commit();
    } catch (...) {
        p_->rules = old;
        throw;
    }
}

void Library::setLimits(const Limits& l) {
    std::lock_guard g(p_->m);
    p_->limits = l;
}

std::vector<int64_t> Library::Impl::ids(const ListRef& r) const {
    const auto w = words(r.search);
    std::string from = "songs s", where = kThere, order, with;
    std::vector<std::string> keys;
    int64_t list = 0;
    const std::string cap = std::to_string(std::max(1, limits.listSize));
    const auto top = [&](const std::string& cond, const std::string& by) {
        where += " AND s.id IN (SELECT id FROM songs WHERE missing=0 AND stream=0 AND " + cond + " ORDER BY " + by + ",id LIMIT " + cap + ")";
        order = by;
    };
    constexpr const char* album = "s.albumKey,s.disc,s.track,s.nameKey,s.cue";
    switch (r.kind) {
        case Kind::AllSongs:
            order = "s.titleKey";
            if (r.one()) where = "s.id=" + std::to_string(std::strtoll(r.key.c_str(), nullptr, 10));
            break;
        case Kind::MostPlayed: top("plays>0", "plays DESC,lastPlayed DESC"); break;
        case Kind::TopRated: top("(liked=1 OR (liked=0 AND stars>=4))", "liked DESC,stars DESC,titleKey"); break;
        case Kind::LowRated: top("(liked=-1 OR (liked=0 AND stars BETWEEN 1 AND 2))", "liked,stars,titleKey"); break;
        case Kind::RecentlyPlayed: top("lastPlayed>0", "lastPlayed DESC"); break;
        case Kind::RecentlyAdded: top("1", "added DESC,modified DESC,titleKey"); break;
        case Kind::Long: where += " AND s.lengthMs>=" + std::to_string(limits.longMs); order = "s.titleKey"; break;
        case Kind::Streams: where = "s.missing=0 AND s.stream=1"; order = "s.titleKey"; break;
        case Kind::Bookmarks: where = "s.missing=0"; from = "songs s JOIN (SELECT song,max(made) AS m FROM bookmarks GROUP BY song) b ON b.song=s.id"; order = "b.m DESC"; break;
        case Kind::Queue:
        case Kind::Playlist:
            list = r.kind == Kind::Queue ? kQueueId : std::strtoll(r.key.c_str(), nullptr, 10);
            from = "items i JOIN songs s ON s.id=i.song";
            where = "s.missing=0 AND i.list=" + std::to_string(list);
            order = "i.pos";
            break;
        case Kind::Folder: where += " AND s.folder=?"; keys = {r.key}; order = "s.nameKey,s.cue"; break;
        case Kind::FolderTree:
            with = "WITH RECURSIVE t(uri) AS (SELECT ? UNION SELECT f.uri FROM folders f JOIN t ON f.parent=t.uri) ";
            keys = {r.key};
            from += " LEFT JOIN folders f ON f.uri=s.folder";
            where += " AND s.folder IN t";
            order = "f.path,s.nameKey,s.cue";
            break;
        case Kind::Album: order = "s.disc,s.track,s.nameKey,s.cue"; break;
        case Kind::Artist:
        case Kind::AlbumArtist: order = album; break;
        default: order = std::string("s.artistKey,") + album; break;
    }
    if (r.kind == Kind::Album || r.kind == Kind::Artist || r.kind == Kind::AlbumArtist || r.kind == Kind::Genre || r.kind == Kind::Year || r.kind == Kind::Composer) {
        if (byName(r.kind)) from.replace(from.find("songs s"), 7, songsOf(r.kind));
        where += std::string(" AND ") + groupBy(r.kind, limits.joinAlbums).key + "=?";
        keys = {r.key};
    }
    switch (r.sort) {
        case Sort::Natural: break;
        case Sort::Title: order = "s.titleKey"; break;
        case Sort::FileName: order = "s.nameKey,s.cue"; break;
        case Sort::Artist: order = std::string("s.artistKey,") + album; break;
        case Sort::Album: order = album; break;
        case Sort::TrackNumber: order = "s.disc,s.track,s.titleKey"; break;
        case Sort::Length: order = "s.lengthMs,s.titleKey"; break;
        case Sort::Year: order = std::string("s.year,") + album; break;
        case Sort::Added: order = "s.added,s.titleKey"; break;
        case Sort::Modified: order = "s.modified,s.titleKey"; break;
        case Sort::LastPlayed: order = "s.lastPlayed,s.titleKey"; break;
        case Sort::Plays: order = "s.plays,s.titleKey"; break;
        case Sort::Rating: order = "s.liked,s.stars,s.titleKey"; break;
        case Sort::FolderPath:
            if (r.kind != Kind::FolderTree) from += " LEFT JOIN folders f ON f.uri=s.folder";
            order = "f.path,s.nameKey,s.cue";
            break;
    }
    auto q = db(with + "SELECT s.id FROM " + from + " WHERE " + where + matches(w.size(), limits.titlesOnly ? "substr(s.find,1,instr(s.find||char(10),char(10)))" : "s.find") + " ORDER BY " + order + ",s.id");
    bindAll(q, keys);
    bindAll(q, w);
    std::vector<int64_t> out;
    while (q.next()) out.push_back(q.num(0));
    if (r.down) std::ranges::reverse(out);
    return out;
}
std::vector<int64_t> Library::songIds(const ListRef& r) const {
    std::lock_guard l(p_->m);
    return p_->ids(r);
}
std::vector<Song> Library::songs(std::span<const int64_t> ids) const {
    std::lock_guard l(p_->m);
    std::vector<Song> out;
    out.reserve(ids.size());
    for (const int64_t id : ids)
        if (auto s = song(id)) out.push_back(std::move(*s));
    return out;
}
std::optional<Song> Library::song(int64_t id) const {
    std::lock_guard l(p_->m);
    auto q = p_->db(std::string("SELECT ") + kSong + "WHERE s.id=?");
    if (!q.with(id).next()) return {};
    return readSong(q);
}
std::optional<Song> Library::songByUri(const std::string& uri) const {
    std::lock_guard l(p_->m);
    auto q = p_->db(std::string("SELECT ") + kSong + "WHERE s.uri=? AND s.missing=0 ORDER BY s.cue LIMIT 1");
    if (!q.with(uri).next()) return {};
    return readSong(q);
}

std::vector<GroupRow> Library::groups(Kind k, const std::string& search, GroupSort sort, bool down) const {
    std::lock_guard l(p_->m);
    if (k == Kind::FolderTree) return foldersIn("");
    if (!isGroup(k)) return {};
    const auto w = words(search);
    std::vector<GroupRow> out;
    const auto by = [&](const char* title) -> std::string {
        const std::string d = down ? " DESC" : "";
        switch (sort) {
            case GroupSort::Title: return title + d;
            case GroupSort::Artist: return "sub" + d + "," + title;
            case GroupSort::Year: return "y" + d + "," + title;
            case GroupSort::Songs: return "n" + d + "," + title;
            case GroupSort::Length: return "len" + d + "," + title;
            case GroupSort::Added: return "ad" + d + "," + title;
        }
        return title;
    };
    std::string sql;
    if (k == Kind::Playlist) {
        // Empty playlists show too.
        sql = "SELECT CAST(p.id AS TEXT),p.name,'' AS sub,count(s.id) AS n,coalesce(sum(s.lengthMs),0) AS len,coalesce(max(s.year),0) AS y,"
              "coalesce(min(s.id),0),p.id AS ad FROM playlists p LEFT JOIN items i ON i.list=p.id LEFT JOIN songs s ON s.id=i.song AND s.missing=0"
              " WHERE p.id<>1" + matches(w.size(), "p.nameKey") + " GROUP BY p.id ORDER BY " + by("p.nameKey") + ",p.id";
    } else {
        const GroupBy g = groupBy(k, p_->limits.joinAlbums);
        // Groups are found by their own names, not by the songs in them.
        const char* look = k == Kind::Album ? "(s.albumKey||char(10)||s.artistKey||char(10)||s.albumArtistKey)" : g.sort;
        sql = std::string("SELECT ") + g.key + " AS k," + g.title + "," + g.sub + " AS sub,count(*) AS n,sum(s.lengthMs) AS len,max(s.year) AS y,"
              "min(s.id),max(s.added) AS ad FROM " + songsOf(k) + " LEFT JOIN folders f ON f.uri=s.folder WHERE " + kThere + matches(w.size(), look) +
              " GROUP BY k ORDER BY " + by(g.sort) + ",k";
    }
    auto q = p_->db(sql);
    // These columns hold padded numbers, so the words need them too.
    for (const auto& x : w) {
        const std::string bare = x.substr(1, x.size() - 2);
        q.with("%" + (std::ranges::all_of(bare, [](char c) { return c >= '0' && c <= '9'; }) ? bare : foldText(bare)) + "%");
    }
    while (q.next()) out.push_back({q.text(0), q.text(1), q.text(2), q.small(3), 0, q.num(4), q.small(5), q.num(6)});
    return out;
}
std::vector<GroupRow> Library::albumsOf(Kind k, const std::string& key) const {
    std::lock_guard l(p_->m);
    if (k != Kind::Artist && k != Kind::AlbumArtist && k != Kind::Genre && k != Kind::Composer && k != Kind::Year) return {};
    const GroupBy g = groupBy(Kind::Album, p_->limits.joinAlbums);
    auto q = p_->db(std::string("SELECT ") + g.key + " AS k," + g.title + "," + g.sub + " AS sub,count(*),sum(s.lengthMs),max(s.year) AS y,min(s.id) FROM " + songsOf(Kind::Album) +
                    " LEFT JOIN folders f ON f.uri=s.folder WHERE " + kThere + " AND s.albumKey<>'' AND s.id IN (SELECT s.id FROM " + (byName(k) ? songsOf(k) : "songs s") + " WHERE " +
                    groupBy(k, p_->limits.joinAlbums).key + "=?) GROUP BY k ORDER BY y," + g.sort + ",k");
    q.with(key);
    std::vector<GroupRow> out;
    while (q.next()) out.push_back({q.text(0), q.text(1), q.text(2), q.small(3), 0, q.num(4), q.small(5), q.num(6)});
    return out;
}
std::vector<int> Library::playCounts(std::span<const int64_t> songs) const {
    std::lock_guard l(p_->m);
    std::unordered_map<int64_t, int> heard;
    for (auto q = p_->db("SELECT id,plays FROM songs WHERE plays>0"); q.next();) heard[q.num(0)] = q.small(1);
    std::vector<int> out(songs.size());
    for (size_t i = 0; i < songs.size(); ++i)
        if (const auto f = heard.find(songs[i]); f != heard.end()) out[i] = f->second;
    return out;
}
std::vector<GroupRow> Library::foldersIn(const std::string& at) const {
    std::lock_guard l(p_->m);
    std::vector<std::string> start;
    if (at.empty()) start = roots();
    else
        for (auto q = p_->db("SELECT uri FROM folders WHERE parent=? ORDER BY nameKey,uri", at); q.next();) start.push_back(q.text(0));
    std::vector<GroupRow> out;
    for (const auto& u : start) {
        GroupRow g;
        g.key = u;
        { auto q = p_->db("SELECT name,path FROM folders WHERE uri=?"); if (!q.with(u).next()) continue; g.title = q.text(0); g.subtitle = q.text(1); }
        auto q = p_->db("WITH RECURSIVE t(uri) AS (SELECT ? UNION SELECT f.uri FROM folders f JOIN t ON f.parent=t.uri) SELECT count(*),coalesce(sum(lengthMs),0),"
                        "coalesce(min(id),0),(SELECT count(*) FROM folders WHERE parent=?) FROM songs s WHERE s.missing=0 AND s.stream=0 AND s.folder IN t");
        q.with(u, u).next();
        g.songs = q.small(0), g.lengthMs = q.num(1), g.coverSong = q.num(2), g.groups = q.small(3);
        if (g.songs) out.push_back(std::move(g));
    }
    return out;
}
std::map<Kind, int> Library::counts() const {
    std::lock_guard l(p_->m);
    std::map<Kind, int> out;
    for (int i = 0; i < kKinds; ++i) {
        const Kind k = Kind(i);
        if (k == Kind::FolderTree) out[k] = int(foldersIn("").size());
        else if (k == Kind::Playlist) {
            auto q = p_->db("SELECT count(*)-1 FROM playlists");
            q.next();
            out[k] = q.small(0);
        } else if (isGroup(k)) {
            auto q = p_->db(std::string("SELECT count(DISTINCT ") + groupBy(k, p_->limits.joinAlbums).key + ") FROM " + songsOf(k) + " WHERE " + kThere);
            q.next();
            out[k] = q.small(0);
        } else out[k] = int(p_->ids({k}).size());
    }
    return out;
}

// --- what the listener did

void Library::like(int64_t s, int v) { std::lock_guard l(p_->m); p_->db("UPDATE songs SET liked=? WHERE id=?").with(std::clamp(v, -1, 1), s).run(); }
void Library::setStars(int64_t s, int v) { std::lock_guard l(p_->m); p_->db("UPDATE songs SET stars=? WHERE id=?").with(std::clamp(v, 0, 5), s).run(); }
void Library::countPlay(int64_t s, int64_t when) { std::lock_guard l(p_->m); p_->db("UPDATE songs SET plays=plays+1,lastPlayed=? WHERE id=?").with(when, s).run(); }
void Library::setResume(int64_t s, int64_t ms) { std::lock_guard l(p_->m); p_->db("UPDATE songs SET resumeMs=? WHERE id=?").with(std::max<int64_t>(0, ms), s).run(); }
void Library::resetStats() { std::lock_guard l(p_->m); p_->db.run("UPDATE songs SET plays=0,lastPlayed=0"); }

// --- playlists

Result<int64_t> Library::makePlaylist(const std::string& name) {
    if (searchText(name).find_first_not_of(" \t\n") == std::string::npos) return playback::fail("Give the playlist a name.");
    std::lock_guard l(p_->m);
    { auto q = p_->db("SELECT 1 FROM playlists WHERE name=? AND id<>1"); if (q.with(name).next()) return playback::fail("There is already a playlist with that name."); }
    p_->db("INSERT INTO playlists(name,nameKey) VALUES(?,?)").with(name, sortKey(name)).run();
    return p_->db.lastId();
}
Result<void> Library::renamePlaylist(int64_t id, const std::string& name) {
    if (id == kQueueId || searchText(name).find_first_not_of(" \t\n") == std::string::npos) return playback::fail("Give the playlist a name.");
    std::lock_guard l(p_->m);
    { auto q = p_->db("SELECT 1 FROM playlists WHERE name=? AND id NOT IN (1,?)"); if (q.with(name, id).next()) return playback::fail("There is already a playlist with that name."); }
    p_->db("UPDATE playlists SET name=?,nameKey=? WHERE id=?").with(name, sortKey(name), id).run();
    return {};
}
void Library::removePlaylist(int64_t id) {
    if (id == kQueueId) return;
    std::lock_guard l(p_->m);
    Transaction tx(p_->db);
    p_->db("DELETE FROM items WHERE list=?").with(id).run();
    p_->db("DELETE FROM playlists WHERE id=?").with(id).run();
    tx.commit();
}

// Changes to a list work on its whole contents, songs that are away right now included.
namespace {
struct Item {
    int64_t song;
    std::string line;
    bool shown;
};
std::vector<Item> load(Db& db, int64_t list) {
    std::vector<Item> v;
    auto q = db("SELECT i.song,i.line,coalesce(s.missing,1) FROM items i LEFT JOIN songs s ON s.id=i.song WHERE i.list=? ORDER BY i.pos");
    q.with(list);
    while (q.next()) v.push_back({q.num(0), q.text(1), q.small(2) == 0});
    return v;
}
void store(Db& db, int64_t list, const std::vector<Item>& v) {
    Transaction tx(db);
    { auto q = db("SELECT 1 FROM playlists WHERE id=?"); if (!q.with(list).next()) return; }
    db("DELETE FROM items WHERE list=?").with(list).run();
    int64_t pos = 0;
    for (const auto& i : v) db("INSERT INTO items(list,pos,song,line) VALUES(?,?,?,?)").with(list, pos++, i.song, i.line).run();
    tx.commit();
}
}  // namespace

int Library::removeDoubles(int64_t list) {
    std::lock_guard l(p_->m);
    auto v = load(p_->db, list);
    std::unordered_set<int64_t> seen;
    const auto n = std::erase_if(v, [&](const Item& i) { return i.song && !seen.insert(i.song).second; });
    if (n) store(p_->db, list, v);
    return int(n);
}
void Library::addTo(int64_t list, std::span<const int64_t> songs, Place place, uint64_t seed, bool skipDoubles) {
    std::lock_guard l(p_->m);
    auto v = load(p_->db, list);
    std::vector<Item> add;
    std::unordered_set<int64_t> have;
    if (skipDoubles) for (const auto& i : v) have.insert(i.song);
    for (const int64_t s : songs)
        if (!skipDoubles || have.insert(s).second) add.push_back({s, "", true});
    if (place == Place::Shuffled) {
        std::mt19937_64 rng(seed);
        for (size_t i = add.size(); i > 1; --i) std::swap(add[i - 1], add[rng() % i]);
    }
    v.insert(place == Place::Start ? v.begin() : v.end(), add.begin(), add.end());
    store(p_->db, list, v);
}
void Library::setItems(int64_t list, std::span<const int64_t> songs) {
    std::lock_guard l(p_->m);
    std::vector<Item> v;
    for (const int64_t s : songs) v.push_back({s, "", true});
    for (auto& i : load(p_->db, list))
        if (!i.shown) v.push_back(std::move(i));
    store(p_->db, list, v);
}
void Library::moveItems(int64_t list, std::vector<int> places, int to) {
    std::lock_guard l(p_->m);
    const std::unordered_set<int> pick(places.begin(), places.end());
    std::vector<Item> block, before, after;
    int n = 0;
    for (auto& i : load(p_->db, list)) {
        const int at = n;
        if (i.shown) ++n;
        (i.shown && pick.contains(at) ? block : at < to ? before : after).push_back(std::move(i));
    }
    before.insert(before.end(), block.begin(), block.end());
    before.insert(before.end(), after.begin(), after.end());
    store(p_->db, list, before);
}
void Library::removeItems(int64_t list, std::vector<int> places) {
    std::lock_guard l(p_->m);
    const std::unordered_set<int> pick(places.begin(), places.end());
    std::vector<Item> keep;
    int n = 0;
    for (auto& i : load(p_->db, list))
        if (!(i.shown && pick.contains(n++))) keep.push_back(std::move(i));
    store(p_->db, list, keep);
}
void Library::sortItems(int64_t list, Sort sort, bool down) {
    std::lock_guard l(p_->m);
    setItems(list, p_->ids({list == kQueueId ? Kind::Queue : Kind::Playlist, std::to_string(list), "", sort, down}));
}
std::vector<int64_t> Library::items(int64_t list) const { return songIds({list == kQueueId ? Kind::Queue : Kind::Playlist, std::to_string(list)}); }

std::string Library::exportPlaylist(int64_t list) const {
    std::vector<playback::ListEntry> v;
    for (const auto& s : songs(items(list))) v.push_back({s.uri, s.artist.empty() ? s.title : s.artist + " - " + s.title, int(s.lengthMs / 1000)});
    return playback::writeM3u8(v);
}

// Finds the song a playlist line means: the same address, or the same file name with the most folder names in common.
int64_t Library::Impl::find(const std::string& line, const std::string& nextTo) const {
    { auto q = db("SELECT id FROM songs WHERE uri=? ORDER BY missing,cue LIMIT 1"); if (q.with(line).next()) return q.num(0); }
    if (playback::isWebAddress(line)) return 0;
    const auto parts = [](std::string s) {
        if (s.starts_with("file://")) {
            std::string d;
            for (size_t i = 7; i < s.size(); ++i)
                if (s[i] == '%' && i + 2 < s.size() && std::isxdigit(static_cast<unsigned char>(s[i + 1])) && std::isxdigit(static_cast<unsigned char>(s[i + 2])))
                    d += char(std::stoi(s.substr(i + 1, 2), nullptr, 16)), i += 2;
                else d += s[i];
            s = d;
        }
        std::vector<std::string> out(1);
        for (const char c : s) c == '/' || c == '\\' ? void(out.emplace_back()) : void(out.back() += c);
        std::vector<std::string> clean;
        for (auto& x : out) {
            if (x == ".." && !clean.empty()) clean.pop_back();
            else if (!x.empty() && x != "." && x != "..") clean.push_back(foldText(x));
        }
        return clean;
    };
    const auto want = parts(line);
    if (want.empty()) return 0;
    std::string home;
    if (!nextTo.empty()) { auto q = db("SELECT path FROM folders WHERE uri=?"); if (q.with(nextTo).next()) home = q.text(0); }
    // A plain name or a relative path starts from the playlist's own folder.
    const auto full = parts(home.empty() ? line : home + "/" + line);
    int64_t best = 0;
    int bestScore = -1;
    auto q = db("SELECT s.id,coalesce(f.path,''),s.missing FROM songs s LEFT JOIN folders f ON f.uri=s.folder WHERE s.nameKey=? AND s.stream=0 ORDER BY s.missing,s.cue,s.id");
    q.with(want.back());
    while (q.next()) {
        const auto have = parts(q.text(1) + "/x");
        const auto common = [&](const std::vector<std::string>& w) {
            int n = 0;
            for (size_t i = 1; i < w.size() && i < have.size() && w[w.size() - 1 - i] == have[have.size() - 1 - i]; ++i) ++n;
            return n;
        };
        const int score = std::max(common(want), common(full)) * 2 + (q.small(2) ? 0 : 1);
        if (score > bestScore) bestScore = score, best = q.num(0);
    }
    return best;
}
void Library::Impl::link(int64_t list) {
    std::string folder;
    { auto q = db("SELECT folder FROM playlists WHERE id=?"); if (q.with(list).next()) folder = q.text(0); }
    std::vector<std::pair<int64_t, std::string>> open;
    for (auto q = db("SELECT pos,line FROM items WHERE list=? AND song=0", list); q.next();) open.emplace_back(q.num(0), q.text(1));
    for (const auto& [pos, line] : open)
        if (const int64_t s = find(line, folder)) db("UPDATE items SET song=? WHERE list=? AND pos=?").with(s, list, pos).run();
}
Result<Library::Imported> Library::importPlaylist(const std::string& name, const std::string& text, const std::string& nextTo) {
    const auto lines = playback::parsePlaylist(playback::toUtf8(text));
    if (lines.empty()) return playback::fail("There are no songs in that file.");
    std::lock_guard l(p_->m);
    std::string use = name;
    Result<int64_t> id = makePlaylist(use);
    for (int n = 2; !id && n < 1000 && !name.empty(); ++n) id = makePlaylist(use = name + " " + std::to_string(n));
    if (!id) return playback::fail(id.error().message);
    Imported r{*id, 0, {}};
    Transaction tx(p_->db);
    p_->db("UPDATE playlists SET folder=? WHERE id=?").with(nextTo, *id).run();
    int64_t pos = 0;
    for (const auto& e : lines) {
        int64_t s = p_->find(e.location, nextTo);
        if (!s && playback::isWebAddress(e.location)) {
            p_->db("INSERT INTO songs(uri,title,titleKey,find,stream) VALUES(?,?,?,?,1)")
                .with(e.location, e.title.empty() ? e.location : e.title, sortKey(e.title.empty() ? e.location : e.title), searchText(e.title + "\n" + e.location)).run();
            s = p_->db.lastId();
        }
        s ? void(++r.found) : r.notFound.push_back(e.location);
        p_->db("INSERT INTO items(list,pos,song,line) VALUES(?,?,?,?)").with(*id, pos++, s, e.location).run();
    }
    tx.commit();
    return r;
}

// --- stations and bookmarks

Result<int64_t> Library::addStream(const std::string& url, const std::string& name) {
    if (!playback::isWebAddress(url)) return playback::fail("That is not a web address.");
    std::lock_guard l(p_->m);
    const std::string title = name.empty() ? url : name;
    p_->db("INSERT INTO songs(uri,title,titleKey,find,stream) VALUES(?,?,?,?,1) ON CONFLICT(uri,cue) DO UPDATE SET title=excluded.title,"
           "titleKey=excluded.titleKey,find=excluded.find,stream=1,missing=0")
        .with(url, title, sortKey(title), searchText(title + "\n" + url)).run();
    auto q = p_->db("SELECT id FROM songs WHERE uri=? AND cue=0");
    q.with(url).next();
    return q.num(0);
}
void Library::editStream(int64_t id, const std::string& url, const std::string& name) {
    std::lock_guard l(p_->m);
    const std::string title = name.empty() ? url : name;
    try {
        p_->db("UPDATE songs SET uri=?,title=?,titleKey=?,find=? WHERE id=? AND stream=1").with(url, title, sortKey(title), searchText(title + "\n" + url), id).run();
    } catch (const DbError&) {}  // another station already has this address
}
int64_t Library::addBookmark(int64_t s, int64_t ms, const std::string& note, int64_t when) {
    std::lock_guard l(p_->m);
    p_->db("INSERT INTO bookmarks(song,positionMs,note,made) VALUES(?,?,?,?)").with(s, ms, note, when).run();
    return p_->db.lastId();
}
void Library::removeBookmark(int64_t id) { std::lock_guard l(p_->m); p_->db("DELETE FROM bookmarks WHERE id=?").with(id).run(); }
std::vector<Bookmark> Library::bookmarks() const {
    std::lock_guard l(p_->m);
    std::vector<Bookmark> v;
    for (auto q = p_->db("SELECT b.id,b.song,b.positionMs,b.made,b.note FROM bookmarks b JOIN songs s ON s.id=b.song WHERE s.missing=0 ORDER BY b.made DESC,b.id DESC"); q.next();)
        v.push_back({q.num(0), q.num(1), q.num(2), q.num(3), q.text(4)});
    return v;
}

// --- settings and shapes

std::optional<std::string> Library::get(const std::string& n) const {
    std::lock_guard l(p_->m);
    auto q = p_->db("SELECT value FROM settings WHERE name=?");
    if (!q.with(n).next()) return {};
    return q.text(0);
}
void Library::set(const std::string& n, const std::string& v) {
    std::lock_guard l(p_->m);
    p_->db("INSERT INTO settings(name,value) VALUES(?,?) ON CONFLICT(name) DO UPDATE SET value=excluded.value").with(n, v).run();
}
void Library::unset(const std::string& n) { std::lock_guard l(p_->m); p_->db("DELETE FROM settings WHERE name=?").with(n).run(); }
std::map<std::string, std::string> Library::settings(const std::string& start) const {
    std::lock_guard l(p_->m);
    std::map<std::string, std::string> out;
    for (auto q = p_->db("SELECT name,value FROM settings WHERE substr(name,1,?)=?", int(start.size()), start); q.next();) out[q.text(0)] = q.text(1);
    return out;
}
std::optional<std::string> Library::shape(int64_t s) const {
    std::lock_guard l(p_->m);
    auto q = p_->db("SELECT data FROM shapes WHERE song=?");
    if (!q.with(s).next()) return {};
    return q.text(0);
}
void Library::saveShape(int64_t s, const std::string& d) {
    std::lock_guard l(p_->m);
    p_->db("INSERT INTO shapes(song,data) VALUES(?,?) ON CONFLICT(song) DO UPDATE SET data=excluded.data").with(s, d).run();
}

// --- backup. Songs are written down by address and by name and length, so they are found again on another phone or PC.

namespace {
const char* kBackupTables =
    "CREATE TABLE hemBackup(version INTEGER, parts INTEGER);"
    "CREATE TABLE song(id INTEGER PRIMARY KEY, uri TEXT, cue INTEGER, nameKey TEXT, lengthMs INTEGER, title TEXT, stream INTEGER,"
    " plays INTEGER, lastPlayed INTEGER, liked INTEGER, stars INTEGER, resumeMs INTEGER);"
    "CREATE TABLE playlist(id INTEGER PRIMARY KEY, name TEXT);"
    "CREATE TABLE item(list INTEGER, pos INTEGER, song INTEGER, line TEXT);"
    "CREATE TABLE bookmark(song INTEGER, positionMs INTEGER, note TEXT, made INTEGER);"
    "CREATE TABLE setting(name TEXT PRIMARY KEY, value TEXT);";
}  // namespace

Result<void> Library::backup(const std::string& path, unsigned parts, const std::vector<std::string>& skip) const {
    std::lock_guard l(p_->m);
    try {
        Db out(path);
        out.run("PRAGMA journal_mode=DELETE");
        { auto q = out("SELECT count(*) FROM sqlite_master"); q.next(); if (q.num(0)) return playback::fail("That file already has something in it."); }
        Transaction tx(out);
        out.run(kBackupTables);
        out("INSERT INTO hemBackup VALUES(1,?)").with(int(parts)).run();
        // Every song the other parts point at, or that has something worth keeping.
        for (auto q = p_->db("SELECT id,uri,cue,nameKey,lengthMs,title,stream,plays,lastPlayed,liked,stars,resumeMs FROM songs WHERE "
                             "stream=1 OR plays<>0 OR lastPlayed<>0 OR liked<>0 OR stars<>0 OR resumeMs<>0 OR id IN (SELECT song FROM items) OR id IN (SELECT song FROM bookmarks)");
             q.next();) {
            const bool st = parts & kStats;
            if (q.small(6) && !(parts & (kStreams | kPlaylists | kQueue))) continue;
            out("INSERT INTO song VALUES(?,?,?,?,?,?,?,?,?,?,?,?)")
                .with(q.num(0), q.text(1), q.small(2), q.text(3), q.num(4), q.text(5), q.small(6), st ? q.small(7) : 0, st ? q.num(8) : 0,
                      st ? q.small(9) : 0, st ? q.small(10) : 0, st ? q.num(11) : 0).run();
        }
        for (auto q = p_->db("SELECT id,name FROM playlists"); q.next();)
            if (parts & (q.num(0) == kQueueId ? kQueue : kPlaylists)) {
                out("INSERT INTO playlist VALUES(?,?)").with(q.num(0), q.text(1)).run();
                for (auto i = p_->db("SELECT pos,song,line FROM items WHERE list=? ORDER BY pos", q.num(0)); i.next();)
                    out("INSERT INTO item VALUES(?,?,?,?)").with(q.num(0), i.num(0), i.num(1), i.text(2)).run();
            }
        if (parts & kBookmarks)
            for (auto q = p_->db("SELECT song,positionMs,note,made FROM bookmarks"); q.next();)
                out("INSERT INTO bookmark VALUES(?,?,?,?)").with(q.num(0), q.num(1), q.text(2), q.num(3)).run();
        for (const auto& [n, v] : settings()) {
            if (!(parts & (n == "music.folders" ? kFolders : kSettings))) continue;
            if (std::ranges::any_of(skip, [&](const std::string& s) { return n.starts_with(s); })) continue;
            out("INSERT INTO setting VALUES(?,?)").with(n, v).run();
        }
        tx.commit();
        return {};
    } catch (const DbError& e) {
        return playback::fail(e.what());
    }
}

int Library::placeOf(const ListRef& r, char letter) const {
    const auto ids = songIds(r);
    const std::string want(1, char(letter | 32));
    std::lock_guard l(p_->m);
    const auto it = std::partition_point(ids.begin(), ids.end(), [&](int64_t id) {
        auto q = p_->db("SELECT titleKey FROM songs WHERE id=?");
        return (q.with(id).next() ? q.text(0) : std::string()) < want;
    });
    return int(it - ids.begin());
}
Result<unsigned> Library::restore(const std::string& path, unsigned want) {
    std::lock_guard l(p_->m);
    try {
        Db in(path);
        unsigned parts;
        try {
            auto q = in("SELECT version,parts FROM hemBackup");
            if (!q.next() || q.small(0) != 1) return playback::fail("That is not a backup this version can read.");
            parts = unsigned(q.small(1)) & want;
        } catch (const DbError&) {
            return playback::fail("That is not a HEM Unleashed backup.");
        }
        auto& db = p_->db;
        Transaction tx(db);
        std::unordered_map<int64_t, int64_t> here;  // their number to ours
        for (auto q = in("SELECT id,uri,cue,nameKey,lengthMs,title,stream,plays,lastPlayed,liked,stars,resumeMs FROM song"); q.next();) {
            int64_t id = 0;
            { auto f = db("SELECT id FROM songs WHERE uri=? AND cue=?"); if (f.with(q.text(1), q.small(2)).next()) id = f.num(0); }
            if (!id && !q.small(6)) {
                auto f = db("SELECT id FROM songs WHERE nameKey=? AND cue=? AND abs(lengthMs-?)<1500 AND stream=0 ORDER BY missing LIMIT 1");
                if (f.with(q.text(3), q.small(2), q.num(4)).next()) id = f.num(0);
            }
            if (!id) {
                // Not here yet: keep a hidden note, which a later scan turns into the real song.
                const bool st = q.small(6) != 0;
                if (st && !(parts & (kStreams | kPlaylists | kQueue))) continue;
                db("INSERT INTO songs(uri,cue,nameKey,lengthMs,title,titleKey,find,stream,missing) VALUES(?,?,?,?,?,?,?,?,?)")
                    .with(q.text(1), q.small(2), q.text(3), q.num(4), q.text(5), sortKey(q.text(5)), searchText(q.text(5) + "\n" + q.text(1)), int(st), int(!st)).run();
                id = db.lastId();
            }
            here[q.num(0)] = id;
            if (parts & kStats)
                db("UPDATE songs SET plays=max(plays,?),lastPlayed=max(lastPlayed,?),liked=?,stars=?,resumeMs=? WHERE id=?")
                    .with(q.small(7), q.num(8), q.small(9), q.small(10), q.num(11), id).run();
        }
        for (auto q = in("SELECT id,name FROM playlist"); q.next();) {
            const bool queue = q.num(0) == kQueueId;
            if (!(parts & (queue ? kQueue : kPlaylists))) continue;
            int64_t id = queue ? kQueueId : 0;
            if (!id) { auto f = db("SELECT id FROM playlists WHERE name=? AND id<>1"); if (f.with(q.text(1)).next()) id = f.num(0); }
            if (!id) {
                db("INSERT INTO playlists(name,nameKey) VALUES(?,?)").with(q.text(1), sortKey(q.text(1))).run();
                id = db.lastId();
            }
            db("DELETE FROM items WHERE list=?").with(id).run();
            for (auto i = in("SELECT pos,song,line FROM item WHERE list=? ORDER BY pos", q.num(0)); i.next();) {
                const auto s = here.find(i.num(1));
                db("INSERT INTO items(list,pos,song,line) VALUES(?,?,?,?)").with(id, i.num(0), s == here.end() ? int64_t(0) : s->second, i.text(2)).run();
            }
        }
        if (parts & kBookmarks)
            for (auto q = in("SELECT song,positionMs,note,made FROM bookmark"); q.next();)
                if (const auto s = here.find(q.num(0)); s != here.end()) {
                    db("DELETE FROM bookmarks WHERE song=? AND positionMs=? AND made=?").with(s->second, q.num(1), q.num(3)).run();
                    db("INSERT INTO bookmarks(song,positionMs,note,made) VALUES(?,?,?,?)").with(s->second, q.num(1), q.text(2), q.num(3)).run();
                }
        for (auto q = in("SELECT name,value FROM setting"); q.next();)
            if (parts & (q.text(0) == "music.folders" ? kFolders : kSettings)) set(q.text(0), q.text(1));
        tx.commit();
        return parts;
    } catch (const DbError& e) {
        return playback::fail(e.what());
    }
}

}  // namespace hem::library
