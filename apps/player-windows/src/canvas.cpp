// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "canvas.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <stdexcept>

#include "../res/resource.h"

namespace hem::ui {
namespace {
void must(HRESULT hr, const char* what) {
    if (FAILED(hr)) throw std::runtime_error(what);
}
D2D1_COLOR_F f(Color c) { return D2D1::ColorF(c.rgb, c.a); }
D2D1_RECT_F f(Rect r) { return D2D1::RectF(r.x, r.y, r.r(), r.b()); }

// Part of an ellipse as smooth curves, angles in radians. The figure must already be at the start point.
void addArc(ID2D1GeometrySink* s, float cx, float cy, float rx, float ry, float from, float sweep) {
    const int n = std::max(1, int(std::ceil(std::abs(sweep) / 1.6f)));
    const float d = sweep / float(n), k = 4.f / 3 * std::tan(d / 4);
    for (int i = 0; i < n; ++i) {
        const float a = from + d * float(i), b = a + d;
        s->AddBezier(D2D1::BezierSegment({cx + rx * (std::cos(a) - k * std::sin(a)), cy + ry * (std::sin(a) + k * std::cos(a))},
                                         {cx + rx * (std::cos(b) + k * std::sin(b)), cy + ry * (std::sin(b) - k * std::cos(b))},
                                         {cx + rx * std::cos(b), cy + ry * std::sin(b)}));
    }
}
}  // namespace

std::wstring wide(std::string_view s) {
    std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size()));
    return w;
}
std::string narrow(std::wstring_view w) {
    std::string s(size_t(WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr)), 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr);
    return s;
}
Skin lightSkin() {
    Skin s;
    s.page = {0xF2F4F7}, s.bar = {0xE6EAEF}, s.panel = {0xFFFFFF}, s.raised = {0xDDE4EC}, s.well = {0xE3E8EE}, s.line = {0xD0D7E0};
    s.edge = {0xB4BECA}, s.idle = {0x98A4B3}, s.text = {0x12161C}, s.soft = {0x4A5563}, s.accent = {0x007B86}, s.onAccent = {0xFFFFFF};
    s.warm = {0xB35300}, s.alarm = {0xC4281F}, s.good = {0x157F3D}, s.warn = {0x9A7400}, s.meter = {0x9CCDD3}, s.light = true;
    return s;
}

Canvas::Canvas() {
    must(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), nullptr, d2d_.voids()), "Direct2D is missing");
    must(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5), reinterpret_cast<IUnknown**>(dw_.put())), "DirectWrite is missing");
    must(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, __uuidof(IWICImagingFactory), wic_.voids()), "Picture support is missing");
    must(d2d_->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND), nullptr, 0,
                                 round_.put()),
         "Direct2D strokes");
    must(dw_->CreateInMemoryFontFileLoader(loader_.put()), "Font loader");
    must(dw_->RegisterFontFileLoader(loader_.get()), "Font loader");
    Com<IDWriteFontSetBuilder1> set;
    must(dw_->CreateFontSetBuilder(set.put()), "Font set");
    HMODULE me = GetModuleHandleW(nullptr);
    for (int id = FONT_FIRST; id <= FONT_LAST; ++id) {
        HRSRC r = FindResourceW(me, MAKEINTRESOURCEW(id), RT_RCDATA);
        if (!r) throw std::runtime_error("A font is missing from the program");
        Com<IDWriteFontFile> file;
        must(loader_->CreateInMemoryFontFileReference(dw_.get(), LockResource(LoadResource(me, r)), SizeofResource(me, r), nullptr, file.put()), "Font file");
        must(set->AddFontFile(file.get()), "Font file");
    }
    Com<IDWriteFontSet> done;
    must(set->CreateFontSet(done.put()), "Font set");
    must(dw_->CreateFontCollectionFromFontSet(done.get(), fonts_.put()), "Font collection");
}
Canvas::~Canvas() {
    if (dw_ && loader_) dw_->UnregisterFontFileLoader(loader_.get());
}

