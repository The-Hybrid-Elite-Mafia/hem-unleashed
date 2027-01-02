// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
#include <thread>

#include "../../tests/test.h"
#include "hem/library/play_order.h"

using namespace hem;
using namespace hem::library;
namespace fs = std::filesystem;

namespace {

// A folder of its own for each test, gone afterwards.
struct Box {
    fs::path at;
    std::unique_ptr<Library> lib;
    std::unique_ptr<FileTree> tree = diskTree();
    Box() {
        static std::atomic<int> n{0};
        at = fs::temp_directory_path() / ("hem-lib-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" + std::to_string(++n));
        fs::create_directories(at / "music");
        open();
    }
    ~Box() {
        lib.reset();
        std::error_code e;
        fs::remove_all(at, e);
    }
    void open() {
        lib.reset();
        auto r = Library::open((at / "lib.db").string());
        CHECK(r.has_value());
        if (r) lib = std::move(*r);
    }
    std::string root() const { return (at / "music").generic_string(); }
    fs::path wav(const std::string& rel, double sec, const playback::TagEdit& t = {}) const {
        const fs::path f = at / "music" / rel;
        fs::create_directories(f.parent_path());
        const uint32_t rate = 8000, data = uint32_t(sec * rate) * 2;
        std::ofstream o(f, std::ios::binary);
        const auto u32 = [&](uint32_t v) { o.write(reinterpret_cast<const char*>(&v), 4); };
        const auto u16 = [&](uint16_t v) { o.write(reinterpret_cast<const char*>(&v), 2); };
        o << "RIFF"; u32(36 + data); o << "WAVEfmt "; u32(16); u16(1); u16(1); u32(rate); u32(rate * 2); u16(2); u16(16); o << "data"; u32(data);
        o << std::string(data, '\0');
        o.close();
        CHECK(playback::writeTags(f.string(), t).has_value());
        return f;
    }
    void write(const std::string& rel, const std::string& text) const {
        fs::create_directories((at / "music" / rel).parent_path());
        std::ofstream(at / "music" / rel, std::ios::binary) << text;
    }
    ScanReport scan(ScanOptions o = {}) {
        lib->setRoots({root()});
        auto r = lib->scan(*tree, o);
        CHECK(r.has_value());
        return r ? *r : ScanReport{};
    }
    std::string titles(const std::vector<int64_t>& ids) const {
        std::string s;
        for (const auto& x : lib->songs(ids)) s += (s.empty() ? "" : ",") + x.title;
        return s;
    }
    int64_t id(const std::string& title) const {
        for (const auto& s : lib->songs(lib->songIds({}))) if (s.title == title) return s.id;
        return 0;
    }
};
playback::TagEdit tag(std::string title, std::string artist, std::string album, int track, int year = 2020, std::string genre = "Rock") {
    playback::TagEdit t;
    t.title = std::move(title), t.artist = std::move(artist), t.album = std::move(album), t.genre = std::move(genre);
    t.track = track, t.year = year;
    return t;
}
// Three albums, eight songs.
void fill(Box& b) {
    b.wav("One/01.wav", 1, tag("Alpha", "The Zebras", "One", 1));
    b.wav("One/02.wav", 2, tag("Bravo", "The Zebras", "One", 2));
    b.wav("One/10.wav", 3, tag("Charlie", "The Zebras", "One", 10));
    b.wav("Two/a.wav", 1, tag("Delta", "Älpha", "Two", 1, 1999, "Jazz"));
    b.wav("Two/b.wav", 1, tag("Echo", "Älpha", "Two", 2, 1999, "Jazz"));
    b.wav("Two/Bonus/c.wav", 1, tag("Foxtrot", "Älpha", "Two", 3, 1999, "Jazz"));
    b.wav("Three/x.wav", 1, tag("Golf 2", "Mid", "Three", 1, 2005));
    b.wav("Three/y.wav", 1, tag("Golf 10", "Mid", "Three", 2, 2005));
}
bool same(const ScanReport& r, int added, int changed, int gone) {
    if (r.added == added && r.changed == changed && r.gone == gone) return true;
    std::printf("  scan said added %d changed %d gone %d\n", r.added, r.changed, r.gone);
    return false;
}

}  // namespace

TEST("library", "text is folded for search and sorted like a person would") {
    CHECK(searchText("ÀÉîõü ŁÓDŹ Straße") == "aeiou lodz strasse");
    CHECK(searchText("e\xCC\x81") == "e");
    CHECK(searchText("ЖУК") == searchText("жук"));
    CHECK(sortKey("The Beat") == "beat");
    CHECK(sortKey("The") == "the");
    CHECK(sortKey("Song 2") < sortKey("Song 10"));
    CHECK(sortKey("007") == sortKey("7"));
    CHECK(searchText("bad \xFF\xC3 bytes") == "bad  bytes");
}

TEST("library", "finds songs, reads names, and only reads again what changed") {
    Box b;
    fill(b);
    b.write("One/cover.jpg", "x");
    b.write("One/back.jpg", "x");
    b.write("One/01.lrc", "[00:00.10]hello");
    b.write("One/broken.mp3", "not music");
    b.write("Hidden/.nomedia", "");
    b.wav("Hidden/ring.wav", 1, tag("Ringtone", "", "", 0));
    auto r = b.scan();
    CHECK(same(r, 8, 0, 0));
    CHECK(r.songs == 8);
    CHECK(b.titles(b.lib->songIds({})) == "Alpha,Bravo,Charlie,Delta,Echo,Foxtrot,Golf 2,Golf 10");
    const auto s = b.lib->song(b.id("Alpha"));
    NEED(s);
    CHECK(s->artist == "The Zebras" && s->album == "One" && s->year == 2020 && s->track == 1 && s->genre == "Rock");
    NEAR(s->lengthMs, 1000, 5);
    CHECK(s->type() == "WAV" && s->sampleRate == 8000);
    CHECK(s->coverUri.ends_with("One/cover.jpg"));
    CHECK(s->lyricsUri.ends_with("One/01.lrc"));
    CHECK(same(b.scan(), 0, 0, 0));
    b.wav("One/02.wav", 2.5, tag("Bravo two", "The Zebras", "One", 2));
    fs::remove(b.at / "music/One/10.wav");
    b.wav("One/11.wav", 1, tag("New", "The Zebras", "One", 11));
    CHECK(same(b.scan(), 1, 1, 1));
    CHECK(b.titles(b.lib->songIds({Kind::Album, b.lib->groups(Kind::Album)[0].key})) == "Alpha,Bravo two,New");
    ScanOptions all;
    all.everything = true;
    CHECK(same(b.scan(all), 0, 8, 0));
}

