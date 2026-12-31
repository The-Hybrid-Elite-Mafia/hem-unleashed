// HEM Unleashed visuals. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/visualizer/stage.h"

#include <cmath>
#include <GLES3/gl3.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace hem::visuals {
namespace fs = std::filesystem;
namespace {
// The owner saved this one himself: his own name for it, and it starts out liked.
const std::string kHis = "big-rig-7", kHisName = "My Big Rig 1";

// Just enough to read our own two lists: words in quotes, numbers and true or false, one after another.
struct Words {
    std::string_view s;
    size_t at = 0;
    bool word(std::string& out) {
        const auto a = s.find('"', at);
        if (a == s.npos) return false;
        const auto b = s.find('"', a + 1);
        if (b == s.npos) return false;
        out = s.substr(a + 1, b - a - 1), at = b + 1;
        return true;
    }
    bool number(double& v) {
        while (at < s.size() && s[at] != '-' && (s[at] < '0' || s[at] > '9')) {
            if (s[at] == ']' || s[at] == '"') return false;
            ++at;
        }
        size_t e = at;
        while (e < s.size() && (s[e] == '-' || s[e] == '.' || (s[e] >= '0' && s[e] <= '9'))) ++e;
        if (e == at) return false;
        std::istringstream n{std::string(s.substr(at, e - at))};
        n.imbue(std::locale::classic());
        at = e;
        return bool(n >> v);
    }
};
std::string readFile(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    std::ostringstream o;
    o << f.rdbuf();
    return o.str();
}
void writeFile(const std::string& p, const void* data, size_t n) {  // whole or not at all
    const auto t = p + ".new";
    bool ok = false;
    if (std::ofstream f(t, std::ios::binary); f) ok = bool(f.write(static_cast<const char*>(data), std::streamsize(n)).flush());
    std::error_code e;
    if (ok) fs::rename(t, p, e);
    else fs::remove(t, e);
}
std::set<std::string> split(const std::string& s) {
    std::istringstream i(s);
    std::set<std::string> o;
    for (std::string w; i >> w;) o.insert(w);
    return o;
}
std::string join(const std::set<std::string>& s) {
    std::string o;
    for (const auto& w : s) o += (o.empty() ? "" : " ") + w;
    return o;
}
}  // namespace

Stage::Stage(Files f, std::uint64_t seed) : files_(std::move(f)) {
    std::vector<Item> all;
    std::set<std::string> photo;
    {
        const std::string text = files_.read("looks.json");
        // every look on its own line, each with its own names for things
        for (size_t at = 0; (at = text.find('{', at)) != text.npos;) {
            const size_t end = std::min(text.find('}', at), text.size());
            const std::string_view one = std::string_view(text).substr(at, end - at);
            const auto after = [&](std::string_view key) {
                const auto k = one.find("\"" + std::string(key) + "\"");
                return Words{one, k == one.npos ? one.size() : one.find(':', k)};
            };
            Look l;
            double start = .5;
            if (auto w = after("id"); !w.word(l.id)) l.id.clear();
            if (auto w = after("name"); !w.word(l.name)) l.name = l.id;
            if (auto w = after("start"); w.number(start)) l.start = float(start);
            if (auto w = after("image"); w.at < one.size()) l.image = one.substr(w.at + 1, 6).find("true") != one.npos;
            if (!l.id.empty()) looks_.push_back(l), byId_[l.id] = l;
            if (l.id.starts_with("photo-")) photo.insert(l.id);
            at = end;
        }
    }
    {
        const std::string text = files_.read("show.json");
        const size_t from = text.find("\"show\"");
        Words w{text, from == text.npos ? text.size() : from + 6};
        Item it;
        while (w.word(it.look)) {
            double v = 1;
            if (!w.number(v)) break;
            it.number = int(v);
            bool ok = true;
            for (float* x : {&it.mix.hue, &it.mix.spread, &it.mix.drift, &it.mix.mirror, &it.mix.twist, &it.mix.spin, &it.mix.zoom, &it.mix.speed, &it.mix.punch}) ok = ok && w.number(v), *x = float(v);
            it.mix.shake = ok && w.number(v) ? float(v) : 1;  // the last two are left out when they are 1
            it.mix.shine = ok && w.number(v) ? float(v) : 1;
            if (ok && byId_.contains(it.look)) all.push_back(it);
        }
    }
    show_ = std::make_unique<Show>(std::move(all), std::move(photo), seed);
    votes("");
    if (!files_.keep.empty()) {
        std::error_code e;
        fs::create_directories(files_.keep, e);
        show_->setHad(split(readFile(path("turns"))));
    }
    worker_ = std::thread([this] { work(); });
}

