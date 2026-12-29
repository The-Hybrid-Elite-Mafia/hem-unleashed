// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include "hem/playback/byte_source.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#include "hem/playback/tags.h"

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace hem::playback {
namespace {

class FileSource : public ByteSource {
public:
    explicit FileSource(std::FILE* f) : f_(f) {
        std::setvbuf(f_, nullptr, _IOFBF, 1 << 16);
        go(0, SEEK_END);
        size_ = tell();
        go(0, SEEK_SET);
    }
    ~FileSource() override { std::fclose(f_); }
    int64_t read(void* dst, int64_t n) override {
        const size_t got = std::fread(dst, 1, size_t(n), f_);
        if (!got && std::ferror(f_)) return -1;
        return int64_t(got);
    }
    bool seek(int64_t at) override { return at >= 0 && go(at, SEEK_SET); }
    int64_t size() const override { return size_; }
    bool seekable() const override { return size_ >= 0; }

private:
#ifdef _WIN32
    bool go(int64_t at, int how) { return _fseeki64(f_, at, how) == 0; }
    int64_t tell() { return _ftelli64(f_); }
#else
    bool go(int64_t at, int how) { return fseeko(f_, off_t(at), how) == 0; }
    int64_t tell() { return int64_t(ftello(f_)); }
#endif
    std::FILE* f_;
    int64_t size_ = -1;
};

class MemorySource : public ByteSource {
public:
    explicit MemorySource(std::string d) : d_(std::move(d)) {}
    int64_t read(void* dst, int64_t n) override {
        n = std::min<int64_t>(n, int64_t(d_.size()) - at_);
        std::memcpy(dst, d_.data() + at_, size_t(n));
        at_ += n;
        return n;
    }
    bool seek(int64_t at) override {
        if (at < 0 || at > int64_t(d_.size())) return false;
        at_ = at;
        return true;
    }
    int64_t size() const override { return int64_t(d_.size()); }
    bool seekable() const override { return true; }

private:
    std::string d_;
    int64_t at_ = 0;
};

// One background thread fills a buffer; read() takes from it.
class StreamImpl : public StreamSource {
public:
    StreamImpl(std::string url, StreamOptions o) : url_(std::move(url)), o_(std::move(o)) {
        buf_.resize(size_t(std::clamp(o_.bufferBytes, 1 << 15, 1 << 26)));
    }
    ~StreamImpl() override {
        interrupt();
        if (thread_.joinable()) thread_.join();
    }
    Result<void> begin() {
        auto r = connect(0);
        if (!r) return std::unexpected(r.error());
        src_ = std::move(*r);
        first_ = src_;
        size_ = src_->size();
        // Only a file with a known length can be continued in the middle or searched.
        live_ = size_ < 0;
        meta_ = std::atoi(src_->header("icy-metaint").c_str());
        if (meta_ < 0 || meta_ > (1 << 24)) meta_ = 0;
        left_ = meta_;
        {
            std::lock_guard g(m_);
            station_ = toUtf8(src_->header("icy-name"));
        }
        thread_ = std::thread([this] { run(); });
        return {};
    }

    int64_t read(void* dst, int64_t want) override {
        std::unique_lock l(m_);
        const auto limit = std::chrono::milliseconds(o_.timeoutMs + 1000);
        if (!cv_.wait_for(l, limit, [&] { return stop_ || held() > 0 || done_; })) return -1;
        if (stop_) return -1;
        if (!held()) return failed_ ? -1 : 0;
        const auto cap = int64_t(buf_.size());
        const int64_t n = std::min({want, held(), cap - tail_ % cap});
        std::memcpy(dst, &buf_[size_t(tail_ % cap)], size_t(n));
        tail_ += n;
        while (!titles_.empty() && titles_.front().first < tail_) {
            title_ = titles_.front().second;
            titles_.pop_front();
        }
        cv_.notify_all();
        return n;
    }
    bool seek(int64_t at) override {
        std::unique_lock l(m_);
        if (live_ || at < 0 || at > size_) return false;
        if (at >= base_ + tail_ && at <= base_ + head_) {  // already in the buffer
            tail_ = at - base_;
            cv_.notify_all();
            return true;
        }
        jump_ = at;
        base_ = at;
        head_ = tail_ = 0;
        done_ = failed_ = false;
        cv_.notify_all();
        return true;
    }
    int64_t size() const override { return size_; }
    bool seekable() const override { return !live_; }
    void interrupt() override {
        std::shared_ptr<ByteSource> s;
        {
            std::lock_guard g(m_);
            stop_ = true;
            s = active_;
        }
        cv_.notify_all();
        if (s) s->interrupt();
    }
    std::string header(const std::string& k) const override { return first_ ? first_->header(k) : std::string(); }
    std::string title() const override {
        std::lock_guard g(m_);
        return title_;
    }
    std::string stationName() const override {
        std::lock_guard g(m_);
        return station_;
    }
    int bufferedBytes() const override {
        std::lock_guard g(m_);
        return int(held());
    }
    int reconnectCount() const override { return again_.load(); }

private:
    int64_t held() const { return head_ - tail_; }
    Result<SourcePtr> connect(int64_t at) {
        WebRequest q;
        q.url = url_;
        q.offset = at;
        q.userAgent = o_.userAgent;
        q.timeoutMs = o_.timeoutMs;
        auto r = o_.opener(q);
        if (r) {
            std::lock_guard g(m_);
            active_ = *r;
        }
        return r;
    }
    // Reads exactly n bytes, or says no.
    bool full(char* p, int64_t n) {
        while (n > 0) {
            const int64_t g = src_->read(p, n);
            if (g <= 0) return false;
            p += g;
            n -= g;
        }
        return true;
    }
    bool readTitle() {
        unsigned char len = 0;
        if (!full(reinterpret_cast<char*>(&len), 1)) return false;
        if (len) {
            std::string t(size_t(len) * 16, 0);
            if (!full(t.data(), int64_t(t.size()))) return false;
            const auto a = t.find("StreamTitle='");
            if (a != std::string::npos) {
                auto b = t.find("';", a + 13);
                if (b == std::string::npos) b = t.find_first_of(std::string("\0", 1), a);
                std::lock_guard g(m_);
                titles_.emplace_back(head_, toUtf8(t.substr(a + 13, b == std::string::npos ? b : b - a - 13)));
            }
        }
        left_ = meta_;
        return true;
    }
    void run() {
        std::vector<char> tmp(16384);
        int tries = 0;
        for (;;) {
            int64_t room = 0, go = -1;
            {
                std::unique_lock l(m_);
                cv_.wait(l, [&] { return stop_ || jump_ >= 0 || (!done_ && held() < int64_t(buf_.size())); });
                if (stop_) return;
                go = jump_;
                jump_ = -1;
                room = int64_t(buf_.size()) - held();
            }
            if (go >= 0) {
                src_.reset();
                if (auto r = connect(go)) src_ = std::move(*r);
            }
            int64_t got = -1;
            if (src_) {
                if (meta_ && !left_) {
                    if (!readTitle()) goto dropped;
                }
                {
                    int64_t n = std::min<int64_t>(room, int64_t(tmp.size()));
                    if (meta_) n = std::min<int64_t>(n, left_);
                    got = src_->read(tmp.data(), n);
                }
            }
            if (got > 0) {
                tries = 0;
                if (meta_) left_ -= int(got);
                std::lock_guard g(m_);
                if (jump_ >= 0) continue;  // moved while we were reading: these bytes are old
                const auto cap = int64_t(buf_.size());
                for (int64_t i = 0; i < got;) {
                    const int64_t k = (head_ + i) % cap, n = std::min(got - i, cap - k);
                    std::memcpy(&buf_[size_t(k)], &tmp[size_t(i)], size_t(n));
                    i += n;
                }
                head_ += got;
                cv_.notify_all();
                continue;
            }
        dropped:
            int64_t at = 0;
            {
                std::unique_lock l(m_);
                if (stop_) return;
                if (jump_ >= 0) continue;
                at = base_ + head_;
                const bool whole = !live_ && at >= size_;
                if (whole || tries >= o_.reconnects) {
                    done_ = true;
                    failed_ = !whole;
                    cv_.notify_all();
                    continue;
                }
                const auto pause = std::min<int64_t>(int64_t(o_.reconnectDelayMs) << std::min(tries, 10), 8000);
                cv_.wait_for(l, std::chrono::milliseconds(pause), [&] { return stop_ || jump_ >= 0; });
                if (stop_) return;
                if (jump_ >= 0) continue;
            }
            ++tries;
            src_.reset();
            if (auto r = connect(live_ ? 0 : at)) {
                src_ = std::move(*r);
                left_ = meta_;
                ++again_;
            }
        }
    }

    const std::string url_;
    const StreamOptions o_;
    SourcePtr src_;       // filling thread only, after begin()
    SourcePtr first_;     // never changes after begin()
    SourcePtr active_;    // same object, for interrupt()
    bool live_ = true;
    int64_t size_ = -1;
    int meta_ = 0, left_ = 0;
    mutable std::mutex m_;
    std::condition_variable cv_;
    std::vector<char> buf_;
    int64_t base_ = 0, head_ = 0, tail_ = 0, jump_ = -1;
    bool stop_ = false, done_ = false, failed_ = false;
    std::deque<std::pair<int64_t, std::string>> titles_;
    std::string title_, station_;
    std::atomic<int> again_{0};
    std::thread thread_;
};

}  // namespace

Result<SourcePtr> openFile(const std::string& path) {
#ifdef _WIN32
    const int n = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    std::wstring w(size_t(std::max(n, 1)), 0);
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, w.data(), n);
    std::FILE* f = _wfopen(w.c_str(), L"rb");
#else
    struct stat st{};
    if (stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) return fail("That is a folder: " + path);
    std::FILE* f = std::fopen(path.c_str(), "rb");
#endif
    if (!f) return fail("Can not open " + path);
    return std::make_shared<FileSource>(f);
}

