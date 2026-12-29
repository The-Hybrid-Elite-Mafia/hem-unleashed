// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Drawing with Direct2D and DirectWrite. Sizes are in 96-per-inch units; the target's DPI does the scaling.
#pragma once
#include <d2d1_1.h>
#include <dwrite_3.h>
#include <wincodec.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hem::ui {

template <class T>
class Com {
public:
    Com() = default;
    Com(const Com& o) : p_(o.p_) { if (p_) p_->AddRef(); }
    Com(Com&& o) noexcept : p_(std::exchange(o.p_, nullptr)) {}
    ~Com() { reset(); }
    Com& operator=(Com o) noexcept { return std::swap(p_, o.p_), *this; }
    void reset() { if (auto* q = std::exchange(p_, nullptr)) q->Release(); }
    T* get() const { return p_; }
    T* operator->() const { return p_; }
    T** put() { return reset(), &p_; }
    void** voids() { return reinterpret_cast<void**>(put()); }
    explicit operator bool() const { return p_; }

private:
    T* p_ = nullptr;
};

std::wstring wide(std::string_view);
std::string narrow(std::wstring_view);

struct Color {
    uint32_t rgb = 0;
    float a = 1;
    constexpr Color with(float alpha) const { return {rgb, alpha}; }
};

// Every color a skin can change.
struct Skin {
    Color page{0x0B0D10}, bar{0x0F1216}, panel{0x161A20}, raised{0x1C232D}, well{0x05070A}, line{0x2A303C}, edge{0x3A424F}, idle{0x4A5464};
    Color text{0xEEF2F6}, soft{0xAEB8C4}, accent{0x00E5F2}, onAccent{0x0B0D10}, warm{0xFF9A2E}, alarm{0xFF5B52}, good{0x3EDC78}, warn{0xFFD23F}, meter{0x1C5560};
    bool light = false;
};
Skin lightSkin();

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    float r() const { return x + w; }
    float b() const { return y + h; }
    float cx() const { return x + w / 2; }
    float cy() const { return y + h / 2; }
    bool has(float px, float py) const { return px >= x && py >= y && px < r() && py < b(); }
    Rect in(float d) const { return {x + d, y + d, w - 2 * d, h - 2 * d}; }
    Rect in(float dx, float dy) const { return {x + dx, y + dy, w - 2 * dx, h - 2 * dy}; }
    // Cut a piece off one side; what is left stays here.
    Rect cutTop(float n) { Rect c{x, y, w, n}; y += n, h -= n; return c; }
    Rect cutBottom(float n) { h -= n; return {x, b(), w, n}; }
    Rect cutLeft(float n) { Rect c{x, y, n, h}; x += n, w -= n; return c; }
    Rect cutRight(float n) { w -= n; return {r(), y, n, h}; }
};

enum class Face { Body, Display };
struct Font {
    float size = 14;
    int weight = 400;
    Face face = Face::Body;
};
enum class Align { Left, Center, Right };

// Picture held by the canvas.
struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> bgra;  // premultiplied
    Com<ID2D1Bitmap> bmp;
    unsigned owner = 0;
};
using ImagePtr = std::shared_ptr<Image>;

class Canvas {
public:
    Canvas();
    ~Canvas();
    Canvas(const Canvas&) = delete;

    // Point at a target. Call again after the target was lost.
    void attach(ID2D1RenderTarget*);
    ID2D1RenderTarget* target() const { return rt_; }
    ID2D1Factory1* factory() const { return d2d_.get(); }
    IWICImagingFactory* wic() const { return wic_.get(); }

    void clear(Color);
    void fill(Rect, Color, float radius = 0);
    void stroke(Rect, Color, float width = 1, float radius = 0);
    void fade(Rect, Color top, Color bottom);
    void line(float x0, float y0, float x1, float y1, Color, float width = 1, bool round = false);
    void circle(float x, float y, float r, Color, float width = 0);  // width 0 fills it
    void arc(float x, float y, float r, float fromDeg, float sweepDeg, Color, float width);
    void curve(const std::vector<D2D1_POINT_2F>&, Color, float width, Color under, float baseY);
    void text(Rect, std::string_view, Font, Color, Align = Align::Left, bool wrap = false);
    float measure(std::string_view, Font);
    float wrapped(std::string_view, Font, float width);  // height once wrapped
    // Icon drawn on a 24 by 24 grid from path letters (M L H V C Z A). Lines when width is above 0.
    void icon(Rect, const char* path, Color, float lineWidth = 0);
    void image(Rect, const ImagePtr&, float radius = 0, float alpha = 1);  // fills the box, cropped
    void clip(Rect);
    void unclip();

    ImagePtr loadImage(const void* data, size_t bytes, int maxSide);
    ImagePtr loadImage(const std::wstring& file, int maxSide);

private:
    IDWriteTextFormat* format(Font);
    Com<IDWriteTextLayout> layout(std::string_view, Font, float w, float h, bool wrap);
    ID2D1SolidColorBrush* brush(Color);
    ID2D1PathGeometry* path(const char*);
    ImagePtr decode(IWICBitmapDecoder*, int maxSide);

    Com<ID2D1Factory1> d2d_;
    Com<IDWriteFactory5> dw_;
    Com<IDWriteInMemoryFontFileLoader> loader_;
    Com<IDWriteFontCollection1> fonts_;
    Com<IWICImagingFactory> wic_;
    Com<ID2D1StrokeStyle> round_;
    Com<IDWriteInlineObject> dots_;
    ID2D1RenderTarget* rt_ = nullptr;
    unsigned generation_ = 0;
    Com<ID2D1SolidColorBrush> brush_;
    std::map<std::tuple<int, float, int>, Com<IDWriteTextFormat>> formats_;
    std::unordered_map<const char*, Com<ID2D1PathGeometry>> paths_;
};

}  // namespace hem::ui
