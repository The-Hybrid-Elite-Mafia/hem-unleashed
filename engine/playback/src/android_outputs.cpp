// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Android sound: AAudio and OpenSL ES.
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <SLES/OpenSLES_AndroidConfiguration.h>
#include <aaudio/AAudio.h>
#include <time.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <string>

#include "outputs.h"

namespace hem::playback {
namespace {

std::atomic<int> wantedSession{0}, openSession{0};

class AAudioOut : public Output {
public:
    ~AAudioOut() override { close(); }
    Result<OutputInfo> open(const OutputRequest& q) override {
        close();
        if (isDsd(q.format) && q.format != SampleFormat::DoP) return fail("Raw DSD does not go through this output");
        dop_ = q.format == SampleFormat::DoP;
        // 24 and 32 bit whole numbers came with Android 12; older phones get float.
        const bool modern = android_get_device_api_level() >= 31;
        std::vector<std::pair<aaudio_format_t, SampleFormat>> tries;
        if (dop_) {
            if (!modern) return fail("DSD over PCM needs Android 12 or newer");
            tries = {{AAUDIO_FORMAT_PCM_I32, SampleFormat::DoP}};
        } else {
            if (q.format == SampleFormat::S16) tries.push_back({AAUDIO_FORMAT_PCM_I16, SampleFormat::S16});
            if (modern && (q.format == SampleFormat::S32 || q.format == SampleFormat::S24in32)) tries.push_back({AAUDIO_FORMAT_PCM_I32, q.format});
            if (modern && q.format == SampleFormat::S24) tries.push_back({AAUDIO_FORMAT_PCM_I24_PACKED, SampleFormat::S24});
            tries.push_back({AAUDIO_FORMAT_PCM_FLOAT, SampleFormat::F32});
            tries.push_back({AAUDIO_FORMAT_PCM_I16, SampleFormat::S16});
        }
        std::string why = "The phone refused this sound setup";
        for (auto [af, sf] : tries)
            for (bool exclusive : {true, false}) {
                AAudioStreamBuilder* b = nullptr;
                if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return fail("AAudio is not available");
                AAudioStreamBuilder_setDirection(b, AAUDIO_DIRECTION_OUTPUT);
                AAudioStreamBuilder_setFormat(b, af);
                AAudioStreamBuilder_setChannelCount(b, 2);
                if (q.sampleRate) AAudioStreamBuilder_setSampleRate(b, dop_ ? q.sampleRate / 16 : q.sampleRate);
                if (!q.deviceId.empty()) AAudioStreamBuilder_setDeviceId(b, std::atoi(q.deviceId.c_str()));
                AAudioStreamBuilder_setSharingMode(b, exclusive ? AAUDIO_SHARING_MODE_EXCLUSIVE : AAUDIO_SHARING_MODE_SHARED);
                // Music with the screen off: big sleepy buffers save the battery.
                AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_POWER_SAVING);
                if (__builtin_available(android 28, *)) {
                    AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_MEDIA);
                    AAudioStreamBuilder_setContentType(b, AAUDIO_CONTENT_TYPE_MUSIC);
                    if (const int id = wantedSession; id > 0 && !dop_ && !q.fixedLevel) AAudioStreamBuilder_setSessionId(b, id);
                }
                const int rate = q.sampleRate ? (dop_ ? q.sampleRate / 16 : q.sampleRate) : 48000;
                if (q.bufferMs > 0) AAudioStreamBuilder_setBufferCapacityInFrames(b, int(int64_t(rate) * q.bufferMs * std::max(2, q.bufferCount) / 1000));
                AAudioStreamBuilder_setDataCallback(b, &AAudioOut::onData, this);
                AAudioStreamBuilder_setErrorCallback(b, &AAudioOut::onError, this);
                const auto e = AAudioStreamBuilder_openStream(b, &s_);
                AAudioStreamBuilder_delete(b);
                if (e != AAUDIO_OK) {
                    s_ = nullptr;
                    why = std::string("The phone refused this sound setup: ") + AAudio_convertResultToText(e);
                    continue;
                }
                const int got = AAudioStream_getSampleRate(s_);
                if (AAudioStream_getFormat(s_) != af || (q.exactRate && got != rate)) {
                    close();
                    continue;
                }
                if (q.bufferMs > 0) AAudioStream_setBufferSizeInFrames(s_, int(int64_t(got) * q.bufferMs * std::max(1, q.bufferCount) / 1000));
                rate_ = got;
                if (__builtin_available(android 28, *)) openSession = std::max(0, int(AAudioStream_getSessionId(s_)));
                OutputInfo i;
                i.driver = Driver::AAudio;
                i.deviceId = std::to_string(AAudioStream_getDeviceId(s_));
                i.sampleRate = dop_ ? got * 16 : got;
                i.format = sf;
                i.bufferFrames = AAudioStream_getFramesPerBurst(s_);
                i.buffers = std::max(1, AAudioStream_getBufferSizeInFrames(s_) / std::max(1, i.bufferFrames));
                i.maxRenderFrames = std::max(AAudioStream_getBufferCapacityInFrames(s_), i.bufferFrames);
                i.exclusive = AAudioStream_getSharingMode(s_) == AAUDIO_SHARING_MODE_EXCLUSIVE;
                i.lowLatency = AAudioStream_getPerformanceMode(s_) == AAUDIO_PERFORMANCE_MODE_LOW_LATENCY;
                return i;
            }
        return fail(why);
    }
    bool start(RenderFn fn, void* user) override {
        if (!s_) return false;
        fn_ = fn;
        user_ = user;
        gate_ = true;
        if (AAudioStream_requestStart(s_) != AAUDIO_OK) {
            gate_ = false;
            return false;
        }
        return true;
    }
    void stop() override {
        if (!s_ || !gate_) return;
        gate_ = false;
        if (!lost_) {
            AAudioStream_requestStop(s_);
            aaudio_stream_state_t now = AAUDIO_STREAM_STATE_STOPPING;
            for (int i = 0; i < 10 && now != AAUDIO_STREAM_STATE_STOPPED && now != AAUDIO_STREAM_STATE_DISCONNECTED; ++i)
                if (AAudioStream_waitForStateChange(s_, now, &now, 100000000) != AAUDIO_OK && i > 5) break;
        }
        while (inside_.load()) {
            timespec t{0, 1000000};
            nanosleep(&t, nullptr);
        }
    }
    void close() override {
        stop();
        if (s_) {
            AAudioStream_close(s_);
            openSession = 0;
        }
        s_ = nullptr;
        lost_ = false;
    }
    double latencySec() const override {
        int64_t frame = 0, when = 0;
        if (s_ && AAudioStream_getTimestamp(s_, CLOCK_MONOTONIC, &frame, &when) == AAUDIO_OK) {
            timespec t{};
            clock_gettime(CLOCK_MONOTONIC, &t);
            const double now = double(t.tv_sec) + t.tv_nsec * 1e-9;
            const double heard = double(frame) + (now - double(when) * 1e-9) * rate_;
            const double d = (double(AAudioStream_getFramesWritten(s_)) - heard) / rate_;
            if (d >= 0 && d < 5) return d;
        }
        return s_ ? double(AAudioStream_getBufferSizeInFrames(s_)) / rate_ : 0;
    }

private:
    static aaudio_data_callback_result_t onData(AAudioStream*, void* me, void* data, int32_t n) {
        auto& o = *static_cast<AAudioOut*>(me);
        o.inside_.fetch_add(1);
        const bool go = o.gate_;
        if (go) o.fn_(o.user_, data, n);
        o.inside_.fetch_sub(1);
        return go ? AAUDIO_CALLBACK_RESULT_CONTINUE : AAUDIO_CALLBACK_RESULT_STOP;
    }
    static void onError(AAudioStream*, void* me, aaudio_result_t) { static_cast<AAudioOut*>(me)->lost_ = true; }