TEST("library", "a song that moves or comes back keeps its likes and counts") {
    Box b;
    fill(b);
    b.scan();
    const int64_t a = b.id("Alpha"), d = b.id("Delta");
    b.lib->like(a, 1);
    b.lib->countPlay(a, 1000);
    b.lib->setStars(d, 4);
    fs::create_directories(b.at / "music/Else");
    fs::rename(b.at / "music/One/01.wav", b.at / "music/Else/01.wav");
    CHECK(same(b.scan(), 0, 1, 0));
    CHECK(b.id("Alpha") == a);
    CHECK(b.lib->song(a)->liked == 1 && b.lib->song(a)->plays == 1);
    CHECK(b.lib->song(a)->uri.ends_with("Else/01.wav"));
    fs::rename(b.at / "music/Two", b.at / "gone");
    b.scan();
    CHECK(b.id("Delta") == 0);
    CHECK(b.lib->song(d)->missing);
    fs::rename(b.at / "gone", b.at / "music/Two");
    b.scan();
    CHECK(b.id("Delta") == d && b.lib->song(d)->stars == 4);
}

TEST("library", "losing access to the whole folder changes nothing") {
    Box b;
    fill(b);
    b.scan();
    fs::rename(b.at / "music", b.at / "away");
    auto r = b.scan();
    CHECK(r.unreadableRoots.size() == 1 && r.gone == 0);
    CHECK(b.lib->songIds({}).size() == 8);
    fs::rename(b.at / "away", b.at / "music");
}

TEST("library", "lists, groups, folders and sorting") {
    Box b;
    fill(b);
    b.scan();
    auto& l = *b.lib;
    const auto names = [&](Kind k, const std::string& q = {}, GroupSort s = GroupSort::Title, bool down = false) {
        std::string o;
        for (const auto& g : l.groups(k, q, s, down)) o += g.title + ":" + std::to_string(g.songs) + " ";
        return o;
    };
    CHECK(names(Kind::Album) == "One:3 Three:2 Two:3 ");
    CHECK(names(Kind::Album, "", GroupSort::Year) == "Two:3 Three:2 One:3 ");
    CHECK(names(Kind::Album, "", GroupSort::Year, true) == "One:3 Three:2 Two:3 ");
    CHECK(names(Kind::Album, "zebra") == "One:3 ");
    CHECK(names(Kind::Artist) == "Älpha:3 Mid:2 The Zebras:3 ");
    CHECK(names(Kind::Artist, "alp") == "Älpha:3 ");
    CHECK(names(Kind::Genre) == "Jazz:3 Rock:5 ");
    CHECK(names(Kind::Year) == "1999:3 2005:2 2020:3 ");
    CHECK(names(Kind::Year, "199") == "1999:3 ");
    CHECK(names(Kind::Folder) == "Bonus:1 One:3 Three:2 Two:2 ");
    const auto top = l.foldersIn("");
    NEED(top.size() == 1);
    CHECK(top[0].songs == 8 && top[0].groups == 3);
    const auto in = l.foldersIn(top[0].key);
    NEED(in.size() == 3);
    CHECK(in[2].title == "Two" && in[2].songs == 3 && in[2].groups == 1);
    CHECK(b.titles(l.songIds({Kind::Folder, in[2].key})) == "Delta,Echo");
    CHECK(b.titles(l.songIds({Kind::FolderTree, in[2].key})) == "Delta,Echo,Foxtrot");
    CHECK(b.titles(l.songIds({Kind::AllSongs, "", "zeb rav"})) == "Bravo");
    CHECK(b.titles(l.songIds({Kind::AllSongs, "", "golf 1"})) == "Golf 10");
    l.setLimits({.titlesOnly = true});
    CHECK(b.titles(l.songIds({Kind::AllSongs, "", "golf 1"})) == "Golf 10");
    CHECK(b.titles(l.songIds({Kind::AllSongs, "", "zeb"})).empty() && b.titles(l.songIds({Kind::AllSongs, "", "rav"})) == "Bravo");
    l.setLimits({});
    CHECK(b.titles(l.songIds({Kind::AllSongs, "", "100%"})).empty());
    CHECK(b.titles(l.songIds({Kind::AllSongs, "", "", Sort::Year, true})).starts_with("Charlie"));
    CHECK(b.titles(l.songIds({Kind::AllSongs, "", "one", Sort::Length, true})) == "Charlie,Bravo,Alpha");
    l.setLimits({500, 2500});
    CHECK(b.titles(l.songIds({Kind::Long})) == "Charlie");
    const auto c = l.counts();
    CHECK(c.at(Kind::AllSongs) == 8 && c.at(Kind::Album) == 3 && c.at(Kind::Folder) == 4 && c.at(Kind::Playlist) == 0 && c.at(Kind::Long) == 1);
}

TEST("library", "likes, history and their limits") {
    Box b;
    fill(b);
    b.scan();
    auto& l = *b.lib;
    const int64_t a = b.id("Alpha"), d = b.id("Delta"), e = b.id("Echo");
    l.countPlay(d, 100);
    l.countPlay(d, 200);
    l.countPlay(a, 300);
    l.countPlay(e, 50);
    CHECK(b.titles(l.songIds({Kind::MostPlayed})) == "Delta,Alpha,Echo");
    CHECK(b.titles(l.songIds({Kind::RecentlyPlayed})) == "Alpha,Delta,Echo");
    l.setLimits({2});
    CHECK(b.titles(l.songIds({Kind::MostPlayed})) == "Delta,Alpha");
    CHECK(b.titles(l.songIds({Kind::MostPlayed, "", "", Sort::Title})) == "Alpha,Delta");
    l.like(a, -1);
    l.like(d, 1);
    l.setStars(e, 5);
    CHECK(b.titles(l.songIds({Kind::TopRated})) == "Delta,Echo");
    CHECK(b.titles(l.songIds({Kind::LowRated})) == "Alpha");
    l.resetStats();
    CHECK(l.songIds({Kind::MostPlayed}).empty());
    CHECK(l.song(d)->liked == 1);
}

