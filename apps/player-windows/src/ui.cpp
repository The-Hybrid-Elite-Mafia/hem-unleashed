// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "ui.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace hem::ui {

Id id(std::string_view s, uint64_t n) {
    Id h = 1469598103934665603ull ^ (n * 0x9E3779B97F4A7C15ull);
    for (unsigned char ch : s) h = (h ^ ch) * 1099511628211ull;
    return h | 1;
}

void Ui::begin(const Input& i, float w, float h) {
    in = i;
    seen_.clear();
    clips_ = {{0, 0, w, h}};
    again_ = false;
    cursor_ = LoadCursorW(nullptr, IDC_ARROW);
    if (in.pressed) byKeys_ = false, focus_ = 0;
}
void Ui::end() {
    // Tab walks through what is on the screen.
    for (int k : in.keys)
        if (k == VK_TAB && !in.ctrl && !seen_.empty()) {
            auto at = std::find_if(seen_.begin(), seen_.end(), [&](auto& e) { return e.id == focus_; });
            const size_t n = seen_.size();
            const size_t now = at == seen_.end() ? (in.shift ? 0 : n - 1) : size_t(at - seen_.begin());
            focus_ = seen_[(now + (in.shift ? n - 1 : 1)) % n].id;
            byKeys_ = again_ = true;
        }
    if (in.released || !in.down) held_ = 0;
}
bool Ui::inClip(float x, float y) const { return clips_.back().has(x, y); }

bool Ui::press(Id i, Rect r, std::string_view name, std::string_view value) {
    seen_.push_back({i, r, std::string(name), std::string(value)});
    const bool over = hover(r);
    if (over) cursor_ = LoadCursorW(nullptr, IDC_HAND);
    if (over && in.pressed) held_ = i, startX_ = in.x, startY_ = in.y, moved_ = false, focus_ = i;
    bool go = over && in.released && held_ == i;
    if (focus_ == i)
        for (int k : in.keys) go |= k == VK_RETURN || (k == VK_SPACE && byKeys_);
    return go;
}
int Ui::nudge(Id i) {
    int n = 0;
    if (focus_ == i)
        for (int k : in.keys) n += (k == VK_UP || k == VK_RIGHT) - (k == VK_DOWN || k == VK_LEFT);
    return n;
}
void Ui::focusRing(Id i, Rect r, float radius) {
    if (byKeys_ && focus_ == i) c.stroke(r.in(-3), s.text, 2, radius + 3);
}

bool Ui::button(std::string_view name, Rect r, Look look, std::optional<Color> tint, Font f, Id i) {
    if (!i) i = id(name);
    const bool go = press(i, r, name);
    const Color t = tint.value_or(s.accent);
    const bool over = hover(r);
    Color ink = s.text, back = over ? s.raised : s.panel, edge = s.edge;
    if (look == Look::Filled) ink = s.onAccent, back = t, edge = over ? s.text : t;
    else if (look == Look::Chosen) ink = edge = t;
    else if (look == Look::Alarm) ink = edge = s.alarm;
    if (look != Look::Bare) {
        c.fill(r, back, 10);
        c.stroke(r, edge, look == Look::Alarm ? 2.f : 1.f, 10);
    } else {
        if (over) c.fill(r, s.raised, 8);
        ink = tint.value_or(s.text);
    }
    c.text(r.in(8, 0), name, f, ink, Align::Center);
    focusRing(i, r, 10);
    return go;
}
bool Ui::iconButton(std::string_view name, const char* path, Rect r, Color ink, float size, float line, Id i) {
    if (!i) i = id(name);
    const bool go = press(i, r, name);
    if (hover(r)) c.fill(r, s.raised, r.h / 2);
    c.icon({r.cx() - size / 2, r.cy() - size / 2, size, size}, path, ink, line);
    focusRing(i, r, r.h / 2);
    return go;
}
bool Ui::toggle(std::string_view name, Rect r, bool& on, Color tint) {
    const Id i = id(name, 7);
    const bool go = press(i, r, name, on ? "On" : "Off");
    if (go) on = !on, again_ = true;
    const Rect b{r.cx() - 25, r.cy() - 14, 50, 28};
    c.fill(b, on ? tint : s.idle, 14);
    c.circle(on ? b.r() - 14 : b.x + 14, b.cy(), 10, on ? s.onAccent : s.text);
    focusRing(i, b, 14);
    return go;
}
bool Ui::tab(std::string_view name, Rect r, bool on, Color tint) {
    const Id i = id(name, 9);
    const bool go = press(i, r, name, on ? "Chosen" : "");
    c.text(r, name, {15, 600}, on ? tint : hover(r) ? s.text : s.text, Align::Center);
    if (on) c.fill({r.x, r.b() - 3, r.w, 3}, tint);
    focusRing(i, r.in(4), 6);
    return go;
}

