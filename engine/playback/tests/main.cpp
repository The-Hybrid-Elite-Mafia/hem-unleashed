// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <new>

#include "test.h"

namespace {
int fails = 0, checks = 0;
std::atomic<long> bad{0};
thread_local bool watching = false;
void seen() {
    if (watching) bad.fetch_add(1);
}
}  // namespace
std::vector<Test>& tests() {
    static std::vector<Test> t;
    return t;
}
void report(bool ok, const char* file, int line, const std::string& what) {
    ++checks;
    if (ok) return;
    ++fails;
    std::printf("  FAIL %s:%d  %s\n", std::strrchr(file, '/') ? std::strrchr(file, '/') + 1 : file, line, what.c_str());
}
std::string fixture(const std::string& n) {
    const char* d = std::getenv("HEM_FIXTURES");
    return std::string(d ? d : "fixtures") + "/" + n;
}
AllocWatch::AllocWatch() { watching = true; }
AllocWatch::~AllocWatch() { watching = false; }
long AllocWatch::count() { return bad.exchange(0); }

#if defined(__linux__) && !defined(__ANDROID__) && !defined(__SANITIZE_ADDRESS__) && !defined(__SANITIZE_THREAD__)
// Catches every request, C library ones included.
extern "C" {
void* __libc_malloc(size_t);
void __libc_free(void*);
void* __libc_realloc(void*, size_t);
void* malloc(size_t n) { return seen(), __libc_malloc(n); }
void free(void* p) {
    if (p) seen();
    __libc_free(p);
}
void* realloc(void* p, size_t n) { return seen(), __libc_realloc(p, n); }
}
#else
void* operator new(size_t n) {
    seen();
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new(size_t n, const std::nothrow_t&) noexcept { return seen(), std::malloc(n ? n : 1); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
#endif

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    int ran = 0;
    for (auto& t : tests()) {
        bool want = argc < 2;
        for (int i = 1; i < argc; ++i) want |= t.group == argv[i] || t.name == argv[i];
        if (!want) continue;
        const int before = fails;
        t.run();
        ++ran;
        std::printf("%s %s: %s\n", fails == before ? "ok  " : "BAD ", t.group.c_str(), t.name.c_str());
    }
    std::printf("%d tests, %d checks, %d failed\n", ran, checks, fails);
    return fails || !ran ? 1 : 0;
}