TEST("library", "CUE sheets cut one file into songs") {
    Box b;
    b.wav("Mix/set.wav", 10, tag("Whole", "DJ", "", 0));
    b.write("Mix/set.cue", "PERFORMER \"DJ\"\nTITLE \"The Set\"\nFILE \"set.wav\" WAVE\n TRACK 01 AUDIO\n  TITLE \"First\"\n  INDEX 01 00:00:00\n"
                           " TRACK 02 AUDIO\n  TITLE \"Second\"\n  PERFORMER \"Guest\"\n  INDEX 01 00:04:00\n");
    auto r = b.scan();
    CHECK(same(r, 2, 0, 0));
    const auto s = b.lib->songs(b.lib->songIds({}));
    NEED(s.size() == 2);
    CHECK(s[0].title == "First" && s[0].artist == "DJ" && s[0].album == "The Set" && s[0].endSec == 4 && s[0].lengthMs == 4000);
    CHECK(s[1].title == "Second" && s[1].artist == "Guest" && s[1].startSec == 4);
    NEAR(s[1].lengthMs, 6000, 5);
    fs::remove(b.at / "music/Mix/set.cue");
    b.scan();
    CHECK(b.titles(b.lib->songIds({})) == "Whole");
    ScanOptions none;
    none.shortestMs = 20000;
    b.scan(none);
    CHECK(b.lib->songIds({}).empty());
}

TEST("library", "playlists: add, move a block, remove, sort, and hidden songs stay") {
    Box b;
    fill(b);
    b.scan();
    auto& l = *b.lib;
    const int64_t A = b.id("Alpha"), B = b.id("Bravo"), C = b.id("Charlie"), D = b.id("Delta"), E = b.id("Echo");
    const auto p = l.makePlaylist("Night");
    NEED(p);
    CHECK(!l.makePlaylist("Night"));
    CHECK(!l.makePlaylist("  "));
    l.addTo(*p, std::vector{A, B, C, D, E});
    l.moveItems(*p, {0, 2}, 5);
    CHECK(b.titles(l.items(*p)) == "Bravo,Delta,Echo,Alpha,Charlie");
    l.moveItems(*p, {3, 4}, 1);
    CHECK(b.titles(l.items(*p)) == "Bravo,Alpha,Charlie,Delta,Echo");
    fs::rename(b.at / "music/Two", b.at / "gone");
    b.scan();
    CHECK(b.titles(l.items(*p)) == "Bravo,Alpha,Charlie");
    l.removeItems(*p, {1});
    l.addTo(*p, std::vector{A}, Library::Place::Start);
    fs::rename(b.at / "gone", b.at / "music/Two");
    b.scan();
    CHECK(b.titles(l.items(*p)) == "Alpha,Bravo,Charlie,Delta,Echo");
    l.sortItems(*p, Sort::Title, true);
    CHECK(b.titles(l.items(*p)) == "Echo,Delta,Charlie,Bravo,Alpha");
    l.addTo(*p, std::vector{A});  // the same song twice is fine
    CHECK(l.items(*p).size() == 6);
    CHECK(l.renamePlaylist(*p, "Day").has_value());
    CHECK(l.groups(Kind::Playlist)[0].title == "Day" && l.groups(Kind::Playlist)[0].songs == 6);
    const std::vector<int64_t> many{A, B, C, D, E};
    const auto q = l.makePlaylist("Mixed");
    l.addTo(*q, many, Library::Place::Shuffled, 7);
    auto got = l.items(*q);
    CHECK(got != many);
    std::ranges::sort(got);
    auto want = many;
    std::ranges::sort(want);
    CHECK(got == want);
    l.removePlaylist(*p);
    CHECK(l.groups(Kind::Playlist).size() == 1);
}

TEST("library", "playlist files: from the folder, from elsewhere, and out again") {
    Box b;
    fill(b);
    b.write("Lists/road.m3u8", "#EXTM3U\n../One/02.wav\n/storage/card/Music/Two/a.wav\nC:\\Songs\\Three\\y.wav\nnope.wav\n");
    b.scan();
    auto& l = *b.lib;
    auto g = l.groups(Kind::Playlist);
    NEED(g.size() == 1);
    CHECK(g[0].title == "road");
    CHECK(b.titles(l.songIds({Kind::Playlist, g[0].key})) == "Bravo,Delta,Golf 10");
    b.wav("Lists/nope.wav", 1, tag("Late", "", "", 0));
    b.scan();
    CHECK(b.titles(l.songIds({Kind::Playlist, g[0].key})) == "Bravo,Delta,Golf 10,Late");
    const std::string out = l.exportPlaylist(std::stoll(g[0].key));
    const auto r = l.importPlaylist("road", out);
    NEED(r);
    CHECK(r->found == 4 && r->notFound.empty());
    CHECK(l.groups(Kind::Playlist)[1].title == "road 2");
    const auto w = l.importPlaylist("web", "#EXTINF:-1,My Station\nhttp://example.com/live\nmissing.mp3\n");
    NEED(w);
    CHECK(w->found == 1 && w->notFound.size() == 1);
    CHECK(b.titles(l.songIds({Kind::Streams})) == "My Station");
    CHECK(!l.importPlaylist("empty", ""));
}

