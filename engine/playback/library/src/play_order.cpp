// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/library/play_order.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace hem::library {
namespace {

// The same seed and number always give the same place, so a mix survives a restart.
uint64_t mix(uint64_t seed, uint64_t v) {
    v += seed * 0x9E3779B97F4A7C15u + 0x9E3779B97F4A7C15u;
    v = (v ^ v >> 30) * 0xBF58476D1CE4E5B9u;
    v = (v ^ v >> 27) * 0x94D049BB133111EBu;
    return v ^ v >> 31;
}
uint64_t mix(uint64_t seed, const std::string& s) {
    uint64_t h = 1469598103934665603u;
    for (const char c : s) h = (h ^ static_cast<unsigned char>(c)) * 1099511628211u;
    return mix(seed, h);
}
bool songsMixed(Shuffle s) { return s == Shuffle::Songs || s == Shuffle::SongsAndLists || s == Shuffle::Everything; }
bool listsMixed(Shuffle s) { return s == Shuffle::Lists || s == Shuffle::SongsAndLists; }

}  // namespace

bool PlayOrder::tooShort(int64_t id) const {
    if (shortest_ <= 0) return false;
    const auto s = lib_.song(id);
    return s && !s->stream && s->lengthMs > 0 && s->lengthMs < shortest_;
}

// `first` goes to the front of a mix.
void PlayOrder::fill(State& s, int64_t first) const {
    s.order = lib_.songIds(shuffle_ == Shuffle::Everything && !s.list.one() ? ListRef{} : s.list);
    if (songsMixed(shuffle_)) {
        // Every song draws a number and the lowest goes first. Having been heard often pushes the number up.
        const auto plays = unheard_ > 0 ? lib_.playCounts(s.order) : std::vector<int>(s.order.size());
        std::vector<std::pair<double, int64_t>> draw(s.order.size());
        for (size_t i = 0; i < draw.size(); ++i) {
            const int64_t id = s.order[i];
            const double u = (double(mix(s.seed, uint64_t(id)) >> 11) + 1) / 9007199254740993.0;
            draw[i] = {id == first ? -1 : -std::log(u) * std::pow(1.0 + plays[i], unheard_), id};
        }
        std::ranges::stable_sort(draw, {}, &std::pair<double, int64_t>::first);
        std::ranges::transform(draw, s.order.begin(), &std::pair<double, int64_t>::second);
        s.at = s.order.empty() ? -1 : 0;
    } else {
        const auto i = std::ranges::find(s.order, first);
        s.at = s.order.empty() ? -1 : i == s.order.end() ? 0 : int(i - s.order.begin());
    }
}

std::optional<Pick> PlayOrder::pick(const State& s, bool natural) const {
    if (s.queueAt >= 0) return Pick{s.queueSong, true, false, natural};
    if (s.at < 0 || s.at >= int(s.order.size())) return {};
    const bool mixed = songsMixed(shuffle_);
    return Pick{s.order[size_t(s.at)], false, mixed, natural && !mixed};
}

std::optional<Pick> PlayOrder::start(const ListRef& list, int64_t song, uint64_t seed) {
    std::lock_guard l(m_);
    State s;
    s.list = list;
    s.seed = seed;
    s.waiting = s_.waiting;
    if (list.kind == Kind::Queue) {
        const auto q = lib_.items(Library::kQueueId);
        const auto i = std::ranges::find(q, song);
        return startQueue(i == q.end() ? 0 : int(i - q.begin()));
    }
    fill(s, song);
    if (s.order.empty()) return {};
    if (!song)
        for (size_t i = 0; i + 1 < s.order.size() && tooShort(s.order[size_t(s.at)]); ++i) ++s.at;
    s_ = std::move(s);
    return pick(s_, false);
}
std::optional<Pick> PlayOrder::startQueue(int place) {
    std::lock_guard l(m_);
    const auto q = lib_.items(Library::kQueueId);
    if (place < 0 || place >= int(q.size())) return {};
    s_.queueAt = place;
    s_.queueSong = q[size_t(place)];
    s_.waiting = 0;
    return pick(s_, false);
}
void PlayOrder::queueAdded(QueueStart w) {
    std::lock_guard l(m_);
    if (s_.queueAt < 0) s_.waiting = w == QueueStart::AfterSong ? 1 : w == QueueStart::AfterList ? 2 : 0;
}
void PlayOrder::repeatQueue(bool on) { std::lock_guard l(m_); repeatQueue_ = on; }
std::optional<Pick> PlayOrder::current() const {
    std::lock_guard l(m_);
    return pick(s_, false);
}