Stage::~Stage() {
    {
        std::lock_guard g(workM_);
        quit_ = true;
    }
    workCv_.notify_all();
    worker_.join();
}

std::string Stage::path(const std::string& n) const { return files_.keep + "/" + n; }

// What the listener set, on top of what the version has. A phone without animations gets a quarter.
static float shakeOf(const Mix& m, const Rules& r) { return m.shake * r.shake * (r.calm ? .25f : 1); }

// ---------- what the screens ask for ----------
void Stage::rules(const Rules& r) {
    std::lock_guard g(m_);
    rules_ = r;
    rules_.shake = std::isfinite(r.shake) ? std::clamp(r.shake, 0.f, 2.f) : 1;
    rules_.shine = std::isfinite(r.shine) ? std::clamp(r.shine, 0.f, 1.f) : 1;
    show_->setOnlyLiked(r.onlyLiked);
}
void Stage::votes(const std::string& kept) {
    std::lock_guard g(m_);
    if (kept.empty()) return show_->setVotes({kHis}, {});
    const auto bar = kept.find('|');
    show_->setVotes(split(kept.substr(0, bar)), bar == kept.npos ? std::set<std::string>{} : split(kept.substr(bar + 1)));
}
std::string Stage::votes() const {
    std::lock_guard g(m_);
    return join(show_->liked()) + "|" + join(show_->out());
}
void Stage::next() {
    std::lock_guard g(m_);
    picking_ = false, forward_ = true;
}
void Stage::vote(const std::string& id, int v) {
    std::lock_guard g(m_);
    if (!show_->find(id)) return;
    if (v > 0) show_->like(id);
    else if (v == 0) show_->unlike(id);
    else {
        show_->nope(id);
        if (any_ && now_.id() == id && !picking_) forward_ = true;
        if (picking_ && pick_.id() == id) picking_ = false, forward_ = true;
    }
}
void Stage::bringBack(const std::string& id) {
    std::lock_guard g(m_);
    if (id.empty()) show_->bringBack();
    else show_->bringBack(id);
    settle_ = std::max(settle_, .1);
}
void Stage::retry() {
    std::lock_guard g(m_);
    leftOut_.clear(), show_->setBroken({}), again_ = true;
}
bool Stage::start(const std::string& id) {
    std::lock_guard g(m_);
    const Item* i = show_->find(id);
    if (!i) {  // a look: its first version that was not kicked out
        for (const auto& x : show_->all()) if (x.look == id && !show_->out().contains(x.id())) { i = &x; break; }
        if (!i) i = show_->find(id + "-1");
    }
    if (!i) return false;
    show_->start(i->id());
    pick_ = *show_->find(i->id()), picking_ = true, forward_ = false;
    return true;
}
void Stage::picture(std::vector<std::uint8_t> rgba, int w, int h, bool real) {
    if (w <= 0 || h <= 0 || rgba.size() < size_t(w) * size_t(h) * 4) return;
    std::lock_guard g(m_);
    picture_ = std::move(rgba), pictureW_ = w, pictureH_ = h, newPicture_ = true;
    show_->setPhoto(real);
}
std::string Stage::name(const std::string& id) const {
    if (id == kHis) return kHisName;
    const auto dash = id.rfind('-');
    const auto l = byId_.find(id.substr(0, dash));
    if (dash == id.npos || l == byId_.end()) return id;
    const auto n = id.substr(dash + 1);
    return n == "1" ? l->second.name : l->second.name + " " + n;
}
Playing Stage::playing() const {
    std::lock_guard g(m_);
    Playing p;
    if (any_) p.id = now_.id(), p.look = now_.look, p.name = name(p.id), p.liked = show_->liked().contains(p.id), p.shake = shakeOf(now_.mix, rules_), p.shine = now_.mix.shine * rules_.shine, p.canShine = now_.mix.shine > 0 && shiny_.contains(now_.look);
    p.waiting = forward_ || picking_;
    p.left = show_->count(), p.pictures = pictures_, p.scale = scale_, p.perSecond = perSecond_, p.leftOut = leftOut_;
    return p;
}
std::vector<std::pair<std::string, std::string>> Stage::liked() const {
    std::lock_guard g(m_);
    std::vector<std::pair<std::string, std::string>> o;
    for (const auto& i : show_->all()) if (const auto id = i.id(); show_->liked().contains(id)) o.emplace_back(id, name(id));
    return o;
}
std::vector<std::pair<std::string, std::string>> Stage::out() const {
    std::lock_guard g(m_);
    std::vector<std::pair<std::string, std::string>> o;
    for (const auto& i : show_->all()) if (const auto id = i.id(); show_->out().contains(id)) o.emplace_back(id, name(id));
    return o;
}
bool Stage::busy() const {
    std::lock_guard g(m_);
    return forward_ || picking_ || newPicture_ || settle_ > 0;
}