TEST("library", "settings, bookmarks, shapes and everything survive a restart") {
    Box b;
    fill(b);
    b.scan();
    const int64_t a = b.id("Alpha");
    b.lib->set("look.skin", "dark");
    b.lib->set("login.token", "secret");
    b.lib->saveShape(a, std::string("\0\1\2", 3));
    b.lib->setResume(a, 5000);
    const int64_t m = b.lib->addBookmark(a, 700, "drop", 10);
    b.open();
    CHECK(b.lib->get("look.skin") == "dark" && !b.lib->get("nope"));
    CHECK(b.lib->settings("look.").size() == 1);
    CHECK(b.lib->shape(a) == std::string("\0\1\2", 3));
    CHECK(b.lib->song(a)->resumeMs == 5000);
    CHECK(b.lib->bookmarks().size() == 1 && b.lib->bookmarks()[0].note == "drop");
    CHECK(b.titles(b.lib->songIds({Kind::Bookmarks})) == "Alpha");
    b.lib->removeBookmark(m);
    CHECK(b.lib->bookmarks().empty());
    b.lib->unset("look.skin");
    CHECK(!b.lib->get("look.skin"));
}

TEST("library", "jumping to a letter") {
    Box r;
    r.lib->addStream("http://a/1", "9 lives"), r.lib->addStream("http://a/2", "The Beat"), r.lib->addStream("http://a/3", "\u00c9toile"), r.lib->addStream("http://a/4", "zulu");
    const ListRef l{.kind = Kind::Streams, .sort = Sort::Title};
    CHECK(r.lib->songIds(l).size() == 4);
    CHECK(r.lib->placeOf(l, 'A') == 1 && r.lib->placeOf(l, 'c') == 2 && r.lib->placeOf(l, 'E') == 2 && r.lib->placeOf(l, 'T') >= 2 && r.lib->placeOf(l, 'Z') == 3);
}
TEST("library", "backup comes back on another device, before or after its first scan") {
    Box b;
    fill(b);
    b.scan();
    const int64_t a = b.id("Alpha");
    b.lib->like(a, 1);
    b.lib->countPlay(a, 77);
    const auto p = b.lib->makePlaylist("Mine");
    b.lib->addTo(*p, std::vector{a, b.id("Echo")});
    b.lib->addBookmark(a, 500, "here", 5);
    b.lib->set("x", "1");
    b.lib->set("login.token", "secret");
    const std::string file = (b.at / "my.hembackup").string();
    CHECK(b.lib->backup(file, kEverything, {"login."}).has_value());
    CHECK(!b.lib->backup(file, kEverything));  // never writes over something
    for (const bool scanFirst : {true, false}) {
        Box n;
        fill(n);
        if (scanFirst) n.scan();
        const auto r = n.lib->restore(file, kEverything & ~unsigned(kFolders));
        NEED(r);
        if (!scanFirst) CHECK(n.lib->songIds({}).empty());
        n.scan();
        CHECK(n.lib->songIds({}).size() == 8);
        CHECK(n.lib->song(n.id("Alpha"))->liked == 1 && n.lib->song(n.id("Alpha"))->plays == 1);
        CHECK(n.titles(n.lib->songIds({Kind::Playlist, n.lib->groups(Kind::Playlist).at(0).key})) == "Alpha,Echo");
        CHECK(n.lib->bookmarks().size() == 1);
        CHECK(n.lib->get("x") == "1" && !n.lib->get("login.token"));
        CHECK(n.lib->roots() == std::vector{n.root()});
        CHECK(n.lib->restore(file, kEverything & ~unsigned(kFolders)).has_value());
        CHECK(n.lib->bookmarks().size() == 1 && n.lib->groups(Kind::Playlist).size() == 1);
    }
    b.write("junk", "junk junk junk junk");
    CHECK(!b.lib->restore((b.at / "music/junk").string(), kEverything));
}

TEST("library", "tag editor: one song is read again; a deleted song is forgotten") {
    Box b;
    fill(b);
    b.scan();
    const auto s = b.lib->song(b.id("Foxtrot"));
    NEED(s);
    CHECK(playback::writeTags(s->uri, tag("Renamed", "X", "Y", 1)).has_value());
    CHECK(b.lib->reread(*b.tree, s->id).has_value());
    CHECK(b.lib->song(s->id)->title == "Renamed");
    CHECK(b.lib->songIds({}).size() == 8);
    const auto d = b.lib->song(b.id("Delta"));
    playback::TagEdit t;
    t.title = "Delta 2";
    CHECK(playback::writeTags(d->uri, t).has_value());
    CHECK(b.lib->reread(*b.tree, d->id).has_value());
    CHECK(b.lib->songIds({}).size() == 8);  // the folder inside was left alone
    b.lib->forget(s->id);
    CHECK(!b.lib->song(s->id) && b.lib->songIds({}).size() == 7);
}

TEST("library", "a scan can be stopped, and the screens can read during one") {
    Box b;
    for (int i = 0; i < 300; ++i) b.wav("Big/" + std::to_string(i) + ".wav", 0.01, tag("S" + std::to_string(i), "A", "B", i));
    b.lib->setRoots({b.root()});
    std::atomic<bool> stop{false};
    const auto r = b.lib->scan(*b.tree, {}, &stop, [&](const ScanProgress& p) { if (p.read) stop = true; });
    NEED(r);
    CHECK(r->canceled && b.lib->songIds({}).size() == 128);
    std::atomic<bool> done{false};
    std::jthread reader([&] {
        size_t last = 0;
        while (!done) {
            const size_t n = b.lib->songIds({}).size();
            if (n < last) CHECK(false);
            last = n;
        }
    });
    CHECK(same(b.scan(), 172, 0, 0));
    done = true;
}

namespace {
struct Order {
    Box b;
    PlayOrder o{*b.lib};
    Order() { fill(b); b.scan(); }
    std::string t(const std::optional<Pick>& p) const { return p ? b.lib->song(p->song)->title : "-"; }
    ListRef album(const std::string& name) const {
        for (const auto& g : b.lib->groups(Kind::Album)) if (g.title == name) return {Kind::Album, g.key};
        return {};
    }
    std::string run(int n) {
        std::string s;
        for (int i = 0; i < n; ++i) {
            const auto p = o.peek();
            const auto a = o.advance();
            CHECK(p == a);
            s += (i ? "," : "") + t(a);
        }
        return s;
    }
};
}  // namespace