std::vector<std::string> PlayOrder::neighbors(const State& s) const {
    std::vector<std::string> keys;
    if (!isGroup(s.list.kind) || shuffle_ == Shuffle::Everything) return keys;
    // The folder tree walks through real folders one after the other.
    const Kind k = s.list.kind == Kind::FolderTree ? Kind::Folder : s.list.kind;
    for (const auto& g : lib_.groups(k))
        if (g.songs > 0 || g.key == s.list.key) keys.push_back(g.key);
    if (listsMixed(shuffle_)) std::ranges::stable_sort(keys, {}, [&](const std::string& x) { return mix(s.seed ^ 0x5bd1e995, x); });
    return keys;
}

// Moves to the next or previous list that has songs. False when there is none.
bool PlayOrder::moveList(State& s, int by, bool wrap, uint64_t seed) const {
    const auto keys = neighbors(s);
    const int n = int(keys.size());
    if (n == 0) return false;
    const auto found = std::ranges::find(keys, s.list.key);
    int at = found == keys.end() ? (by > 0 ? -1 : n) : int(found - keys.begin());
    for (int tries = 0; tries < n; ++tries) {
        at += by;
        if (at < 0 || at >= n) {
            if (!wrap) return false;
            at = (at + n) % n;
        }
        State t = s;
        t.list.key = keys[size_t(at)];
        t.list.search.clear();
        if (t.list.kind == Kind::FolderTree) t.list.kind = Kind::Folder;
        t.seed = seed;
        fill(t, 0);
        t.at = 0;
        while (t.at < int(t.order.size()) && tooShort(t.order[size_t(t.at)])) ++t.at;
        if (t.at < int(t.order.size())) {
            t.seed = s.seed;  // the order of the lists stays; only the songs were mixed anew
            s = std::move(t);
            return true;
        }
    }
    return false;
}

bool PlayOrder::enterQueue(State& s, const std::vector<int64_t>& q) const {
    s.waiting = 0;
    for (size_t i = 0; i < q.size(); ++i)
        if (!tooShort(q[i])) {
            s.queueAt = int(i);
            s.queueSong = q[i];
            return true;
        }
    return false;
}

// One step forward. False = nothing more to play.
bool PlayOrder::step(State& s, bool byItself) const {
    if (byItself && repeat_ == Repeat::Song && pick(s, false)) return true;
    if (byItself && repeat_ == Repeat::SongThenStop) return false;
    const auto q = lib_.items(Library::kQueueId);
    if (s.queueAt >= 0) {
        // The song may have been moved or taken out while it played.
        int at = s.queueAt;
        if (at >= int(q.size()) || q[size_t(at)] != s.queueSong) {
            const auto i = std::ranges::find(q, s.queueSong);
            at = i == q.end() ? at - 1 : int(i - q.begin());
        }
        for (++at; at < int(q.size()); ++at)
            if (!tooShort(q[size_t(at)])) {
                s.queueAt = at;
                s.queueSong = q[size_t(at)];
                return true;
            }
        if (repeatQueue_ && enterQueue(s, q)) return true;
        s.queueAt = -1;  // back to the list, one song after the one it was left at
        s.queueSong = 0;
    } else if (s.waiting == 1 && enterQueue(s, q)) return true;
    if (s.order.empty()) return false;
    for (int i = s.at + 1; i < int(s.order.size()); ++i)
        if (!tooShort(s.order[size_t(i)])) {
            s.at = i;
            return true;
        }
    if (s.waiting == 2 && enterQueue(s, q)) return true;
    const auto again = [&] {
        for (int i = 0; i < int(s.order.size()); ++i)
            if (!tooShort(s.order[size_t(i)])) {
                s.at = i;
                return true;
            }
        s.at = 0;
        return true;
    };
    if (s.list.one() && byItself && repeat_ != Repeat::List) return false;  // one file opened by hand: no list comes after it
    switch (repeat_) {
        case Repeat::ListThenStop: return byItself ? false : again();
        case Repeat::Song:  // the Next button
        case Repeat::SongThenStop:
        case Repeat::List:
            if (songsMixed(shuffle_)) {
                const int64_t last = s.order[size_t(s.at)];
                s.seed = mix(s.seed, uint64_t(1));
                fill(s, 0);
                if (s.order.size() > 1 && s.order[0] == last) std::swap(s.order[0], s.order[1]);
            }
            return again();
        case Repeat::AllThenStop:
            if (moveList(s, 1, false, mix(s.seed, uint64_t(2)))) return true;
            return byItself ? false : again();
        case Repeat::Advance:
            if (moveList(s, 1, true, mix(s.seed, uint64_t(3)))) return true;
            return again();
    }
    return false;
}