// ---------- the helper thread: files, and building shaders when the drawing thread may not wait ----------
void Stage::work() {
    for (;;) {
        std::function<void()> job;
        {
            std::unique_lock g(workM_);
            workCv_.wait(g, [&] { return quit_ || !jobs_.empty(); });
            if (jobs_.empty()) return;  // what was asked is finished first
            job = std::move(jobs_.front()), jobs_.pop_front();
        }
        job();
    }
}
void Stage::later(std::function<void()> f) {
    {
        std::lock_guard g(workM_);
        jobs_.push_back(std::move(f));
    }
    workCv_.notify_one();
}

// A look that stops the whole app twice in a row, before it ever got a picture on the screen, is left alone after that.
void Stage::strikes(const std::string& look, bool worked) {
    if (files_.keep.empty()) return;
    later([this, look, worked, file = path(stamp_ + "/tries")] {
        if (worked ? !tries_.erase(look) : (++tries_[look], false)) return;
        std::string t;
        for (const auto& [k, n] : tries_) t += k + " " + std::to_string(n) + "\n";
        writeFile(file, t.data(), t.size());
    });
}

// ---------- the drawing thread ----------
void Stage::begin(std::function<bool(bool)> attach) {
    painter_ = std::make_unique<Painter>();
    asked_.clear(), building_.clear();
    attach_ = std::move(attach), on_ = false, drawn_ = 0;
    {  // the same phone, driver and app version, or it is built again
        std::string s = files_.version + " looks 4";  // 2: the shake, 3: the 3D shine, 4: the groove. Goes up when the looks change, so nothing finished before that is used
        for (const unsigned k : {GL_RENDERER, GL_VERSION}) if (const auto* t = reinterpret_cast<const char*>(glGetString(k))) s += t;
        std::uint64_t h = 1469598103934665603u;
        for (const char c : s) h = (h ^ std::uint8_t(c)) * 1099511628211u;
        char b[24];
        std::snprintf(b, sizeof b, "s%016llx", static_cast<unsigned long long>(h));
        stamp_ = b;
    }
    if (!files_.keep.empty()) {
        std::error_code e;
        for (const auto& d : fs::directory_iterator(files_.keep, e)) if (d.is_directory() && d.path().filename() != stamp_) fs::remove_all(d.path(), e);
        fs::create_directories(path(stamp_), e);
        std::istringstream sizes(readFile(path(stamp_ + "/sizes"))), tries(readFile(path(stamp_ + "/tries")));
        std::map<std::string, float> found;
        std::map<std::string, int> before;
        std::string look;
        for (float v; sizes >> look >> v;) if (byId_.contains(look)) found[look] = std::clamp(v, .16f, 1.f);
        painter_->setSizes(found);
        for (int n; tries >> look >> n;) if (byId_.contains(look)) before[look] = n;
        {
            std::lock_guard g(m_);
            for (const auto& [l, n] : before) if (n >= 2) drop(l, "stopped the app");
        }
        later([this, before] { tries_ = before; });
    }
    helper_ = !painter_->canAsk() && attach_;
    later([this, on = helper_] {
        if (on && !attach_(true)) {
            std::lock_guard g(m_);
            built_.push_back({"", "", "alone", {}, 0});
        }
    });
    std::lock_guard g(m_);
    newPicture_ = !picture_.empty();
    settle_ = 1;
    if (any_ && !picking_ && !forward_) pick_ = now_, picking_ = true;  // go on with the same one
}

