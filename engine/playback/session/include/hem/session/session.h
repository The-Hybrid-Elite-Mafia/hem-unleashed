// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// One running player: the library, the play order, the sound engine and the equalizer joined together.
// The phone app and the PC app are both a thin layer on top of this. Any normal thread may call it.
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "hem/dsp/headphones.h"
#include "hem/dsp/meters.h"
#include "hem/dsp/presets.h"
#include "hem/library/play_order.h"
#include "hem/playback/analysis.h"
#include "hem/playback/player.h"
#include "options.h"

namespace hem::session {

using library::ListRef;
using library::Repeat;
using library::Shuffle;

// What the system has to supply. Everything may be left empty on a PC.
struct Host {
    std::function<playback::Result<playback::SourcePtr>(const std::string& uri)> open;  // for addresses that are not plain files
    playback::WebOpener web;
    std::function<std::unique_ptr<playback::Output>(playback::Driver)> makeOutput;
    std::function<int64_t()> now;                                                        // seconds since 1970
};

// Something the screens may want to redraw or say.
enum class Event {
    Song,     // another song is heard
    State,    // playing, paused, stopped
    Lists,    // library, queue, playlists, repeat or shuffle changed
    Sound,    // equalizer or presets changed
    Problem,  // the text says what went wrong
};

struct Now {
    int64_t song = 0;       // 0 = nothing
    playback::Status sound;
    ListRef list;
    int place = 0, count = 0;
    bool queue = false;     // this song came from the queue
    Repeat repeat = Repeat::Advance;
    Shuffle shuffle = Shuffle::Off;
    int sleepSec = -1;      // -1 = no sleep timer
    bool sleepAfterSong = false;
    std::string format() const;  // "FLAC, 96 kHz, 24 bit"
};

// One number for every equalizer control, so both apps share the same names, ranges and saving.
enum class Knob {
    Power, EqOn, Parametric, Preamp, ToneOn, Bass, BassFreq, BassWidth, Treble, TrebleFreq, TrebleWidth,
    CompOn, CompThreshold, CompRatio, CompAttack, CompRelease, CompFreq, CompGain, CompKnee,
    Balance, Expand, Mono, ReverbOn, Damp, Filter, Fade, PreDelay, PreDelayMix, Size, Mix, Limiter,
    SliderOverlap, BandOverlap, SmoothEq, SmoothTone, Accurate, Block, HiResBlock, Sliders,
    SliderFreq, SliderGain,                                                      // `at` = which slider
    BandType, BandSide, BandOn, BandFreq, BandGain, BandWidth,                   // `at` = which band
};
constexpr int kKnobs = int(Knob::BandWidth) + 1;

class Session {
public:
    static playback::Result<std::unique_ptr<Session>> open(const std::string& utf8DatabasePath, Host = {});
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    void setListener(std::function<void(Event, const std::string&)>);

    library::Library& library();
    playback::Player& player();

    // ---- playing
    bool playList(const ListRef&, int64_t song = 0);  // song 0 = the first, or any when shuffling. False = empty list
    // A file opened by hand from somewhere else: plays whatever its length, alone, and does not enter the lists.
    bool playFile(library::FileTree&, const std::string& uri, const std::string& name);
    bool playQueue(int place = 0);
    void playPause();
    void play();
    void pause();
    void stop();
    void next();
    void previous();
    void nextList();
    void previousList();
    void seek(int64_t ms);
    void skip(int64_t ms);  // forward or back from here
    void setRepeat(Repeat);
    void setShuffle(Shuffle);
    void sleep(int seconds, bool finishSong);  // 0 = off
    void addToPlaylist(int64_t playlist, std::vector<int64_t> songs);  // where, and whether twice, is in the settings
    void enqueue(std::vector<int64_t> songs, bool playNext);  // the settings decide when the queue starts
    // Call after changing lists through library(): the play order reads them again.
    void listsChanged();
    playback::Result<library::ScanReport> scan(library::FileTree&, bool everything, const std::atomic<bool>* cancel,
                                               const std::function<void(const library::ScanProgress&)>& progress);
    Now now() const;
    // Brings a backup back and uses it at once. Returns the parts that were in it.
    playback::Result<unsigned> restore(const std::string& utf8Path, unsigned parts);
    void save();     // everything needed to carry on after a restart. Also done by itself while playing
    // 400 loudness values for the seek bar. Takes seconds the first time, then remembered. Not on the screen thread.
    std::vector<float> shape(int64_t song, const std::atomic<bool>* cancel = nullptr);

