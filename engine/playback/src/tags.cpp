// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/playback/decoder.h"
#include "hem/playback/tags.h"

#include <asffile.h>
#include <attachedpictureframe.h>
#include <fileref.h>
#include <id3v2tag.h>
#include <mp4file.h>
#include <mpegfile.h>
#include <aifffile.h>
#include <popularimeterframe.h>
#include <synchronizedlyricsframe.h>
#include <tfilestream.h>
#include <tpropertymap.h>
#include <wavfile.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace hem::playback {
namespace {
namespace TL = TagLib;

TL::String in(const std::string& s) { return {s, TL::String::UTF8}; }
std::string out(const TL::String& s) { return s.to8Bit(true); }

// TagLib picks the format by file name first; an open descriptor has none, so we lend it one.
class NamedStream : public TL::FileStream {
public:
    NamedStream(int fd, bool readOnly, const std::string& hint) : TL::FileStream(fd, readOnly), hint_(hint.begin(), hint.end()) {}
    TL::FileName name() const override { return hint_.c_str(); }

private:
#ifdef _WIN32
    std::wstring hint_;
#else
    std::string hint_;
#endif
};
struct Opened {
    std::unique_ptr<TL::FileStream> stream;
    std::unique_ptr<TL::FileRef> ref;
    explicit operator bool() const { return ref && !ref->isNull(); }
};
Opened openPath(const std::string& path, bool readOnly, bool lengths) {
    Opened o;
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    std::wstring w(size_t(std::max(n, 1)), 0);
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, w.data(), n);
    o.stream = std::make_unique<TL::FileStream>(w.c_str(), readOnly);
#else
    o.stream = std::make_unique<TL::FileStream>(path.c_str(), readOnly);
#endif
    if (o.stream->isOpen()) o.ref = std::make_unique<TL::FileRef>(o.stream.get(), lengths);
    return o;
}
Opened openDescriptor(int fd, bool readOnly, const std::string& hint, bool lengths) {
    Opened o;
#ifdef _WIN32
    const int mine = _dup(fd);
#else
    const int mine = fcntl(fd, F_DUPFD_CLOEXEC, 0);
#endif
    if (mine < 0) return o;
    o.stream = std::make_unique<NamedStream>(mine, readOnly, hint);
    o.stream->seek(0);
    if (o.stream->isOpen()) o.ref = std::make_unique<TL::FileRef>(o.stream.get(), lengths);
    return o;
}

TL::ID3v2::Tag* id3(TL::File* f, bool create) {
    if (auto* m = dynamic_cast<TL::MPEG::File*>(f)) return m->ID3v2Tag(create);
    if (auto* w = dynamic_cast<TL::RIFF::WAV::File*>(f)) return w->ID3v2Tag();
    if (auto* a = dynamic_cast<TL::RIFF::AIFF::File*>(f)) return a->tag();
    return nullptr;
}
std::optional<double> number(const std::string& s) {
    double v = 0;
    if (std::sscanf(s.c_str(), "%lf", &v) != 1 || !std::isfinite(v)) return {};
    return v;
}
std::string lrcTime(unsigned ms) {
    char b[32];
    std::snprintf(b, sizeof b, "[%02u:%02u.%02u]", ms / 60000, ms / 1000 % 60, ms / 10 % 100);
    return b;
}