// Nothing went wrong until now, so an app that is closed while it rests was not stopped by a look.
void Stage::rest() {
    for (const auto& l : std::set<std::string>(risky_)) fine(l);
}

void Stage::end(bool lost) {
    if (!painter_) return;
    rest();
    // the helper lets go of its context, and nothing it built may be used after this
    std::mutex m;
    std::condition_variable cv;
    bool done = false;
    later([&] {
        if (helper_) attach_(false);
        std::lock_guard g(m);
        done = true, cv.notify_one();
    });
    {
        std::unique_lock g(m);
        cv.wait(g, [&] { return done; });
    }
    {
        std::lock_guard g(m_);
        built_.clear();
    }
    if (lost) glGetError();
    painter_.reset();
    helper_ = false;
}

void Stage::want(const std::string& look) {
    if (painter_->has(look) || !asked_.insert(look).second) return;
    risk(look), building_.insert(look);
    const bool make = helper_;
    later([this, look, make, file = files_.keep.empty() ? std::string{} : path(stamp_ + "/" + look)] {
        Built b;
        b.look = look, b.text = files_.read("looks/" + look + ".frag");
        if (b.text.find("H_shine") != std::string::npos) {
            std::lock_guard g(m_);
            shiny_.insert(look);
        }
        if (!file.empty()) {
            const auto s = readFile(file);
            b.kept.assign(s.begin(), s.end());
        }
        if (make) {
            b.program = Painter::make(b.text, b.kept, b.why);
            if (!b.program && b.why.empty()) b.why = "it could not be built";
        }
        std::lock_guard g(m_);
        built_.push_back(std::move(b));
    });
}

void Stage::collect() {
    std::vector<Built> got;
    {
        std::lock_guard g(m_);
        got.swap(built_);
    }
    for (auto& b : got) {
        if (b.look.empty()) {  // no second context here after all: build on this thread
            helper_ = false, asked_.clear();
            continue;
        }
        if (b.program) painter_->take(b.look, b.program);
        else if (!b.why.empty() && helper_) {
            fine(b.look), building_.erase(b.look);
            std::lock_guard g(m_);
            drop(b.look, b.why);
        }
        else if (b.kept.empty() || !painter_->restore(b.look, b.kept)) painter_->warm(b.look, b.text);
    }
}

void Stage::drop(const std::string& look, const std::string& why) {
    if (std::ranges::any_of(leftOut_, [&](const auto& x) { return x.first == look; })) return;
    leftOut_.emplace_back(look, why);
    show_->leaveOut(look);
    if (picking_ && pick_.look == look) picking_ = false, forward_ = true;
    if (any_ && now_.look == look && !picking_) forward_ = true;
}

void Stage::keepTurns() {
    if (files_.keep.empty()) return;
    std::string turns, sizes;
    {
        std::lock_guard g(m_);
        turns = join(show_->had());
    }
    for (const auto& [l, s] : painter_->sizes_found()) sizes += l + " " + std::to_string(s) + "\n";
    later([this, turns, sizes, stamp = stamp_] {
        writeFile(path("turns"), turns.data(), turns.size());
        writeFile(path(stamp + "/sizes"), sizes.data(), sizes.size());
    });
}

