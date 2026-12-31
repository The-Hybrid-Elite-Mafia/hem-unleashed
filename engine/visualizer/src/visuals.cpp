// HEM Unleashed visuals. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/visualizer/visuals.h"

#include <GLES3/gl3.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <numbers>

namespace hem::visuals {
namespace {
constexpr double kPi = std::numbers::pi;
}

// ---------- hearing ----------
Ear::Ear() : window_(kWindow), re_(kWindow), im_(kWindow), cos_(kWindow / 2), sin_(kWindow / 2), smooth_(kWindow / 2), swap_(kWindow) {
    for (int i = 0; i < kWindow; ++i) {
        std::uint32_t r = 0;
        for (int b = 0; b < 11; ++b) if (i >> b & 1) r |= 1u << (10 - b);
        swap_[i] = r;
    }
    for (int i = 0; i < kWindow / 2; ++i) cos_[i] = std::cos(2 * kPi * i / kWindow), sin_[i] = -std::sin(2 * kPi * i / kWindow);
    slow_.fill(-120);
    silence();
}

void Ear::reset() {
    std::ranges::fill(smooth_, 0);
    last_ = 0, average_ = .01, since_ = 1;
    slow_.fill(-120), usual_ = 1, loudest_ = -60;
    bass_ = voice_ = push_ = {}, usualMid_ = 0;  // turn_ and way_ stay, or a new song would make the picture jump
    silence(0);
}

void Ear::Hand::go(double to, double up, double down, double ms) {
    first += (1 - std::exp(-ms / (to > first ? up : down))) * (to - first);
    second += (1 - std::exp(-ms / up)) * (first - second);
}

// Bass pulses, voices swirl, drums and guitar push the spin and the clock. Everything leans in fast and lets go slowly.
const Heard& Ear::glide(bool live, double dt) {
    const double s = std::clamp(dt, 0., .1), ms = 1000 * s;
    bass_.go(out_.beat, 35, 150, ms), push_.go(out_.hit, 40, 260, ms);
    voice_.go(live ? std::clamp(.35 + 5 * (out_.mid - usualMid_), 0., 1.) * std::min(1., 4. * out_.level) : 0., 110, 420, ms);
    usualMid_ += (1 - std::exp(-ms / 3000)) * (out_.mid - usualMid_);
    turn_ += s * (.05 + (live ? .10 : 0) + 1.1 * push_.value()), way_ += s * (.45 + .9 * voice_.value());
    const double pulse = std::min(1., 1.5 * bass_.value());
    out_.move = {float(turn_), float(voice_.value() * std::sin(way_)), float(pulse), float(voice_.value())};
    out_.rush = float(0.85 * push_.value() + .35 * pulse - (live ? .2 : 0));
    return out_;
}

const Heard& Ear::silence(double dt) {
    std::fill_n(out_.picture.begin(), 512, std::uint8_t(0));
    std::fill_n(out_.picture.begin() + 512, 512, std::uint8_t(128));
    out_.bass = out_.mid = out_.treble = out_.level = out_.beat = out_.hit = 0;
    return glide(false, dt);
}

const Heard& Ear::step(const float* mono, int count, double rate, double dt) {
    constexpr int n = kWindow;
    const int have = std::clamp(count, 0, n);
    if (have < 16 || rate < 8000) return silence(dt);
    mono += count - have;
    const double steps = std::clamp(dt, .001, .1) * 60;  // the rules below are written for 60 steps a second
    std::ranges::fill(re_, 0);
    std::ranges::fill(im_, 0);
    for (int i = 0; i < have; ++i) {
        const double w = .42 - .5 * std::cos(2 * kPi * i / have) + .08 * std::cos(4 * kPi * i / have);
        const double x = std::isfinite(mono[i]) ? double(mono[i]) : 0;
        re_[swap_[i]] = x * w;
    }
    for (int len = 2; len <= n; len <<= 1) {
        const int h = len / 2, st = n / len;
        for (int i = 0; i < n; i += len)
            for (int k = 0, q = 0; k < h; ++k, q += st) {
                const int u = i + k, v = u + h;
                const double xr = re_[v] * cos_[q] - im_[v] * sin_[q], xi = re_[v] * sin_[q] + im_[v] * cos_[q];
                re_[v] = re_[u] - xr, im_[v] = im_[u] - xi, re_[u] += xr, im_[u] += xi;
            }
    }
    const double keep = std::pow(.68, steps);
    std::array<std::uint8_t, n / 2> loud{};
    // The looks expect 48 kHz: slot i is the pitch i * 48000 / 2048.
    const double per = 48000. / rate;
    for (int i = 0; i < n / 2; ++i) {
        const double at = i * per;
        const int k = int(at);
        double m = 0;
        if (k + 1 < n / 2) {
            const double a = std::hypot(re_[k], im_[k]);
            m = (at == k ? a : a + (at - k) * (std::hypot(re_[k + 1], im_[k + 1]) - a)) / have;
        }
        smooth_[i] = keep * smooth_[i] + (1 - keep) * m;
        const double db = smooth_[i] > 0 ? 20 * std::log10(smooth_[i]) : -200;
        loud[i] = std::uint8_t(std::clamp(std::floor(255 * (db + 92) / 80), 0., 255.));
    }
    // A hit: many slices between 190 and 4500 Hz jump up at once, more than they usually do in this song.
    const auto ease = [&](double a) { return 1 - std::pow(1 - a, steps); };
    double jump = 0, sum = 0;
    for (int b = 0, i = std::max(8, int(std::lround(190 * n / rate))); b < 20; ++b) {
        const int end = std::min(n / 2, std::max(i + 1, int(std::lround(190 * std::pow(4500. / 190, (b + 1) / 20.) * n / rate))));
        double s = 1e-12;
        for (; i < end; ++i) s += (re_[i] * re_[i] + im_[i] * im_[i]) / (double(have) * have);
        sum += s;
        const double db = std::max(-100., 10 * std::log10(s)), up = db - slow_[b];
        jump += std::clamp(up, 0., 18.) / 20;
        slow_[b] += ease(up > 0 ? .30 : .14) * up;
    }
    const double now = 10 * std::log10(sum);
    loudest_ = std::max(now, loudest_ - 4 * steps / 60);
    const double big = std::clamp((now - loudest_ + 26) / 14, 0., 1.) * std::clamp((now + 72) / 12, 0., 1.);  // not for the noise between songs
    const double strike = std::clamp((jump - .7 - .75 * usual_) / (1.6 + .6 * usual_), 0., 1.) * big;
    usual_ += ease(jump > usual_ ? .02 : .03) * (jump - usual_);
    out_.hit = float(std::max(strike, out_.hit * std::exp(-steps * (1000. / 60) / 180)));
    double energy = 0;
    for (int i = 0; i < 512; ++i) {
        out_.picture[i] = std::uint8_t((loud[2 * i] + loud[2 * i + 1]) >> 1);
        const double x = mono[std::int64_t(i) * have / 512];
        const int w = int(std::clamp(std::floor(128 * (1 + (std::isfinite(x) ? x : 0))), 0., 255.));
        out_.picture[512 + i] = std::uint8_t(w);
        energy += (w - 128) / 128. * (w - 128) / 128.;
    }
    const auto part = [&](double lo, double hi) {
        const int a = int(std::ceil(lo * n / 48000)), b = int(std::ceil(std::min(n / 2., hi * n / 48000)));
        double s = 0;
        for (int i = a; i < b; ++i) s += loud[i];
        return s / (255. * std::max(1, b - a));
    };
    const double bass = part(25, 190), rise = std::max(0., bass - last_);
    last_ = bass;
    since_ += steps / 60;
    if (rise > 2 * average_ + .01 && bass > .18 && since_ > .23) out_.beat = 1, since_ = 0;
    else out_.beat = float(out_.beat * std::exp(-steps * (1000. / 60) / 170));
    average_ += (1 - std::pow(.97, steps)) * (rise - average_);
    out_.bass = float(bass), out_.mid = float(part(190, 3000)), out_.treble = float(part(3000, 15000));
    out_.level = float(std::min(1., 3 * std::sqrt(energy / 512)));
    return glide(true, dt);
}

// ---------- the show ----------
Show::Show(std::vector<Item> all, std::set<std::string> photoLooks, std::uint64_t seed) : all_(std::move(all)), photoLooks_(std::move(photoLooks)), random_(seed) {}
void Show::setPhoto(bool there) { if (photo_ != there) photo_ = there, queue_.clear(); }
void Show::setHad(std::set<std::string> ids) { had_ = std::move(ids), queue_.clear(); }
void Show::bringBack(const std::string& id) { out_.erase(id), queue_.clear(); }
void Show::setOnlyLiked(bool on) { if (onlyLiked_ != on) onlyLiked_ = on, queue_.clear(); }
void Show::setVotes(std::set<std::string> liked, std::set<std::string> out) { liked_ = std::move(liked), out_ = std::move(out), queue_.clear(); }
void Show::like(const std::string& id) {
    liked_.insert(id), out_.erase(id);
    if (onlyLiked_) queue_.clear();
}
void Show::nope(const std::string& id) { out_.insert(id), liked_.erase(id); }
void Show::bringBack() { out_.clear(), queue_.clear(); }

bool Show::plays(const Item& i) const {
    if (!photo_ && photoLooks_.contains(i.look)) return false;
    if (broken_.contains(i.look)) return false;
    const auto id = i.id();
    if (out_.contains(id)) return false;
    return !onlyLiked_ || liked_.contains(id);
}

int Show::count() const { return int(std::ranges::count_if(all_, [&](const Item& i) { return plays(i); })); }

void Show::deal() {
    std::vector<int> left;
    for (int i = 0; i < int(all_.size()); ++i) if (plays(all_[size_t(i)])) left.push_back(i);
    if (left.empty() && onlyLiked_) {  // likes that cannot play now, or none yet: everything, not a black screen
        onlyLiked_ = false;
        for (int i = 0; i < int(all_.size()); ++i) if (plays(all_[size_t(i)])) left.push_back(i);
        onlyLiked_ = true;
    }
    std::vector<int> fresh;
    for (const int i : left) if (!had_.contains(all_[size_t(i)].id())) fresh.push_back(i);
    if (!fresh.empty()) left = std::move(fresh);
    else for (const int i : left) had_.erase(all_[size_t(i)].id());  // everyone had a turn: a new round
    std::ranges::shuffle(left, random_);
    std::vector<std::string> recent;
    if (!now_.look.empty()) recent.push_back(now_.look);
    queue_.clear();
    while (!left.empty()) {
        const auto look = [&](int i) -> const std::string& { return all_[size_t(i)].look; };
        auto it = std::ranges::find_if(left, [&](int i) { return std::ranges::find(recent, look(i)) == recent.end(); });
        if (it == left.end()) it = std::ranges::find_if(left, [&](int i) { return recent.empty() || look(i) != recent.back(); });
        if (it == left.end()) it = left.begin();
        queue_.push_back(*it);
        recent.push_back(look(*it));
        if (recent.size() > 5) recent.erase(recent.begin());
        left.erase(it);
    }
    std::ranges::reverse(queue_);  // taken from the back
}

const Item* Show::peek() {
    while (!queue_.empty() && !plays(all_[size_t(queue_.back())]) && (!onlyLiked_ || out_.contains(all_[size_t(queue_.back())].id()))) queue_.pop_back();
    if (queue_.empty()) deal();
    return queue_.empty() ? nullptr : &all_[size_t(queue_.back())];
}

const Item* Show::next() {
    const Item* i = peek();
    if (i) now_ = *i, had_.insert(i->id()), queue_.pop_back();
    return i;
}

const Item* Show::after() {
    if (!peek()) return nullptr;
    for (size_t i = queue_.size() - 1; i-- > 0;) if (!out_.contains(all_[size_t(queue_[i])].id())) return &all_[size_t(queue_[i])];
    return nullptr;
}

const Item* Show::find(const std::string& id) const {
    const auto i = std::ranges::find_if(all_, [&](const Item& x) { return x.id() == id; });
    return i == all_.end() ? nullptr : &*i;
}

const Item* Show::start(const std::string& id) {
    const Item* i = find(id);
    if (i) now_ = *i, had_.insert(id), queue_.clear();
    return i;
}

// ---------- drawing ----------
namespace {
const char* const kVertex = "#version 300 es\nvoid main(){vec2 q=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(q*2.-1.,0,1);}";
const char* const kCopy = "#version 300 es\nprecision highp float;\nuniform sampler2D from,was;uniform vec3 fade;out vec4 o;\n"
                          "void main(){vec2 p=gl_FragCoord.xy/fade.yz;vec3 c=texture(from,p).rgb;if(fade.x>0.)c=mix(c,texture(was,p).rgb,fade.x);o=vec4(c,1.);}";
constexpr unsigned kDone = 0x91B1;  // GL_COMPLETION_STATUS_KHR
void soft() {
    for (const unsigned k : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, k, GL_LINEAR);
    for (const unsigned k : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, k, GL_CLAMP_TO_EDGE);
}
}  // namespace

unsigned Painter::build(unsigned kind, const char* text) {
    const unsigned s = glCreateShader(kind);
    glShaderSource(s, 1, &text, nullptr);
    glCompileShader(s);
    return s;
}

void Painter::start() {
    if (vertex_) return;
    int n = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &n);
    for (int i = 0; i < n; ++i) if (const auto* e = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, unsigned(i))); e && !std::strcmp(e, "GL_KHR_parallel_shader_compile")) canAsk_ = !std::getenv("HEM_VISUALS_NO_ASKING");  // the switch is for tests
    vertex_ = build(GL_VERTEX_SHADER, kVertex);
    const unsigned f = build(GL_FRAGMENT_SHADER, kCopy);
    copy_ = glCreateProgram();
    glAttachShader(copy_, vertex_), glAttachShader(copy_, f), glLinkProgram(copy_), glDeleteShader(f);
    copyFromAt_ = glGetUniformLocation(copy_, "from"), copyWasAt_ = glGetUniformLocation(copy_, "was"), copyFadeAt_ = glGetUniformLocation(copy_, "fade");
    glGenVertexArrays(1, &array_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glGenTextures(1, &audio_), glBindTexture(GL_TEXTURE_2D, audio_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, 512, 2, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr), soft();
    const std::uint8_t none[4] = {};
    glGenTextures(1, &photo_), glBindTexture(GL_TEXTURE_2D, photo_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, none), soft();
    glGenTextures(3, picture_), glGenFramebuffers(3, buffer_);
}

