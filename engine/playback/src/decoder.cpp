// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/playback/decoder.h"

#include <libopenmpt/libopenmpt.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
}

namespace hem::playback {
namespace {

std::string why(int code) {
    char b[AV_ERROR_MAX_STRING_SIZE]{};
    av_strerror(code, b, sizeof b);
    return b;
}

// How loud each speaker of a surround file goes into left and right.
std::array<double, 2> mixFor(AVChannel c) {
    constexpr double h = 0.7071067811865476;
    switch (c) {
        case AV_CHAN_FRONT_LEFT:
        case AV_CHAN_STEREO_LEFT:
        case AV_CHAN_WIDE_LEFT: return {1, 0};
        case AV_CHAN_FRONT_RIGHT:
        case AV_CHAN_STEREO_RIGHT:
        case AV_CHAN_WIDE_RIGHT: return {0, 1};
        case AV_CHAN_FRONT_CENTER:
        case AV_CHAN_TOP_CENTER: return {h, h};
        case AV_CHAN_FRONT_LEFT_OF_CENTER: return {0.9, 0.4};
        case AV_CHAN_FRONT_RIGHT_OF_CENTER: return {0.4, 0.9};
        case AV_CHAN_BACK_LEFT:
        case AV_CHAN_SIDE_LEFT:
        case AV_CHAN_TOP_FRONT_LEFT:
        case AV_CHAN_TOP_BACK_LEFT: return {h, 0};
        case AV_CHAN_BACK_RIGHT:
        case AV_CHAN_SIDE_RIGHT:
        case AV_CHAN_TOP_FRONT_RIGHT:
        case AV_CHAN_TOP_BACK_RIGHT: return {0, h};
        case AV_CHAN_BACK_CENTER:
        case AV_CHAN_TOP_BACK_CENTER:
        case AV_CHAN_TOP_FRONT_CENTER: return {0.5, 0.5};
        default: return {0, 0};  // the deep-bass effects channel is left out
    }
}

template <class T>
double number(const uint8_t* p) {
    T v;
    std::memcpy(&v, p, sizeof v);
    if constexpr (std::is_floating_point_v<T>) return double(v);
    else if constexpr (std::is_same_v<T, uint8_t>) return (double(v) - 128) / 128;
    else return double(v) / (double(std::numeric_limits<T>::max()) + 1);
}

class FfDecoder : public Decoder {
public:
    ~FfDecoder() override {
        avcodec_free_context(&cc_);
        av_frame_free(&frame_);
        av_packet_free(&pkt_);
        avformat_close_input(&fc_);
        if (io_) av_freep(&io_->buffer);
        avio_context_free(&io_);
    }

