// HEM Unleashed. GPL-3.0-or-later. The door between the Kotlin screens and the sound engine.
#include <jni.h>

#include <memory>
#include <vector>

#include "hem/dsp/engine.h"
#include "hem/dsp/filters.h"
#include "hem/dsp/presets.h"

using namespace hem::dsp;

namespace {
struct Session {
    explicit Session(double rate) {
        engine.prepare(rate);
        meters = std::make_unique<MeterReader>(engine.meterLog(), rate);
    }
    Engine engine;
    std::unique_ptr<MeterReader> meters;
};
Session* at(jlong p) { return reinterpret_cast<Session*>(p); }
}  // namespace

#define FN(ret, name) extern "C" JNIEXPORT ret JNICALL Java_com_hybridelitemafia_unleashed_soundtest_Native_##name

FN(jlong, create)(JNIEnv*, jobject, jint rate) { return reinterpret_cast<jlong>(new Session(rate)); }
FN(void, destroy)(JNIEnv*, jobject, jlong p) { delete at(p); }

FN(void, process)(JNIEnv* env, jobject, jlong p, jobject buffer, jint frames) {
    auto* x = static_cast<float*>(env->GetDirectBufferAddress(buffer));
    if (x && jlong(frames) * 8 <= env->GetDirectBufferCapacity(buffer)) at(p)->engine.process(x, frames);
}

FN(jobjectArray, presetNames)(JNIEnv* env, jobject) {
    const auto all = builtInPresets();
    auto out = env->NewObjectArray(jsize(all.size()), env->FindClass("java/lang/String"), nullptr);
    for (jsize i = 0; i < jsize(all.size()); ++i) env->SetObjectArrayElement(out, i, env->NewStringUTF(all[i].name.c_str()));
    return out;
}

FN(void, set)(JNIEnv*, jobject, jlong p, jboolean on, jint preset) {
    Settings s;
    const auto all = builtInPresets();
    if (preset >= 0 && preset < jint(all.size())) all[preset].applyTo(s);
    s.processing = on;
    // The device volume is not near the top as far as this test knows, so no easing of the tone.
    s.smoothToneGains = false;
    at(p)->engine.setSettings(s);
}

FN(jfloatArray, curve)(JNIEnv* env, jobject, jint preset, jfloatArray hz) {
    Settings s;
    const auto all = builtInPresets();
    if (preset >= 0 && preset < jint(all.size())) all[preset].applyTo(s);
    const jsize n = env->GetArrayLength(hz);
    std::vector<float> f(n), v(n + 1);
    env->GetFloatArrayRegion(hz, 0, n, f.data());
    const EqCurve eq(s, 48000);
    v[0] = float(s.preampDb - eqTrimDb(s, 48000));
    for (jsize i = 0; i < n; ++i) v[i + 1] = float(eq.db(f[i], Side::Left) + toneResponseDb(s, 48000, f[i]));
    auto a = env->NewFloatArray(n + 1);
    env->SetFloatArrayRegion(a, 0, n + 1, v.data());
    return a;
}

FN(jint, latencyFrames)(JNIEnv*, jobject, jlong p) { return at(p)->engine.latencyFrames(); }

// Left dB, right dB, limiter dB, Limit light (0 or 1), for the frame being heard now.
FN(jfloatArray, meters)(JNIEnv* env, jobject, jlong p, jlong framesNotYetHeard) {
    Session* s = at(p);
    const auto out = s->engine.framesOut();
    const auto late = std::uint64_t(framesNotYetHeard < 0 ? 0 : framesNotYetHeard);
    const auto m = s->meters->update(out > late ? out - late : 0);
    const float v[4] = {m.peakLeftDb, m.peakRightDb, m.limiterDb, m.limitLight ? 1.0f : 0.0f};
    auto a = env->NewFloatArray(4);
    env->SetFloatArrayRegion(a, 0, 4, v);
    return a;
}
