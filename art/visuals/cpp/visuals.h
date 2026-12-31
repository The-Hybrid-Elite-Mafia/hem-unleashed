// HEM Unleashed visuals. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Everything the visuals need besides a window: hearing the song, picking what plays next, and drawing with OpenGL ES 3.0.
// Nothing here belongs on the audio thread. Painter wants one thread with the GL context; Ear and Show have no locks of their own.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace hem::visuals {

struct Mix {  // the eleven numbers of one version. show.json leaves the last two out when they are 1
    float hue = 0, spread = 0, drift = 0, mirror = 0, twist = 0, spin = 0, zoom = 1, speed = 1, punch = 1, shake = 1, shine = 1;
};

struct Heard {  // all 0 to 1
    float bass = 0, mid = 0, treble = 0, level = 0, beat = 0;
    float hit = 0;  // a drum, a guitar or a voice coming in, not the bass. Jumps up, fades in about a fifth of a second
    // The groove, smoothed so nothing jumps: how far it has spun (keeps growing), the swirl (-1 to 1), the bass pulse and the voice (0 to 1)
    std::array<float, 4> move{};
    float rush = 0;  // how much faster than normal a look's own clock should run now. A little below 0 when the music is soft
    std::array<std::uint8_t, 1024> picture{};  // 512 pitches, low on the left, then 512 steps of the wave, 128 = silence
};

class Ear {
public:
    static constexpr int kWindow = 2048;
    Ear();
    // The newest `count` samples (left plus right, halved) that are coming out of the speaker now, oldest first, at `rate`.
    // Fewer than kWindow is fine (a phone's own analyzer gives 1024). dt = seconds since the last call.
    const Heard& step(const float* mono, int count, double rate, double dt);
    const Heard& silence(double dt = 1 / 60.);  // nothing playing: the visuals keep moving slowly by themselves. Call it for every picture
    void reset();

private:
    std::vector<double> window_, re_, im_, cos_, sin_, smooth_;
    std::vector<std::uint32_t> swap_;
    Heard out_;
    double last_ = 0, average_ = .01, since_ = 1;
    const Heard& glide(bool live, double dt);
    struct Hand { double first = 0, second = 0; void go(double to, double up, double down, double ms); double value() const { return second; } } bass_, voice_, push_;
    double usualMid_ = 0, turn_ = 0, way_ = 0;
    std::array<double, 20> slow_{};  // the middle of the music in 20 slices, as loud as they were a moment ago
    double usual_ = 1, loudest_ = -60;
};

struct Item {
    std::string look;
    int number = 1;
    Mix mix;
    std::string id() const { return look + "-" + std::to_string(number); }  // save likes by this. It never changes
};

// What plays next. Not rated = stays in. Liked = saved. Nope = out. Nothing repeats until the rest had a turn.
class Show {
public:
    Show(std::vector<Item> all, std::set<std::string> photoLooks, std::uint64_t seed);
    void setPhoto(bool there);  // the photo looks only play when there is a picture
    void setOnlyLiked(bool on);  // with no likes yet it plays everything
    void setVotes(std::set<std::string> liked, std::set<std::string> out);
    const std::set<std::string>& liked() const { return liked_; }
    const std::set<std::string>& out() const { return out_; }
    void like(const std::string& id);
    void nope(const std::string& id);
    void bringBack();  // everything that was kicked out
    int count() const;
    const Item* peek();  // so its shader can be started ahead of time. Null when everything was kicked out
    const Item* next();

private:
    bool plays(const Item& i) const;
    void deal();
    std::vector<Item> all_;
    std::set<std::string> photoLooks_, liked_, out_;
    std::vector<int> queue_;
    Item now_;
    bool photo_ = false, onlyLiked_ = false;
    std::mt19937_64 random_;
};

class Painter {
public:
    ~Painter();
    // Call with the GL context current. After the context is lost: make a new Painter.
    void warm(const std::string& look, const std::string& shader);  // starts it, does not wait
    bool ready(const std::string& look);                            // true once switching to it will not stall (always true when the phone cannot tell)
    std::string use(const std::string& look);                       // empty = fine, else why not. Melts from the old look over 0.6 s
    void photo(const std::uint8_t* rgba, int width, int height);    // top row first, colors already multiplied by alpha
    void screen(int width, int height);                             // the size of the view in pixels
    void draw(const Heard& h, const Mix& mix, double dt);           // draws the next picture and puts it on the bound framebuffer
    float scale() const { return scale_; }                          // part of the full size it draws at, so a slow phone stays smooth
    void setScale(float s);                                         // for tests, and to start gently
    void setSelfScaling(bool on) { selfScaling_ = on; }
    // A finished shader can be kept on disk, so the next start of the app does not have to build it again.
    bool save(const std::string& look, std::vector<std::uint8_t>& to) const;
    bool restore(const std::string& look, const std::vector<std::uint8_t>& from);

private:
    struct Program { unsigned id = 0, shader = 0; bool done = false; std::map<std::string, int> at; };
    void start();
    void sizes();
    void clear();
    unsigned build(unsigned kind, const char* text);
    std::string finish(Program& p);
    std::map<std::string, Program> programs_;
    std::map<std::string, float> scales_;
    std::string now_;
    unsigned vertex_ = 0, array_ = 0, audio_ = 0, photo_ = 0, copy_ = 0;
    int copyFromAt_ = 0, copyWasAt_ = 0, copyFadeAt_ = 0;
    unsigned picture_[3] = {}, buffer_[3] = {};  // two take turns, the third holds the look that is melting away
    int front_ = 0, width_ = 0, height_ = 0, viewW_ = 0, viewH_ = 0, frames_ = 0;
    float scale_ = .6f, fade_ = 0;
    double time_ = 0, spent_ = 0;
    bool selfScaling_ = true, canAsk_ = false, clear_ = true;
};

}  // namespace hem::visuals
