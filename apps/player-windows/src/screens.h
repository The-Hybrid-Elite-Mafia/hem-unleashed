// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// The main window's screens. They draw a Model and report what was asked through Actions.
#pragma once
#include "ui.h"

namespace hem::ui {

struct Song {
    int64_t id = 0;
    std::string title, artist, album, type;
    double seconds = 0;
    ImagePtr art;
};
struct Band {
    std::string shape, channel = "L+R";
    double freq = 1000;
    float gain = 0, width = 1;
    Color color;
    bool on = true;
};
enum class Page { Playing, List, Eq, Settings, Help };
enum class Side { Queue, Lyrics, Info };

struct Model {
    // Left side: the first is Now playing, then the lists.
    std::vector<std::string> places;
    size_t place = 0;
    Page page = Page::Playing;
    std::vector<Song> list, queue;
    std::string listTitle;

    std::optional<Song> song;
    ImagePtr bigArt;
    bool playing = false;
    double position = 0;
    std::vector<float> shape;
    std::string format;
    bool shuffleOn = false, repeatOn = false;
    std::string shuffle = "Shuffle", repeat = "Repeat";
    int rate = 0;  // 1 like, -1 dislike
    float volume = .72f;

    Side side = Side::Queue;
    std::vector<std::pair<double, std::string>> lyrics;  // seconds (below 0: no time), words
    std::vector<std::pair<std::string, std::string>> info;

    bool eqOn = true, parametric = false, limiter = true, limiting = false, presetChanged = false;
    std::string preset;
    std::vector<double> sliderHz;
    std::vector<float> sliderDb;
    std::vector<Band> bands;
    float preamp = 0, bass = 0, treble = 0, stereo = 0, balance = 0;
    std::vector<float> curve, spectrum;  // evenly spread by pitch, 20 Hz to 20 kHz
    float meterL = -90, meterR = -90;    // dB
};

struct Actions {
    std::function<void(size_t)> place;
    std::function<void()> settings, help, eq, playPause, next, previous, nextGroup, previousGroup, shuffle, repeat, audioInfo;
    std::function<void(float)> seek, volume;
    std::function<void(int)> rate;
    std::function<void(Side)> side;
    std::function<void(const Song&)> play, songMenu;
    std::function<void(size_t)> playQueue;
    std::function<void()> shuffleAll, playAll, select, listOptions;
    std::function<void(bool)> eqOn, parametric;
    std::function<void()> presets, savePreset, limiter, addBand, resetEq;
    std::function<void(size_t, float)> slider;
    std::function<void(size_t, const Band&)> band;
    std::function<void(size_t)> bandShape, bandChannel, bandMenu;
    std::function<void(float)> preamp, bass, treble, stereo, balance;
};

void drawMain(Ui&, Model&, const Actions&, float w, float h);

}  // namespace hem::ui