void Canvas::attach(ID2D1RenderTarget* rt) {
    rt_ = rt;
    ++generation_;
    brush_.reset();
    if (rt_) {
        rt_->CreateSolidColorBrush(D2D1::ColorF(0), brush_.put());
        rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    }
}
ID2D1SolidColorBrush* Canvas::brush(Color c) {
    brush_->SetColor(f(c));
    return brush_.get();
}
void Canvas::clear(Color c) { rt_->Clear(f(c)); }
void Canvas::fill(Rect r, Color c, float radius) {
    if (r.w <= 0 || r.h <= 0) return;
    if (radius > 0) rt_->FillRoundedRectangle(D2D1::RoundedRect(f(r), radius, radius), brush(c));
    else rt_->FillRectangle(f(r), brush(c));
}
void Canvas::stroke(Rect r, Color c, float w, float radius) {
    r = r.in(w / 2);
    if (radius > 0) rt_->DrawRoundedRectangle(D2D1::RoundedRect(f(r), radius, radius), brush(c), w);
    else rt_->DrawRectangle(f(r), brush(c), w);
}
void Canvas::fade(Rect r, Color a, Color b) {
    const D2D1_GRADIENT_STOP s[] = {{0, f(a)}, {1, f(b)}};
    Com<ID2D1GradientStopCollection> c;
    Com<ID2D1LinearGradientBrush> g;
    if (FAILED(rt_->CreateGradientStopCollection(s, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, c.put()))) return;
    if (FAILED(rt_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({r.x, r.y}, {r.x, r.b()}), D2D1::BrushProperties(), c.get(), g.put()))) return;
    rt_->FillRectangle(f(r), g.get());
}
void Canvas::line(float x0, float y0, float x1, float y1, Color c, float w, bool round) {
    rt_->DrawLine({x0, y0}, {x1, y1}, brush(c), w, round ? round_.get() : nullptr);
}
void Canvas::circle(float x, float y, float r, Color c, float w) {
    const auto e = D2D1::Ellipse({x, y}, r, r);
    if (w > 0) rt_->DrawEllipse(e, brush(c), w);
    else rt_->FillEllipse(e, brush(c));
}
void Canvas::arc(float x, float y, float r, float from, float sweep, Color c, float w) {
    if (std::abs(sweep) < 0.05f) return;
    if (sweep < 0) from += sweep, sweep = -sweep;
    sweep = std::min(sweep, 359.9f);
    const float a0 = from * std::numbers::pi_v<float> / 180;
    Com<ID2D1PathGeometry> g;
    Com<ID2D1GeometrySink> s;
    if (FAILED(d2d_->CreatePathGeometry(reinterpret_cast<ID2D1PathGeometry**>(g.put()))) || FAILED(g->Open(s.put()))) return;
    s->BeginFigure({x + r * std::cos(a0), y + r * std::sin(a0)}, D2D1_FIGURE_BEGIN_HOLLOW);
    addArc(s.get(), x, y, r, r, a0, sweep * std::numbers::pi_v<float> / 180);
    s->EndFigure(D2D1_FIGURE_END_OPEN);
    s->Close();
    rt_->DrawGeometry(g.get(), brush(c), w);
}
void Canvas::curve(const std::vector<D2D1_POINT_2F>& p, Color c, float w, Color under, float baseY) {
    if (p.size() < 2) return;
    for (int pass = under.a > 0 ? 0 : 1; pass < 2; ++pass) {
        Com<ID2D1PathGeometry> g;
        Com<ID2D1GeometrySink> s;
        if (FAILED(d2d_->CreatePathGeometry(reinterpret_cast<ID2D1PathGeometry**>(g.put()))) || FAILED(g->Open(s.put()))) return;
        s->BeginFigure(p[0], pass ? D2D1_FIGURE_BEGIN_HOLLOW : D2D1_FIGURE_BEGIN_FILLED);
        s->AddLines(p.data() + 1, UINT32(p.size() - 1));
        if (!pass) s->AddLine({p.back().x, baseY}), s->AddLine({p.front().x, baseY});
        s->EndFigure(pass ? D2D1_FIGURE_END_OPEN : D2D1_FIGURE_END_CLOSED);
        s->Close();
        if (pass) rt_->DrawGeometry(g.get(), brush(c), w, round_.get());
        else rt_->FillGeometry(g.get(), brush(under));
    }
}

