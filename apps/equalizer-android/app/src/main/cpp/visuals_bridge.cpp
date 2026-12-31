// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later. The visuals engine, for the Kotlin side (Stage.kt).
// Everything but `build` belongs to the one thread that draws.
#include <jni.h>

#include <array>
#include <memory>

#include "hem/visualizer/visuals.h"

using namespace hem::visuals;

namespace {
struct Stage {
    std::vector<Item> all;
    std::unique_ptr<Show> show;
    std::unique_ptr<Painter> painter;
    Ear ear;
    std::vector<float> wave;
    std::array<float, 4> move{};
};
Stage& at(jlong h) { return *reinterpret_cast<Stage*>(h); }
std::string text(JNIEnv* env, jstring s) {
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string t = c ? c : "";
    if (c) env->ReleaseStringUTFChars(s, c);
    return t;
}
std::set<std::string> words(JNIEnv* env, jobjectArray a) {
    std::set<std::string> v;
    for (jsize i = 0; i < env->GetArrayLength(a); ++i) {
        const auto s = static_cast<jstring>(env->GetObjectArrayElement(a, i));
        v.insert(text(env, s));
        env->DeleteLocalRef(s);
    }
    return v;
}
jstring id(JNIEnv* env, const Item* i) { return i ? env->NewStringUTF(i->id().c_str()) : nullptr; }
jbyteArray bytes(JNIEnv* env, const std::vector<std::uint8_t>& v) {
    const auto a = env->NewByteArray(jsize(v.size()));
    if (a) env->SetByteArrayRegion(a, 0, jsize(v.size()), reinterpret_cast<const jbyte*>(v.data()));
    return a;
}
}  // namespace

#define FN(ret, name) extern "C" JNIEXPORT ret JNICALL Java_com_hybridelitemafia_unleashed_equalizer_Visuals_##name

FN(jlong, make)(JNIEnv*, jobject) { return reinterpret_cast<jlong>(new Stage); }
FN(void, free)(JNIEnv*, jobject, jlong h) { delete &at(h); }
// Eleven numbers for each version, in the order of Mix.
FN(void, show)(JNIEnv* env, jobject, jlong h, jobjectArray looks, jintArray numbers, jfloatArray mixes, jobjectArray photoLooks, jlong seed) {
    auto& s = at(h);
    s.all.clear();
    const jsize n = env->GetArrayLength(looks);
    std::vector<jint> no(static_cast<std::size_t>(n));
    std::vector<float> m(std::size_t(n) * 11);
    env->GetIntArrayRegion(numbers, 0, n, no.data());
    env->GetFloatArrayRegion(mixes, 0, n * 11, m.data());
    for (jsize i = 0; i < n; ++i) {
        const auto l = static_cast<jstring>(env->GetObjectArrayElement(looks, i));
        const float* x = &m[std::size_t(i) * 11];
        s.all.push_back({text(env, l), no[std::size_t(i)], {x[0], x[1], x[2], x[3], x[4], x[5], x[6], x[7], x[8], x[9], x[10]}});
        env->DeleteLocalRef(l);
    }
    s.show = std::make_unique<Show>(s.all, words(env, photoLooks), std::uint64_t(seed));
}
FN(void, votes)(JNIEnv* env, jobject, jlong h, jobjectArray liked, jobjectArray out) { at(h).show->setVotes(words(env, liked), words(env, out)); }
FN(void, like)(JNIEnv* env, jobject, jlong h, jstring i) { at(h).show->like(text(env, i)); }
FN(void, nope)(JNIEnv* env, jobject, jlong h, jstring i) { at(h).show->nope(text(env, i)); }
FN(void, havePhoto)(JNIEnv*, jobject, jlong h, jboolean on) { at(h).show->setPhoto(on); }
FN(void, onlyLiked)(JNIEnv*, jobject, jlong h, jboolean on) { at(h).show->setOnlyLiked(on); }
FN(jstring, peek)(JNIEnv* env, jobject, jlong h) { return id(env, at(h).show->peek()); }
FN(jstring, next)(JNIEnv* env, jobject, jlong h) { return id(env, at(h).show->next()); }