Painter::~Painter() {
    for (auto& [k, p] : programs_) glDeleteProgram(p.id), glDeleteShader(p.shader);
    if (!vertex_) return;
    glDeleteShader(vertex_), glDeleteProgram(copy_), glDeleteVertexArrays(1, &array_), glDeleteTextures(1, &audio_), glDeleteTextures(1, &photo_);
    glDeleteTextures(3, picture_), glDeleteFramebuffers(3, buffer_);
}

void Painter::warm(const std::string& look, const std::string& shader) {
    start();
    if (programs_.contains(look)) return;
    Program p;
    p.shader = build(GL_FRAGMENT_SHADER, shader.c_str());
    p.id = glCreateProgram();
    glProgramParameteri(p.id, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
    glAttachShader(p.id, vertex_), glAttachShader(p.id, p.shader), glLinkProgram(p.id);
    programs_[look] = std::move(p);
}

bool Painter::canAsk() { return start(), canAsk_; }

unsigned Painter::make(const std::string& shader, const std::vector<std::uint8_t>& kept, std::string& why) {
    int ok = 0;
    if (kept.size() > 4) {
        unsigned kind;
        std::memcpy(&kind, kept.data(), 4);
        const unsigned id = glCreateProgram();
        glProgramBinary(id, kind, kept.data() + 4, int(kept.size() - 4));
        while (glGetError() != GL_NO_ERROR) {}
        glGetProgramiv(id, GL_LINK_STATUS, &ok);
        if (ok) return glFinish(), id;
        glDeleteProgram(id);
    }
    const char *v = kVertex, *f = shader.c_str();
    unsigned part[2] = {glCreateShader(GL_VERTEX_SHADER), glCreateShader(GL_FRAGMENT_SHADER)};
    glShaderSource(part[0], 1, &v, nullptr), glShaderSource(part[1], 1, &f, nullptr);
    const unsigned id = glCreateProgram();
    glProgramParameteri(id, GL_PROGRAM_BINARY_RETRIEVABLE_HINT, GL_TRUE);
    for (const unsigned s : part) glCompileShader(s), glAttachShader(id, s);
    glLinkProgram(id);
    glGetProgramiv(id, GL_LINK_STATUS, &ok);
    if (!ok) {
        char text[2048] = "";
        glGetShaderInfoLog(part[1], sizeof text, nullptr, text);
        if (!text[0]) glGetProgramInfoLog(id, sizeof text, nullptr, text);
        why = text[0] ? text : "it would not link";
    }
    for (const unsigned s : part) glDetachShader(id, s), glDeleteShader(s);
    if (!ok) return glDeleteProgram(id), 0u;
    glFinish();  // so the other thread sees all of it
    return id;
}

void Painter::take(const std::string& look, unsigned program) {
    start();
    if (programs_.contains(look)) return glDeleteProgram(program);
    Program p;
    p.id = program;
    programs_[look] = std::move(p);
}

std::map<std::string, float> Painter::sizes_found() const {
    auto s = scales_;
    if (!now_.empty() && most_ >= 1) s[now_] = scale_;
    return s;
}

bool Painter::ready(const std::string& look) {
    const auto it = programs_.find(look);
    if (it == programs_.end()) return false;
    if (it->second.done || !canAsk_) return true;
    int ok = 0;
    glGetProgramiv(it->second.id, kDone, &ok);
    return ok;
}

std::string Painter::finish(Program& p) {
    if (p.done) return {};
    int ok = 0;
    glGetProgramiv(p.id, GL_LINK_STATUS, &ok);
    if (!ok) {
        char why[2048] = "";
        if (p.shader) glGetShaderInfoLog(p.shader, sizeof why, nullptr, why);
        if (!why[0]) glGetProgramInfoLog(p.id, sizeof why, nullptr, why);
        return why[0] ? why : "it would not link";
    }
    if (p.shader) glDeleteShader(p.shader), p.shader = 0;
    int n = 0;
    glGetProgramiv(p.id, GL_ACTIVE_UNIFORMS, &n);
    for (int i = 0; i < n; ++i) {
        char name[128];
        int size;
        unsigned type;
        glGetActiveUniform(p.id, unsigned(i), sizeof name, nullptr, &size, &type, name);
        p.at[name] = glGetUniformLocation(p.id, name);
    }
    p.done = true;
    return {};
}

std::string Painter::use(const std::string& look) {
    const auto it = programs_.find(look);
    if (it == programs_.end()) return "it was never started";
    if (auto why = finish(it->second); !why.empty()) {
        glDeleteProgram(it->second.id), glDeleteShader(it->second.shader);
        programs_.erase(it);
        return why;
    }
    if (!now_.empty() && most_ >= 1) scales_[now_] = scale_;  // on a hot phone it is no measure
    if (const auto m = most_of_.find(look); m != most_of_.end()) m->second = std::min(1.f, m->second * 1.06f);  // it may try a bit more each time
    if (width_ && !now_.empty()) {  // the picture on screen now becomes the one that melts away
        std::swap(picture_[front_], picture_[2]), std::swap(buffer_[front_], buffer_[2]);
        fade_ = 1;
    }
    now_ = look;
    clear_ = true;
    frames_ = 0, spent_ = 0;
    if (const auto s = scales_.find(look); s != scales_.end()) scale_ = s->second;
    return {};
}

void Painter::photo(const std::uint8_t* rgba, int w, int h) {
    start();
    std::vector<std::uint8_t> up(size_t(w) * size_t(h) * 4);
    for (int y = 0; y < h; ++y) std::memcpy(up.data() + size_t(y) * size_t(w) * 4, rgba + size_t(h - 1 - y) * size_t(w) * 4, size_t(w) * 4);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glBindTexture(GL_TEXTURE_2D, photo_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, up.data()), soft();
}

void Painter::screen(int w, int h) { viewW_ = std::max(1, w), viewH_ = std::max(1, h); }
void Painter::setScale(float s) { scale_ = std::clamp(s, .16f, 1.f); }

void Painter::clear() {
    for (int i = 0; i < 2; ++i) glBindFramebuffer(GL_FRAMEBUFFER, buffer_[i]), glClearColor(0, 0, 0, 1), glClear(GL_COLOR_BUFFER_BIT);
    clear_ = false;
}

void Painter::sizes() {
    const float k = std::min({scale_, most_, 1440.f / float(std::min(viewW_, viewH_))});
    const int w = std::max(48, int(std::lround(viewW_ * k))), h = std::max(48, int(std::lround(viewH_ * k)));
    if (w == width_ && h == height_ && !clear_) return;
    const auto room = [&](int i) {
        glBindTexture(GL_TEXTURE_2D, picture_[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr), soft();
        glBindFramebuffer(GL_FRAMEBUFFER, buffer_[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture_[i], 0);
    };
    if (clear_) {
        room(0), room(1);  // the third keeps its own size
        width_ = w, height_ = h;
        return clear();
    }
    // The same look at another size: the picture so far goes along, or looks that draw on top of themselves would start from black.
    const auto across = [&](int from, int to) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, buffer_[from]), glBindFramebuffer(GL_DRAW_FRAMEBUFFER, buffer_[to]);
    };
    const int old = front_, other = front_ ^ 1;
    room(other);
    across(old, other), glBlitFramebuffer(0, 0, width_, height_, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    room(old);
    across(other, old), glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    width_ = w, height_ = h;
}

void Painter::draw(const Heard& h, const Mix& m, double dt) {
    start();
    const auto it = programs_.find(now_);
    if (it == programs_.end() || !viewW_) return;
    int target = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &target);
    // Clearly slower than it should be: draw smaller. Room to spare: draw bigger again, but not back to where it was too slow.
    if (selfScaling_ && dt > 0 && dt < .25) {
        spent_ += dt;
        if (++frames_ >= 24) {
            const double a = spent_ / frames_;
            frames_ = 0, spent_ = 0;
            const auto found = most_of_.find(now_);
            const float top = found == most_of_.end() ? 1.f : found->second;
            if (a > 1.44 * pace_ && scale_ > .16f) most_of_[now_] = std::max(.16f, scale_ * .93f), scale_ = std::max(.16f, scale_ * std::max(.6f, float(1.14 * pace_ / a)));
            else if (a < 1.07 * pace_ && scale_ < top && scale_ < most_) scale_ = std::min(top, scale_ * 1.12f);
        }
    }
    sizes();
    if (calm_) fade_ = 0;
    time_ += std::clamp(dt, 0., .1) * m.speed * std::max(.3f, 1 + std::min(m.shake, 2.f) * h.rush) * (calm_ ? 1 / 3. : 1);  // speed is already in the time, so K_SPEED stays 1
    glDisable(GL_BLEND), glDisable(GL_DEPTH_TEST), glDisable(GL_SCISSOR_TEST), glDisable(GL_CULL_FACE), glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindVertexArray(array_);
    const auto bind = [](unsigned slot, unsigned t) { glActiveTexture(GL_TEXTURE0 + slot), glBindTexture(GL_TEXTURE_2D, t); };
    const Program& p = it->second;
    glUseProgram(p.id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    bind(0, audio_), glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 512, 2, GL_RED, GL_UNSIGNED_BYTE, h.picture.data());
    bind(1, picture_[front_]), bind(2, photo_);
    front_ ^= 1;
    glBindFramebuffer(GL_FRAMEBUFFER, buffer_[front_]), glViewport(0, 0, width_, height_);
    const auto at = [&](const char* n) { const auto u = p.at.find(n); return u == p.at.end() ? -1 : u->second; };
    const auto one = [&](const char* n, float v) { glUniform1f(at(n), v); };  // -1 is ignored
    glUniform2f(at("u_resolution"), float(width_), float(height_));
    one("u_time", float(time_)), one("u_bass", h.bass), one("u_mid", h.mid), one("u_treble", h.treble), one("u_level", h.level), one("u_beat", h.beat);
    glUniform4f(at("u_move"), h.move[0], h.move[1], h.move[2], h.move[3]);
    glUniform1i(at("u_audio"), 0), glUniform1i(at("u_previous"), 1), glUniform1i(at("u_image"), 2);
    one("K_HUE", m.hue), one("K_SPREAD", m.spread), one("K_DRIFT", m.drift), one("K_MIRROR", m.mirror), one("K_TWIST", m.twist);
    one("K_SPIN", m.spin), one("K_ZOOM", m.zoom), one("K_SPEED", 1), one("K_PUNCH", m.punch), one("K_SHAKE", m.shake), one("K_SHINE", m.shine);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    // on the screen, with the last look melting away on top
    glBindFramebuffer(GL_FRAMEBUFFER, unsigned(target)), glViewport(0, 0, viewW_, viewH_);
    glUseProgram(copy_);
    bind(0, picture_[front_]), bind(1, fade_ > 0 ? picture_[2] : picture_[front_]);
    glUniform1i(copyFromAt_, 0), glUniform1i(copyWasAt_, 1), glUniform3f(copyFadeAt_, fade_, float(viewW_), float(viewH_));
    glDrawArrays(GL_TRIANGLES, 0, 3);
    fade_ = std::max(0.f, fade_ - float(std::clamp(dt, 0., .1) / .6));
    glActiveTexture(GL_TEXTURE0);
}

bool Painter::save(const std::string& look, std::vector<std::uint8_t>& to) const {
    const auto it = programs_.find(look);
    if (it == programs_.end() || !it->second.done) return false;
    int n = 0;
    glGetProgramiv(it->second.id, GL_PROGRAM_BINARY_LENGTH, &n);
    if (n <= 0) return false;
    to.resize(size_t(n) + 4);
    unsigned kind = 0;
    glGetProgramBinary(it->second.id, n, nullptr, &kind, to.data() + 4);
    std::memcpy(to.data(), &kind, 4);
    return glGetError() == GL_NO_ERROR;
}

bool Painter::restore(const std::string& look, const std::vector<std::uint8_t>& from) {
    start();
    if (from.size() < 5 || programs_.contains(look)) return false;
    unsigned kind;
    std::memcpy(&kind, from.data(), 4);
    Program p;
    p.id = glCreateProgram();
    glProgramBinary(p.id, kind, from.data() + 4, int(from.size() - 4));
    while (glGetError() != GL_NO_ERROR) {}
    int ok = 0;
    glGetProgramiv(p.id, GL_LINK_STATUS, &ok);
    if (!ok) return glDeleteProgram(p.id), false;  // another driver version: build it from the text again
    programs_[look] = std::move(p);
    return true;
}

}  // namespace hem::visuals