TEST("order", "goes on to the next list, round and round") {
    Order x;
    CHECK(x.t(x.o.start(x.album("One"), x.b.id("Bravo"), 1)) == "Bravo");
    CHECK(x.o.peek()->followsPrevious);
    CHECK(x.run(8) == "Charlie,Golf 2,Golf 10,Delta,Echo,Foxtrot,Alpha,Bravo");
    CHECK(x.t(x.o.previous()) == "Alpha");
    CHECK(x.t(x.o.previous()) == "Foxtrot");
    CHECK(x.t(x.o.nextList(1)) == "Alpha");
    CHECK(x.t(x.o.previousList(1)) == "Delta");
}
TEST("order", "a mix that favors songs heard least") {
    Order x;
    const auto a = x.b.id("Alpha");
    for (int i = 0; i < 20; ++i) x.b.lib->countPlay(a, 5 + i);
    CHECK(x.b.lib->playCounts(std::vector{a, x.b.id("Bravo")}) == (std::vector{20, 0}));
    x.o.setShuffle(Shuffle::Songs, 1);
    const int n = x.o.start({}, x.b.id("Bravo"), 1) ? x.o.count() : 0;
    const auto place = [&](double k) {
        x.o.favorUnheard(k);
        double sum = 0;
        for (uint64_t seed = 1; seed <= 200; ++seed) {
            x.o.start({}, x.b.id("Bravo"), seed);
            int at = 0;
            while (x.o.peek(at)->song != a) ++at;
            sum += at;
        }
        return sum / 200;
    };
    NEAR(place(0), n / 2.0, .5);  // anywhere
    CHECK(place(1) > n - 2.0 && place(2) >= n - 1.1);  // nearly always last, and never left out
}
TEST("library", "the albums of an artist") {
    Box b;
    fill(b);
    b.scan();
    size_t all = 0;
    for (const auto& g : b.lib->groups(Kind::Artist)) {
        std::set<int64_t> own;
        for (const auto x : b.lib->songIds({Kind::Artist, g.key})) own.insert(x);
        int n = 0;
        for (const auto& al : b.lib->albumsOf(Kind::Artist, g.key)) {
            n += al.songs, ++all;
            CHECK(own.contains(al.coverSong) && !al.title.empty());
        }
        CHECK(n > 0 && n <= int(own.size()));
    }
    CHECK(all > 0 && b.lib->albumsOf(Kind::Album, "x").empty() && b.lib->albumsOf(Kind::Artist, "nobody").empty());
}
TEST("order", "each repeat mode") {
    Order x;
    x.o.setRepeat(Repeat::ListThenStop);
    x.o.start(x.album("Three"), 0, 1);
    CHECK(x.run(2) == "Golf 10,-");
    CHECK(x.t(x.o.next()) == "Golf 2");
    x.o.setRepeat(Repeat::List);
    CHECK(x.run(3) == "Golf 10,Golf 2,Golf 10");
    x.o.setRepeat(Repeat::Song);
    CHECK(x.run(2) == "Golf 10,Golf 10");
    CHECK(!x.o.peek()->followsPrevious);
    CHECK(x.t(x.o.next()) == "Golf 2");
    x.o.setRepeat(Repeat::AllThenStop);
    x.o.start(x.album("Two"), x.b.id("Foxtrot"), 1);
    CHECK(!x.o.peek());
    x.o.start({Kind::AllSongs}, x.b.id("Golf 10"), 1);
    CHECK(!x.o.peek());
    x.o.setRepeat(Repeat::Advance);
    CHECK(x.t(x.o.peek()) == "Alpha");
}
TEST("order", "each shuffle mode") {
    Order x;
    x.o.setShuffle(Shuffle::Songs, 5);
    x.o.setRepeat(Repeat::ListThenStop);
    const auto first = x.o.start({Kind::AllSongs}, x.b.id("Echo"), 5);
    CHECK(x.t(first) == "Echo" && first->shuffled);
    std::set<std::string> heard{"Echo"};
    std::string order;
    for (int i = 0; i < 7; ++i) heard.insert(x.t(x.o.advance()));
    CHECK(heard.size() == 8 && !heard.contains("-") && !x.o.peek());
    CHECK(x.t(x.o.current()) != "Echo");
    // Different seeds give different orders.
    std::set<std::string> orders;
    for (uint64_t seed = 1; seed <= 20; ++seed) {
        x.o.start({Kind::AllSongs}, 0, seed);
        orders.insert(x.t(x.o.current()) + x.run(7));
    }
    CHECK(orders.size() == 20);
    // Mixed lists, songs in order: every album whole.
    x.o.setShuffle(Shuffle::Lists, 3);
    x.o.setRepeat(Repeat::Advance);
    x.o.start(x.album("One"), 0, 3);
    const std::string s = x.t(x.o.current()) + "," + x.run(8);
    CHECK(s.contains("Alpha,Bravo,Charlie") && s.contains("Delta,Echo,Foxtrot") && s.contains("Golf 2,Golf 10"));
    // Turning the mix on and off keeps the song.
    x.o.start({Kind::AllSongs}, x.b.id("Delta"), 1);
    x.o.setShuffle(Shuffle::SongsAndLists, 9);
    CHECK(x.t(x.o.current()) == "Delta" && x.o.place() == 0);
    x.o.setShuffle(Shuffle::Off, 9);
    CHECK(x.t(x.o.current()) == "Delta" && x.t(x.o.peek()) == "Echo");
}
TEST("order", "the queue plays, empties itself, and the list carries on") {
    Order x;
    auto& l = *x.b.lib;
    x.o.start(x.album("One"), 0, 1);
    l.addTo(Library::kQueueId, std::vector{x.b.id("Golf 2"), x.b.id("Echo"), x.b.id("Golf 10")});
    CHECK(x.t(x.o.startQueue()) == "Golf 2" && x.o.current()->fromQueue);
    l.removeItems(Library::kQueueId, {0});  // taken out while it plays
    CHECK(x.t(x.o.peek()) == "Echo");
    CHECK(x.run(3) == "Echo,Golf 10,Bravo");
    CHECK(l.items(Library::kQueueId).empty());
    CHECK(!x.o.startQueue());
}
TEST("order", "short songs are skipped, edits keep the place, and a restart carries on") {
    Order x;
    x.o.skipShorterThan(1500);
    x.o.setRepeat(Repeat::ListThenStop);
    x.o.start({Kind::AllSongs}, 0, 1);
    CHECK(x.t(x.o.current()) == "Bravo");
    CHECK(x.run(2) == "Charlie,-");
    x.o.skipShorterThan(0);
    const auto p = x.b.lib->makePlaylist("P");
    auto id = [&](const char* n) { return x.b.id(n); };
    x.b.lib->addTo(*p, std::vector{id("Alpha"), id("Bravo"), id("Charlie")});
    x.o.start({Kind::Playlist, std::to_string(*p)}, id("Bravo"), 1);
    x.b.lib->removeItems(*p, {1});
    x.o.listsChanged();
    CHECK(x.t(x.o.peek()) == "Charlie");
    x.o.start({Kind::AllSongs, "", "zebra"}, id("Bravo"), 1);
    x.o.setShuffle(Shuffle::Songs, 4);
    const std::string saved = x.o.save();
    PlayOrder again(*x.b.lib);
    CHECK(again.load(saved));
    CHECK(x.t(again.current()) == "Bravo" && again.peek() == x.o.peek() && again.shuffle() == Shuffle::Songs && again.list() == x.o.list());
    CHECK(!again.load("nonsense") && !again.load("2 0 0 5 -1 0 0 0 1 7\n0\t0\t0\t\t"));
}
TEST("library", "several artists on one song, and names that stay whole") {
    Box b;
    b.wav("1.wav", 1, tag("Duet", "Ann; Bob", "Both", 1, 2020, "Rock;Pop"));
    b.wav("2.wav", 1, tag("Solo", "Bob", "Both", 2, 2020, "Pop"));
    b.wav("3.wav", 1, tag("Loud", "Day/Night / The Cat", "Other", 1));
    b.scan();
    auto& l = *b.lib;
    const auto names = [&](Kind k) {
        std::string o;
        for (const auto& g : l.groups(k)) o += g.title + ":" + std::to_string(g.songs) + " ";
        return o;
    };
    CHECK(names(Kind::Artist) == "Ann:1 Bob:2 Day/Night / The Cat:1 ");
    CHECK(names(Kind::Genre) == "Pop:2 Rock:2 ");
    CHECK(b.titles(l.songIds({Kind::Artist, "bob"})) == "Duet,Solo");
    CHECK(l.counts().at(Kind::Artist) == 3);
    auto r = l.nameRules();
    r.splitArtists = ";/";
    r.keepWhole = {"Day/Night"};
    l.setNameRules(r);
    CHECK(names(Kind::Artist) == "Ann:1 Bob:2 The Cat:1 Day/Night:1 ");
    r.keepArticles = r.showWhole = true;
    l.setNameRules(r);
    CHECK(names(Kind::Artist) == "Ann:1 Ann; Bob:1 Bob:2 Day/Night:1 Day/Night / The Cat:1 The Cat:1 ");
    b.open();
    CHECK(b.lib->nameRules() == r);
    b.lib->setNameRules({});
    CHECK(b.lib->groups(Kind::Artist).size() == 3);
    CHECK(b.lib->groups(Kind::Album).size() == 2);
    Limits m;
    m.joinAlbums = false;
    b.lib->setLimits(m);
    CHECK(b.lib->groups(Kind::Album).size() == 3 && b.lib->counts().at(Kind::Album) == 3);
    const auto p = b.lib->makePlaylist("P");
    const std::vector<int64_t> two{b.id("Duet"), b.id("Solo"), b.id("Duet")};
    b.lib->addTo(*p, two);
    CHECK(b.lib->removeDoubles(*p) == 1 && b.titles(b.lib->items(*p)) == "Duet,Solo");
    b.lib->addTo(*p, two, Library::Place::End, 0, true);
    CHECK(b.lib->items(*p).size() == 2);
}
TEST("order", "one song then stop, shuffle everything, and when the queue takes over") {
    Order x;
    auto& l = *x.b.lib;
    x.o.start(x.album("One"), 0, 1);
    x.o.setRepeat(Repeat::SongThenStop);
    CHECK(!x.o.peek() && x.t(x.o.next()) == "Bravo");
    x.o.setRepeat(Repeat::ListThenStop);
    const auto echo = std::vector{x.b.id("Echo")};
    l.addTo(Library::kQueueId, echo);
    x.o.queueAdded(QueueStart::AfterSong);
    CHECK(x.run(3) == "Echo,Charlie,-");
    x.o.start(x.album("One"), 0, 1);
    l.addTo(Library::kQueueId, echo);
    x.o.queueAdded(QueueStart::AfterList);
    PlayOrder again(l);
    CHECK(again.load(x.o.save()));
    CHECK(x.run(4) == "Bravo,Charlie,Echo,-");
    CHECK(x.t(again.advance()) == "Bravo");
    l.addTo(Library::kQueueId, std::vector{x.b.id("Echo"), x.b.id("Delta")});
    CHECK(l.items(Library::kQueueId).size() == 2);
    x.o.repeatQueue(true);
    x.o.startQueue();
    CHECK(x.run(3) == "Delta,Echo,Delta");
    x.o.repeatQueue(false);
    l.setItems(Library::kQueueId, {});
    x.o.start(x.album("Three"), x.b.id("Golf 2"), 1);
    x.o.setShuffle(Shuffle::Everything, 8);
    CHECK(x.o.count() == 8 && x.t(x.o.current()) == "Golf 2");
    std::set<std::string> heard{"Golf 2"};
    for (int i = 0; i < 7; ++i) heard.insert(x.t(x.o.advance()));
    CHECK(heard.size() == 8 && !x.o.peek());
    x.o.setShuffle(Shuffle::Off, 8);
    CHECK(x.o.count() == 2);
}
TEST("library", "fifty thousand songs stay quick") {
    // Rows go in through a pretend folder, so no files are needed.
    struct Many final : FileTree {
        Result<std::vector<Entry>> list(const std::string& u) override {
            std::vector<Entry> v;
            if (u == "root") for (int i = 0; i < 500; ++i) v.push_back({"root/" + std::to_string(i), "Album " + std::to_string(i), true});
            else for (int i = 0; i < 100; ++i) v.push_back({u + "/" + std::to_string(i) + ".mp3", std::to_string(i) + ".mp3", false, 1000 + i, 5});
            return v;
        }
        Result<playback::Tags> tags(const Entry& e) override {
            playback::Tags t;
            t.title = "Song " + e.uri, t.artist = "Artist " + std::to_string(e.uri.size() * 7 + std::hash<std::string>{}(e.uri) % 900), t.album = e.uri.substr(0, e.uri.rfind('/')), t.durationMs = 1000;
            return t;
        }
        Result<std::string> text(const std::string&, size_t) override { return playback::fail("none"); }
    } many;
    Box b;
    b.lib->setRoots({"root"});
    const auto time = [](auto f) {
        const auto t = std::chrono::steady_clock::now();
        f();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
    };
    const double scan = time([&] { CHECK(b.lib->scan(many)->songs == 50000); });
    const double again = time([&] { CHECK(b.lib->scan(many)->changed == 0); });
    const double all = time([&] { CHECK(b.lib->songIds({}).size() == 50000); });
    const double find = time([&] { CHECK(!b.lib->songIds({Kind::AllSongs, "", "99 artist"}).empty()); });
    const double groups = time([&] { CHECK(b.lib->groups(Kind::Album).size() == 500); });
    std::printf("  50,000 songs: first scan %.1f s, next scan %.2f s, all songs %.0f ms, search %.0f ms, albums %.0f ms\n", scan, again, all * 1e3, find * 1e3, groups * 1e3);
    CHECK(all < 2 && find < 2 && groups < 2);
}