    AAudioStream* s_ = nullptr;
    RenderFn fn_ = nullptr;
    void* user_ = nullptr;
    int rate_ = 48000;
    bool dop_ = false;
    std::atomic<bool> gate_{false};
    std::atomic<int> inside_{0};
};

class OpenSlOut : public Output {
public:
    ~OpenSlOut() override { close(); }
    Result<OutputInfo> open(const OutputRequest& q) override {
        close();
        if (isDsd(q.format)) return fail("DSD does not go through OpenSL ES");
        const int rate = q.sampleRate ? q.sampleRate : 48000;
        const bool wide = q.format != SampleFormat::S16;
        const int block = std::max(64, rate * (q.bufferMs > 0 ? q.bufferMs : 20) / 1000);
        const int count = std::clamp(q.bufferCount, 2, 8);
        SLEngineItf en = nullptr;
        if (slCreateEngine(&eng_, 0, nullptr, 0, nullptr, nullptr) != SL_RESULT_SUCCESS || (*eng_)->Realize(eng_, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
            (*eng_)->GetInterface(eng_, SL_IID_ENGINE, &en) != SL_RESULT_SUCCESS || (*en)->CreateOutputMix(en, &mix_, 0, nullptr, nullptr) != SL_RESULT_SUCCESS ||
            (*mix_)->Realize(mix_, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS) {
            close();
            return fail("OpenSL ES is not available");
        }
        SLDataLocator_AndroidSimpleBufferQueue from{SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, SLuint32(count)};
        SLAndroidDataFormat_PCM_EX pcm{};
        pcm.formatType = SL_ANDROID_DATAFORMAT_PCM_EX;
        pcm.numChannels = 2;
        pcm.sampleRate = SLuint32(rate) * 1000;
        pcm.bitsPerSample = pcm.containerSize = wide ? 32 : 16;
        pcm.channelMask = SL_SPEAKER_FRONT_LEFT | SL_SPEAKER_FRONT_RIGHT;
        pcm.endianness = SL_BYTEORDER_LITTLEENDIAN;
        pcm.representation = wide ? SL_ANDROID_PCM_REPRESENTATION_FLOAT : SL_ANDROID_PCM_REPRESENTATION_SIGNED_INT;
        SLDataSource src{&from, &pcm};
        SLDataLocator_OutputMix to{SL_DATALOCATOR_OUTPUTMIX, mix_};
        SLDataSink sink{&to, nullptr};
        const SLInterfaceID ids[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE, SL_IID_ANDROIDCONFIGURATION};
        const SLboolean need[] = {SL_BOOLEAN_TRUE, SL_BOOLEAN_FALSE};
        SLAndroidConfigurationItf cfg = nullptr;
        bool ok = (*en)->CreateAudioPlayer(en, &pl_, &src, &sink, 2, ids, need) == SL_RESULT_SUCCESS;
        if (ok && (*pl_)->GetInterface(pl_, SL_IID_ANDROIDCONFIGURATION, &cfg) == SL_RESULT_SUCCESS) {
            SLint32 stream = SL_ANDROID_STREAM_MEDIA;
            (*cfg)->SetConfiguration(cfg, SL_ANDROID_KEY_STREAM_TYPE, &stream, sizeof stream);
            SLuint32 mode = SL_ANDROID_PERFORMANCE_POWER_SAVING;
            (*cfg)->SetConfiguration(cfg, SL_ANDROID_KEY_PERFORMANCE_MODE, &mode, sizeof mode);
        }
        ok = ok && (*pl_)->Realize(pl_, SL_BOOLEAN_FALSE) == SL_RESULT_SUCCESS && (*pl_)->GetInterface(pl_, SL_IID_PLAY, &play_) == SL_RESULT_SUCCESS &&
             (*pl_)->GetInterface(pl_, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &bq_) == SL_RESULT_SUCCESS &&
             (*bq_)->RegisterCallback(bq_, &OpenSlOut::onDone, this) == SL_RESULT_SUCCESS;
        if (!ok) {
            close();
            return fail("The phone refused this sound setup in OpenSL ES");
        }
        OutputInfo i;
        i.driver = Driver::OpenSLES;
        i.sampleRate = rate_ = rate;
        i.format = wide ? SampleFormat::F32 : SampleFormat::S16;
        i.bufferFrames = i.maxRenderFrames = block_ = block;
        i.buffers = count;
        step_ = size_t(block) * (wide ? 8 : 4);
        mem_.assign(step_ * size_t(count), 0);
        return i;
    }
    bool start(RenderFn fn, void* user) override {
        if (!bq_) return false;
        fn_ = fn;
        user_ = user;
        next_ = 0;
        gate_ = true;
        for (size_t i = 0; i < mem_.size() / step_; ++i) push();
        if ((*play_)->SetPlayState(play_, SL_PLAYSTATE_PLAYING) == SL_RESULT_SUCCESS) return true;
        stop();
        return false;
    }
    void stop() override {
        if (!gate_) return;
        gate_ = false;
        (*play_)->SetPlayState(play_, SL_PLAYSTATE_STOPPED);
        while (inside_.load()) {
            timespec t{0, 1000000};
            nanosleep(&t, nullptr);
        }
        (*bq_)->Clear(bq_);
    }
    void close() override {
        if (bq_) stop();
        for (auto* o : {&pl_, &mix_, &eng_}) {
            if (*o) (**o)->Destroy(*o);
            *o = nullptr;
        }
        bq_ = nullptr;
        play_ = nullptr;
    }
    // OpenSL ES does not tell the phone's own delay; this is only what sits in our buffers.
    double latencySec() const override { return step_ ? double(block_) * double(mem_.size() / step_) / rate_ : 0; }

private:
    void push() noexcept {
        auto* p = mem_.data() + next_ * step_;
        next_ = (next_ + 1) % (mem_.size() / step_);
        fn_(user_, p, block_);
        (*bq_)->Enqueue(bq_, p, SLuint32(step_));
    }
    static void onDone(SLAndroidSimpleBufferQueueItf, void* me) {
        auto& o = *static_cast<OpenSlOut*>(me);
        o.inside_.fetch_add(1);
        if (o.gate_) o.push();
        o.inside_.fetch_sub(1);
    }
    SLObjectItf eng_ = nullptr, mix_ = nullptr, pl_ = nullptr;
    SLPlayItf play_ = nullptr;
    SLAndroidSimpleBufferQueueItf bq_ = nullptr;
    RenderFn fn_ = nullptr;
    void* user_ = nullptr;
    int rate_ = 48000, block_ = 0;
    size_t step_ = 0, next_ = 0;
    std::vector<uint8_t> mem_;
    std::atomic<bool> gate_{false};
    std::atomic<int> inside_{0};
};
}  // namespace

void setPhoneSession(int id) { wantedSession = id; }
int phoneSession() { return openSession; }

std::unique_ptr<Output> makeAAudio() { return std::make_unique<AAudioOut>(); }
std::unique_ptr<Output> makeOpenSl() { return std::make_unique<OpenSlOut>(); }

}  // namespace hem::playback
