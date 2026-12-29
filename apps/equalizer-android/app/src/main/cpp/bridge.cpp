// HEM Unleashed. GPL-3.0-or-later. The curves and presets of engine/dsp, for the Kotlin side.
// A sound travels as one row of numbers, in the order Sound.pack() in Sound.kt writes it.
#include <jni.h>

#include <algorithm>
#include <mutex>
#include <string>
#include <vector>

#include "hem/dsp/filters.h"
#include "hem/dsp/headphones.h"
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
    s.graphicOverlap = next() != 0 ? Overlap::Cascade : Overlap::Envelope;
    s.parametricOverlap = next() != 0 ? Overlap::Cascade : Overlap::Envelope;
    s.smoothToneGains = false;  // the room for boosts is worked out in Direct.kt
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
                          s.trebleDb, s.trebleFreq, s.trebleQ, double(s.smoothEqGains), double(s.graphicOverlap == Overlap::Cascade),
                          double(s.parametricOverlap == Overlap::Cascade), double(s.graphicCount)};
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
template <class T> T jobjectLocal(JNIEnv* env, jobjectArray a, jsize i) { return static_cast<T>(env->GetObjectArrayElement(a, i)); }
std::string text(JNIEnv* env, jbyteArray a) {
    std::string t(std::size_t(env->GetArrayLength(a)), '\0');
    env->GetByteArrayRegion(a, 0, jsize(t.size()), reinterpret_cast<jbyte*>(t.data()));
    return t;
}
jbyteArray bytes(JNIEnv* env, const std::string& t) {
    auto a = env->NewByteArray(jsize(t.size()));
    if (a) env->SetByteArrayRegion(a, 0, jsize(t.size()), reinterpret_cast<const jbyte*>(t.data()));
    return a;
}
jobjectArray words(JNIEnv* env, const std::vector<std::string>& v) {  // as UTF-8 bytes, so every letter survives
    auto out = env->NewObjectArray(jsize(v.size()), env->FindClass("[B"), nullptr);
    for (std::size_t i = 0; out && i < v.size(); ++i) {
        const auto b = bytes(env, v[i]);
        env->SetObjectArrayElement(out, jsize(i), b);
        env->DeleteLocalRef(b);
    }
    return out;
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
    std::vector<std::string> v;
    for (const Preset& p : builtInPresets()) v.push_back(p.name);
    return words(env, v);
}
FN(jdoubleArray, preset)(JNIEnv* env, jobject, jint i) {
    const auto all = builtInPresets();
    Settings s;
    if (i >= 0 && i < jint(all.size())) all[std::size_t(i)].applyTo(s);
    return give(env, pack(s));
}
// The same sound with every number inside its range.
FN(jdoubleArray, clean)(JNIEnv* env, jobject, jdoubleArray sound) { return give(env, pack(unpack(take(env, sound)))); }
// The standard slider pitches for a number of sliders.
FN(jdoubleArray, layout)(JNIEnv* env, jobject, jint count) {
    Settings s;
    setGraphicLayout(s, count);
    return give(env, {s.graphicFreq.begin(), s.graphicFreq.begin() + s.graphicCount});
}

// The .hempreset text both apps share.
FN(jbyteArray, write)(JNIEnv* env, jobject, jobjectArray names, jobjectArray sounds) {
    Library lib;
    for (jsize i = 0; i < env->GetArrayLength(names); ++i) {
        const auto name = jobjectLocal<jbyteArray>(env, names, i);
        const auto sound = jobjectLocal<jdoubleArray>(env, sounds, i);
        lib.presets.push_back({text(env, name), unpack(take(env, sound))});
        env->DeleteLocalRef(name);
        env->DeleteLocalRef(sound);
    }
    return bytes(env, writeLibrary(lib));
}
// Ours, or the common headphone correction text. First row: names as text; then one row of numbers for each.
FN(jobjectArray, read)(JNIEnv* env, jobject, jbyteArray file, jbyteArray nameIfNone) {
    const std::string in = text(env, file);
    Library lib;
    std::string problem, second;
    if (!readLibrary(in, lib, problem)) {
        Settings s;
        if (!readFilterText(in, s, second)) return nullptr;
        lib = {};
        lib.presets.push_back({text(env, nameIfNone), s});
    }
    auto out = env->NewObjectArray(jsize(lib.presets.size() * 2), env->FindClass("java/lang/Object"), nullptr);
    for (std::size_t i = 0; i < lib.presets.size(); ++i) {
        const auto n = bytes(env, lib.presets[i].name);
        Settings s;
        lib.presets[i].applyTo(s);
        const auto v = give(env, pack(s));
        env->SetObjectArrayElement(out, jsize(2 * i), n);
        env->SetObjectArrayElement(out, jsize(2 * i + 1), v);
        env->DeleteLocalRef(n);
        env->DeleteLocalRef(v);
    }
    return out;
}

namespace {
HeadphoneList phones;
std::mutex phonesM;
}
FN(jint, phonesLoad)(JNIEnv* env, jobject, jbyteArray file) {
    const std::string f = text(env, file);
    std::lock_guard g(phonesM);
    return phones.load({reinterpret_cast<const std::uint8_t*>(f.data()), f.size()}) ? jint(phones.models()) : 0;
}
// number, name, who measured it, how; one line each
FN(jobjectArray, phonesFind)(JNIEnv* env, jobject, jbyteArray what, jboolean device) {
    std::lock_guard g(phonesM);
    std::vector<std::string> v;
    for (std::size_t i : device ? phones.suggest(text(env, what)) : phones.search(text(env, what))) {
        const auto& x = phones.item(i);
        v.push_back(std::to_string(i) + "\t" + std::string(x.name) + "\t" + std::string(x.source) + "\t" + std::string(x.rig));
    }
    return words(env, v);
}
FN(jdoubleArray, phonesUse)(JNIEnv* env, jobject, jint i, jboolean sliders) {
    std::lock_guard g(phonesM);
    Settings s;
    if (i >= 0 && std::size_t(i) < phones.size()) (sliders ? phones.sliders(std::size_t(i)) : phones.bands(std::size_t(i))).applyTo(s);
    return give(env, pack(s));
}