    Result<void> open(SourcePtr s, const std::string& hint, const DecoderOptions& o) {
        src_ = std::move(s);
        constexpr int kBuf = 32768;
        io_ = avio_alloc_context(static_cast<unsigned char*>(av_malloc(kBuf)), kBuf, 0, this, &readCb, nullptr,
                                 src_->seekable() ? &seekCb : nullptr);
        fc_ = avformat_alloc_context();
        fc_->pb = io_;
        fc_->flags |= AVFMT_FLAG_CUSTOM_IO;
        fc_->interrupt_callback = {[](void* me) { return static_cast<FfDecoder*>(me)->stop_.load() ? 1 : 0; }, this};
        // A file is only ever read through the source we were given: never follow names inside it.
        fc_->io_open = [](AVFormatContext*, AVIOContext**, const char*, int, AVDictionary**) { return AVERROR(EACCES); };
        if (int e = avformat_open_input(&fc_, hint.empty() ? nullptr : hint.c_str(), nullptr, nullptr); e < 0)
            return fail("Not a music file we can read (" + why(e) + ")");
        if (int e = avformat_find_stream_info(fc_, nullptr); e < 0) return fail("Damaged file (" + why(e) + ")");
        const AVCodec* codec = nullptr;
        index_ = av_find_best_stream(fc_, AVMEDIA_TYPE_AUDIO, -1, -1, &codec, 0);
        if (index_ < 0) return fail("No sound in this file");
        for (unsigned i = 0; i < fc_->nb_streams; ++i)
            if (int(i) != index_) fc_->streams[i]->discard = AVDISCARD_ALL;
        st_ = fc_->streams[index_];
        const auto* p = st_->codecpar;
        pkt_ = av_packet_alloc();
        frame_ = av_frame_alloc();

        const auto id = p->codec_id;
        const bool plainDsd = id == AV_CODEC_ID_DSD_LSBF || id == AV_CODEC_ID_DSD_MSBF ||
                              id == AV_CODEC_ID_DSD_LSBF_PLANAR || id == AV_CODEC_ID_DSD_MSBF_PLANAR;
        info_.dsd = plainDsd || id == AV_CODEC_ID_DST;
        info_.rawDsd = o.rawDsd && plainDsd && p->ch_layout.nb_channels <= 2;
        info_.container = fc_->iformat->name;
        info_.codec = avcodec_get_name(id);
        info_.channels = p->ch_layout.nb_channels;
        info_.seekable = src_->seekable();
        info_.bitRate = p->bit_rate > 0 ? p->bit_rate : fc_->bit_rate;
        if (const auto* d = avcodec_descriptor_get(id))
            info_.lossless = (d->props & AV_CODEC_PROP_LOSSLESS) && !(d->props & AV_CODEC_PROP_LOSSY);
        // Two formats come in both kinds; look inside to tell.
        if (id == AV_CODEC_ID_WAVPACK) info_.lossless = true;  // corrected below when the block says hybrid
        if (info_.dsd) info_.lossless = true;

        if (info_.rawDsd) {
            rate_ = p->sample_rate / 2;  // DSD bytes per second to 16-bit words per second
            info_.fileSampleRate = p->sample_rate * 8;
            info_.bits = 1;
        } else {
            cc_ = avcodec_alloc_context3(codec);
            avcodec_parameters_to_context(cc_, p);
            cc_->pkt_timebase = st_->time_base;
            cc_->thread_count = 1;
            av_opt_set_int(cc_, "drc_scale", 0, AV_OPT_SEARCH_CHILDREN);
            if (int e = avcodec_open2(cc_, codec, nullptr); e < 0) return fail("Can not decode this file (" + why(e) + ")");
            // Read the first piece now: some files only tell the truth about themselves here.
            if (!nextFrame()) return fail("No sound could be decoded from this file");
            rate_ = frame_->sample_rate;
            if (id == AV_CODEC_ID_DTS) info_.lossless = cc_->profile == AV_PROFILE_DTS_HD_MA;
            if (hybrid_) info_.lossless = false;
            info_.fileSampleRate = info_.dsd ? p->sample_rate * 8 : rate_;
            info_.channels = frame_->ch_layout.nb_channels;
            info_.bits = info_.dsd ? 1 : info_.lossless ? realBits() : 0;
        }
        info_.sampleRate = rate_;
        zero_ = info_.rawDsd ? stamp(st_->start_time == AV_NOPTS_VALUE ? 0 : st_->start_time) : std::max<int64_t>(0, frameStart_);
        if (!info_.rawDsd) {
            frameStart_ -= zero_;
            next_ = frameStart_;
            frameEnd_ -= zero_;
            firstEnd_ = frameEnd_;
        }
        double len = -1;
        if (st_->duration != AV_NOPTS_VALUE && st_->duration > 0) len = double(st_->duration) * av_q2d(st_->time_base);
        else if (fc_->duration != AV_NOPTS_VALUE && fc_->duration > 0) len = double(fc_->duration) / AV_TIME_BASE;
        if (src_->size() < 0) len = -1;
        findEnd(len);
        info_.gaplessInfo = info_.lossless || p->initial_padding > 0 || p->trailing_padding > 0 ||
                            st_->start_time > 0 || std::string_view(info_.codec) == "vorbis" || std::string_view(info_.codec) == "opus";
        info_.durationSec = len;
        return {};
    }

