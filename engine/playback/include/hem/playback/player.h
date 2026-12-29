// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// The player engine: songs in, sound out. Gapless, crossfade, seek, tempo, ReplayGain,
// and changing devices while playing. All public calls are safe from any normal thread.
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "byte_source.h"
#include "decoder.h"
#include "output.h"
#include "resampler.h"
#include "tags.h"

namespace hem::playback {

struct Track {
    int64_t id = 0;                       // the app's own number for this song
    std::string location;                 // file path or web address
    std::function<Result<SourcePtr>()> open;  // set when the app opens it itself (phone documents)
    std::string nameHint;                 // file name, helps with odd formats
    double startSec = 0, endSec = -1;     // CUE tracks
    ReplayGainInfo gain;
    bool followsPrevious = false;         // next track of the same album or CUE sheet
    bool shuffled = false;                // picked by shuffle
    uint64_t mark = 0;                    // the app's own note, handed back in the events
};

enum class AutoFade { None, NonGapless, All, Shuffled };
enum class ManualFade { None, Short, Full };
enum class Preload { None, Normal, More };
enum class GainMode { Off, Apply, ApplyNoClip };
enum class GainSource { Album, Track };

struct FadeSettings {
    AutoFade autoAdvance = AutoFade::None;
    ManualFade manual = ManualFade::None;
    int crossfadeMs = 5000, shortMs = 400, playPauseMs = 400, seekMs = 100, silenceMs = 0;
    bool fadePlayPause = true, fadeSeek = true;
    Preload preload = Preload::Normal;
};
struct GainSettings {
    GainMode mode = GainMode::Off;
    GainSource source = GainSource::Album;
    double preampDb = 0, untaggedPreampDb = 0;
};
struct OutputSettings {
    Driver driver = Driver::Auto;
    std::string deviceId;
    int sampleRate = 0;                   // 0 = automatic
    SampleFormat format = SampleFormat::F32;
    int bufferMs = 0, bufferCount = 2;
    Dither dither = Dither::None;
    bool followTrackRate = false;         // device runs at each file's own rate
    bool precision64 = true;
    bool exactUsb = false;                // ask the system for its straight way to a USB device
    bool fullLevelOk = false;             // untouched sound may go to a USB DAC that has no volume of its own
    bool perfect = false;                 // untouched sound: no equalizer, gain, volume, fades or tempo
    bool dsdDirect = false;               // send DSD files to the device as DSD (format must be a DSD one)
    int remasterDsdRate = 0;              // above 0: everything becomes DSD at this rate
    void* window = nullptr;
};
struct PlayerSettings {
    FadeSettings fade;
    GainSettings gain;
    OutputSettings output;
    ResamplerOptions resampler;
    DecoderOptions decoder;               // tracker file options
    StreamOptions stream;
    int queueMs = 300;                    // sound kept ready for the audio thread
};

enum class PlayState { Stopped, Loading, Playing, Paused };
struct Status {
    PlayState state = PlayState::Stopped;
    int64_t trackId = 0;
    uint64_t trackSerial = 0;             // goes up each time a song starts
    double positionSec = 0, durationSec = -1;
    double latencySec = 0;                // engine to ear
    double tempo = 1, gainDb = 0;         // ReplayGain really applied
    int64_t underruns = 0;
    StreamInfo source;
    OutputInfo output;
    int engineRate = 0;
    bool resampling = false, untouched = false, dsdOut = false, remastering = false;
    std::string streamTitle, stationName;
    int streamBufferedBytes = 0;
};
struct PlayerEvents {  // called on the engine thread; keep them short
    std::function<void(const Track&)> trackStarted;             // heard now
    std::function<void(const Track&, double heardSec, bool finished)> trackLeft;
    std::function<void(const Track&, const std::string&)> trackFailed;
    std::function<void()> queueFinished;
    std::function<void(PlayState)> stateChanged;
    std::function<void(const std::string&)> outputFailed;       // device lost or refused; now paused
    std::function<void(const std::string&)> streamTitle;
};
// Called on the engine thread: what plays after this one? Empty = nothing.
using NextTrack = std::function<std::optional<Track>(const Track& current)>;

class Player {
public:
    // makeOut lets tests and the file renderer put their own output in place.
    explicit Player(PlayerSettings = {}, std::function<std::unique_ptr<Output>(Driver)> makeOut = {});
    ~Player();
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    void setEvents(PlayerEvents);
    void setNextTrack(NextTrack);
    void nextTrackChanged();                    // the list was edited: ask again
    void setProcessor(std::shared_ptr<Processor>);

    void play(Track, double fromSec = 0, bool startPlaying = true);
    void resume();
    void pause();
    void stop();
    void seek(double sec);
    void skip(double sec);                      // from the place being heard; less than 0 = back
    void setTempo(double);
    void setVolume(float linear);
    void rest();                          // paused: let go of the device until play. Waits until it is free
    void setDuck(float linear);
    void setSettings(PlayerSettings);           // reopens the device only when it has to
    PlayerSettings settings() const;

    Status status() const;
    // Finished stereo sound that is reaching the ear now (plus extraDelaySec). For visuals and meters.
    bool heard(float* leftRight, int frames, double extraDelaySec = 0) const;
    // For CaptureOutput: is this much sound ready, or has the music ended?
    bool readyFor(int deviceFrames) const;

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

// Song shape for the seek bar: `points` loudness values 0 to 1, by decoding the whole file.
// `cancel` may be set from another thread.
Result<std::vector<float>> songShape(Decoder&, int points, const std::atomic<bool>* cancel = nullptr);
// dB to apply, after clip prevention.
double replayGainDb(const ReplayGainInfo&, const GainSettings&);

}  // namespace hem::playback