IDWriteTextFormat* Canvas::format(Font o) {
    auto& t = formats_[{o.weight, o.size, int(o.face)}];
    if (!t) {
        must(dw_->CreateTextFormat(o.face == Face::Body ? L"Saira HEM" : L"Saira HEM Display", fonts_.get(), DWRITE_FONT_WEIGHT(o.weight), DWRITE_FONT_STYLE_NORMAL,
                                   DWRITE_FONT_STRETCH_NORMAL, o.size, L"", t.put()),
             "Text format");
    }
    return t.get();
}
Com<IDWriteTextLayout> Canvas::layout(std::string_view s, Font o, float w, float h, bool wrap) {
    Com<IDWriteTextLayout> l;
    const auto t = wide(s);
    auto* fm = format(o);
    if (FAILED(dw_->CreateTextLayout(t.data(), UINT32(t.size()), fm, std::max(0.f, w), std::max(0.f, h), l.put()))) return l;
    l->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    if (!wrap) {
        DWRITE_TRIMMING cut{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        if (!dots_) dw_->CreateEllipsisTrimmingSign(fm, dots_.put());
        l->SetTrimming(&cut, dots_.get());
    }
    return l;
}
void Canvas::text(Rect r, std::string_view s, Font o, Color c, Align a, bool wrap) {
    if (s.empty() || r.w <= 0) return;
    auto l = layout(s, o, r.w, r.h, wrap);
    if (!l) return;
    l->SetTextAlignment(a == Align::Left ? DWRITE_TEXT_ALIGNMENT_LEADING : a == Align::Center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_TRAILING);
    l->SetParagraphAlignment(wrap ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    rt_->DrawTextLayout({r.x, r.y}, l.get(), brush(c), D2D1_DRAW_TEXT_OPTIONS_NONE);
}
float Canvas::measure(std::string_view s, Font o) {
    auto l = layout(s, o, 1e5f, 100, false);
    DWRITE_TEXT_METRICS m{};
    if (l) l->GetMetrics(&m);
    return m.widthIncludingTrailingWhitespace;
}
float Canvas::wrapped(std::string_view s, Font o, float w) {
    auto l = layout(s, o, w, 1e5f, true);
    DWRITE_TEXT_METRICS m{};
    if (l) l->GetMetrics(&m);
    return m.height;
}

ID2D1PathGeometry* Canvas::path(const char* d) {
    auto& g = paths_[d];
    if (g) return g.get();
    Com<ID2D1GeometrySink> s;
    must(d2d_->CreatePathGeometry(reinterpret_cast<ID2D1PathGeometry**>(g.put())), "Icon");
    must(g->Open(s.put()), "Icon");
    s->SetFillMode(D2D1_FILL_MODE_WINDING);
    const char* p = d;
    float x = 0, y = 0, sx = 0, sy = 0;
    char op = 0;
    bool open = false;
    auto num = [&] {
        while (*p == ' ' || *p == ',') ++p;
        char* e;
        // One dot per number, so "2.5.5" reads as 2.5 and .5.
        const char* q = p;
        if (*q == '-' || *q == '+') ++q;
        bool dot = false;
        std::string t(p, q);
        while ((*q >= '0' && *q <= '9') || (*q == '.' && !dot)) dot |= *q == '.', t += *q++;
        const float v = std::strtof(t.c_str(), &e);
        p = q;
        return v;
    };
    auto flag = [&] {
        while (*p == ' ' || *p == ',') ++p;
        return *p++ == '1';
    };
    while (true) {
        while (*p == ' ' || *p == ',') ++p;
        if (!*p) break;
        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) op = *p++;
        const bool rel = op >= 'a';
        const float ox = rel ? x : 0, oy = rel ? y : 0;
        switch (op & ~32) {
            case 'M':
                if (open) s->EndFigure(D2D1_FIGURE_END_OPEN);
                x = ox + num(), y = oy + num();
                sx = x, sy = y;
                s->BeginFigure({x, y}, D2D1_FIGURE_BEGIN_FILLED);
                open = true;
                op = rel ? 'l' : 'L';
                break;
            case 'L': x = ox + num(), y = oy + num(), s->AddLine({x, y}); break;
            case 'H': x = ox + num(), s->AddLine({x, y}); break;
            case 'V': y = oy + num(), s->AddLine({x, y}); break;
            case 'C': {
                D2D1_BEZIER_SEGMENT b;
                b.point1 = {ox + num(), 0}, b.point1.y = oy + num();
                b.point2 = {ox + num(), 0}, b.point2.y = oy + num();
                x = ox + num(), y = oy + num();
                b.point3 = {x, y};
                s->AddBezier(b);
                break;
            }
            case 'A': {
                // Round arcs only, the one kind our icons use.
                float r = num();
                num(), num();
                const bool big = flag(), cw = flag();
                const float px = x, py = y;
                x = ox + num(), y = oy + num();
                const float dx = x - px, dy = y - py, len = std::hypot(dx, dy);
                if (len == 0) break;
                r = std::max(r, len / 2);
                const float side = std::sqrt(std::max(0.f, r * r - len * len / 4)) * (big == cw ? -1.f : 1.f);
                const float cx = (px + x) / 2 - side * dy / len, cy = (py + y) / 2 + side * dx / len;
                const float a0 = std::atan2(py - cy, px - cx);
                float sw = std::atan2(y - cy, x - cx) - a0;
                constexpr float full = 2 * std::numbers::pi_v<float>;
                if (cw && sw < 0) sw += full;
                if (!cw && sw > 0) sw -= full;
                addArc(s.get(), cx, cy, r, r, a0, sw);
                break;
            }
            case 'Z':
                if (open) s->EndFigure(D2D1_FIGURE_END_CLOSED);
                open = false;
                x = sx, y = sy;
                break;
            default: throw std::runtime_error("Bad icon");
        }
    }
    if (open) s->EndFigure(D2D1_FIGURE_END_OPEN);
    must(s->Close(), "Icon");
    return g.get();
}
void Canvas::icon(Rect r, const char* d, Color c, float w) {
    auto* g = path(d);
    D2D1_MATRIX_3X2_F old;
    rt_->GetTransform(&old);
    const float k = std::min(r.w, r.h) / 24;
    rt_->SetTransform(D2D1::Matrix3x2F::Scale(k, k) * D2D1::Matrix3x2F::Translation(r.cx() - 12 * k, r.cy() - 12 * k) * *D2D1::Matrix3x2F::ReinterpretBaseType(&old));
    if (w > 0) rt_->DrawGeometry(g, brush(c), w, round_.get());
    else rt_->FillGeometry(g, brush(c));
    rt_->SetTransform(old);
}
void Canvas::image(Rect r, const ImagePtr& i, float radius, float alpha) {
    if (!i || i->bgra.empty() || r.w <= 0 || r.h <= 0) return;
    if (!i->bmp || i->owner != generation_) {
        i->owner = generation_;
        if (FAILED(rt_->CreateBitmap(D2D1::SizeU(UINT32(i->w), UINT32(i->h)), i->bgra.data(), UINT32(i->w * 4),
                                     D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), i->bmp.put())))
            return;
    }
    const float k = std::max(r.w / float(i->w), r.h / float(i->h));
    Com<ID2D1BitmapBrush> b;
    if (FAILED(rt_->CreateBitmapBrush(i->bmp.get(), D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR),
                                      D2D1::BrushProperties(alpha, D2D1::Matrix3x2F::Scale(k, k) *
                                                                       D2D1::Matrix3x2F::Translation(r.cx() - float(i->w) * k / 2, r.cy() - float(i->h) * k / 2)),
                                      b.put())))
        return;
    if (radius > 0) rt_->FillRoundedRectangle(D2D1::RoundedRect(f(r), radius, radius), b.get());
    else rt_->FillRectangle(f(r), b.get());
}
void Canvas::clip(Rect r) { rt_->PushAxisAlignedClip(f(r), D2D1_ANTIALIAS_MODE_ALIASED); }
void Canvas::unclip() { rt_->PopAxisAlignedClip(); }