    std::map<std::string, std::string> names() const {
        std::map<std::string, std::string> m;
        for (const AVDictionary* d : {st_->metadata, fc_->metadata})
            for (const AVDictionaryEntry* e = nullptr; (e = av_dict_iterate(d, e));) {
                std::string k = e->key;
                std::transform(k.begin(), k.end(), k.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
                m[k] = e->value;
            }
        return m;
    }
    const StreamInfo& info() const override { return info_; }
    bool ended() const override { return (eof_ && !left_) || (end_ >= 0 && next_ >= end_); }
    double position() const override { return double(next_) / rate_; }
    void interrupt() override {
        stop_ = true;
        src_->interrupt();
    }

    int read(double* out, int frames) override {
        int done = 0;
        if (end_ >= 0) frames = int(std::clamp<int64_t>(end_ - next_, 0, frames));
        while (done < frames) {
            if (!left_) {
                if (eof_) break;
                if (info_.rawDsd ? !nextWords() : !nextFrame()) {
                    if (stop_) return done ? done : -1;
                    eof_ = true;
                    break;
                }
                if (!info_.rawDsd && frame_->sample_rate != rate_) {
                    rate_ = frame_->sample_rate;  // a station changed its mind
                    info_.sampleRate = info_.fileSampleRate = rate_;
                    next_ = 0;
                    if (done) return done;
                }
                continue;
            }
            const int n = std::min(frames - done, left_);
            if (info_.rawDsd) std::copy_n(&words_[size_t(at_) * 2], size_t(n) * 2, out + done * 2);
            else convert(out + done * 2, at_, n);
            at_ += n;
            left_ -= n;
            next_ += n;
            done += n;
        }
        return done;
    }

    bool seek(double sec) override {
        if (!info_.seekable) return false;
        sec = std::max(0.0, sec);
        const auto target = int64_t(std::llround(sec * rate_));
        // Start a little early so lossy formats have settled when we get there.
        const bool settle = !info_.lossless;
        const double from = double(target + zero_) / rate_ - (settle ? 0.15 : 0.0);
        const auto ts = int64_t(std::floor(from / av_q2d(st_->time_base)));
        // The last try is for the very start, where some formats begin a little before zero.
        if (avformat_seek_file(fc_, index_, INT64_MIN, ts, ts, 0) < 0 && av_seek_frame(fc_, index_, ts, AVSEEK_FLAG_BACKWARD) < 0 &&
            avformat_seek_file(fc_, index_, INT64_MIN, ts, INT64_MAX, 0) < 0)
            return false;
        if (cc_) avcodec_flush_buffers(cc_);
        eof_ = draining_ = false;
        left_ = 0;
        next_ = target;
        fresh_ = true;
        while (true) {
            if (info_.rawDsd ? !nextWords() : !nextFrame()) {
                eof_ = true;
                return !stop_;
            }
            if (frameStart_ + left_ <= target) {
                left_ = 0;
                continue;
            }
            const auto skip = int(std::clamp<int64_t>(target - frameStart_, 0, left_));
            at_ += skip;
            left_ -= skip;
            next_ = frameStart_ + skip;
            return true;
        }
    }

private:
    static int readCb(void* me, uint8_t* b, int n) {
        const auto g = static_cast<FfDecoder*>(me)->src_->read(b, n);
        return g > 0 ? int(g) : g == 0 ? AVERROR_EOF : AVERROR(EIO);
    }
    static int64_t seekCb(void* me, int64_t at, int how) {
        auto& s = *static_cast<FfDecoder*>(me)->src_;
        if (how & AVSEEK_SIZE) return s.size();
        if ((how & ~AVSEEK_FORCE) != SEEK_SET) return AVERROR(EINVAL);
        return s.seek(at) ? at : AVERROR(EIO);
    }
    int realBits() const {
        const auto* p = st_->codecpar;
        if (p->bits_per_raw_sample > 0) return p->bits_per_raw_sample;
        if (cc_->bits_per_raw_sample > 0) return cc_->bits_per_raw_sample;
        if (const int b = av_get_exact_bits_per_sample(p->codec_id); b > 0) return b;
        return av_get_bytes_per_sample(cc_->sample_fmt) * 8;
    }
    int64_t stamp(int64_t pts) const { return av_rescale_q_rnd(pts, st_->time_base, {1, rate_}, AV_ROUND_NEAR_INF); }

    // Some containers only keep time to the millisecond. Most formats cut sound into equal pieces,
    // so the true start is on a regular grid that we know from the first piece.
    int64_t onGrid(int64_t at) const {
        if (firstEnd_ == INT64_MIN || av_q2d(st_->time_base) * rate_ < 1.5 || cc_->codec_id == AV_CODEC_ID_VORBIS) return at;
        const double n = left_, k = std::round(double(at - firstEnd_) / n);
        const auto g = firstEnd_ + int64_t(k * n);
        return std::abs(double(g - at)) <= av_q2d(st_->time_base) * rate_ * 1.5 ? g : at;
    }
    // MP4 files note how much padding the encoder left at the end, but the padding still gets decoded.
    void findEnd(double& len) {
        if (info_.lossless || std::string_view(info_.container).find("mp4") == std::string_view::npos || !info_.seekable) return;
        if (const auto* t = av_dict_get(fc_->metadata, "iTunSMPB", nullptr, 0)) {
            unsigned a = 0, before = 0, after = 0;
            unsigned long long frames = 0;
            if (std::sscanf(t->value, " %x %x %x %llx", &a, &before, &after, &frames) == 4 && frames > 0) end_ = int64_t(frames);
        }
        if (end_ < 0 && zero_ == 0 && st_->start_time != AV_NOPTS_VALUE && fc_->duration > 0)
            end_ = av_rescale(fc_->duration, rate_, AV_TIME_BASE);
        const auto natural = int64_t(std::llround(len * rate_));
        if (end_ > natural || end_ < natural - 8192) end_ = -1;  // does not add up: play everything
        if (end_ >= 0) len = double(end_) / rate_;
    }

    bool nextFrame() {
        int bad = 0;
        for (;;) {
            const int e = avcodec_receive_frame(cc_, frame_);
            if (e >= 0) {
                if (frame_->nb_samples <= 0 || frame_->sample_rate <= 0) continue;
                left_ = frame_->nb_samples;
                at_ = 0;
                if (!rate_) rate_ = frame_->sample_rate;
                // Trust the file's clock at the start and after a jump, then count samples ourselves.
                if (fresh_ && frame_->pts != AV_NOPTS_VALUE) frameStart_ = onGrid(stamp(frame_->pts) - zero_);
                else if (!fresh_) frameStart_ = frameEnd_;
                else frameStart_ = next_;
                fresh_ = false;
                frameEnd_ = frameStart_ + left_;
                makeMatrix();
                return true;
            }
            if (e == AVERROR_EOF) return false;
            if (e != AVERROR(EAGAIN) && ++bad > 200) return false;
            if (draining_) return false;
            const int r = av_read_frame(fc_, pkt_);
            if (r < 0) {
                if (stop_) return false;
                if (r == AVERROR(EAGAIN)) continue;
                draining_ = true;
                avcodec_send_packet(cc_, nullptr);
                continue;
            }
            if (pkt_->stream_index == index_ && cc_->codec_id == AV_CODEC_ID_WAVPACK && pkt_->size >= 32 && pkt_->data[24] & 8) hybrid_ = true;
            if (pkt_->stream_index == index_ && avcodec_send_packet(cc_, pkt_) < 0 && ++bad > 200) {
                av_packet_unref(pkt_);
                return false;  // nothing but damage
            }
            av_packet_unref(pkt_);
        }
    }

    bool nextWords() {
        for (;;) {
            if (av_read_frame(fc_, pkt_) < 0) return false;
            if (pkt_->stream_index != index_) {
                av_packet_unref(pkt_);
                continue;
            }
            const auto id = st_->codecpar->codec_id;
            const int ch = st_->codecpar->ch_layout.nb_channels;
            const bool planar = id == AV_CODEC_ID_DSD_LSBF_PLANAR || id == AV_CODEC_ID_DSD_MSBF_PLANAR;
            const bool lsb = id == AV_CODEC_ID_DSD_LSBF_PLANAR || id == AV_CODEC_ID_DSD_LSBF;
            const int per = pkt_->size / ch;
            if (fresh_) {
                const int64_t t = pkt_->pts != AV_NOPTS_VALUE ? pkt_->pts : 0;
                frameStart_ = av_rescale_q(t, st_->time_base, {1, rate_}) - zero_;
                fresh_ = false;
            } else frameStart_ = frameEnd_;
            words_.resize(size_t(per / 2) * 2);
            auto byteAt = [&](int c, int i) {
                uint8_t b = pkt_->data[planar ? c * per + i : i * ch + c];
                if (lsb) {
                    b = uint8_t((b & 0xF0) >> 4 | (b & 0x0F) << 4);
                    b = uint8_t((b & 0xCC) >> 2 | (b & 0x33) << 2);
                    b = uint8_t((b & 0xAA) >> 1 | (b & 0x55) << 1);
                }
                return unsigned(b);
            };
            for (int i = 0; i < per / 2; ++i)
                for (int c = 0; c < 2; ++c) {
                    const int k = std::min(c, ch - 1);
                    words_[size_t(i) * 2 + size_t(c)] = double(byteAt(k, i * 2) << 8 | byteAt(k, i * 2 + 1));
                }
            av_packet_unref(pkt_);
            at_ = 0;
            left_ = per / 2;
            frameEnd_ = frameStart_ + left_;
            if (left_) return true;
        }
    }

    void makeMatrix() {
        const int n = frame_->ch_layout.nb_channels;
        if (n == matrixFor_) return;
        matrixFor_ = n;
        mix_.assign(size_t(n), {0, 0});
        if (n == 1) mix_[0] = {1, 1};
        else if (n == 2) mix_ = {{1, 0}, {0, 1}};
        else {
            double l = 0, r = 0;
            for (int c = 0; c < n; ++c) {
                auto ch = av_channel_layout_channel_from_index(&frame_->ch_layout, unsigned(c));
                if (frame_->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC) ch = c == 0 ? AV_CHAN_FRONT_LEFT : c == 1 ? AV_CHAN_FRONT_RIGHT : AV_CHAN_NONE;
                mix_[size_t(c)] = mixFor(ch);
                l += mix_[size_t(c)][0];
                r += mix_[size_t(c)][1];
            }
            // All speakers at full level together must still fit.
            if (const double top = std::max({l, r, 1.0}); top > 1)
                for (auto& m : mix_) m = {m[0] / top, m[1] / top};
        }
    }

    template <class T>
    void convertAs(double* out, int from, int n) const {
        const bool planar = av_sample_fmt_is_planar(AVSampleFormat(frame_->format));
        const auto ch = size_t(matrixFor_);
        std::fill_n(out, size_t(n) * 2, 0.0);
        for (size_t c = 0; c < ch; ++c) {
            const auto [ml, mr] = mix_[c];
            if (ml == 0 && mr == 0) continue;
            const uint8_t* p = planar ? frame_->extended_data[c] + size_t(from) * sizeof(T)
                                      : frame_->extended_data[0] + (size_t(from) * ch + c) * sizeof(T);
            const size_t step = planar ? sizeof(T) : sizeof(T) * ch;
            for (int i = 0; i < n; ++i, p += step) {
                const double v = number<T>(p);
                out[i * 2] += v * ml;
                out[i * 2 + 1] += v * mr;
            }
        }
    }
    void convert(double* out, int from, int n) const {
        switch (av_get_packed_sample_fmt(AVSampleFormat(frame_->format))) {
            case AV_SAMPLE_FMT_U8: return convertAs<uint8_t>(out, from, n);
            case AV_SAMPLE_FMT_S16: return convertAs<int16_t>(out, from, n);
            case AV_SAMPLE_FMT_S32: return convertAs<int32_t>(out, from, n);
            case AV_SAMPLE_FMT_S64: return convertAs<int64_t>(out, from, n);
            case AV_SAMPLE_FMT_FLT: return convertAs<float>(out, from, n);
            case AV_SAMPLE_FMT_DBL: return convertAs<double>(out, from, n);
            default: std::fill_n(out, size_t(n) * 2, 0.0);
        }
    }

    SourcePtr src_;
    std::atomic<bool> stop_{false};
    AVIOContext* io_ = nullptr;
    AVFormatContext* fc_ = nullptr;
    AVCodecContext* cc_ = nullptr;
    AVStream* st_ = nullptr;
    AVPacket* pkt_ = nullptr;
    AVFrame* frame_ = nullptr;
    StreamInfo info_;
    int index_ = -1, rate_ = 0, at_ = 0, left_ = 0, matrixFor_ = 0;
    int64_t zero_ = 0, next_ = 0, frameStart_ = 0, frameEnd_ = 0;
    int64_t firstEnd_ = INT64_MIN, end_ = -1;
    bool hybrid_ = false;
    bool eof_ = false, draining_ = false, fresh_ = true;
    std::vector<std::array<double, 2>> mix_;
    std::vector<double> words_;
};

// Tracker music.
class ModuleDecoder : public Decoder {
public:
    static constexpr int kRate = 48000;
    ~ModuleDecoder() override {
        if (m_) openmpt_module_destroy(m_);
    }
    Result<void> open(ByteSource& s, const DecoderOptions& o) {
        if (!s.seekable() || s.size() <= 0 || s.size() > (64 << 20)) return fail("Not a tracker file");
        s.seek(0);
        std::string d(size_t(s.size()), 0);
        for (int64_t at = 0; at < s.size();) {
            const auto g = s.read(d.data() + at, s.size() - at);
            if (g <= 0) return fail("Can not read this file");
            at += g;
        }
        m_ = openmpt_module_create_from_memory2(d.data(), d.size(), openmpt_log_func_silent, nullptr, openmpt_error_func_ignore,
                                                nullptr, nullptr, nullptr, nullptr);
        if (!m_) return fail("Not a tracker file");
        openmpt_module_set_render_param(m_, OPENMPT_MODULE_RENDER_MASTERGAIN_MILLIBEL, int(std::lround(o.moduleGainDb * 100)));
        openmpt_module_set_render_param(m_, OPENMPT_MODULE_RENDER_STEREOSEPARATION_PERCENT, std::clamp(o.moduleStereoPercent, 0, 200));
        constexpr int taps[] = {0, 1, 2, 4, 8};
        openmpt_module_set_render_param(m_, OPENMPT_MODULE_RENDER_INTERPOLATIONFILTER_LENGTH, taps[int(o.moduleInterpolation)]);
        const char* type = openmpt_module_get_metadata(m_, "type");
        info_.container = "module";
        info_.codec = type ? type : "module";
        openmpt_free_string(type);
        info_.sampleRate = info_.fileSampleRate = kRate;
        info_.channels = 2;
        info_.durationSec = openmpt_module_get_duration_seconds(m_);
        info_.seekable = info_.lossless = info_.gaplessInfo = true;
        return {};
    }
    const StreamInfo& info() const override { return info_; }
    bool ended() const override { return end_; }
    double position() const override { return double(at_) / kRate; }
    int read(double* out, int frames) override {
        buf_.resize(size_t(frames) * 2);
        int done = 0;
        while (done < frames) {
            const auto g = int(openmpt_module_read_interleaved_float_stereo(m_, kRate, size_t(frames - done), &buf_[size_t(done) * 2]));
            if (!g) {
                end_ = true;
                break;
            }
            done += g;
        }
        std::copy_n(buf_.begin(), size_t(done) * 2, out);
        at_ += done;
        return done;
    }
    bool seek(double sec) override {
        // The library jumps to the nearest row; play on silently to the exact spot.
        const auto want = int64_t(std::llround(std::max(0.0, sec) * kRate));
        const double got = openmpt_module_set_position_seconds(m_, std::max(0.0, sec));
        end_ = false;
        at_ = int64_t(std::llround(got * kRate));
        double skip[1024];
        while (at_ < want && !end_) read(skip, int(std::min<int64_t>(512, want - at_)));
        return true;
    }

private:
    openmpt_module* m_ = nullptr;
    StreamInfo info_;
    int64_t at_ = 0;
    bool end_ = false;
    std::vector<float> buf_;
};

// One track of a CUE album: a window on a longer file.
class WindowDecoder : public Decoder {
public:
    WindowDecoder(DecoderPtr d, double from, double to) : d_(std::move(d)), info_(d_->info()) {
        rate_ = info_.sampleRate;
        from_ = std::llround(from * rate_);
        to_ = to >= 0 ? std::llround(to * rate_) : -1;
        const double end = to >= 0 ? to : info_.durationSec;
        info_.durationSec = end >= 0 ? std::max(0.0, end - from) : -1;
        info_.gaplessInfo = true;
    }
    bool begin() { return from_ == 0 || seek(0); }
    const StreamInfo& info() const override { return info_; }
    bool ended() const override { return d_->ended() || (to_ >= 0 && here() >= to_); }
    double position() const override { return double(here() - from_) / rate_; }
    int read(double* out, int frames) override {
        if (to_ >= 0) frames = int(std::clamp<int64_t>(to_ - here(), 0, frames));
        return frames ? d_->read(out, frames) : 0;
    }
    bool seek(double sec) override {
        return d_->seek((double(from_) + std::max(0.0, sec) * rate_) / rate_);
    }
    void interrupt() override { d_->interrupt(); }

private:
    int64_t here() const { return std::llround(d_->position() * rate_); }
    DecoderPtr d_;
    StreamInfo info_;
    int rate_ = 1;
    int64_t from_ = 0, to_ = -1;
};

bool looksLikeModule(const std::string& name) {
    const auto dot = name.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string e = name.substr(dot + 1);
    std::transform(e.begin(), e.end(), e.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
    return openmpt_is_extension_supported(e.c_str()) == 1;
}

Result<DecoderPtr> openAny(const SourcePtr& s, const std::string& hint, const DecoderOptions& o) {
    auto module = [&]() -> Result<DecoderPtr> {
        auto d = std::make_unique<ModuleDecoder>();
        if (auto r = d->open(*s, o); !r) return std::unexpected(r.error());
        return d;
    };
    const bool mod = looksLikeModule(hint);
    if (mod)
        if (auto r = module()) return r;
    if (s->seekable()) s->seek(0);
    auto d = std::make_unique<FfDecoder>();
    auto r = d->open(s, hint, o);
    if (r) return d;
    if (!mod && s->seekable())
        if (auto m = module()) return m;
    return std::unexpected(r.error());
}
}  // namespace

Result<DecoderPtr> openDecoder(SourcePtr s, const std::string& hint, const DecoderOptions& o) {
    av_log_set_level(AV_LOG_QUIET);
    auto d = openAny(s, hint, o);
    if (!d || (o.startSec <= 0 && o.endSec < 0)) return d;
    auto w = std::make_unique<WindowDecoder>(std::move(*d), std::max(0.0, o.startSec), o.endSec);
    if (!w->begin()) return fail("Can not find the start of this track");
    return w;
}

Result<DecoderPtr> openDecoder(const std::string& path, const DecoderOptions& o) {
    auto f = openFile(path);
    if (!f) return std::unexpected(f.error());
    const auto cut = path.find_last_of("/\\");
    return openDecoder(*f, cut == std::string::npos ? path : path.substr(cut + 1), o);
}

Result<ContainerTags> readContainerTags(SourcePtr s, const std::string& hint) {
    av_log_set_level(AV_LOG_QUIET);
    FfDecoder d;
    if (auto r = d.open(std::move(s), hint, {}); !r) return std::unexpected(r.error());
    return ContainerTags{d.names(), d.info()};
}

}  // namespace hem::playback