bool Ui::songShape(Rect r, const std::vector<float>& shape, float at, float& to, bool enabled) {
    const Id i = id("Place in the song");
    press(i, r, "Place in the song", clockText(0));
    bool done = false;
    float show = at;
    if (enabled && held_ == i) {
        show = to = std::clamp((in.x - r.x) / r.w, 0.f, 1.f);
        done = in.released;
    } else if (const int n = nudge(i); enabled && n) to = std::clamp(at + float(n) * 0.02f, 0.f, 1.f), done = true;
    const int n = std::max(1, int(r.w / 5.2f));
    const float gap = n > 1 ? (r.w - 3) / float(n - 1) : 0;
    const int here = std::clamp(int(show * float(n)), 0, n - 1);
    for (int k = 0; k < n; ++k) {
        float v = 0;
        const size_t z = shape.size();
        for (size_t q = z * size_t(k) / size_t(n), e = std::max(q + 1, z * size_t(k + 1) / size_t(n)); q < std::min(e, z); ++q) v = std::max(v, shape[q]);
        const float h = std::max(3.f, std::min(1.f, v) * r.h);
        c.fill({r.x + float(k) * gap, r.cy() - h / 2, 3, h}, k == here ? s.warm : k < here ? s.accent : s.idle, 1.5f);
    }
    focusRing(i, r, 6);
    return done;
}

bool Ui::knob(std::string_view name, std::string_view value, Rect r, float& turn, float from, Color tint, float size, bool big) {
    const Id i = id(name, uint64_t(r.x) * 4096 + uint64_t(r.y));
    const Rect k{r.cx() - size / 2, r.y + 20, size, size};
    press(i, k, name, value);
    bool changed = false;
    if (held_ == i) {
        cursor_ = LoadCursorW(nullptr, IDC_SIZENS);
        if (in.pressed) startV_ = turn;
        const float v = std::clamp(startV_ + (startY_ - in.y) / (in.shift ? 1200.f : 200.f), 0.f, 1.f);
        if (v != turn && (in.y != startY_)) turn = v, changed = true;
    }
    if (hover(k) && in.wheel != 0) turn = std::clamp(turn + in.wheel * (in.shift ? .002f : .02f), 0.f, 1.f), changed = true, in.wheel = 0;
    if (const int n = nudge(i)) turn = std::clamp(turn + float(n) * .01f, 0.f, 1.f), changed = true;
    c.text({r.x - 20, r.y, r.w + 40, 18}, name, {big ? 14.f : 13.f}, s.soft, Align::Center);
    const float u = size / 100, x = k.cx(), y = k.cy();
    c.arc(x, y, 43 * u, 135, 270, s.line, 6 * u);
    c.arc(x, y, 43 * u, 135 + 270 * from, 270 * (turn - from), tint, 6 * u);
    c.circle(x, y, 34 * u, s.raised);
    c.circle(x, y, 35 * u, s.idle, 1.2f * u);
    const auto ray = [&](float deg, float d) {
        const float a = deg * std::numbers::pi_v<float> / 180;
        return D2D1::Point2F(x + d * u * std::cos(a), y + d * u * std::sin(a));
    };
    for (int t = 0; t < 18; ++t) {
        const auto a = ray(float(t) * 20, 30), b = ray(float(t) * 20, 33);
        c.line(a.x, a.y, b.x, b.y, s.idle, 1.5f * u);
    }
    c.circle(x, y, 28 * u, s.well, 2 * u);
    const auto a = ray(135 + 270 * turn, 10), b = ray(135 + 270 * turn, 25);
    c.line(a.x, a.y, b.x, b.y, s.text, 5 * u, true);
    c.text({r.x - 20, k.b() + 2, r.w + 40, 20}, value, {big ? 15.f : 13.f, 600}, s.text, Align::Center);
    focusRing(i, k, size / 2);
    return changed;
}

bool Ui::fader(std::string_view name, std::string_view value, Rect r, float& v, float range, float step, Color tint) {
    const Id i = id(name, uint64_t(r.x) + 77);
    c.text({r.x, r.y, r.w, 18}, value, {13, 600}, v == 0 ? s.text : tint, Align::Center);
    c.text({r.x, r.b() - 18, r.w, 18}, name, {13}, s.soft, Align::Center);
    const Rect t{r.x, r.y + 20, r.w, r.h - 40};
    const float top = t.y + 12, run = t.h - 24;
    const float cap = top + run * (0.5f - v / (2 * range));
    const bool click = press(i, t, name, value);
    bool changed = false;
    if (held_ == i) {
        if (in.pressed) startV_ = v;
        if (std::abs(in.y - startY_) > 2) moved_ = true;
        if (moved_) {
            const float to = std::clamp(startV_ - (in.y - startY_) / run * 2 * range, -range, range);
            changed = to != v, v = to;
        }
    }
    int n = nudge(i);
    if (click && !moved_ && std::abs(in.y - cap) > 13) n += in.y < cap ? 1 : -1;
    if (hover(t) && in.wheel != 0) n += in.wheel > 0 ? 1 : -1, in.wheel = 0;
    if (n) v = std::clamp(v + float(n) * step, -range, range), changed = true;
    const float x = t.cx();
    for (int k = 0; k < 5; ++k) c.line(x - 9, top + run * float(k) / 4, x + 9, top + run * float(k) / 4, s.edge);
    c.fill({x - 3, top - 3, 6, run + 6}, s.well, 3);
    c.stroke({x - 3, top - 3, 6, run + 6}, s.edge, 1, 3);
    const float y = top + run * (0.5f - v / (2 * range));
    c.line(x, top + run / 2, x, y, tint, 4);
    const float w = std::min(30.f, r.w - 4);
    c.fill({x - w / 2, y - 12, w, 24}, s.idle, 5);
    c.stroke({x - w / 2, y - 12, w, 24}, s.soft, 1, 5);
    c.line(x - w / 2, y, x + w / 2, y, tint, 3);
    focusRing(i, {x - w / 2, y - 12, w, 24}, 5);
    return changed;
}

