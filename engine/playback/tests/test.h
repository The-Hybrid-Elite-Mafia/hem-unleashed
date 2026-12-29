// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
#include <cmath>
#include <cstdio>
#include <functional>
#include <numbers>
#include <string>
#include <vector>

struct Test {
    std::string group, name;
    std::function<void()> run;
};
std::vector<Test>& tests();
void report(bool ok, const char* file, int line, const std::string& what);
std::string fixture(const std::string& name);

struct Reg {
    Reg(const char* g, const char* n, std::function<void()> f) { tests().push_back({g, n, std::move(f)}); }
};
#define CAT2(a, b) a##b
#define CAT(a, b) CAT2(a, b)
#define TEST(group, name)                                  \
    static void CAT(t_, __LINE__)();                       \
    static Reg CAT(r_, __LINE__)(group, name, CAT(t_, __LINE__)); \
    static void CAT(t_, __LINE__)()
#define CHECK(x) report(bool(x), __FILE__, __LINE__, #x)
#define NEAR(a, b, tol)                                                                              \
    do {                                                                                             \
        const double va = double(a), vb = double(b);                                                 \
        report(std::abs(va - vb) <= (tol), __FILE__, __LINE__,                                       \
               std::string(#a) + " = " + std::to_string(va) + ", wanted " + std::to_string(vb) + " +-" + #tol); \
    } while (0)
#define NEED(x)                \
    do {                       \
        const bool ok_ = bool(x); \
        CHECK(ok_ && #x);      \
        if (!ok_) return;      \
    } while (0)

// Counts memory requests made on a thread while it is being watched.
struct AllocWatch {
    AllocWatch();
    ~AllocWatch();
    static long count();
};

// Strength of one tone in a mono signal, 1 = full scale.
inline double tone(const std::vector<double>& x, double hz, double rate, size_t from = 0, size_t n = 0) {
    if (!n) n = x.size() - from;
    double re = 0, im = 0, wsum = 0;
    for (size_t i = 0; i < n; ++i) {
        const double p = double(i) / double(n - 1) * 2 * std::numbers::pi;
        const double w = 0.35875 - 0.48829 * std::cos(p) + 0.14128 * std::cos(2 * p) - 0.01168 * std::cos(3 * p);
        const double a = 2 * std::numbers::pi * std::fmod(hz * double(i) / rate, 1.0);
        re += x[from + i] * w * std::cos(a);
        im += x[from + i] * w * std::sin(a);
        wsum += w;
    }
    return 2 * std::hypot(re, im) / wsum;
}
inline double db(double v) { return 20 * std::log10(std::max(v, 1e-15)); }
