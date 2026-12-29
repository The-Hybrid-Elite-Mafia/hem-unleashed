// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "screens.h"

#include <algorithm>
#include <cmath>

namespace hem::ui {
namespace {
template <class F, class... A>
void go(const F& f, A&&... a) {
    if (f) f(std::forward<A>(a)...);
}

void sidebar(Ui& u, Model& m, const Actions& a, Rect r) {
    auto& c = u.c;
    c.fill(r, u.s.bar);
    c.fill({r.r() - 1, r.y, 1, r.h}, u.s.line);
    c.text({r.x + 28, r.y + 22, r.w, 26}, "HEM", {22, 800, Face::Display}, u.s.text);
    c.text({r.x + 28, r.y + 48, r.w, 26}, "UNLEASHED", {22, 800, Face::Display}, u.s.text);
    Rect in = r.in(14, 0);
    in.cutTop(96);
    Rect foot = in.cutBottom(100);
    u.list(id("places"), in, m.places.size(), 44, [&](size_t i, Rect row) {
        const Rect b{row.x, row.y, row.w, 42};
        const Id k = id("place", i);
        const bool on = m.place == i && (m.page == Page::Playing || m.page == Page::List);
        if (u.press(k, b, m.places[i])) go(a.place, i);
        if (on || u.hover(b)) c.fill(b, u.s.raised, 8);
        c.text(b.in(14, 0), m.places[i], {15, on ? 700 : 500}, on ? u.s.accent : u.s.text);
        u.focusRing(k, b, 8);
    });
    foot.cutTop(8);
    for (auto [name, page, f] : {std::tuple{"Settings", Page::Settings, &a.settings}, {"Help", Page::Help, &a.help}}) {
        const Rect b = foot.cutTop(42);
        if (u.press(id(name), b, name)) go(*f);
        if (m.page == page || u.hover(b)) c.fill(b, u.s.raised, 8);
        c.text(b.in(14, 0), name, {15, 500}, m.page == page ? u.s.accent : u.s.soft);
        u.focusRing(id(name), b, 8);
    }
}

void songRow(Ui& u, const Song& s, Rect r, bool now, bool wide, Id key, const std::function<void()>& play, const std::function<void()>& menu) {
    auto& c = u.c;
    const bool over = u.hover(r);
    if (u.press(key, r, s.title, s.artist)) go(play);
    if (now || over) c.fill(r, u.s.raised);
    if (over && u.in.right) go(menu);
    u.cover({r.x + 16, r.cy() - 22, 44, 44}, s.art);
    Rect t{r.x + 72, r.y, r.w - 72 - 70, r.h};
    const Font big{16, 600}, small{13};
    if (wide) {
        Rect al = t.cutRight(t.w * .3f), ar = t.cutRight(t.w * .36f);
        c.text(ar.in(8, 0), s.artist, {14}, u.s.soft);
        c.text(al.in(8, 0), s.album, {14}, u.s.soft);
        c.text(t, s.title, big, now ? u.s.accent : u.s.text);
    } else {
        c.text({t.x, r.cy() - 21, t.w, 22}, s.title, big, now ? u.s.accent : u.s.text);
        c.text({t.x, r.cy() + 1, t.w, 18}, s.artist, small, u.s.soft);
    }
    c.text({r.r() - 72, r.y, 56, r.h}, clockText(s.seconds), small, u.s.soft, Align::Right);
    u.focusRing(key, r.in(3), 6);
}

void sidePanel(Ui& u, Model& m, const Actions& a, Rect r) {
    auto& c = u.c;
    c.fill(r, u.s.panel);
    c.fill({r.x, r.y, 1, r.h}, u.s.line);
    Rect tabs = r.cutTop(60);
    c.fill({tabs.x, tabs.b() - 1, tabs.w, 1}, u.s.line);
    const float w = tabs.w / 3;
    for (auto [name, which] : {std::pair{"Queue", Side::Queue}, {"Lyrics", Side::Lyrics}, {"Info", Side::Info}})
        if (u.tab(name, tabs.cutLeft(w), m.side == which, u.s.accent)) go(a.side, which);
    r.cutTop(10);
    if (m.side == Side::Queue) {
        if (m.queue.empty()) c.text(r.in(20, 10), "The queue is empty. Songs you play show up here.", {15}, u.s.soft, Align::Left, true);
        u.list(id("queue"), r, m.queue.size(), 60, [&](size_t i, Rect row) {
            const Song& s = m.queue[i];
            songRow(u, s, row, m.song && m.song->id == s.id, false, id("queued", i), [&] { go(a.playQueue, i); }, [&] { go(a.songMenu, s); });
        });
    } else if (m.side == Side::Lyrics) {
        if (m.lyrics.empty()) c.text(r.in(20, 10), "This song has no lyrics in its tags and no .lrc file next to it.", {15}, u.s.soft, Align::Left, true);
        size_t now = m.lyrics.size();
        for (size_t i = 0; i < m.lyrics.size(); ++i)
            if (m.lyrics[i].first >= 0 && m.lyrics[i].first <= m.position) now = i;
        u.list(id("lyrics"), r, m.lyrics.size(), 40, [&](size_t i, Rect row) {
            const auto& [at, words] = m.lyrics[i];
            if (at >= 0 && m.song && m.song->seconds > 0 && u.press(id("line", i), row, words)) go(a.seek, float(at / m.song->seconds));
            c.text(row.in(20, 0), words, {17, i == now ? 700 : 500}, i == now ? u.s.accent : u.s.text);
        });
    } else
        u.list(id("info"), r, m.info.size(), 48, [&](size_t i, Rect row) {
            c.text({row.x + 20, row.y + 2, row.w - 40, 18}, m.info[i].first, {13}, u.s.soft);
            c.text({row.x + 20, row.y + 20, row.w - 40, 22}, m.info[i].second, {15, 600}, u.s.text);
        });
}

void bottom(Ui& u, Model& m, const Actions& a, Rect r) {
    auto& c = u.c;
    c.fill(r, u.s.panel);
    c.fill({r.x, r.y, r.w, 1}, u.s.edge);
    r = r.in(28, 0);
    Rect left = r.cutLeft(std::min(280.f, r.w * .24f)), right = r.cutRight(250);
    u.cover({left.x, left.cy() - 46, 92, 92}, m.song ? m.song->art : ImagePtr{});
    const Rect t{left.x + 108, left.y, left.w - 108, left.h};
    c.text({t.x, t.cy() - 46, t.w, 36}, m.song ? m.song->title : "Nothing playing", {28, 700, Face::Display}, u.s.text);
    c.text({t.x, t.cy() - 9, t.w, 22}, m.song ? m.song->artist : "Pick a song", {15}, u.s.soft);
    const Rect fm{t.x, t.cy() + 13, t.w, 20};
    if (u.press(id("Audio info"), fm, "Audio info", m.format)) go(a.audioInfo);
    c.text(fm, m.format, {13}, u.hover(fm) ? u.s.text : u.s.soft);
    if (m.song) {
        if (u.iconButton("Like", icons::like, {t.x - 8, t.cy() + 34, 36, 36}, m.rate > 0 ? u.s.accent : u.s.idle, 20)) go(a.rate, m.rate > 0 ? 0 : 1);
        if (u.iconButton("Dislike", icons::dislike, {t.x + 30, t.cy() + 34, 36, 36}, m.rate < 0 ? u.s.warm : u.s.idle, 20)) go(a.rate, m.rate < 0 ? 0 : -1);
    }

    r = r.in(32, 0);
    const double len = m.song ? m.song->seconds : 0;
    float to = 0;
    if (u.songShape({r.x, r.y + 20, r.w, 56}, m.shape, len > 0 ? float(m.position / len) : 0, to, len > 0)) go(a.seek, to);
    c.text({r.x, r.y + 78, 80, 20}, clockText(m.position), {13, 600}, u.s.warm);
    c.text({r.r() - 80, r.y + 78, 80, 20}, len > 0 ? clockText(len) : m.song ? "Live" : "0:00", {13}, u.s.soft, Align::Right);
    const float y = r.y + 129, x = r.cx();
    const auto b = [&](float dx, float s) { return Rect{x + dx - s / 2, y - s / 2, s, s}; };
    if (u.button(m.shuffle, {x - 270, y - 22, 96, 44}, Look::Bare, m.shuffleOn ? u.s.accent : u.s.text, {14, 600}, id("Shuffle mode"))) go(a.shuffle);
    if (u.iconButton("Previous album or folder", icons::previousGroup, b(-133, 44), u.s.soft, 20)) go(a.previousGroup);
    if (u.iconButton("Previous song", icons::previous, b(-72, 48), u.s.text, 24)) go(a.previous);
    c.circle(x, y, 35, u.s.idle, 1);
    const Id pp = id("play or pause");
    if (u.press(pp, b(0, 60), m.playing ? "Pause" : "Play")) go(a.playPause);
    c.circle(x, y, 30, u.s.accent);
    c.icon({x - 14 + (m.playing ? 0.f : 2.f), y - 14, 28, 28}, m.playing ? icons::pause : icons::play, u.s.onAccent);
    u.focusRing(pp, b(0, 60), 30);
    if (u.iconButton("Next song", icons::next, b(72, 48), u.s.text, 24)) go(a.next);
    if (u.iconButton("Next album or folder", icons::nextGroup, b(133, 44), u.s.soft, 20)) go(a.nextGroup);
    if (u.button(m.repeat, {x + 174, y - 22, 96, 44}, Look::Bare, m.repeatOn ? u.s.accent : u.s.text, {14, 600}, id("Repeat mode"))) go(a.repeat);

    if (u.button(m.page == Page::Eq ? "Close EQ" : "Open EQ", {right.r() - 216, right.cy() - 24, 98, 48}, Look::Chosen, u.s.warm, {15, 700}, id("Open EQ"))) go(a.eq);
    float v = m.volume;
    if (u.knob("Volume", std::to_string(int(std::lround(m.volume * 100))) + "%", {right.r() - 92, right.cy() - 70, 92, 140}, v, 0, u.s.accent, 92)) go(a.volume, v);
}

void curveView(Ui& u, Model& m, Rect r, const Actions& a) {
    auto& c = u.c;
    constexpr float range = 18;
    c.fill(r, u.s.well, 12);
    Rect g = r.in(1);
    const Rect scale = g.cutBottom(32);
    const float mid = g.cy();
    const auto y = [&](float db) { return mid - db / range * g.h / 2; };
    const auto x = [&](double f) { return g.x + g.w * float(std::log(f / 20) / std::log(1000.0)); };
    const size_t n = m.spectrum.size();
    const float w = g.w / float(std::max<size_t>(1, n));
    for (size_t i = 0; i < n; ++i) {
        const float h = std::clamp(m.spectrum[i], 0.f, 1.f) * g.h * .9f;
        c.fill({g.x + float(i) * w + w * .14f, g.b() - h, w * .72f, h}, u.s.meter);
    }
    for (float d : {-12.f, -6.f, 6.f, 12.f}) {
        c.line(g.x, y(d), g.r(), y(d), u.s.line);
        if (g.h > 150) c.text({g.x + 8, y(d) - 18, 60, 16}, signedText(d) + " dB", {12}, u.s.soft);
    }
    c.line(g.x, mid, g.r(), mid, u.s.soft, 1.5f);
    for (double f : {30., 50., 100., 200., 500., 1000., 2000., 5000., 10000., 15000.}) c.text({x(f) - 30, scale.y, 60, scale.h}, hzText(f), {13}, u.s.soft, Align::Center);
    if (m.curve.size() > 1) {
        std::vector<D2D1_POINT_2F> p;
        for (size_t i = 0; i < m.curve.size(); ++i) p.push_back({g.x + g.w * float(i) / float(m.curve.size() - 1), std::clamp(y(m.curve[i]), g.y + 2, g.b() - 2)});
        const Color t = m.eqOn ? u.s.warm : u.s.idle;
        c.clip(g);
        c.curve(p, t, 3, t.with(.22f), mid);
        c.unclip();
        if (m.parametric)
            for (size_t i = 0; i < m.bands.size(); ++i) {
                Band b = m.bands[i];
                const float bx = std::clamp(x(b.freq), g.x + 12, g.r() - 12);
                const float by = p[std::min(p.size() - 1, size_t((bx - g.x) / g.w * float(p.size() - 1)))].y;
                const Rect dot{bx - 13, by - 13, 26, 26};
                const Id k = id("point", i);
                u.press(k, dot, "Band " + std::to_string(i + 1));
                if (u.held(k) && !u.in.pressed) {
                    b.freq = std::clamp(20 * std::pow(1000.0, double((u.in.x - g.x) / g.w)), 20.0, 24000.0);
                    b.gain = std::clamp((mid - u.in.y) / (g.h / 2) * range, -15.f, 15.f);
                    go(a.band, i, b);
                }
                c.circle(bx, by, 13, u.s.page);
                c.circle(bx, by, 10, b.on ? b.color : u.s.idle);
                c.text(dot, std::to_string(i + 1), {13, 700}, {0x0B0D10}, Align::Center);
                u.focusRing(k, dot, 13);
            }
    }
    c.stroke(r, u.s.edge, 1, 12);
}

void eqPage(Ui& u, Model& m, const Actions& a, Rect r) {
    auto& c = u.c;
    r = r.in(24, 18);
    Rect top = r.cutTop(48);
    c.text(top, "Equalizer", {26, 700, Face::Display}, u.s.text);
    bool on = m.eqOn;
    if (u.toggle("Equalizer", top.cutRight(56), on, u.s.warm)) go(a.eqOn, on);
    c.text(top.cutRight(40), m.eqOn ? "On" : "Off", {15, 600}, u.s.text, Align::Center);
    Rect modes{top.x + 140, top.y, 210, 48};
    if (u.button("Sliders", modes.cutLeft(100), m.parametric ? Look::Bare : Look::Chosen, m.parametric ? u.s.text : u.s.warm)) go(a.parametric, false);
    modes.cutLeft(10);
    if (u.button("Bands", modes, m.parametric ? Look::Chosen : Look::Bare, m.parametric ? u.s.warm : u.s.text)) go(a.parametric, true);
    r.cutTop(12);

    Rect out = r.cutRight(190);
    r.cutRight(16);
    c.fill(out, u.s.panel, 12);
    c.stroke(out, u.s.line, 1, 12);
    float t = (m.preamp + 24) / 48;
    if (u.knob("Preamp", signedText(m.preamp, 1) + " dB", {out.cx() - 60, out.y + 16, 120, 160}, t, .5f, u.s.warm, 112, true)) go(a.preamp, t * 48 - 24);
    const Rect lim{out.x + 16, out.b() - 62, out.w - 32, 46};
    const Rect mt{out.x + 34, out.y + 190, out.w - 84, lim.y - out.y - 226};
    const int cells = std::max(6, int(mt.h / 13));
    for (int side = 0; side < 2; ++side) {
        const float v = side ? m.meterR : m.meterL, bw = mt.w / 2 - 5, bx = mt.x + float(side) * (bw + 10);
        for (int i = 0; i < cells; ++i) {
            const float db = -54 + 54 * float(i + 1) / float(cells);
            const Color lit = db > -1 ? u.s.alarm : db > -9 ? u.s.warn : u.s.good;
            c.fill({bx, mt.b() - float(i + 1) * 13, bw, 10}, v >= db - 54.f / float(cells) ? lit : u.s.line, 1);
        }
        c.text({bx, mt.b() + 4, bw, 18}, side ? "R" : "L", {13}, u.s.soft, Align::Center);
    }
    for (int d : {0, -12, -24, -48}) c.text({mt.r() + 6, mt.b() - float(cells) * 13 * float(54 + d) / 54 - (d ? 8.f : 2.f), 44, 16}, std::to_string(d), {12}, u.s.soft);
    if (u.button("Limit", lim, m.limiting ? Look::Alarm : m.limiter ? Look::Chosen : Look::Plain, u.s.warm, {15, 700})) go(a.limiter);

    Rect low = r.cutBottom(std::clamp(r.h * .42f, 236.f, 300.f));
    Rect bar = r.cutBottom(64).in(0, 10);
    curveView(u, m, r, a);
    if (m.parametric) {
        if (u.button("Add band", bar.cutLeft(110), Look::Filled, u.s.warm)) go(a.addBand);
        bar.cutLeft(10);
    }
    if (u.button("Reset", bar.cutLeft(80))) go(a.resetEq);
    if (u.button("Save", bar.cutRight(80), Look::Plain, {}, {14, 600}, id("Save preset"))) go(a.savePreset);
    bar.cutRight(10);
    if (u.button(m.preset + (m.presetChanged ? " *" : ""), bar.cutRight(std::min(220.f, bar.w * .5f)), Look::Plain, {}, {14, 600}, id("Preset"))) go(a.presets);
    c.text(bar.cutRight(70), "Preset", {14}, u.s.soft);

    Rect tone = low.cutRight(290);
    low.cutRight(16);
    c.fill(tone, u.s.panel, 12);
    c.stroke(tone, u.s.line, 1, 12);
    const float kw = tone.w / 2, ky = std::max(0.f, (tone.h - 220) / 3);
    const auto put = [&](int col, int row, const char* name, std::string val, float turn, float from, const std::function<void(float)>& f) {
        if (u.knob(name, val, {tone.x + kw * float(col), tone.y + ky + float(row) * (110 + ky), kw, 104}, turn, from, u.s.warm, 64)) go(f, turn);
    };
    put(0, 0, "Bass", signedText(m.bass, 1) + " dB", m.bass / 22.5f, 0, [&](float v) { go(a.bass, v * 22.5f); });
    put(1, 0, "Treble", signedText(m.treble, 1) + " dB", m.treble / 15, 0, [&](float v) { go(a.treble, v * 15); });
    put(0, 1, "Stereo", std::to_string(int(std::lround(m.stereo * 100))) + "%", m.stereo, 0, a.stereo);
    put(1, 1, "Balance", m.balance == 0 ? "Center" : signedText(m.balance, 2), (m.balance + 1) / 2, .5f, [&](float v) { go(a.balance, v * 2 - 1); });

    if (!m.parametric) {
        c.fill(low, u.s.panel, 12);
        c.stroke(low, u.s.line, 1, 12);
        Rect f = low.in(14, 12);
        const float w = f.w / float(std::max<size_t>(1, m.sliderDb.size()));
        for (size_t i = 0; i < m.sliderDb.size(); ++i) {
            float v = m.sliderDb[i];
            if (u.fader(hzText(m.sliderHz[i]), signedText(v, w > 40 ? 1 : 0), f.cutLeft(w), v, 15, .5f, u.s.warm)) go(a.slider, i, v);
        }
        return;
    }
    // Two rows of band cards; more bands scroll.
    const size_t cols = std::max<size_t>(1, size_t(low.w / 205));
    const float cw = low.w / float(cols);
    u.list(id("bands"), low, (m.bands.size() + cols - 1) / cols, 152, [&](size_t row, Rect line) {
        for (size_t k = 0; k < cols && row * cols + k < m.bands.size(); ++k) {
            const size_t i = row * cols + k;
            Band b = m.bands[i];
            const Color tint = b.on ? b.color : u.s.idle;
            const Rect card{line.x + float(k) * cw, line.y, cw - 10, 142};
            c.fill(card, u.s.panel, 12);
            c.stroke(card, u.s.line, 1, 12);
            c.fill({card.x + 10, card.y, card.w - 20, 3}, tint, 1.5f);
            Rect head = Rect{card.x + 6, card.y + 5, card.w - 12, 32};
            if (u.iconButton("Menu for band " + std::to_string(i + 1), icons::more, head.cutRight(30), u.s.soft, 16)) go(a.bandMenu, i);
            if (u.button(b.channel, head.cutRight(44), Look::Bare, u.s.soft, {13, 600}, id("channel", i))) go(a.bandChannel, i);
            const Id sk = id("shape", i);
            if (u.press(sk, head, "Shape of band " + std::to_string(i + 1), b.shape)) go(a.bandShape, i);
            c.text(head.in(6, 0), std::to_string(i + 1) + ". " + b.shape, {15, 600}, u.hover(head) ? tint : u.s.text);
            const float w = (card.w - 12) / 3;
            const auto kn = [&](int n, const char* name, std::string val, float turn, float from) -> std::optional<float> {
                if (u.knob(name, val, {card.x + 6 + w * float(n), card.y + 38, w, 96}, turn, from, tint, 54)) return turn;
                return {};
            };
            if (auto v = kn(0, "Gain", signedText(b.gain, 1) + " dB", (b.gain + 15) / 30, .5f)) b.gain = *v * 30 - 15, go(a.band, i, b);
            if (auto v = kn(1, "Freq", b.freq < 1000 ? hzText(b.freq) + " Hz" : hzText(b.freq).substr(0, hzText(b.freq).size() - 1) + " kHz",
                            float(std::log(b.freq / 20) / std::log(1200.0)), 0))
                b.freq = 20 * std::pow(1200.0, double(*v)), go(a.band, i, b);
            char q[16];
            std::snprintf(q, sizeof q, "%.2f", double(b.width));
            if (auto v = kn(2, "Q", q, std::log(b.width / .1f) / std::log(120.f), 0)) b.width = .1f * std::pow(120.f, *v), go(a.band, i, b);
        }
    });
}

void listPage(Ui& u, Model& m, const Actions& a, Rect r) {
    auto& c = u.c;
    Rect top = r.cutTop(84).in(24, 18);
    if (u.button("List options", top.cutRight(120), Look::Bare, u.s.accent)) go(a.listOptions);
    top.cutRight(8);
    if (u.button("Select", top.cutRight(84))) go(a.select);
    top.cutRight(8);
    if (u.button("Play", top.cutRight(84), Look::Plain, {}, {14, 600}, id("Play list"))) go(a.playAll);
    top.cutRight(8);
    if (u.button("Shuffle all", top.cutRight(110), Look::Filled)) go(a.shuffleAll);
    top.cutRight(16);
    c.text(top, m.listTitle, {32, 700, Face::Display}, u.s.text);
    const bool wide = r.w > 700;
    u.list(id("songs", m.place), r, m.list.size(), 60, [&](size_t i, Rect row) {
        const Song& s = m.list[i];
        songRow(u, s, {row.x + 8, row.y, row.w - 8, row.h}, m.song && m.song->id == s.id, wide, id("song", i), [&] { go(a.play, s); }, [&] { go(a.songMenu, s); });
    });
}
}  // namespace

void drawMain(Ui& u, Model& m, const Actions& a, float w, float h) {
    u.c.clear(u.s.page);
    Rect r{0, 0, w, h};
    bottom(u, m, a, r.cutBottom(186));
    sidebar(u, m, a, r.cutLeft(w < 1100 ? 180.f : 220.f));
    if (w >= 1180 && m.page != Page::Eq) sidePanel(u, m, a, r.cutRight(340));
    switch (m.page) {
        case Page::Eq: eqPage(u, m, a, r); break;
        case Page::List: listPage(u, m, a, r); break;
        default:
            // Covers are square. Show all of it, on a big dim copy of itself.
            u.c.fill(r, u.s.well);
            u.c.clip(r);
            if (m.bigArt) {
                const float k = std::min((r.w - 48) / float(m.bigArt->w), (r.h - 48) / float(m.bigArt->h));
                const float iw = float(m.bigArt->w) * k, ih = float(m.bigArt->h) * k;
                u.c.image(r, m.bigArt, 0, .22f);
                u.cover({r.cx() - iw / 2, r.cy() - ih / 2, iw, ih}, m.bigArt, 12);
            } else u.cover(r, {}, 0);
            u.c.unclip();
    }
}

}  // namespace hem::ui