Result<SourcePtr> openFd(int fd) {
#ifdef _WIN32
    const int mine = _dup(fd);
    std::FILE* f = mine < 0 ? nullptr : _fdopen(mine, "rb");
#else
    const int mine = fcntl(fd, F_DUPFD_CLOEXEC, 0);
    std::FILE* f = mine < 0 ? nullptr : fdopen(mine, "rb");
#endif
    if (!f) return fail("Can not open this file");
    return std::make_shared<FileSource>(f);
}

Result<SourcePtr> openMemory(std::string b) { return std::make_shared<MemorySource>(std::move(b)); }

bool isWebAddress(const std::string& s) {
    std::string h = s.substr(0, 8);
    std::transform(h.begin(), h.end(), h.begin(), [](char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; });
    return h.starts_with("http://") || h.starts_with("https://");
}

Result<std::shared_ptr<StreamSource>> openStream(const std::string& url, const StreamOptions& in) {
    StreamOptions o = in;
    if (!o.opener) o.opener = systemWebOpener();
    if (!o.opener) return fail("No web access here");
    auto s = std::make_shared<StreamImpl>(url, o);
    if (auto r = s->begin(); !r) return std::unexpected(r.error());
    return s;
}

#ifndef _WIN32
WebOpener systemWebOpener() { return {}; }
#endif

}  // namespace hem::playback