namespace {
// Plain folders, but some files keep their length to themselves and some are what the phone calls a ringtone.
struct Odd final : FileTree {
    std::unique_ptr<FileTree> disk = diskTree();
    std::set<std::string> noLength, flagged;
    Result<std::vector<Entry>> list(const std::string& u) override {
        auto r = disk->list(u);
        if (r) for (auto& e : *r) e.notMusic = flagged.contains(e.name);
        return r;
    }
    Result<playback::Tags> tags(const Entry& e) override {
        auto t = disk->tags(e);
        if (t && noLength.contains(e.name)) t->durationMs = 0;
        return t;
    }
    Result<std::string> text(const std::string& u, size_t n) override { return disk->text(u, n); }
};
ScanOptions asShipped() {
    ScanOptions o;
    o.shortestMs = 120'000, o.musicOnly = true;
    return o;
}
}  // namespace

TEST("library", "short songs stay out: 119 seconds out, 120 in, unknown in, and what he gave them comes back") {
    Box b;
    b.wav("a.wav", 119, tag("Short", "X", "Y", 1));
    b.wav("b.wav", 120, tag("Just", "X", "Y", 2));
    b.wav("c.wav", 3, tag("Unknown", "X", "Y", 3));
    Odd* odd = new Odd;
    b.tree.reset(odd);
    odd->noLength = {"c.wav"};
    b.scan();
    auto& l = *b.lib;
    const auto id = b.id("Short");
    l.like(id, 1), l.setStars(id, 4), l.countPlay(id, 1000), l.countPlay(id, 2000);
    const auto list = l.makePlaylist("P");
    NEED(list);
    l.addTo(*list, std::vector{id});
    const auto size = fs::file_size(b.at / "music/a.wav");
    const auto when = fs::last_write_time(b.at / "music/a.wav");
    auto r = b.scan(asShipped());
    CHECK(b.titles(l.songIds({})) == "Just,Unknown");
    CHECK(r.tooShort == 1 && r.notMusic == 0 && r.out == 1 && r.gone == 0 && r.songs == 2);
    CHECK(l.items(*list).empty());
    r = b.scan(asShipped());  // nothing new, and the number is still told
    CHECK(r.tooShort == 1 && r.out == 0 && r.changed == 0);
    CHECK(fs::file_size(b.at / "music/a.wav") == size && fs::last_write_time(b.at / "music/a.wav") == when);
    ScanOptions lower = asShipped();
    lower.shortestMs = 119'000;
    r = b.scan(lower);
    CHECK(r.tooShort == 0 && b.titles(l.songIds({})) == "Just,Short,Unknown");
    const auto s = l.song(id);
    NEED(s);
    CHECK(s->liked == 1 && s->stars == 4 && s->plays == 2 && s->lastPlayed == 2000);
    CHECK(l.items(*list) == std::vector{id});
}
TEST("library", "sounds that are not music stay out, by the phone's word and by their folder, and come back with the switch") {
    Box b;
    b.wav("Ringtones/Long ring.wav", 130, tag("Ring", "", "", 0));
    b.wav("Voice Recorder/Memo.wav", 200, tag("Memo", "", "", 0));
    b.wav("Songs/flagged.wav", 130, tag("Flagged", "", "", 0));
    b.wav("Songs/song.wav", 130, tag("Song", "", "", 0));
    b.wav("Songs/Recordings/live.wav", 130, tag("Live", "", "", 0));
    Odd* odd = new Odd;
    b.tree.reset(odd);
    odd->flagged = {"flagged.wav"};
    b.scan();
    auto& l = *b.lib;
    CHECK(l.songIds({}).size() == 5);
    const auto memo = b.id("Memo");
    l.setStars(memo, 5);
    auto r = b.scan(asShipped());
    CHECK(b.titles(l.songIds({})) == "Live,Song");
    CHECK(r.notMusic == 3 && r.tooShort == 0 && r.out == 3);
    ScanOptions off = asShipped();
    off.musicOnly = false;
    r = b.scan(off);
    CHECK(r.notMusic == 0 && l.songIds({}).size() == 5 && l.song(memo)->stars == 5);
}
TEST("library", "the usual folders for sounds, plain and in a picked folder's address") {
    const std::string e = "/storage/emulated/0/";
    for (const char* p : {"Ringtones/a.mp3", "Notifications/a.ogg", "Alarms/a.ogg", "Recordings/a.m4a", "Recordings/Voice Recorder/a.m4a", "Recordings/Call/a.m4a", "Voice Recorder/a.m4a", "Call/a.m4a",
                          "Music/Ringtones/a.mp3", "MIUI/sound_recorder/call_rec/a.mp3", "Android/media/com.whatsapp/WhatsApp/Media/WhatsApp Voice Notes/202601/a.opus"}) {
        CHECK(inSoundFolder(e + p));
        CHECK(inSoundFolder(std::string("/storage/1A2B-3C4D/") + p));
    }
    for (const char* p : {"Music/a.mp3", "Download/a.mp3", "Music/Recordings/a.mp3", "Music/Call/a.mp3", "Music/The Ringtones Band/a.mp3", "Music/Ringtones.mp3", "Recordings.mp3", "Podcasts/a.mp3", "Audiobooks/a.m4b"}) CHECK(!inSoundFolder(e + p));
    CHECK(!inSoundFolder("/home/me/recordings/a.wav"));
    const std::string t = "content://com.android.externalstorage.documents/tree/primary%3A/document/";
    CHECK(phonePath(t + "primary%3ARecordings%2FCall%2Fa%20b.m4a") == e + "Recordings/Call/a b.m4a");
    CHECK(phonePath(t + "1A2B-3C4D%3AMusic%2Fa.mp3") == "/storage/1A2B-3C4D/Music/a.mp3");
    CHECK(phonePath("content://com.android.providers.downloads.documents/document/raw%3A%2Fstorage%2Femulated%2F0%2FDownload%2Fa.mp3") == e + "Download/a.mp3");
    CHECK(phonePath("content://some.app/files/12").empty() && phonePath("content://other/document/primary%3Aa").empty());
    CHECK(phonePath("/sdcard/Music/a.mp3") == e + "Music/a.mp3");
}
TEST("library", "a file opened by hand plays whatever its length, and stays out of the lists") {
    Box b;
    b.wav("a.wav", 2, tag("Tiny", "X", "Y", 1));
    b.wav("b.wav", 121, tag("Song", "X", "Y", 1));
    b.scan();
    auto& l = *b.lib;
    const auto tiny = b.id("Tiny");
    l.setStars(tiny, 3);
    b.scan(asShipped());
    CHECK(l.openFile(*b.tree, b.root() + "/a.wav", "a.wav") == tiny);  // left out, but known: its stars are there
    CHECK(l.songIds(ListRef::only(tiny)) == std::vector{tiny});
    CHECK(l.openFile(*b.tree, b.root() + "/b.wav", "b.wav") == b.id("Song"));
    fs::create_directories(b.at / "else");
    fs::copy_file(b.at / "music/a.wav", b.at / "else/x.wav");
    const auto other = l.openFile(*b.tree, (b.at / "else/x.wav").generic_string(), "x.wav");
    CHECK(other != tiny && l.song(other)->title == "Tiny" && l.song(other)->lengthMs == 2000);
    CHECK(b.titles(l.songIds({})) == "Song" && l.counts().at(Kind::AllSongs) == 1);
    PlayOrder o(l);
    for (const auto sh : {Shuffle::Off, Shuffle::Everything}) {
        o.setShuffle(sh, 1);
        const auto p = o.start(ListRef::only(other), other, 5);
        NEED(p);
        CHECK(p->song == other && !o.peek());  // alone, then it stops
        o.listsChanged();
        CHECK(o.current()->song == other);
    }
    const auto again = l.openFile(*b.tree, b.root() + "/a.wav", "a.wav");
    CHECK(again == tiny && l.song(tiny)->stars == 3);
}