ImagePtr Canvas::decode(IWICBitmapDecoder* d, int maxSide) {
    Com<IWICBitmapFrameDecode> fr;
    UINT w = 0, h = 0;
    if (FAILED(d->GetFrame(0, fr.put())) || FAILED(fr->GetSize(&w, &h)) || !w || !h || w > 30000 || h > 30000) return {};
    Com<IWICBitmapSource> src;
    fr->QueryInterface(__uuidof(IWICBitmapSource), src.voids());
    if (maxSide > 0 && int(std::max(w, h)) > maxSide) {
        const double k = double(maxSide) / std::max(w, h);
        w = std::max(1u, UINT(w * k)), h = std::max(1u, UINT(h * k));
        Com<IWICBitmapScaler> sc;
        if (FAILED(wic_->CreateBitmapScaler(sc.put())) || FAILED(sc->Initialize(src.get(), w, h, WICBitmapInterpolationModeFant))) return {};
        sc->QueryInterface(__uuidof(IWICBitmapSource), src.voids());
    }
    Com<IWICFormatConverter> cv;
    if (FAILED(wic_->CreateFormatConverter(cv.put())) ||
        FAILED(cv->Initialize(src.get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        return {};
    auto i = std::make_shared<Image>();
    i->w = int(w), i->h = int(h);
    i->bgra.resize(size_t(w) * h * 4);
    if (FAILED(cv->CopyPixels(nullptr, w * 4, UINT(i->bgra.size()), i->bgra.data()))) return {};
    return i;
}
ImagePtr Canvas::loadImage(const void* data, size_t bytes, int maxSide) {
    Com<IWICStream> s;
    Com<IWICBitmapDecoder> d;
    if (FAILED(wic_->CreateStream(s.put())) || FAILED(s->InitializeFromMemory(static_cast<BYTE*>(const_cast<void*>(data)), DWORD(bytes))) ||
        FAILED(wic_->CreateDecoderFromStream(s.get(), nullptr, WICDecodeMetadataCacheOnDemand, d.put())))
        return {};
    return decode(d.get(), maxSide);
}
ImagePtr Canvas::loadImage(const std::wstring& file, int maxSide) {
    Com<IWICBitmapDecoder> d;
    if (FAILED(wic_->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, d.put()))) return {};
    return decode(d.get(), maxSide);
}

}  // namespace hem::ui