bool Ui::slider(std::string_view name, Rect r, float& v, float from, Color tint) {
    const Id i = id(name, 5);
    press(i, r, name, std::to_string(int(std::lround(v * 100))) + "%");
    bool changed = false;
    const float x0 = r.x + 9, run = r.w - 18, y = r.cy();
    if (held_ == i) {
        const float to = std::clamp((in.x - x0) / run, 0.f, 1.f);
        changed = to != v, v = to;
    }
    if (const int n = nudge(i)) v = std::clamp(v + float(n) * .01f, 0.f, 1.f), changed = true;
    c.line(x0, y, x0 + run, y, s.edge, 6, true);
    c.line(x0, y, x0 + run, y, s.well, 4, true);
    c.line(x0 + run * from, y, x0 + run * v, y, tint, 4);
    const Rect cap{x0 + run * v - 9, y - 13, 18, 26};
    c.fill(cap, s.idle, 5);
    c.stroke(cap, s.soft, 1, 5);
    focusRing(i, cap, 5);
    return changed;
}
void Ui::cover(Rect r, const ImagePtr& i, float radius) {
    if (i) c.image(r, i, radius);
    else {
        c.fill(r, s.well, radius);
        const float k = std::min(r.w, r.h) * (r.w > 200 ? .25f : .5f);
        c.icon({r.cx() - k / 2, r.cy() - k / 2, k, k}, icons::note, s.idle);
    }
    if (radius > 0) c.stroke(r, s.edge, 1, radius);
}

void Ui::list(Id i, Rect r, size_t rows, float rh, const std::function<void(size_t, Rect)>& row) {
    float& at = mem(i);
    const float full = float(rows) * rh, most = std::max(0.f, full - r.h);
    if (hover(r) && in.wheel != 0) at -= in.wheel * rh * 3, in.wheel = 0;
    if (jump_ && jump_->first == i) {
        const float want = float(jump_->second) * rh;
        if (want < at || want + rh > at + r.h) at = want - (r.h - rh) / 2;
        jump_.reset();
    }
    const Rect track{r.r() - 12, r.y, 12, r.h};
    const float th = most > 0 ? std::max(36.f, r.h * r.h / full) : 0;
    const Id bar = i ^ 0x5bd1e995;
    if (most > 0) {
        if (hover(track) && in.pressed) {
            const float y = r.y + (r.h - th) * at / most;
            held_ = bar, startV_ = in.y >= y && in.y <= y + th ? in.y - y : th / 2;
        }
        if (held_ == bar) at = most * (in.y - startV_ - r.y) / (r.h - th);
    }
    at = std::clamp(at, 0.f, most);
    c.clip(r);
    clips_.push_back(r);
    const float w = most > 0 ? r.w - 12 : r.w;
    for (size_t k = size_t(at / rh); k < rows && float(k) * rh < at + r.h; ++k) row(k, {r.x, r.y + float(k) * rh - at, w, rh});
    clips_.pop_back();
    if (most > 0) c.fill({track.x + 3, r.y + (r.h - th) * at / most, 6, th}, held_ == bar || hover(track) ? s.soft : s.idle, 3);
    c.unclip();
}

std::string clockText(double sec) {
    const long t = long(std::max(0.0, sec));
    char b[32];
    if (t >= 3600) std::snprintf(b, sizeof b, "%ld:%02ld:%02ld", t / 3600, t / 60 % 60, t % 60);
    else std::snprintf(b, sizeof b, "%ld:%02ld", t / 60, t % 60);
    return b;
}
std::string hzText(double f) {
    char b[32];
    if (f < 1000) std::snprintf(b, sizeof b, "%.0f", f);
    else if (f >= 10000 || std::fmod(f / 1000, 1.0) < .05) std::snprintf(b, sizeof b, "%.0fK", f / 1000);
    else std::snprintf(b, sizeof b, "%.1fK", f / 1000);
    return b;
}
std::string signedText(double v, int d) {
    if (std::abs(v) < .5 * std::pow(10.0, -d)) return "0";
    char b[32];
    std::snprintf(b, sizeof b, "%+.*f", d, v);
    return b;
}

}  // namespace hem::ui
