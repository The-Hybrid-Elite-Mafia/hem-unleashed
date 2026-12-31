// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "scene.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <numbers>
#include <random>
#include <stdexcept>

#include <filament/Camera.h>
#include <filament/ColorGrading.h>
#include <filament/Engine.h>
#include <filament/Fence.h>
#include <filament/IndexBuffer.h>
#include <filament/IndirectLight.h>
#include <filament/LightManager.h>
#include <filament/Material.h>
#include <filament/MaterialInstance.h>
#include <filament/RenderTarget.h>
#include <filament/RenderableManager.h>
#include <filament/Renderer.h>
#include <filament/Scene.h>
#include <filament/Skybox.h>
#include <filament/Texture.h>
#include <filament/TextureSampler.h>
#include <filament/ToneMapper.h>
#include <filament/TransformManager.h>
#include <filament/VertexBuffer.h>
#include <filament/View.h>
#include <filament/Viewport.h>
#include <image/Ktx1Bundle.h>
#include <ktxreader/Ktx1Reader.h>
#include <math/mat4.h>
#include <math/quat.h>
#include <utils/EntityManager.h>

namespace hem::rig {
using namespace filament;
using namespace filament::math;
using utils::Entity;
using Bytes = std::vector<unsigned char>;

namespace {
constexpr float kPi = std::numbers::pi_v<float>, kWheel = .52f, kLampGap = 28, kCity = 240;
constexpr int kLamps = 5;  // on each side of the road
enum Part { Paint, Paint2, Chrome, Steel, Rubber, Dark, Glass, Amber, Red, Head, Trailer, WheelChrome, WheelRubber, WheelSteel, Parts };
struct Vertex { float3 p; short4 q; float2 uv; ubyte4 c; };
static_assert(sizeof(Vertex) == 32);
struct Shape { std::vector<Vertex> v; std::vector<uint32_t> i; };

short4 facing(float3 n) {  // the turn that takes +Z to n
    float3 t = normalize(cross(std::abs(n.y) < .95f ? float3{0, 1, 0} : float3{1, 0, 0}, n));
    quatf q = mat3f(t, cross(n, t), n).toQuaternion();
    if (q.w < 0) q = -q;
    q.w = std::max(q.w, 1.5f / 32767); q = normalize(q);
    return {short(std::round(q.x * 32767)), short(std::round(q.y * 32767)), short(std::round(q.z * 32767)), short(std::round(q.w * 32767))};
}
void quad(Shape& s, float3 a, float3 b, float3 c, float3 d, float3 n, ubyte4 col, float2 size = {1, 1}) {
    uint32_t k = uint32_t(s.v.size()); short4 q = facing(n);
    s.v.insert(s.v.end(), {{a, q, {0, 0}, col}, {b, q, {size.x, 0}, col}, {c, q, {size.x, size.y}, col}, {d, q, {0, size.y}, col}});
    s.i.insert(s.i.end(), {k, k + 1, k + 2, k, k + 2, k + 3});
}
void box(Shape& s, float3 a, float3 b, ubyte4 c = {0, 0, 0, 255}) {  // sides count in meters from the ground up, for the windows
    float w = b.x - a.x, h = b.y - a.y, d = b.z - a.z;
    quad(s, {a.x, a.y, b.z}, {b.x, a.y, b.z}, {b.x, b.y, b.z}, {a.x, b.y, b.z}, {0, 0, 1}, c, {w, h});
    quad(s, {b.x, a.y, a.z}, {a.x, a.y, a.z}, {a.x, b.y, a.z}, {b.x, b.y, a.z}, {0, 0, -1}, c, {w, h});
    quad(s, {b.x, a.y, b.z}, {b.x, a.y, a.z}, {b.x, b.y, a.z}, {b.x, b.y, b.z}, {1, 0, 0}, c, {d, h});
    quad(s, {a.x, a.y, a.z}, {a.x, a.y, b.z}, {a.x, b.y, b.z}, {a.x, b.y, a.z}, {-1, 0, 0}, c, {d, h});
    quad(s, {a.x, b.y, b.z}, {b.x, b.y, b.z}, {b.x, b.y, a.z}, {a.x, b.y, a.z}, {0, 1, 0}, c, {0, 0});
    quad(s, {a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, a.y, b.z}, {a.x, a.y, b.z}, {0, -1, 0}, c, {0, 0});
}
void halo(Shape& s, float3 p, float size, float place, int group) {
    uint32_t k = uint32_t(s.v.size()); ubyte4 c{uint8_t(place * 255 + .5f), 0, uint8_t(group * 40), uint8_t(std::clamp(size / 4 * 255 + .5f, 1.f, 255.f))};
    for (float2 u : {float2{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) s.v.push_back({p, {0, 0, 0, 32767}, u, c});
    s.i.insert(s.i.end(), {k, k + 1, k + 2, k, k + 2, k + 3});
}
template <class T> struct Kept { std::vector<T> v; };
template <class B, class T> B upload(std::vector<T> v) {  // the engine lets go of it when the chip has it
    auto* k = new Kept<T>{std::move(v)};
    return B(k->v.data(), k->v.size() * sizeof(T), [](void*, size_t, void* u) { delete static_cast<Kept<T>*>(u); }, k);
}
struct Glide {  // goes to a value without a jump: fast up, slow down
    float now = 0;
    void go(float to, float up, float down, float dt) { now += (to - now) * (1 - std::exp(-dt / (to > now ? up : down))); }
};
}  // namespace

struct Scene::Impl {
    Engine& e;
    filament::Scene* scene;
    View *view, *below;
    Camera *eye, *eyeBelow;
    ColorGrading* grade = nullptr;
    Texture *mirror = nullptr, *mirrorDepth = nullptr, *noise = nullptr, *skyTexture = nullptr, *plain = nullptr;
    RenderTarget* mirrorTarget = nullptr;
    IndirectLight* around = nullptr;
    Skybox* sky = nullptr;
    std::vector<Entity> all;
    std::vector<VertexBuffer*> vbs;
    std::vector<IndexBuffer*> ibs;
    std::map<std::string, Material*> mats;
    std::vector<MaterialInstance*> insts;
    std::array<MaterialInstance*, Parts> part{};
    MaterialInstance *road, *city, *halos, *headHalos, *streetHalos, *beams, *rain, *pole, *poleLight;
    struct Wheel { Entity e; float3 at; };
    std::vector<Wheel> wheels;
    Entity posts, postHalos, rails, houses[2], beam[2], under[4], tail, street[6], rainAll;
    int width = 0, height = 0, level = 2;
    double dist = 0, time = 0;
    float speed = 0, yaw = 38, pitch = 9, far = 10.5f, yawGo = 0, pitchGo = 0, idle = 100;
    Glide bass, voice, loud, on, rush;
    std::array<Glide, 16> bands;
    float turn = 0;

    Impl(Engine& engine, const Files& files) : e(engine) {
        scene = e.createScene(); view = e.createView(); below = e.createView();
        auto& em = utils::EntityManager::get(); eye = e.createCamera(em.create()); eyeBelow = e.createCamera(em.create());
        for (const char* n : {"truck", "road", "city", "glow"}) {
            Bytes b = files(std::string(n) + ".filamat"); mats[n] = Material::Builder().package(b.data(), b.size()).build(e);
            if (!mats[n]) throw std::runtime_error(std::string("material ") + n);
        }
        surroundings(files("sky.ktx"), files("plain.ktx")); makeNoise(); surfaces(); truck(files("truck.hem3d")); world(); lights(); looks();
    }
    ~Impl() {
        auto& em = utils::EntityManager::get();
        for (Entity x : all) { e.destroy(x); em.destroy(x); }
        for (auto* i : insts) e.destroy(i);
        for (auto& [n, m] : mats) e.destroy(m);
        for (auto* b : vbs) e.destroy(b);
        for (auto* b : ibs) e.destroy(b);
        freeMirror(); e.destroy(noise); e.destroy(around); e.destroy(sky); e.destroy(skyTexture); e.destroy(plain); e.destroy(grade);
        e.destroy(view); e.destroy(below); e.destroy(scene);
        for (Camera* c : {eye, eyeBelow}) { Entity x = c->getEntity(); e.destroyCameraComponent(x); em.destroy(x); }
    }

    // ------------------------------------------------------------ making things
    MaterialInstance* inst(const char* m) { auto* i = mats.at(m)->createInstance(); insts.push_back(i); return i; }
    Entity entity() { Entity x = utils::EntityManager::get().create(); all.push_back(x); e.getTransformManager().create(x); return x; }
    void place(Entity x, const mat4f& m) { auto& t = e.getTransformManager(); t.setTransform(t.getInstance(x), m); }
    Entity put(Shape s, MaterialInstance* m, bool cull = true, int order = 4) {
        float3 a{1e9f}, b{-1e9f};
        for (auto& v : s.v) { a = min(a, v.p); b = max(b, v.p); }
        auto* vb = VertexBuffer::Builder().vertexCount(uint32_t(s.v.size())).bufferCount(1)
            .attribute(VertexAttribute::POSITION, 0, VertexBuffer::AttributeType::FLOAT3, 0, 32)
            .attribute(VertexAttribute::TANGENTS, 0, VertexBuffer::AttributeType::SHORT4, 12, 32).normalized(VertexAttribute::TANGENTS)
            .attribute(VertexAttribute::UV0, 0, VertexBuffer::AttributeType::FLOAT2, 20, 32)
            .attribute(VertexAttribute::COLOR, 0, VertexBuffer::AttributeType::UBYTE4, 28, 32).normalized(VertexAttribute::COLOR).build(e);
        auto* ib = IndexBuffer::Builder().indexCount(uint32_t(s.i.size())).bufferType(IndexBuffer::IndexType::UINT).build(e);
        size_t n = s.i.size(); vb->setBufferAt(e, 0, upload<VertexBuffer::BufferDescriptor>(std::move(s.v))); ib->setBuffer(e, upload<IndexBuffer::BufferDescriptor>(std::move(s.i)));
        vbs.push_back(vb); ibs.push_back(ib); Entity x = entity();
        RenderableManager::Builder(1).boundingBox(Box().set(a, b)).geometry(0, RenderableManager::PrimitiveType::TRIANGLES, vb, ib, 0, n).material(0, m)
            .culling(cull).castShadows(false).receiveShadows(false).priority(uint8_t(order)).build(e, x);
        scene->addEntity(x); return x;
    }
    void surroundings(const Bytes& file, const Bytes& seen) {
        auto* k = new image::Ktx1Bundle(file.data(), uint32_t(file.size())); float3 sh[9]; bool ok = k->getSphericalHarmonics(sh);
        skyTexture = ktxreader::Ktx1Reader::createTexture(&e, k, false);
        plain = ktxreader::Ktx1Reader::createTexture(&e, new image::Ktx1Bundle(seen.data(), uint32_t(seen.size())), false);
        if (!ok || !skyTexture || !plain) throw std::runtime_error("sky");
        around = IndirectLight::Builder().reflections(skyTexture).irradiance(3, sh).intensity(3.2f).build(e);
        sky = Skybox::Builder().environment(plain).intensity(1).build(e); scene->setIndirectLight(around); scene->setSkybox(sky);
    }
    void makeNoise() {  // clouds that fit together at the edges: rg = how the road leans, b = grit, a = soft
        constexpr int N = 512; std::mt19937 r(11); std::vector<float> soft(N * N), grit(N * N);
        auto layer = [&](std::vector<float>& out, int cells, float much) {
            std::vector<float> c(size_t(cells * cells)); for (auto& x : c) x = float(r() % 10000) / 10000;
            for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
                float u = float(x) * cells / N, v = float(y) * cells / N; int a = int(u), b = int(v); u -= a; v -= b; u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
                auto g = [&](int i, int j) { return c[size_t((b + j) % cells * cells + (a + i) % cells)]; };
                out[size_t(y * N + x)] += much * std::lerp(std::lerp(g(0, 0), g(1, 0), u), std::lerp(g(0, 1), g(1, 1), u), v);
            }
        };
        layer(soft, 4, .5f); layer(soft, 8, .27f); layer(soft, 16, .15f); layer(soft, 32, .08f); layer(grit, 64, .4f); layer(grit, 128, .35f); layer(grit, 256, .25f);
        std::vector<uint8_t> px(N * N * 4); auto h = [&](int x, int y) { size_t k = size_t(((y + N) % N) * N + (x + N) % N); return grit[k] * .6f + soft[k] * 1.5f; };
        auto b = [](float v) { return uint8_t(std::clamp(v * 255 + .5f, 0.f, 255.f)); };
        for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
            size_t k = size_t(y * N + x) * 4; px[k] = b(.5f + (h(x - 1, y) - h(x + 1, y)) * .9f); px[k + 1] = b(.5f + (h(x, y - 1) - h(x, y + 1)) * .9f);
            px[k + 2] = b(grit[k / 4]); px[k + 3] = b((soft[k / 4] - .5f) * 1.5f + .5f);
        }
        noise = Texture::Builder().width(N).height(N).levels(10).format(Texture::InternalFormat::RGBA8).usage(Texture::Usage::DEFAULT | Texture::Usage::GEN_MIPMAPPABLE).build(e);
        auto* kept = new Kept<uint8_t>{std::move(px)};
        noise->setImage(e, 0, Texture::PixelBufferDescriptor(kept->v.data(), kept->v.size(), Texture::Format::RGBA, Texture::Type::UBYTE, [](void*, size_t, void* u) { delete static_cast<Kept<uint8_t>*>(u); }, kept));
        noise->generateMipmaps(e);
    }
    void surfaces() {
        struct S { float3 base; float4 surface; float4 glow; };  // surface: metal, rough, clear coat, flakes
        const S s[Parts] = {
            {{.100f, .004f, .125f}, {.50f, .30f, 1, 1}, {}}, {{.85f, .42f, .06f}, {.35f, .35f, 1, 0}, {}}, {{.90f, .91f, .93f}, {1, .06f, 0, 0}, {}}, {{.42f, .43f, .45f}, {1, .34f, 0, 0}, {}},
            {{.012f, .012f, .013f}, {0, .78f, 0, 0}, {}}, {{.016f, .016f, .018f}, {.2f, .5f, 0, 0}, {}}, {{.008f, .010f, .013f}, {0, .05f, 1, 0}, {}}, {{.30f, .10f, .01f}, {0, .25f, 0, 0}, {1.8f, .40f, .01f, 1}},
            {{.25f, .01f, .01f}, {0, .25f, 0, 0}, {1.9f, .03f, .015f, 1}}, {{.8f, .8f, .8f}, {0, .15f, 0, 0}, {9, 8.4f, 7.2f, 0}}, {{.018f, .018f, .021f}, {.35f, .30f, .7f, 0}, {}},
            {{.90f, .91f, .93f}, {1, .09f, 0, 0}, {}}, {{.012f, .012f, .013f}, {0, .78f, 0, 0}, {}}, {{.42f, .43f, .45f}, {1, .34f, 0, 0}, {}}};
        auto make = [&](const S& x) { auto* i = inst("truck"); i->setParameter("base", float4(x.base, 1)); i->setParameter("surface", x.surface); i->setParameter("glow", x.glow); return i; };
        for (int k = 0; k < Parts; k++) part[size_t(k)] = make(s[k]);
        pole = make({{.05f, .052f, .056f}, {.8f, .45f, 0, 0}, {}}); poleLight = make({{.5f, .5f, .5f}, {0, .3f, 0, 0}, {14, 10, 5.6f, 0}});
        road = inst("road"); city = inst("city"); halos = inst("glow"); headHalos = inst("glow"); streetHalos = inst("glow"); beams = inst("glow"); rain = inst("glow");
        TextureSampler wrap(TextureSampler::MinFilter::LINEAR_MIPMAP_LINEAR, TextureSampler::MagFilter::LINEAR, TextureSampler::WrapMode::REPEAT); wrap.setAnisotropy(4);
        road->setParameter("noise", noise, wrap); int kind = 0;
        for (auto* g : {halos, headHalos, streetHalos, beams, rain}) { g->setParameter("noise", noise, wrap); g->setParameter("kind", kind < 3 ? 0 : kind - 2); g->setParameter("tint", float4{1, .93f, .80f, 1}); g->setParameter("eye", float3{}); kind++; }
        streetHalos->setParameter("tint", float4{1, .70f, .38f, 1});
    }
    std::vector<float4> lampsAt;  // x y z size of the truck's own lamps, for their halos
    void truck(const Bytes& f) {
        size_t at = 0; auto take = [&](auto& x) { if (at + sizeof x > f.size()) throw std::runtime_error("truck"); std::memcpy(&x, f.data() + at, sizeof x); at += sizeof x; };
        char mark[4]; uint32_t version, nv, ni, units, runs, lamps; take(mark); take(version); take(nv); take(ni); take(units); take(runs); take(lamps);
        if (std::memcmp(mark, "HEM3", 4) || version != 1) throw std::runtime_error("truck");
        std::vector<float3> centers(units); for (auto& c : centers) take(c);
        struct Run { uint32_t unit, part, from, count; float3 a, b; }; std::vector<Run> all(runs); for (auto& r : all) take(r);
        Shape glow;
        for (uint32_t k = 0; k < lamps; k++) { float3 p; uint32_t red, group; float place; take(p); take(red); take(group); take(place); halo(glow, p, red ? .34f : .26f, place, int(group)); }
        if (at + size_t(nv) * 24 + size_t(ni) * 4 != f.size()) throw std::runtime_error("truck");
        std::vector<uint8_t> pts(f.begin() + long(at), f.begin() + long(at + nv * 24)); std::vector<uint32_t> idx(ni); std::memcpy(idx.data(), f.data() + at + nv * 24, ni * 4);
        auto* vb = VertexBuffer::Builder().vertexCount(nv).bufferCount(1).attribute(VertexAttribute::POSITION, 0, VertexBuffer::AttributeType::FLOAT3, 0, 24)
            .attribute(VertexAttribute::TANGENTS, 0, VertexBuffer::AttributeType::SHORT4, 12, 24).normalized(VertexAttribute::TANGENTS)
            .attribute(VertexAttribute::COLOR, 0, VertexBuffer::AttributeType::UBYTE4, 20, 24).normalized(VertexAttribute::COLOR).build(e);
        auto* ib = IndexBuffer::Builder().indexCount(ni).bufferType(IndexBuffer::IndexType::UINT).build(e);
        vb->setBufferAt(e, 0, upload<VertexBuffer::BufferDescriptor>(std::move(pts))); ib->setBuffer(e, upload<IndexBuffer::BufferDescriptor>(std::move(idx))); vbs.push_back(vb); ibs.push_back(ib);
        for (uint32_t u = 0; u < units; u++) {
            std::vector<Run> mine; float3 a{1e9f}, b{-1e9f};
            for (auto& r : all) if (r.unit == u) { mine.push_back(r); a = min(a, r.a); b = max(b, r.b); }
            if (mine.empty()) continue;
            RenderableManager::Builder m(mine.size()); Entity x = entity();
            for (size_t k = 0; k < mine.size(); k++) m.geometry(k, RenderableManager::PrimitiveType::TRIANGLES, vb, ib, mine[k].from, mine[k].count).material(k, part.at(mine[k].part));
            m.boundingBox(Box().set(a, b)).castShadows(false).receiveShadows(false).build(e, x); scene->addEntity(x);
            if (u) wheels.push_back({x, centers[u]});
        }
        put(std::move(glow), halos, true, 6); Shape h;
        for (float s : {-1.f, 1.f}) { halo(h, {4.26f, 1.33f, s * .795f}, 1.25f, 0, 0); halo(h, {4.26f, 1.33f, s * 1.015f}, 1.25f, 0, 0); halo(h, {4.6f, .47f, s * .30f}, .6f, 0, 0); }
        put(std::move(h), headHalos, true, 6);
    }
    void world() {
        Shape s; std::mt19937 r(5); auto any = [&](float a, float b) { return a + (b - a) * float(r() % 100000) / 100000; };
        quad(s, {-390, 0, 200}, {390, 0, 200}, {390, 0, -200}, {-390, 0, -200}, {0, 1, 0}, {}); Entity g = put(std::move(s), road);
        // The road is not in its own mirror
        auto& rm = e.getRenderableManager(); rm.setLayerMask(rm.getInstance(g), 0xff, 2);
        s = {}; Shape lit, glow;  // street lamps
        for (int k = 0; k < kLamps; k++) for (int side = 0; side < 2; side++) {
            float x = (k - kLamps / 2) * kLampGap, z = side ? -14.4f : 6.9f, to = side ? -12.f : 4.6f;
            box(s, {x - .08f, 0, z - .08f}, {x + .08f, 7.8f, z + .08f}); box(s, {x - .05f, 7.7f, std::min(z, to)}, {x + .05f, 7.8f, std::max(z, to)}); box(s, {x - 1.15f, 7.62f, to - .16f}, {x + 1.15f, 7.72f, to + .16f});
            box(lit, {x - 1.1f, 7.59f, to - .12f}, {x + 1.1f, 7.62f, to + .12f}); for (float d : {-.7f, 0.f, .7f}) halo(glow, {x + d, 7.55f, to}, 1.5f, 0, 0);
        }
        posts = put(std::move(s), pole); lampLit = put(std::move(lit), poleLight); postHalos = put(std::move(glow), streetHalos, true, 6);
        s = {};
        for (float z : {6.1f, -13.6f}) {
            for (int k = -36; k <= 36; k++) box(s, {k * 4 - .05f, 0, z - .05f}, {k * 4 + .05f, .72f, z + .05f});
            box(s, {-146, .48f, z - .09f}, {146, .56f, z - .05f}); box(s, {-146, .60f, z - .09f}, {146, .76f, z - .05f}); box(s, {-146, .56f, z - .06f}, {146, .60f, z - .05f});
        }
        rails = put(std::move(s), part[Steel]);
        s = {}; const float3 neon[] = {{1, .10f, .55f}, {.16f, .45f, 1}, {1, .42f, .06f}, {.50f, .16f, 1}, {.06f, .85f, .75f}};
        for (int row = 0; row < 4; row++) {
            float z = row == 0 ? 17.f : row == 1 ? 36.f : row == 2 ? -25.f : -44.f;
            for (float x = 0; x < kCity - 8;) {
                float w = any(9, 20), d = any(9, 14), h = any(8, row % 2 ? 46.f : 24.f), gap = any(1, 6); float3 c = neon[r() % 5]; if (x + w > kCity) break;
                int tall = std::clamp(int((h - 12) / 6), 0, 7), k = int(r() % 16); ubyte4 col{uint8_t(c.x * 255), uint8_t(c.y * 255), uint8_t(c.z * 255), uint8_t(tall << 4 | k)};
                box(s, {x - kCity / 2, 0, z > 0 ? z : z - d}, {x + w - kCity / 2, h, z > 0 ? z + d : z}, col); x += w + gap;
            }
        }
        Shape again = s; houses[0] = put(std::move(s), city); houses[1] = put(std::move(again), city);
        for (int i = 0; i < 2; i++) {  // the beams of the headlights
            Shape b; constexpr int A = 40, L = 14; float z0 = i ? .905f : -.905f; float3 axis = normalize(float3{1, -.045f, i ? .02f : -.02f});
            for (int l = 0; l <= L; l++) for (int a = 0; a <= A; a++) {
                float t = float(l) / L, q = 2 * kPi * float(a) / A, wide = .10f + t * 2.3f; float3 p = float3{4.25f, 1.33f, z0} + axis * (t * 15); p.y += wide * .62f * std::sin(q); p.z += wide * std::cos(q);
                b.v.push_back({p, {0, 0, 0, 32767}, {t, float(a) / A}, {255, 255, 255, 255}});
            }
            for (uint32_t l = 0; l < L; l++) for (uint32_t a = 0; a < A; a++) { uint32_t k = l * (A + 1) + a; b.i.insert(b.i.end(), {k, k + 1, k + A + 2, k, k + A + 2, k + A + 1}); }
            beam[i] = put(std::move(b), beams, true, 5);
        }
        Shape d;
        for (int k = 0; k < 1500; k++) { float3 p{any(0, 1), any(0, 1), any(0, 1)}; uint32_t n = uint32_t(d.v.size()); for (float2 u : {float2{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}) d.v.push_back({p, {0, 0, 0, 32767}, u, {}}); d.i.insert(d.i.end(), {n, n + 1, n + 2, n, n + 2, n + 3}); }
        rainAll = put(std::move(d), rain, false, 7); rm.setLayerMask(rm.getInstance(rainAll), 0xff, 4);
    }
    Entity lampLit;
    void lights() {
        using L = LightManager;
        auto add = [&](L::Builder b) { Entity x = utils::EntityManager::get().create(); all.push_back(x); b.castShadows(false).build(e, x); scene->addEntity(x); return x; };
        for (int i = 0; i < 2; i++) add(L::Builder(L::Type::FOCUSED_SPOT).position({4.3f, 1.33f, i ? .9f : -.9f}).direction(normalize(float3{1, -.10f, i ? .03f : -.03f})).color({1, .93f, .80f}).intensityCandela(1500).falloff(60).spotLightCone(.10f, .42f));
        for (auto& s : street) s = add(L::Builder(L::Type::FOCUSED_SPOT).position({0, 7.5f, 0}).direction({0, -1, 0}).color({1, .72f, .42f}).intensityCandela(700).falloff(26).spotLightCone(.55f, 1.25f));
        const float xs[] = {2.3f, .1f, -2.6f, -9.5f}; for (int k = 0; k < 4; k++) under[k] = add(L::Builder(L::Type::POINT).position({xs[k], .42f, 0}).color({.6f, .1f, 1}).intensityCandela(10).falloff(6));
        // two big soft lights beside the road, so the sides of the truck are seen: warm from one side, cold from the other
        add(L::Builder(L::Type::POINT).position({5.5f, 4.8f, 6.8f}).color({1, .66f, .42f}).intensityCandela(120).falloff(18)); add(L::Builder(L::Type::POINT).position({4.5f, 4.5f, -7.5f}).color({.40f, .58f, 1}).intensityCandela(210).falloff(18));
        add(L::Builder(L::Type::POINT).position({-9, 4.8f, 7}).color({.75f, .35f, 1}).intensityCandela(80).falloff(17)); add(L::Builder(L::Type::POINT).position({-9, 4.8f, -7.5f}).color({.35f, .55f, 1}).intensityCandela(80).falloff(17));
        tail = add(L::Builder(L::Type::POINT).position({-16.6f, 1.1f, 0}).color({1, .04f, .02f}).intensityCandela(12).falloff(9));
        add(L::Builder(L::Type::DIRECTIONAL).direction(normalize(float3{-.5f, -.55f, -.7f})).color({.50f, .62f, 1}).intensity(2.6f));  // a cold edge from the sky
    }
    void looks() {
        view->setScene(scene); view->setCamera(eye); view->setVisibleLayers(0xff, 1 | 2 | 4); below->setScene(scene); below->setCamera(eyeBelow); below->setVisibleLayers(0xff, 1);
        eye->setExposure(1.f); eyeBelow->setExposure(1.f); below->setPostProcessingEnabled(false); below->setShadowingEnabled(false); view->setShadowingEnabled(false);
        FogOptions f; f.enabled = true; f.distance = 5; f.cutOffDistance = 400; f.maximumOpacity = .96f; f.height = 0; f.heightFalloff = .11f; f.color = {.036f, .030f, .060f}; f.density = .034f; view->setFogOptions(f); below->setFogOptions(f);
        BloomOptions b; b.enabled = true; b.strength = .22f; b.levels = 7; b.resolution = 384; b.threshold = true; view->setBloomOptions(b);
        VignetteOptions v; v.enabled = true; v.midPoint = .62f; v.roundness = .5f; v.feather = .7f; view->setVignetteOptions(v);
        PBRNeutralToneMapper tone; grade = ColorGrading::Builder().toneMapper(&tone).contrast(1.06f).saturation(1.08f).build(e); view->setColorGrading(grade);
        view->setRenderQuality({.hdrColorBuffer = QualityLevel::MEDIUM}); view->setAntiAliasing(AntiAliasing::FXAA); view->setDithering(Dithering::TEMPORAL); view->setAmbientOcclusionOptions({}); quality(2);
    }

    // ------------------------------------------------------------ size and care
    void freeMirror() { if (mirrorTarget) { e.destroy(mirrorTarget); e.destroy(mirror); e.destroy(mirrorDepth); mirrorTarget = nullptr; } }
    void quality(int l) {
        const bool exact = l == 3; level = std::clamp(l, 0, 2); DynamicResolutionOptions d; d.enabled = !exact; d.homogeneousScaling = true; d.quality = QualityLevel::MEDIUM; d.sharpness = .6f;
        const float top[] = {.5f, .7f, 1}, low[] = {.35f, .45f, .5f}; d.maxScale = float2(top[level]); d.minScale = float2(low[level]); view->setDynamicResolutionOptions(d);
        view->setMultiSampleAntiAliasingOptions({.enabled = level > 0, .sampleCount = 4});
        if (rainAll) { auto& rm = e.getRenderableManager(); rm.setLayerMask(rm.getInstance(rainAll), 0xff, level ? 4 : 0); }
        if (width) resize(width, height);
    }
    void resize(int w, int h) {
        width = w; height = h; view->setViewport({0, 0, uint32_t(w), uint32_t(h)}); freeMirror();
        const float part = std::min(level == 2 ? .5f : level ? .35f : .25f, 900.f / float(std::max(w, h))); uint32_t mw = uint32_t(std::max(64.f, float(w) * part)), mh = uint32_t(std::max(64.f, float(h) * part));
        mirror = Texture::Builder().width(mw).height(mh).levels(6).format(Texture::InternalFormat::R11F_G11F_B10F).usage(Texture::Usage::COLOR_ATTACHMENT | Texture::Usage::SAMPLEABLE | Texture::Usage::GEN_MIPMAPPABLE).build(e);
        mirrorDepth = Texture::Builder().width(mw).height(mh).levels(1).format(Texture::InternalFormat::DEPTH32F).usage(Texture::Usage::DEPTH_ATTACHMENT).build(e);
        mirrorTarget = RenderTarget::Builder().texture(RenderTarget::AttachmentPoint::COLOR, mirror).texture(RenderTarget::AttachmentPoint::DEPTH, mirrorDepth).build(e);
        below->setRenderTarget(mirrorTarget); below->setViewport({0, 0, mw, mh});
        road->setParameter("mirror", mirror, TextureSampler(TextureSampler::MinFilter::LINEAR_MIPMAP_LINEAR, TextureSampler::MagFilter::LINEAR));
        const double a = double(w) / h; for (Camera* c : {eye, eyeBelow}) if (a < 1) c->setProjection(46, a, .15, 420, Camera::Fov::HORIZONTAL); else c->setProjection(40, a, .15, 420, Camera::Fov::VERTICAL);
    }

    // ------------------------------------------------------------ every picture
    // How far out a line from `from` leaves a box. 0 when it never goes through it
    static float leaves(float3 from, float3 d, float3 a, float3 b) {
        float in = 0, out = 1e9f;
        for (int k = 0; k < 3; k++) {
            if (std::abs(d[k]) < 1e-5f) { if (from[k] < a[k] || from[k] > b[k]) return 0; continue; }
            float t0 = (a[k] - from[k]) / d[k], t1 = (b[k] - from[k]) / d[k]; in = std::max(in, std::min(t0, t1)); out = std::min(out, std::max(t0, t1));
        }
        return in < out ? out : 0;
    }
    void camera(float dt) {
        idle += dt; const float keep = std::exp(-dt * 3.2f); yaw += yawGo * dt; pitch += pitchGo * dt; yawGo *= keep; pitchGo *= keep;
        if (idle > 8) yaw += 5.f * std::min(1.f, (idle - 8) / 3) * dt;  // nobody touches it: a slow walk round the truck
        yaw = std::fmod(yaw + 540, 360.f) - 180; pitch = std::clamp(pitch, -4.f, 78.f); far = std::clamp(far, 3.5f, 26.f);
        const float y = yaw * kPi / 180, p = pitch * kPi / 180, tall = width < height ? 1.12f : 1; float3 d{std::cos(y) * std::cos(p), std::sin(p), std::sin(y) * std::cos(p)};
        float3 to{.9f, 1.55f, 0}; float out = std::max({far * tall, leaves(to, d, {-5.4f, 0, -1.75f}, {5.2f, 4.5f, 1.75f}), leaves(to, d, {-16.6f, 0, -1.75f}, {-1.8f, 4.6f, 1.75f})});
        float3 at = to + d * out; at.y = std::max(at.y, .32f); float3 z = normalize(at - to), x = normalize(cross(float3{0, 1, 0}, z)), up = cross(z, x);
        eye->setModelMatrix(mat4(mat4f(float4(x, 0), float4(up, 0), float4(z, 0), float4(at, 1))));
        auto m = [](float3 v) { return float3{v.x, -v.y, v.z}; };  // the same eye under the road. Its picture comes out left for right
        eyeBelow->setModelMatrix(mat4(mat4f(float4(-m(x), 0), float4(m(up), 0), float4(m(z), 0), float4(m(at), 1))));
        rain->setParameter("eye", at);
    }
    void step(const visuals::Heard& h, bool playing, double seconds) {
        const float dt = float(std::clamp(seconds, 0., .1)); time += dt; on.go(playing ? 1.f : 0.f, .25f, .6f, dt);
        bass.go(playing ? h.move[2] : 0, .03f, .12f, dt); voice.go(playing ? h.move[3] : 0, .05f, .2f, dt); loud.go(playing ? h.level : 0, .06f, .3f, dt); rush.go(playing ? h.rush : 0, .4f, .8f, dt); turn = h.move[0];
        for (size_t k = 0; k < 16; k++) { int n = 0; for (size_t i = k * 26; i < k * 26 + 26; i++) n += h.picture[i]; bands[k].go(playing ? float(n) / 26 / 255 : 0, .04f, .18f, dt); }
        speed += (on.now * (17 + 9 * std::clamp(rush.now, -.4f, 1.f)) - speed) * (1 - std::exp(-dt / 1.4f)); dist += speed * dt;
        const double loop = 672;  // the road pattern, the paint, the lamps and the posts all fit into this many meters, so numbers stay small and nothing jumps
        const float gone = float(std::fmod(dist, loop)); const float4 music{bass.now, voice.now, loud.now, float(std::fmod(dist * .08, 1.) )};
        for (size_t k = 0; k < wheels.size(); k++) place(wheels[k].e, mat4f::translation(wheels[k].at) * mat4f::rotation(-float(std::fmod(dist / kWheel, 2 * std::numbers::pi)), float3{0, 0, 1}));
        for (auto* i : part) { i->setParameter("music", music); i->setParameter("dist", gone); }
        for (auto* i : {pole, poleLight}) { i->setParameter("music", music); i->setParameter("dist", gone); }
        const float t = float(std::fmod(time, 600.));
        for (auto* i : {halos, headHalos, streetHalos, beams, rain}) { i->setParameter("music", music); i->setParameter("time", t); i->setParameter("dist", i == beams ? float(std::fmod(dist + t * 3, 64.)) : float(std::fmod(dist, 26.))); }
        road->setParameter("dist", gone); road->setParameter("time", t); city->setParameter("music", music); float4 b[4]; for (size_t k = 0; k < 16; k++) b[k / 4][k % 4] = bands[k].now; city->setParameter("bands", b, 4);
        const float lampShift = -float(std::fmod(dist, double(kLampGap))), railShift = -float(std::fmod(dist, 4.));
        for (Entity x : {posts, lampLit, postHalos}) place(x, mat4f::translation(float3{lampShift, 0, 0}));
        place(rails, mat4f::translation(float3{railShift, 0, 0})); const float c = -float(std::fmod(dist, double(kCity))); place(houses[0], mat4f::translation(float3{c, 0, 0})); place(houses[1], mat4f::translation(float3{c + kCity, 0, 0}));
        auto& lm = e.getLightManager(); for (int k = 0; k < 6; k++) lm.setPosition(lm.getInstance(street[k]), {lampShift + float(k / 2) * kLampGap - (lampShift < -14 ? 0 : kLampGap), 7.5f, k % 2 ? -12.f : 4.6f});
        for (int k = 0; k < 4; k++) {  // the light under the truck: from violet to gold with the voice, brighter with the bass
            const float v = std::clamp(voice.now + .25f * std::sin(t * .5f + float(k)), 0.f, 1.f); auto i = lm.getInstance(under[k]);
            lm.setColor(i, LinearColor{.42f + .58f * v, .05f + .32f * v, 1 - .95f * v}); lm.setIntensityCandela(i, (3 + 34 * bass.now + 6 * loud.now) * (.35f + .65f * on.now));
        }
        lm.setIntensityCandela(lm.getInstance(tail), 9 + 16 * bass.now); beams->setParameter("tint", float4{float3{1, .93f, .80f} * (1 + .5f * bass.now), 1}); camera(dt);
    }
};

Scene::Scene(Engine& e, const Files& f) : p_(std::make_unique<Impl>(e, f)) {}
Scene::~Scene() = default;
void Scene::resize(int w, int h) { if (w > 0 && h > 0 && (w != p_->width || h != p_->height)) p_->resize(w, h); }
void Scene::drag(float dx, float dy) {
    auto& p = *p_; p.idle = 0; p.yaw += dx * 150; p.pitch += dy * 110; p.yawGo = p.yawGo * .6f + dx * 150 * 60 * .16f; p.pitchGo = p.pitchGo * .6f + dy * 110 * 60 * .10f;
    p.yawGo = std::clamp(p.yawGo, -220.f, 220.f); p.pitchGo = std::clamp(p.pitchGo, -90.f, 90.f);
}
void Scene::pinch(float by) { p_->idle = 0; p_->far /= std::clamp(by, .5f, 2.f); }
void Scene::look(float y, float p, float f) { p_->yaw = y; p_->pitch = p; p_->far = f; p_->yawGo = p_->pitchGo = 0; p_->idle = 0; }
void Scene::quality(int l) { if (l != p_->level) p_->quality(l); }
int Scene::quality() const { return p_->level; }
void Scene::step(const visuals::Heard& h, bool playing, double dt) { p_->step(h, playing, dt); }
void Scene::draw(Renderer& r) {
    if (!p_->mirrorTarget) return;
    r.render(p_->below); p_->mirror->generateMipmaps(p_->e); r.render(p_->view);
}
float Scene::scale() const { return p_->view->getLastDynamicResolutionScale().x; }

}  // namespace hem::rig