// Goes to the next one when it is time and it is ready. Until then the one that is on goes on.
void Stage::change() {
    std::erase_if(building_, [&](const std::string& l) { return painter_->has(l) && painter_->ready(l) && (fine(l), true); });
    std::string to, ahead;
    bool again = false;
    {
        std::lock_guard g(m_);
        std::swap(again, again_);
        if (rules_.seconds > 0 && shown_ >= rules_.seconds && !picking_) forward_ = true;
        if (!any_ && !picking_) forward_ = true;
        if (picking_) to = pick_.look;
        else {
            const Item* n = show_->peek();
            if (!n) {  // everything was kicked out
                if (forward_) forward_ = false, any_ = false, on_ = false;
                return;
            }
            to = n->look;
            if (const Item* a = show_->after()) ahead = a->look;
        }
    }
    if (again) {
        asked_.clear();
        later([this] { tries_.clear(); });
    }
    want(to);
    const bool there = painter_->has(to) && painter_->ready(to);
    if (there && !ahead.empty()) want(ahead);
    if (!there) return;
    {
        std::lock_guard g(m_);
        if (!forward_ && !picking_) return;
        // The screens may have changed their mind since.
        const Item* n = picking_ ? &pick_ : show_->peek();
        if (!n || n->look != to) return;
        const bool known = painter_->sizes_found().contains(to);
        if (const auto why = painter_->use(to); !why.empty()) return drop(to, why);
        if (!known) painter_->setScale(byId_[to].start);
        if (picking_) now_ = pick_;
        else now_ = *show_->next();
        any_ = on_ = true, picking_ = forward_ = false;
        settle_ = 1;
    }
    rest(), risk(to);
    shown_ = 0, slowSince_ = 0, drawn_ = 0;
    keepTurns();
}

bool Stage::frame(const Heard& h, int width, int height, double dt, double pace) {
    if (!painter_) return false;
    int target = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &target);
    collect();
    change();
    Mix mix;
    bool calm, hot;
    {
        std::lock_guard g(m_);
        mix = now_.mix, mix.shake = shakeOf(mix, rules_), mix.shine *= rules_.shine, calm = rules_.calm, hot = rules_.hot;
        if (newPicture_) painter_->photo(picture_.data(), pictureW_, pictureH_), newPicture_ = false, settle_ = std::max(settle_, .1);
    }
    painter_->setCalm(calm), painter_->setMost(hot ? .5f : 1.f), painter_->setPace(pace);
    painter_->screen(width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, unsigned(target));
    if (!on_) {
        glClearColor(0, 0, 0, 1), glClear(GL_COLOR_BUFFER_BIT);
        std::lock_guard g(m_);
        return pictures_ > 0;
    }
    painter_->draw(h, mix, dt);  // it goes on even when the next one is late
    shown_ += std::clamp(dt, 0., .5);
    ++drawn_;
    if (drawn_ == 20) {  // it is on the screen and all is well: keep the finished shader for next time
        const std::string look = [&] { std::lock_guard g(m_); return now_.look; }();
        fine(look);
        if (!files_.keep.empty()) {
            const auto file = path(stamp_ + "/" + look);
            std::vector<std::uint8_t> bits;
            std::error_code e;
            if (!fs::exists(file, e) && painter_->save(look, bits)) later([file, bits = std::move(bits)] { writeFile(file, bits.data(), bits.size()); });
        }
    }
    std::lock_guard g(m_);
    ++pictures_;
    scale_ = std::min(painter_->scale(), hot ? .5f : 1.f);  // as really drawn
    if (dt > 0) perSecond_ = perSecond_ > 0 ? perSecond_ + .05 * (1 / dt - perSecond_) : 1 / dt;
    settle_ -= std::clamp(dt, 0., .1);
    // It crawls even at the smallest size, while others run fine here: out of the show.
    if (perSecond_ < 15 && scale_ <= .17f && !hot) slowSince_ += dt;
    else slowSince_ = 0;
    if (shown_ > 4) speeds_[now_.look] = perSecond_;
    if (slowSince_ > 4 && std::ranges::count_if(speeds_, [](const auto& x) { return x.second > 30; }) >= 3) slowSince_ = 0, drop(now_.look, "too slow here");
    return true;
}

}  // namespace hem::visuals
