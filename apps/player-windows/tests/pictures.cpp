// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Draws the real screens to PNG pictures without opening a window.   hem_ui_pictures <out folder> [demo folder]
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

#include "../src/screens.h"

using namespace hem::ui;

int wmain(int n, wchar_t** v) {
    if (n < 2) return 2;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const std::wstring out = v[1], demo = n > 2 ? v[2] : L"";
    Canvas c;
    Model m;
    m.places = {"Now playing", "All Songs", "Albums", "Artists", "Folders", "Genres", "Playlists", "Streams", "Bookmarks", "Recently added", "Most played"};
    if (!demo.empty()) {
        std::ifstream f((narrow(demo) + "/songs.txt").c_str());
        for (std::string l; std::getline(f, l);) {
            std::vector<std::string> p;
            std::stringstream ss(l);
            for (std::string x; std::getline(ss, x, '|');) p.push_back(x.substr(x.find_first_not_of(' '), x.find_last_not_of(" \r") - x.find_first_not_of(' ') + 1));
            if (p.size() < 5) continue;
            Song s{int64_t(m.list.size()) + 1, p[0], p[1], "Singles", p[3], std::atof(p[2].c_str()), c.loadImage(demo + L"/" + wide(p[4]), 200)};
            m.list.push_back(s);
        }
        m.bigArt = c.loadImage(demo + L"/visual.jpg", 2048);
    }
    for (int i = int(m.list.size()); i < 7; ++i) m.list.push_back({i + 1, "Test song " + std::to_string(i + 1), "Test artist", "Test album", "FLAC", 150. + i * 7, {}});
    m.queue = m.list;
    m.song = m.list[0];
    m.playing = m.shuffleOn = true;
    m.position = 78;
    m.rate = 1;
    m.format = "WAV, 48 kHz, 24 bit";
    m.listTitle = "All Songs";
    auto noise = [](int i) { return float(std::fabs(std::fmod(std::sin(i * 12.9898) * 43758.5453, 1.0))); };
    for (int i = 0; i < 600; ++i) {
        const int k = i * 150 / 600;
        m.shape.push_back((k < 17 ? .35f : k < 45 ? .6f : k < 75 ? .95f : k < 100 ? .62f : k < 132 ? 1.f : .45f) * (.55f + .45f * noise(i)));
    }
    // Pretend sound, for the pictures only; the app draws the engine's own numbers.
    for (int i = 0; i < 140; ++i) m.spectrum.push_back((.75f - float(i) * .0034f) * (.5f + .5f * noise(i)));
    m.meterL = -8, m.meterR = -6, m.limiting = true, m.preset = "My sound", m.preamp = -5, m.bass = 3, m.treble = 2, m.stereo = .2f;
    for (int i = 0; i < 10; ++i) m.sliderHz.push_back(31.25 * std::pow(2., i));
    m.sliderDb = {6, 5, 3, 0, -2, -3, -1, 2, 4, 5};
    m.bands = {{"Low shelf", "L+R", 60, 5, .7f, {0xFF9A2E}}, {"Peak", "L+R", 180, -3, 1.5f, {0xFFD23F}}, {"Peak", "L+R", 900, -2, 1.2f, {0x3EDC78}},
               {"Peak", "L+R", 3200, 3.5f, 1.8f, {0x00E5F2}}, {"High shelf", "L+R", 10000, 4, .7f, {0xB388FF}}};
    auto curve = [&](bool bands) {
        m.curve.clear();
        for (int i = 0; i < 300; ++i) {
            const double f = 20 * std::pow(1000., i / 299.);
            double d = 0;
            if (bands)
                for (auto& b : m.bands)
                    d += b.shape[0] == 'L' ? b.gain / (1 + std::pow(f / b.freq, 2)) : b.shape[0] == 'H' ? b.gain / (1 + std::pow(b.freq / f, 2)) : b.gain / (1 + std::pow(b.width * 2 * std::log(f / b.freq), 2));
            else
                for (size_t k = 0; k < 10; ++k) d += m.sliderDb[k] * .8 / (1 + std::pow(2.8 * std::log(f / m.sliderHz[k]), 2));
            m.curve.push_back(float(d));
        }
    };
    auto shot = [&](const wchar_t* name, int w, int h, float scale, Skin skin = {}) {
        Com<IWICBitmap> bmp;
        const UINT pw = UINT(float(w) * scale), ph = UINT(float(h) * scale);
        c.wic()->CreateBitmap(pw, ph, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, bmp.put());
        Com<ID2D1RenderTarget> rt;
        if (FAILED(c.factory()->CreateWicBitmapRenderTarget(bmp.get(), D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96 * scale, 96 * scale), rt.put())))
            return std::printf("no target\n"), false;
        c.attach(rt.get());
        Ui u(c);
        u.s = skin;
        rt->BeginDraw();
        u.begin({}, float(w), float(h));
        drawMain(u, m, {}, float(w), float(h));
        u.end();
        const HRESULT hr = rt->EndDraw();
        c.attach(nullptr);
        if (FAILED(hr)) return std::printf("drawing failed %lx\n", hr), false;
        Com<IWICStream> st;
        Com<IWICBitmapEncoder> e;
        Com<IWICBitmapFrameEncode> fr;
        GUID px = GUID_WICPixelFormat32bppBGRA;
        c.wic()->CreateStream(st.put());
        if (FAILED(st->InitializeFromFilename((out + L"/" + name + L".png").c_str(), GENERIC_WRITE))) return std::printf("can not write\n"), false;
        c.wic()->CreateEncoder(GUID_ContainerFormatPng, nullptr, e.put());
        e->Initialize(st.get(), WICBitmapEncoderNoCache);
        e->CreateNewFrame(fr.put(), nullptr);
        fr->Initialize(nullptr);
        fr->SetSize(pw, ph);
        fr->SetPixelFormat(&px);
        fr->WriteSource(bmp.get(), nullptr);
        fr->Commit();
        e->Commit();
        std::printf("%ls ok, %zu controls\n", name, u.seen().size());
        return true;
    };
    bool ok = shot(L"pc-1-player", 1440, 900, 1.5f);
    m.page = Page::List, m.place = 1;
    ok &= shot(L"pc-2-songs", 1440, 900, 1.5f);
    m.page = Page::Eq;
    curve(false);
    ok &= shot(L"pc-3-eq", 1440, 900, 1.5f);
    m.parametric = true, m.limiting = false;
    curve(true);
    ok &= shot(L"pc-4-eq-bands", 1440, 900, 1.5f);
    m.page = Page::Playing, m.place = 0;
    ok &= shot(L"pc-5-light", 1440, 900, 1, lightSkin());
    m.page = Page::Eq;
    ok &= shot(L"pc-6-small-window", 1040, 700, 1);
    return ok ? 0 : 1;
}