std::optional<Pick> PlayOrder::peek(int steps) const {
    std::lock_guard l(m_);
    State s = s_;
    bool natural = false;
    for (int i = 0; i < steps; ++i) {
        const State was = s;
        if (!step(s, true)) return {};
        natural = repeat_ != Repeat::Song && s.list == was.list && s.queueAt < 0 && was.queueAt < 0 && s.at == was.at + 1;
    }
    return pick(s, natural);
}
std::optional<Pick> PlayOrder::advance() {
    std::lock_guard l(m_);
    const auto p = peek();
    const bool wasQueue = s_.queueAt >= 0;
    step(s_, true);  // also leaves a finished queue when nothing comes after it
    if (wasQueue && s_.queueAt < 0) lib_.setItems(Library::kQueueId, {});  // played through: empty again
    return p;
}
std::optional<Pick> PlayOrder::next() {
    std::lock_guard l(m_);
    const bool wasQueue = s_.queueAt >= 0;
    State t = s_;
    if (!step(t, false)) return {};
    s_ = std::move(t);
    if (wasQueue && s_.queueAt < 0) lib_.setItems(Library::kQueueId, {});
    return pick(s_, false);
}
std::optional<Pick> PlayOrder::previous() {
    std::lock_guard l(m_);
    if (s_.queueAt > 0) {
        const auto q = lib_.items(Library::kQueueId);
        if (q.empty()) return {};
        s_.queueAt = std::min(s_.queueAt, int(q.size())) - 1;
        s_.queueSong = q[size_t(s_.queueAt)];
        return pick(s_, false);
    }
    if (s_.queueAt == 0 || s_.order.empty()) return pick(s_, false);
    for (int i = s_.at - 1; i >= 0; --i)
        if (!tooShort(s_.order[size_t(i)])) {
            s_.at = i;
            return pick(s_, false);
        }
    if (repeat_ == Repeat::Advance && moveList(s_, -1, true, mix(s_.seed, uint64_t(4)))) s_.at = int(s_.order.size()) - 1;
    else if (repeat_ != Repeat::AllThenStop && repeat_ != Repeat::ListThenStop) s_.at = int(s_.order.size()) - 1;
    return pick(s_, false);
}
std::optional<Pick> PlayOrder::nextList(uint64_t seed) {
    std::lock_guard l(m_);
    s_.queueAt = -1;
    if (!moveList(s_, 1, true, seed)) return next();
    return pick(s_, false);
}
std::optional<Pick> PlayOrder::previousList(uint64_t seed) {
    std::lock_guard l(m_);
    s_.queueAt = -1;
    if (!moveList(s_, -1, true, seed)) return previous();
    return pick(s_, false);
}

