// HEM Unleashed. GPL-3.0-or-later. The sound part without a window, for tests on machines nobody looks at.
//   hem_eq_path run [flat | curve] [exit]     hem_eq_path give-back     hem_eq_path guard <process>
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "route.h"
#include "run.h"
int wmain(int n, wchar_t** a) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const std::wstring what = n > 1 ? a[1] : L"";
    if (what == L"guard" && n > 2) return hem::win::guard(std::wcstoul(a[2], nullptr, 10));
    if (what == L"give-back") return hem::win::giveBack() ? 0 : 1;
    if (what != L"run") { std::puts("run, give-back or guard"); return 1; }
    hem::dsp::Settings s;
    if (n > 2 && std::wstring(a[2]) == L"curve") { s.preampDb = -6; s.graphicGain[1] = 6; s.graphicGain[5] = -6; s.graphicGain[8] = 4; }
    return hem::win::run(s, n > 3 && std::wstring(a[3]) == L"exit", [](hem::win::SoundPath& p) {
        const auto [in, out] = p.longestMs();
        std::printf("own wait %.1f ms, steps in %.1f out %.1f ms, longest between %.1f and %.1f, ran dry %d, skipped %d, lost by Windows %d\n", p.waitMs(), p.inStepMs(), p.outStepMs(), in, out, p.ranDry(), p.skips(), p.gaps()); std::fflush(stdout);
    });
}
