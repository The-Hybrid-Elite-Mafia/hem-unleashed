// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/playback/resampler.h"

#include <soxr.h>

#include <algorithm>
#include <cmath>
#include <vector>

extern "C" {
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
}

namespace hem::playback {
namespace {

// Both engines work in 32- or 64-bit float; this turns our 64-bit sound into what is asked.
class SwrResampler : public Resampler {
public:
    ~SwrResampler() override { swr_free(&swr_); }
    bool init(int in, int out, const ResamplerOptions& o) {
        AVChannelLayout st = AV_CHANNEL_LAYOUT_STEREO;
        const AVSampleFormat inside = o.precision64 ? AV_SAMPLE_FMT_DBLP : AV_SAMPLE_FMT_FLTP;
        if (swr_alloc_set_opts2(&swr_, &st, AV_SAMPLE_FMT_DBL, out, &st, AV_SAMPLE_FMT_DBL, in, 0, nullptr) < 0) return false;
        av_opt_set_sample_fmt(swr_, "internal_sample_fmt", inside, 0);
        av_opt_set_int(swr_, "filter_size", 128, 0);
        av_opt_set_int(swr_, "phase_shift", 10, 0);
        av_opt_set_int(swr_, "linear_interp", 0, 0);
        av_opt_set_int(swr_, "exact_rational", 1, 0);
        av_opt_set_int(swr_, "filter_type", SWR_FILTER_TYPE_KAISER, 0);
        av_opt_set_double(swr_, "kaiser_beta", 12, 0);
        av_opt_set_double(swr_, "cutoff", std::clamp(o.cutoff, 0.8, 0.995), 0);
        return swr_init(swr_) >= 0;
    }
    int process(const double* in, int n, double* out, int max) override {
        const auto* i = reinterpret_cast<const uint8_t*>(in);
        auto* o = reinterpret_cast<uint8_t*>(out);
        return std::max(0, swr_convert(swr_, &o, max, in ? &i : nullptr, in ? n : 0));
    }
    void reset() override {
        swr_close(swr_);
        swr_init(swr_);
    }

private:
    SwrContext* swr_ = nullptr;
};

class SoxResampler : public Resampler {
public:
    ~SoxResampler() override { soxr_delete(sox_); }
    bool init(int in, int out, const ResamplerOptions& o) {
        f64_ = o.precision64;
        const auto type = f64_ ? SOXR_FLOAT64_I : SOXR_FLOAT32_I;
        const auto io = soxr_io_spec(type, type);
        auto q = soxr_quality_spec(f64_ ? SOXR_VHQ : SOXR_HQ, 0);
        q.passband_end = std::clamp(o.cutoff, 0.8, 0.995);
        q.stopband_begin = 1.0;
        soxr_error_t e = nullptr;
        sox_ = soxr_create(in, out, 2, &e, &io, &q, nullptr);
        return !e;
    }
    int process(const double* in, int n, double* out, int max) override {
        size_t used = 0, made = 0;
        if (f64_) {
            if (soxr_process(sox_, in, in ? size_t(n) : 0, &used, out, size_t(max), &made)) return 0;
            return int(made);
        }
        fi_.resize(size_t(n) * 2);
        fo_.resize(size_t(max) * 2);
        if (in) std::transform(in, in + size_t(n) * 2, fi_.begin(), [](double v) { return float(v); });
        if (soxr_process(sox_, in ? fi_.data() : nullptr, in ? size_t(n) : 0, &used, fo_.data(), size_t(max), &made)) return 0;
        std::copy_n(fo_.begin(), made * 2, out);
        return int(made);
    }
    void reset() override { soxr_clear(sox_); }

private:
    soxr_t sox_ = nullptr;
    bool f64_ = true;
    std::vector<float> fi_, fo_;
};

template <class T>
Result<std::unique_ptr<Resampler>> make(int in, int out, const ResamplerOptions& o) {
    auto r = std::make_unique<T>();
    if (!r->init(in, out, o)) return fail("The resampler can not do " + std::to_string(in) + " to " + std::to_string(out));
    return r;
}
}  // namespace

Result<std::unique_ptr<Resampler>> makeResampler(int in, int out, const ResamplerOptions& o) {
    if (in < 1000 || out < 1000 || in > 3100000 || out > 3100000) return fail("Sample rate out of range");
    return o.kind == ResamplerKind::Sox ? make<SoxResampler>(in, out, o) : make<SwrResampler>(in, out, o);
}

}  // namespace hem::playback