// All below: with the GL context current.
FN(void, painter)(JNIEnv*, jobject, jlong h, jboolean on) { at(h).painter = on ? std::make_unique<Painter>() : nullptr; }
FN(void, warm)(JNIEnv* env, jobject, jlong h, jstring look, jstring shader) { at(h).painter->warm(text(env, look), text(env, shader)); }
FN(jboolean, ready)(JNIEnv* env, jobject, jlong h, jstring look) { return at(h).painter->ready(text(env, look)); }
FN(jstring, use)(JNIEnv* env, jobject, jlong h, jstring look) { return env->NewStringUTF(at(h).painter->use(text(env, look)).c_str()); }
FN(jboolean, restore)(JNIEnv* env, jobject, jlong h, jstring look, jbyteArray from) {
    std::vector<std::uint8_t> v(std::size_t(env->GetArrayLength(from)));
    env->GetByteArrayRegion(from, 0, jsize(v.size()), reinterpret_cast<jbyte*>(v.data()));
    return at(h).painter->restore(text(env, look), v);
}
FN(void, photo)(JNIEnv* env, jobject, jlong h, jbyteArray rgba, jint width, jint height) {
    if (width < 1 || height < 1 || env->GetArrayLength(rgba) < jlong(width) * height * 4) return;
    std::vector<std::uint8_t> v(std::size_t(env->GetArrayLength(rgba)));
    env->GetByteArrayRegion(rgba, 0, jsize(v.size()), reinterpret_cast<jbyte*>(v.data()));
    at(h).painter->photo(v.data(), width, height);
}
FN(void, screen)(JNIEnv*, jobject, jlong h, jint width, jint height) { at(h).painter->screen(width, height); }
FN(jfloat, scale)(JNIEnv*, jobject, jlong h) { return at(h).painter->scale(); }
FN(void, setScale)(JNIEnv*, jobject, jlong h, jfloat v, jboolean itself) { at(h).painter->setScale(v), at(h).painter->setSelfScaling(itself); }
// "Remove animations" is on: slower, and no melting from one to the next.
FN(void, calm)(JNIEnv*, jobject, jlong h, jboolean on) { at(h).painter->setCalm(on); }
// wave: the newest steps from the phone's analyzer, 8 bits each, 128 is silence. Null: nothing is playing. groove and shine: 1 as each version has it.
FN(jfloat, draw)(JNIEnv* env, jobject, jlong h, jint item, jbyteArray wave, jint rate, jdouble dt, jfloat groove, jfloat shine) {
    auto& s = at(h);
    if (item < 0 || std::size_t(item) >= s.all.size()) return 0;
    const Heard* heard = nullptr;
    if (wave) {
        std::vector<std::uint8_t> raw(std::size_t(env->GetArrayLength(wave)));
        env->GetByteArrayRegion(wave, 0, jsize(raw.size()), reinterpret_cast<jbyte*>(raw.data()));
        s.wave.resize(raw.size());
        for (std::size_t i = 0; i < raw.size(); ++i) s.wave[i] = (float(raw[i]) - 128) / 128;
        heard = &s.ear.step(s.wave.data(), int(s.wave.size()), rate, dt);
    } else heard = &s.ear.silence(dt);  // every picture, so the motion settles instead of stopping dead
    Mix m = s.all[std::size_t(item)].mix;
    m.shake *= groove, m.shine *= shine;
    s.move = heard->move;
    s.painter->draw(*heard, m, dt);
    return heard->level;
}

// How far it has spun, the swirl, the bass pulse and the voice, as in the last picture.
FN(void, move)(JNIEnv* env, jobject, jlong h, jfloatArray into) { env->SetFloatArrayRegion(into, 0, 4, at(h).move.data()); }

// Builds one shader from its text on a thread and context of its own, so the picture never stops for it.
// Gives back the finished program; an empty array when this phone cannot hand it out; null when it does not build, and why[0] says why.
FN(jbyteArray, build)(JNIEnv* env, jobject, jstring look, jstring shader, jobjectArray why) {
    Painter p;
    const auto l = text(env, look);
    p.warm(l, text(env, shader));
    if (const auto bad = p.use(l); !bad.empty()) return env->SetObjectArrayElement(why, 0, env->NewStringUTF(bad.c_str())), nullptr;
    std::vector<std::uint8_t> v;
    if (!p.save(l, v)) v.clear();
    return bytes(env, v);
}