Result<Tags> read(const Opened& o) {
    if (!o) return fail("Can not read the tags of this file");
    Tags t;
    auto* f = o.ref->file();
    const auto p = f->properties();
    auto get = [&](const char* k) { return p.contains(k) && !p[k].isEmpty() ? out(p[k].toString("; ")) : std::string(); };
    auto first = [&](const char* k) { return p.contains(k) && !p[k].isEmpty() ? out(p[k].front()) : std::string(); };
    auto pair = [&](const std::string& s, int& a, int& b) {
        int x = 0, y = 0;
        const int n = std::sscanf(s.c_str(), "%d/%d", &x, &y);
        if (n >= 1) a = std::max(0, x);
        if (n >= 2) b = std::max(0, y);
    };
    t.title = first("TITLE");
    t.artist = get("ARTIST");
    t.album = first("ALBUM");
    t.albumArtist = get("ALBUMARTIST");
    t.composer = get("COMPOSER");
    t.genre = get("GENRE");
    t.comment = first("COMMENT");
    t.lyrics = first("LYRICS");
    if (t.lyrics.empty()) t.lyrics = first("UNSYNCEDLYRICS");
    t.cueSheet = first("CUESHEET");
    for (const char* k : {"DATE", "YEAR", "ORIGINALDATE"})
        if (!t.year) t.year = int(number(first(k).substr(0, 4)).value_or(0));
    pair(first("TRACKNUMBER"), t.track, t.trackTotal);
    pair(first("DISCNUMBER"), t.disc, t.discTotal);
    if (!t.trackTotal) t.trackTotal = int(number(first("TRACKTOTAL")).value_or(0));
    if (!t.discTotal) t.discTotal = int(number(first("DISCTOTAL")).value_or(0));
    t.gain.trackDb = number(first("REPLAYGAIN_TRACK_GAIN"));
    t.gain.albumDb = number(first("REPLAYGAIN_ALBUM_GAIN"));
    t.gain.trackPeak = number(first("REPLAYGAIN_TRACK_PEAK"));
    t.gain.albumPeak = number(first("REPLAYGAIN_ALBUM_PEAK"));
    // Opus files carry whole numbers in 1/256 dB against a target 5 dB lower.
    if (!t.gain.trackDb)
        if (const auto v = number(first("R128_TRACK_GAIN"))) t.gain.trackDb = *v / 256 + 5;
    if (!t.gain.albumDb)
        if (const auto v = number(first("R128_ALBUM_GAIN"))) t.gain.albumDb = *v / 256 + 5;

    if (const auto v = number(first("RATING"))) t.rating = std::clamp(int(std::lround(*v > 5 ? *v / 20 : *v)), 0, 5);
    if (auto* tag = id3(f, false)) {
        for (auto* fr : tag->frameList("POPM"))
            if (auto* pop = dynamic_cast<TL::ID3v2::PopularimeterFrame*>(fr); pop && t.rating < 0) {
                const int r = pop->rating();
                t.rating = r == 0 ? 0 : r < 32 ? 1 : r < 96 ? 2 : r < 160 ? 3 : r < 224 ? 4 : 5;
            }
        for (auto* fr : tag->frameList("SYLT"))
            if (auto* s = dynamic_cast<TL::ID3v2::SynchronizedLyricsFrame*>(fr);
                s && s->timestampFormat() == TL::ID3v2::SynchronizedLyricsFrame::AbsoluteMilliseconds) {
                std::string text;
                for (const auto& l : s->synchedText()) {
                    auto w = out(l.text);
                    std::erase_if(w, [](char c) { return c == '\n' || c == '\r'; });
                    text += lrcTime(l.time) + w + "\n";
                }
                if (!text.empty()) t.lyrics = text;  // timed words beat plain ones
            }
    }
    if (auto* w = dynamic_cast<TL::ASF::File*>(f); w && w->tag()->contains("WM/SharedUserRating")) {
        const auto v = w->tag()->attribute("WM/SharedUserRating");
        if (!v.isEmpty()) t.rating = std::clamp(int(std::lround(v.front().toUInt() / 24.75)) + (v.front().toUInt() ? 1 : 0), 0, 5);
    }
    if (const auto* a = f->audioProperties()) {
        t.durationMs = a->lengthInMilliseconds();
        t.bitRateKbps = a->bitrate();
        t.sampleRate = a->sampleRate();
        t.channels = a->channels();
    }
    return t;
}

std::optional<Picture> picture(const Opened& o) {
    if (!o) return {};
    const auto list = o.ref->file()->complexProperties("PICTURE");
    const TL::VariantMap* pick = nullptr;
    for (const auto& m : list) {
        if (!pick) pick = &m;
        if (m.contains("pictureType") && out(m["pictureType"].toString()) == "Front Cover") {
            pick = &m;
            break;
        }
    }
    if (!pick) return {};
    Picture p;
    const auto d = (*pick)["data"].toByteVector();
    p.data.assign(d.data(), d.size());
    if (pick->contains("mimeType")) p.mime = out((*pick)["mimeType"].toString());
    if (p.data.empty()) return {};
    return p;
}

Result<void> write(const Opened& o, const TagEdit& e) {
    if (!o) return fail("Can not open this file for writing");
    auto* f = o.ref->file();
    if (f->readOnly()) return fail("This file can only be read");
    auto p = f->properties();
    auto set = [&](const char* k, const std::optional<std::string>& v) {
        if (!v) return;
        if (v->empty()) p.erase(k);
        else p.replace(k, TL::StringList(in(*v)));
    };
    auto setNumber = [&](const char* k, const std::optional<int>& v) {
        if (v) set(k, *v > 0 ? std::to_string(*v) : std::string());
    };
    set("TITLE", e.title);
    set("ARTIST", e.artist);
    set("ALBUM", e.album);
    set("ALBUMARTIST", e.albumArtist);
    set("COMPOSER", e.composer);
    set("GENRE", e.genre);
    set("COMMENT", e.comment);
    set("LYRICS", e.lyrics);
    setNumber("DATE", e.year);
    // Keep "of 12" when only the number changes.
    auto numbered = [&](const char* k, const std::optional<int>& v) {
        if (!v) return;
        std::string rest;
        if (p.contains(k) && !p[k].isEmpty())
            if (const auto s = out(p[k].front()); s.find('/') != std::string::npos) rest = s.substr(s.find('/'));
        set(k, *v > 0 ? std::to_string(*v) + rest : std::string());
    };
    numbered("TRACKNUMBER", e.track);
    numbered("DISCNUMBER", e.disc);
    auto* tag = e.rating ? id3(f, true) : nullptr;
    auto* wma = e.rating ? dynamic_cast<TL::ASF::File*>(f) : nullptr;
    if (e.rating && !tag && !wma) set("RATING", *e.rating >= 0 ? std::to_string(std::clamp(*e.rating, 0, 5) * 20) : std::string());
    f->setProperties(p);
    if (wma) {
        constexpr unsigned level[] = {0, 1, 25, 50, 75, 99};
        wma->tag()->removeItem("WM/SharedUserRating");
        if (*e.rating >= 0) wma->tag()->setAttribute("WM/SharedUserRating", TL::ASF::Attribute(level[std::clamp(*e.rating, 0, 5)]));
    }
    if (tag) {
        tag->removeFrames("POPM");
        if (*e.rating >= 0) {
            constexpr int level[] = {0, 1, 64, 128, 196, 255};
            auto* pop = new TL::ID3v2::PopularimeterFrame;
            pop->setRating(level[std::clamp(*e.rating, 0, 5)]);
            tag->addFrame(pop);
        }
    }
    if (e.picture) {
        TL::List<TL::VariantMap> l;
        if (!e.picture->data.empty()) {
            TL::VariantMap m;
            m["data"] = TL::ByteVector(e.picture->data.data(), unsigned(e.picture->data.size()));
            m["mimeType"] = in(e.picture->mime);
            m["pictureType"] = TL::String("Front Cover");
            l.append(m);
        }
        if (!f->setComplexProperties("PICTURE", l) && !l.isEmpty()) return fail("This kind of file can not hold a picture");
    }
    if (!f->save()) return fail("The file could not be saved");
    return {};
}
}  // namespace

