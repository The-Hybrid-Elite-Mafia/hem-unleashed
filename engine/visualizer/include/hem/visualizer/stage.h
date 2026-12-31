// HEM Unleashed visuals. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Runs the show by itself: what plays, for how long, votes, building shaders ahead of time and keeping them on disk.
// The window (Android, Windows) calls `frame` from its drawing thread. Everything marked "any thread" may come from the screens.
#pragma once
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

#include "hem/visualizer/visuals.h"

namespace hem::visuals {

struct Files {
    std::function<std::string(const std::string&)> read;  // "looks.json", "looks/wax.frag" ... from inside the app. Any thread
    std::string keep;                                     // a folder of our own for what is worth keeping. Empty = keep nothing
    std::string version;                                  // of the app: finished shaders of another version are not used
};
struct Look {
    std::string id, name;
    bool image = false;
    float start = .5f;
};
struct Rules {
    double seconds = 10;  // 0 = stay on this one
    bool onlyLiked = false, calm = false, hot = false;
    float shake = 1;  // 0 to 2: the groove (bass pulses, voices swirl, drums and guitar push the spin), on top of what each version has
    float shine = 1;  // 0 to 1: the 3D shine, on top of what each version has
};
struct Playing {
    std::string id, look, name;  // empty: nothing yet, or everything was kicked out
    bool liked = false, waiting = false;  // waiting: the next one is asked for and still being built
    int left = 0;                // how many can play
    long long pictures = 0;      // drawn so far
    float scale = 0;
    float shake = 0;             // of this version, with the rules counted in
    float shine = 0;             // the same for the 3D shine
    bool canShine = false;       // false: a slider for it does nothing on this one, so show it dead
    double perSecond = 0;
    std::vector<std::pair<std::string, std::string>> leftOut;  // look and why: they do not work on this device
};

class Stage {
public:
    Stage(Files, std::uint64_t seed);
    ~Stage();
    Stage(const Stage&) = delete;
    Stage& operator=(const Stage&) = delete;

    // ---- any thread
    void rules(const Rules&);
    void votes(const std::string& kept);  // what `votes()` gave. Empty = nobody voted yet
    std::string votes() const;
    void next();
    void vote(const std::string& id, int v);  // 1 like, 0 neither, -1 out for good (and on to the next, when it is the one playing)
    void bringBack(const std::string& id);    // empty = all
    void retry();                             // give the ones that did not work another chance
    bool start(const std::string& id);        // a look, or one version of it
    // Top row first, colors already multiplied by alpha. real = false: only something to fill the tunnel with, no photo looks.
    void picture(std::vector<std::uint8_t> rgba, int width, int height, bool real);
    Playing playing() const;
    std::vector<Look> looks() const { return looks_; }
    std::vector<std::pair<std::string, std::string>> liked() const, out() const;  // id and name
    std::string name(const std::string& id) const;
    bool hot() const { std::lock_guard g(m_); return rules_.hot; }
    bool busy() const;  // it needs pictures drawn even while the music is paused

    // ---- the drawing thread, with the GL context current
    // attach(true) makes a second, shared context current on the thread that calls it; attach(false) lets go. Empty = there is none.
    void begin(std::function<bool(bool)> attach);
    void end(bool lost);  // before the context goes, or after it was lost
    void rest();          // no pictures for a while: out of sight, or paused
    // Draws one picture into the framebuffer that is bound now. pace: the time between two pictures when all goes well.
    // False while the very first one is still being built: then there is nothing to put on the screen yet.
    bool frame(const Heard&, int width, int height, double dt, double pace);

private:
    struct Built { std::string look, text, why; std::vector<std::uint8_t> kept; unsigned program = 0; };
    void load();
    void want(const std::string& look);
    void collect();
    void change();
    void drop(const std::string& look, const std::string& why);  // with m_ held
    void work();
    void later(std::function<void()>);
    std::string path(const std::string& name) const;
    void keepTurns();
    void strikes(const std::string& look, bool worked);
    void fine(const std::string& look) { if (risky_.erase(look)) strikes(look, true); }
    void risk(const std::string& look) { if (risky_.insert(look).second) strikes(look, false); }

    const Files files_;
    std::vector<Look> looks_;
    std::map<std::string, Look> byId_;

    mutable std::mutex m_;  // guards everything down to the next gap
    std::unique_ptr<Show> show_;
    Rules rules_;
    Item now_, pick_;  // on the screen; asked for
    bool any_ = false, forward_ = false, picking_ = false, newPicture_ = false, again_ = false;
    std::vector<std::uint8_t> picture_;
    int pictureW_ = 0, pictureH_ = 0;
    long long pictures_ = 0;
    float scale_ = 0;
    double perSecond_ = 0, settle_ = 1;
    std::vector<std::pair<std::string, std::string>> leftOut_;
    std::vector<Built> built_;

    // only the drawing thread
    std::unique_ptr<Painter> painter_;
    std::function<bool(bool)> attach_;
    std::set<std::string> shiny_;  // looks seen so far that have the 3D shine in them. Under m_
    std::set<std::string> asked_, building_, risky_;  // risky: begun, and not yet known to be fine
    std::map<std::string, double> speeds_;  // pictures a second each look reached
    std::string stamp_;
    bool helper_ = false, on_ = false;
    double shown_ = 0, slowSince_ = 0;
    int drawn_ = 0;

    // the helper thread
    std::mutex workM_;
    std::condition_variable workCv_;
    std::deque<std::function<void()>> jobs_;
    bool quit_ = false;
    std::map<std::string, int> tries_;
    std::thread worker_;
};

}  // namespace hem::visuals