    // Measures a whole song. Takes seconds. Not on the screen thread.
    playback::Result<playback::Analysis> analyze(int64_t song, const std::atomic<bool>* cancel, const std::function<void(double)>& progress);
    // How much of the song survives on its way out, from 100 down, with every reason; and how hard the engine works.
    struct Score {
        struct Reason { int points; std::string why; };
        int quality = 100, work = 0;
        std::vector<Reason> lost, busy;
    };
    Score score() const;

    // ---- settings
    std::string option(const std::string& id) const;
    bool setOption(const std::string& id, const std::string& value);  // false = no such setting

    // ---- sound
    dsp::Settings sound() const;
    void setSound(const dsp::Settings&);
    double knob(Knob, int at = 0) const;
    void turn(Knob, double value, int at = 0);
    int addBand();              // -1 = no more room
    void removeBand(int);
    /// The lowest and the highest slider in Hz, the others evenly by pitch between them. The shape is kept. False: not 10 to 24000, or under two octaves apart.
    bool spreadSliders(double low, double high);
    std::vector<dsp::Preset> presets() const;  // built-in ones first
    int builtIns() const;
    std::string preset() const;
    bool presetChanged() const;
    bool loadPreset(const std::string& name);
    bool savePreset(const std::string& name);  // false = that name is taken by a built-in one, or empty
    bool removePreset(const std::string& name);
    bool renamePreset(const std::string& from, const std::string& to);  // false = not the listener's, or the name is taken
    // The listener's presets as a text file, one or all (empty name).
    std::string exportPresets(const std::string& name = {}) const;
    // Reads such a file, or a headphone correction as text (then called `name`). Returns the names added.
    playback::Result<std::vector<std::string>> importPresets(const std::string& name, const std::string& text);

    // A preset can go with a song, with one device or with a kind of output. A song beats a device, a device beats
    // a kind. When a song's own preset is done, the sound from before it comes back.
    enum class With { Song, Device, Output };
    void assignPreset(With, const std::string& key, const std::string& preset);  // empty preset = none any more
    std::string assignedPreset(With, const std::string& key) const;              // Output: key is the kind's number
    void setDevice(const std::string& id, dsp::OutputKind);                      // the app says where the sound goes

    // Headphone corrections, from the packed file that comes with the apps.
    struct Headphone {
        int index = 0;
        std::string name, source, rig;
    };
    int loadHeadphones(std::span<const uint8_t> file);  // how many models, 0 = not a good file
    std::vector<Headphone> searchHeadphones(const std::string& words) const;
    std::vector<Headphone> suggestHeadphones(const std::string& deviceName) const;
    std::string useHeadphone(int index, bool sliders, bool load = true);  // becomes one of the listener's presets. Its name, or empty

    std::vector<dsp::ReverbPreset> reverbs() const;
    bool loadReverb(const std::string& name);

    // The curve of everything that is on, evenly spread by pitch from 20 Hz to 20 kHz.
    std::vector<float> curve(int points) const;
    /// The curve a preset would give, without loading it. Empty: no such preset.
    std::vector<float> presetCurve(const std::string& name, int points) const;
    struct Meters {
        dsp::MeterReading level;
        std::vector<float> bars;  // dB, spread like the curve. Empty when nothing plays
    };
    Meters meters(int bars);  // from one screen thread

private:
    struct Impl;
    explicit Session(std::unique_ptr<Impl>);
    std::unique_ptr<Impl> p_;
};

}  // namespace hem::session
