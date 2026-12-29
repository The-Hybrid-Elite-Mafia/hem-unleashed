// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Controls. The whole window is drawn again each time from the current state, so a control can never show old news.
#pragma once
#include <functional>
#include <optional>

#include "canvas.h"
#include "icons.h"

namespace hem::ui {

// What happened since the last drawing.
struct Input {
    float x = -1e4f, y = -1e4f;
    bool down = false, pressed = false, released = false, doubled = false, right = false;
    bool shift = false, ctrl = false;
    float wheel = 0;               // notches, up is positive
    std::vector<int> keys;         // virtual key codes
    std::u32string typed;
};

using Id = uint64_t;
Id id(std::string_view name, uint64_t n = 0);

enum class Look { Plain, Filled, Chosen, Alarm, Bare };

class Ui {
public:
    Canvas& c;
    Skin s;
    Input in;

    explicit Ui(Canvas& canvas) : c(canvas) {}
    void begin(const Input& i, float w, float h);
    void end();
    bool wantsRedraw() const { return again_; }
    void redraw() { again_ = true; }
    HCURSOR cursor() const { return cursor_; }
    // Everything drawn this round, for the keyboard, screen readers and the tests.
    struct Seen {
        Id id;
        Rect box;
        std::string name, value;
    };
    const std::vector<Seen>& seen() const { return seen_; }

    // Basics for new controls.
    bool hover(Rect r) const { return in.x > -1e3f && r.has(in.x, in.y) && inClip(in.x, in.y); }
    bool press(Id, Rect, std::string_view name, std::string_view value = {});  // true on click, Space or Enter
    bool held(Id i) const { return held_ == i; }
    void focusRing(Id, Rect, float radius);

    bool button(std::string_view name, Rect, Look = Look::Plain, std::optional<Color> tint = {}, Font = {14, 600}, Id = 0);
    bool iconButton(std::string_view name, const char* path, Rect, Color, float size = 24, float line = 0, Id = 0);
    bool toggle(std::string_view name, Rect, bool& on, Color tint);
    bool tab(std::string_view name, Rect, bool on, Color tint);
    // Each returns true when it changed the value (0 to 1).
    bool songShape(Rect, const std::vector<float>& shape, float at, float& to, bool enabled);
    bool knob(std::string_view name, std::string_view value, Rect, float& turn, float from, Color tint, float size, bool big = false);
    bool fader(std::string_view name, std::string_view value, Rect, float& v, float range, float step, Color tint);
    bool slider(std::string_view name, Rect, float& v, float from, Color tint);
    void cover(Rect, const ImagePtr&, float radius = 6);
    // A scrolling list that only draws the rows you can see.
    void list(Id, Rect, size_t rows, float rowHeight, const std::function<void(size_t, Rect)>& row);
    void scrollTo(Id list, size_t row) { jump_ = {list, row}; }

private:
    bool inClip(float x, float y) const;
    float& mem(Id i) { return memory_[i]; }

    std::vector<Seen> seen_;
    std::vector<Rect> clips_;
    std::unordered_map<Id, float> memory_;
    std::optional<std::pair<Id, size_t>> jump_;
    Id held_ = 0, focus_ = 0;
    float startV_ = 0, startX_ = 0, startY_ = 0, dragged_ = 0;
    bool moved_ = false, again_ = false, byKeys_ = false;
    HCURSOR cursor_ = nullptr;
    int nudge(Id);
};

std::string clockText(double seconds);
std::string hzText(double f);
std::string signedText(double v, int digits = 0);

}  // namespace hem::ui