void PlayOrder::setRepeat(Repeat r) { std::lock_guard l(m_); repeat_ = r; }
void PlayOrder::setShuffle(Shuffle sh, uint64_t seed) {
    std::lock_guard l(m_);
    if (sh == shuffle_) return;
    const bool changed = songsMixed(sh) != songsMixed(shuffle_) || (sh == Shuffle::Everything) != (shuffle_ == Shuffle::Everything);
    const int64_t now = s_.at >= 0 && s_.at < int(s_.order.size()) ? s_.order[size_t(s_.at)] : 0;
    shuffle_ = sh;
    s_.seed = seed;
    if (changed && !s_.order.empty()) fill(s_, now);
}
void PlayOrder::skipShorterThan(int64_t ms) { std::lock_guard l(m_); shortest_ = ms; }
void PlayOrder::favorUnheard(double k) { std::lock_guard l(m_); unheard_ = std::clamp(k, 0.0, 4.0); }  // from the next mix on
void PlayOrder::listsChanged() {
    std::lock_guard l(m_);
    if (s_.at < 0) return;
    const std::vector<int64_t> old = s_.order;
    const int at = s_.at;
    const int64_t now = at < int(old.size()) ? old[size_t(at)] : 0;
    std::vector<int64_t> fresh = lib_.songIds(shuffle_ == Shuffle::Everything && !s_.list.one() ? ListRef{} : s_.list);
    if (songsMixed(shuffle_)) {
        // Songs already placed keep their place; new ones go somewhere after the one playing.
        std::vector<int64_t> have = fresh, keep;
        std::ranges::sort(have);
        for (const int64_t id : old)
            if (std::ranges::binary_search(have, id)) keep.push_back(id);
        std::vector<int64_t> placed = keep;
        std::ranges::sort(placed);
        const auto here = std::ranges::find(keep, now);
        const size_t from = here == keep.end() ? std::min(size_t(at), keep.size()) : size_t(here - keep.begin()) + 1;
        for (const int64_t id : fresh)
            if (!std::ranges::binary_search(placed, id)) keep.insert(keep.begin() + long(from + mix(s_.seed, uint64_t(id)) % (keep.size() - from + 1)), id);
        fresh = std::move(keep);
    }
    s_.order = std::move(fresh);
    if (const auto i = std::ranges::find(s_.order, now); i != s_.order.end()) s_.at = int(i - s_.order.begin());
    else s_.at = std::max(s_.order.empty() ? -1 : 0, std::min(at, int(s_.order.size())) - 1);  // the song after it plays next
}
Repeat PlayOrder::repeat() const { std::lock_guard l(m_); return repeat_; }
Shuffle PlayOrder::shuffle() const { std::lock_guard l(m_); return shuffle_; }
ListRef PlayOrder::list() const { std::lock_guard l(m_); return s_.list; }
int PlayOrder::place() const { std::lock_guard l(m_); return s_.queueAt >= 0 ? s_.queueAt : s_.at; }
int PlayOrder::count() const {
    std::lock_guard l(m_);
    return s_.queueAt >= 0 ? int(lib_.items(Library::kQueueId).size()) : int(s_.order.size());
}

std::string PlayOrder::save() const {
    std::lock_guard l(m_);
    std::ostringstream o;
    o << "2 " << int(repeat_) << ' ' << int(shuffle_) << ' ' << s_.at << ' ' << s_.queueAt << ' ' << s_.queueSong << ' ' << s_.waiting << ' ' << s_.seed << ' ' << s_.order.size();
    for (const int64_t id : s_.order) o << ' ' << id;
    o << '\n' << s_.list.text();
    return o.str();
}
bool PlayOrder::load(const std::string& text) {
    const size_t nl = text.find('\n');
    if (nl == std::string::npos) return false;
    std::istringstream in(text.substr(0, nl));
    int version = 0, r = 0, sh = 0;
    size_t n = 0;
    State s;
    if (!(in >> version >> r >> sh >> s.at >> s.queueAt >> s.queueSong >> s.waiting >> s.seed >> n) || version != 2 || r < 0 || r > 5 || sh < 0 || sh > 4 || n > 10'000'000) return false;
    for (int64_t id; n && in >> id; --n) s.order.push_back(id);
    const auto list = ListRef::parse(text.substr(nl + 1));
    if (n || !list || s.at < -1 || s.at >= int(s.order.size())) return false;
    s.list = *list;
    std::lock_guard l(m_);
    repeat_ = Repeat(r);
    shuffle_ = Shuffle(sh);
    s_ = std::move(s);
    listsChanged();
    return true;
}

}  // namespace hem::library
