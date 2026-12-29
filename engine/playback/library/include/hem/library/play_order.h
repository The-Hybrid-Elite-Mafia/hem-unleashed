// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Decides what plays next: lists, repeat, shuffle and the temporary queue.
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "library.h"

namespace hem::library {

enum class Repeat : uint8_t {
    Advance,      // at the end go on to the next album, folder or playlist, round and round
    AllThenStop,  // the same, but stop after the last one
    ListThenStop, // stop at the end of this list
    List,         // this list again and again
    Song,         // this song again and again
    SongThenStop, // one song, then silence
};
enum class Shuffle : uint8_t {
    Off,
    Songs,          // songs mixed inside the list, lists in order
    Lists,          // songs in order, lists mixed
    SongsAndLists,  // both mixed
    Everything,     // the whole library mixed, whatever list was picked
};
enum class QueueStart : uint8_t { Now, AfterSong, AfterList };

struct Pick {
    int64_t song = 0;
    bool fromQueue = false, shuffled = false;
    bool followsPrevious = false;  // the natural next song of the same list, for gapless
    bool operator==(const Pick&) const = default;
};

class PlayOrder {
public:
    explicit PlayOrder(Library& lib) : lib_(lib) {}

    // Starts a list at a song (0 = its first, or a random one when shuffling). Nothing when the list is empty.
    std::optional<Pick> start(const ListRef&, int64_t song, uint64_t seed);
    std::optional<Pick> startQueue(int place = 0);  // plays the queue now; the list waits

    // Songs were added to the queue: when should it take over? Now = the caller uses startQueue().
    void queueAdded(QueueStart);
    void repeatQueue(bool);  // at its end the queue starts again, instead of emptying and going back to the list

    std::optional<Pick> current() const;
    // What follows by itself. Stays the same until advance() or a change; safe to ask as often as needed.
    std::optional<Pick> peek(int steps = 1) const;  // further ahead when asked, 0 = the current song
    std::optional<Pick> advance();                  // the song changed by itself: move on to what peek() said
    std::optional<Pick> next();                     // the Next button: also leaves a repeating song
    std::optional<Pick> previous();
    std::optional<Pick> nextList(uint64_t seed);
    std::optional<Pick> previousList(uint64_t seed);

    void setRepeat(Repeat);
    void setShuffle(Shuffle, uint64_t seed);
    void skipShorterThan(int64_t ms);
    void favorUnheard(double strength);             // 0 = a plain mix; 1 or more = songs heard less often come earlier
    void listsChanged();                            // songs were added, removed or reordered: read again, keep the place
    Repeat repeat() const;
    Shuffle shuffle() const;
    ListRef list() const;
    int place() const;                              // 0-based, in the play order
    int count() const;

    std::string save() const;                       // to carry on after a restart
    bool load(const std::string&);

private:
    struct State {
        ListRef list;
        std::vector<int64_t> order;
        int at = -1;
        uint64_t seed = 0;
        int queueAt = -1;  // 0 or more: playing the queue, `at` marks where the list was left
        int64_t queueSong = 0;
        int waiting = 0;  // 1 = queue comes after this song, 2 = after this list
    };
    std::optional<Pick> pick(const State&, bool natural) const;
    void fill(State&, int64_t first) const;
    bool step(State&, bool byItself) const;
    bool enterQueue(State&, const std::vector<int64_t>& queue) const;
    bool moveList(State&, int by, bool wrap, uint64_t seed) const;
    std::vector<std::string> neighbors(const State&) const;
    bool tooShort(int64_t song) const;

    Library& lib_;
    mutable std::recursive_mutex m_;
    State s_;
    Repeat repeat_ = Repeat::Advance;
    Shuffle shuffle_ = Shuffle::Off;
    int64_t shortest_ = 0;
    bool repeatQueue_ = false;
    double unheard_ = 0;
};

}  // namespace hem::library
