// HEM Unleashed. GPL-3.0-or-later. The curves and presets of engine/dsp, for the Kotlin side.
// A sound travels as one row of numbers, in the order Sound.pack() in Sound.kt writes it.
#include <jni.h>

#include <algorithm>
#include <vector>

#include "hem/dsp/filters.h"
#include "hem/dsp/presets.h"

using namespace hem::dsp;

namespace {
Settings unpack(const std::vector<double>& v) {
    Settings s;
    std::size_t at = 0;
    const auto next = [&] { return at < v.size() ? v[at++] : 0.0; };
    s.mode = next() != 0 ? EqMode::Parametric : EqMode::Graphic;
    s.preampDb = next();
    s.toneOn = next() != 0;
    s.bassDb = next(); s.bassFreq = next(); s.bassQ = next();
    s.trebleDb = next(); s.trebleFreq = next(); s.trebleQ = next();
    s.smoothEqGains = next() != 0;
    s.graphicCount = std::min(int(next()), kMaxGraphicBands);
    for (int i = 0; i < s.graphicCount; ++i) { s.graphicFreq[i] = next(); s.graphicGain[i] = next(); }
    s.parametricCount = std::min(int(next()), kMaxParametricBands);
    for (int i = 0; i < s.parametricCount; ++i) {
        Band& b = s.parametric[i];
        b.type = FilterType(std::clamp(int(next()), 0, 5));
        b.side = Side(std::clamp(int(next()), 0, 2));
        b.on = next() != 0;
        b.freq = next(); b.gain = next(); b.q = next();
    }
    sanitize(s);
    return s;
}
std::vector<double> pack(const Settings& s) {
    std::vector<double> v{double(s.mode == EqMode::Parametric), s.preampDb, double(s.toneOn), s.bassDb, s.bassFreq, s.bassQ,
                          s.trebleDb, s.trebleFreq, s.trebleQ, double(s.smoothEqGains), double(s.graphicCount)};
    for (int i = 0; i < s.graphicCount; ++i) v.insert(v.end(), {s.graphicFreq[i], s.graphicGain[i]});
    v.push_back(s.parametricCount);
    for (int i = 0; i < s.parametricCount; ++i) {
        const Band& b = s.parametric[i];
        v.insert(v.end(), {double(b.type), double(b.side), double(b.on), b.freq, b.gain, b.q});
    }
    return v;
}
std::vector<double> take(JNIEnv* env, jdoubleArray a) {
    std::vector<double> v(std::size_t(env->GetArrayLength(a)));
    env->GetDoubleArrayRegion(a, 0, jsize(v.size()), v.data());
    return v;
}
jdoubleArray give(JNIEnv* env, const std::vector<double>& v) {
    auto a = env->NewDoubleArray(jsize(v.size()));
    if (a) env->SetDoubleArrayRegion(a, 0, jsize(v.size()), v.data());
    return a;
}
}  // namespace

#define FN(ret, name) extern "C" JNIEXPORT ret JNICALL Java_com_hybridelitemafia_unleashed_equalizer_Native_##name

// Preamp in dB with the overlap trim taken off, then the left curve, then the right, at each pitch.
FN(jdoubleArray, curve)(JNIEnv* env, jobject, jdoubleArray sound, jdoubleArray hz) {
    constexpr double kRate = 48000;
    const Settings s = unpack(take(env, sound));
    const auto at = take(env, hz);
    const EqCurve eq(s, kRate);
    std::vector<double> v{s.preampDb - eqTrimDb(s, kRate)};
    for (Side ear : {Side::Left, Side::Right})
        for (double f : at) v.push_back(eq.db(f, ear) + (s.toneOn ? toneResponseDb(s, kRate, f) : 0));
    return give(env, v);
}
FN(jobjectArray, presetNames)(JNIEnv* env, jobject) {
    const auto all = builtInPresets();
    auto out = env->NewObjectArray(jsize(all.size()), env->FindClass("java/lang/String"), nullptr);
    for (jsize i = 0; i < jsize(all.size()); ++i) env->SetObjectArrayElement(out, i, env->NewStringUTF(all[std::size_t(i)].name.c_str()));
    return out;
}
FN(jdoubleArray, preset)(JNIEnv* env, jobject, jint i) {
    const auto all = builtInPresets();
    Settings s;
    if (i >= 0 && i < jint(all.size())) all[std::size_t(i)].applyTo(s);
    return give(env, pack(s));
}