TEST("library", "stems stay out by their names, and the songs that only sound like one stay in") {
    bool n = false;
    for (const char* x : {"1 Woodwinds", "2 Brass", "3 FX", "4 Synth", "5 Strings", "6 Percussion", "7 Keyboard", "8 Guitar", "9 Bass", "10 Drums", "11 Backing_Vocals", "12 Vocals", "10_drums", "11 Backing Vocals (1)", "03 - FX"}) {
        CHECK(!stemPart(x, n).empty() && n);
    }
    CHECK(stemPart("Drums", n) == "drums" && !n);
    for (const char* x : {"10 Drums of War", "99 Drums", "Bass Down Low", "0 My Song", "2 Brassy", "", "12", "808 Bass"}) CHECK(stemPart(x, n).empty());
    Box b;
    b.wav("Kit/0 My Song.wav", 130, tag("", "", "", 0));
    b.wav("Kit/9 Bass.wav", 130, tag("", "", "", 0));
    b.wav("Kit/11 Backing_Vocals.wav", 130, tag("", "", "", 0));
    b.wav("Kit/A real one.wav", 130, tag("Real", "", "", 0));
    b.wav("Plain/Drums.wav", 130, tag("", "", "", 0));
    b.wav("Plain/Bass.wav", 130, tag("", "", "", 0));
    b.wav("Plain/Vocals.wav", 130, tag("", "", "", 0));
    b.wav("Album/Strings.wav", 130, tag("Strings", "X", "Y", 1));
    b.wav("Album/0 to 100.wav", 130, tag("0 to 100", "X", "Y", 2));
    b.wav("Album/x.wav", 130, tag("10 Drums", "X", "Y", 3));
    b.scan();
    auto& l = *b.lib;
    CHECK(l.songIds({}).size() == 10);
    int64_t bass = 0;
    for (const auto& s : l.songs(l.songIds({}))) if (s.name == "9 Bass.wav") bass = s.id;
    l.setStars(bass, 4);
    ScanOptions o = asShipped();
    o.noStems = true;
    auto r = b.scan(o);
    CHECK(b.titles(l.songIds({})) == "0 to 100,Real,Strings");
    CHECK(r.stems == 7 && r.out == 7 && r.tooShort == 0 && r.notMusic == 0 && r.gone == 0);
    const auto left = l.leftOut();
    CHECK(left.size() == 7 && std::ranges::count(left, 4, &Library::LeftOut::why) == 1 && std::ranges::count(left, 3, &Library::LeftOut::why) == 6);
    l.forgetFile(b.root() + "/Plain/Bass.wav");
    CHECK(l.leftOut().size() == 6);
    o.noStems = false;
    b.scan(o);
    CHECK(l.songIds({}).size() == 10 && l.song(bass)->stars == 4 && l.leftOut().empty());
}