// Fills in what the first reader could not find, from what the container itself says.
static Result<Tags> complete(Result<Tags> t, const std::function<Result<SourcePtr>()>& open, const std::string& hint) {
    if (t && (!t->title.empty() || !t->artist.empty()) && t->year && t->durationMs) return t;
    auto src = open();
    if (!src) return t;
    auto c = readContainerTags(*src, hint);
    if (!c) return t;
    Tags o = t.value_or(Tags{});
    auto get = [&](std::initializer_list<const char*> keys) {
        for (auto* k : keys)
            if (const auto i = c->names.find(k); i != c->names.end() && !i->second.empty()) return toUtf8(i->second);
        return std::string();
    };
    auto text = [&](std::string& to, std::initializer_list<const char*> keys) {
        if (to.empty()) to = get(keys);
    };
    auto whole = [&](int& to, int& total, std::initializer_list<const char*> keys) {
        if (to) return;
        int a = 0, b = 0;
        const int n = std::sscanf(get(keys).c_str(), "%d/%d", &a, &b);
        if (n >= 1) to = std::max(0, a);
        if (n >= 2) total = std::max(0, b);
    };
    text(o.title, {"title"});
    text(o.artist, {"artist"});
    text(o.album, {"album"});
    text(o.albumArtist, {"album_artist", "albumartist"});
    text(o.composer, {"composer"});
    text(o.genre, {"genre"});
    text(o.comment, {"comment"});
    text(o.lyrics, {"lyrics", "unsyncedlyrics"});
    text(o.cueSheet, {"cuesheet"});
    whole(o.track, o.trackTotal, {"track"});
    whole(o.disc, o.discTotal, {"disc"});
    if (!o.year) o.year = int(number(get({"date", "year", "originaldate"}).substr(0, 4)).value_or(0));
    if (!o.gain.trackDb) o.gain.trackDb = number(get({"replaygain_track_gain"}));
    if (!o.gain.albumDb) o.gain.albumDb = number(get({"replaygain_album_gain"}));
    if (!o.gain.trackPeak) o.gain.trackPeak = number(get({"replaygain_track_peak"}));
    if (!o.gain.albumPeak) o.gain.albumPeak = number(get({"replaygain_album_peak"}));
    const auto& i = c->info;
    if (!o.durationMs && i.durationSec > 0) o.durationMs = int(std::lround(i.durationSec * 1000));
    if (!o.bitRateKbps) o.bitRateKbps = int(i.bitRate / 1000);
    if (!o.sampleRate) o.sampleRate = i.fileSampleRate;
    if (!o.channels) o.channels = i.channels;
    return o;
}

Result<Tags> readTags(const std::string& path) {
    return complete(read(openPath(path, true, true)), [&] { return openFile(path); }, path.substr(path.find_last_of("/\\") + 1));
}
Result<Tags> readTagsFd(int fd, const std::string& hint) {
    return complete(read(openDescriptor(fd, true, hint, true)),
                    [&] {
                        auto s = openFd(fd);
                        if (s) (*s)->seek(0);
                        return s;
                    },
                    hint);
}
std::optional<Picture> readPicture(const std::string& path) { return picture(openPath(path, true, false)); }
std::optional<Picture> readPictureFd(int fd, const std::string& hint) { return picture(openDescriptor(fd, true, hint, false)); }
Result<void> writeTags(const std::string& path, const TagEdit& e) { return write(openPath(path, false, false), e); }
Result<void> writeTagsFd(int fd, const std::string& hint, const TagEdit& e) { return write(openDescriptor(fd, false, hint, false), e); }

}  // namespace hem::playback
