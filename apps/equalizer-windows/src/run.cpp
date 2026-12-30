// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include "route.h"
#include "run.h"
#include "volume.h"

namespace hem::win {
namespace {
HANDLE quitEvent = nullptr;
BOOL WINAPI closing(DWORD) { SetEvent(quitEvent); Sleep(4000); return TRUE; }  // window closed, sign-out, shutdown: Windows waits for us here
LONG WINAPI crashed(EXCEPTION_POINTERS*) { TerminateProcess(GetCurrentProcess(), 3); return EXCEPTION_EXECUTE_HANDLER; }  // go at once, so the guard can act at once

bool startGuard() {
    std::wstring exe(32768, 0); exe.resize(GetModuleFileNameW(nullptr, exe.data(), DWORD(exe.size())));
    std::wstring line = L"\"" + exe + L"\" guard " + std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
    // Out of our own group of programs if Windows allows it, so that what ends us does not end the guard.
    for (DWORD away : {DWORD(CREATE_BREAKAWAY_FROM_JOB), DWORD(0)})
        if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP | away, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return true; }
    return false;
}
}  // namespace

int guard(unsigned long pid) {
    HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (p) { WaitForSingleObject(p, INFINITE); CloseHandle(p); }
    HANDLE one = CreateMutexW(nullptr, FALSE, kRunning);
    // If the app is already running again, the speakers are its business.
    const DWORD w = WaitForSingleObject(one, 0);
    if (w != WAIT_OBJECT_0 && w != WAIT_ABANDONED) return 0;
    bool ok = giveBack(); for (int i = 0; !ok && i < 20; ++i) { Sleep(500); ok = giveBack(); }
    ReleaseMutex(one); CloseHandle(one);
    return ok ? 0 : 1;
}

int run(const dsp::Settings& s, bool exit, const std::function<void(SoundPath&)>& report) {
    HANDLE one = CreateMutexW(nullptr, FALSE, kRunning);
    const DWORD w = WaitForSingleObject(one, 3000);
    if (w != WAIT_OBJECT_0 && w != WAIT_ABANDONED) { std::puts("already running"); return 2; }
    quitEvent = CreateEventW(nullptr, TRUE, FALSE, kQuit); ResetEvent(quitEvent);
    HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, kReady); ResetEvent(ready);
    SetConsoleCtrlHandler(closing, TRUE); SetUnhandledExceptionFilter(crashed);

    const auto cable = cableIn(); const auto from = exit ? cableOut() : cable.id;
    if (cable.id.empty() || from.empty()) { std::puts("the cable is not installed"); return 3; }
    // The guard first: from here on nothing can leave the speakers switched away.
    if (!startGuard()) { std::puts("the guard did not start"); return 4; }
    auto speakers = sendToCable();
    if (speakers.id.empty()) { std::puts("no speakers to play to"); giveBack(); return 5; }
    int rc = 0; SoundPath path; VolumeLink keys; path.set(s);
    if (!path.start(from, speakers.id, exit)) { std::printf("%s\n", path.error().c_str()); rc = 6; }
    else {
        if (!keys.start(cable.id, speakers.id)) std::puts("the volume keys could not be passed on");
        std::printf("playing to %ls\n", speakers.name.c_str()); std::fflush(stdout); SetEvent(ready);
        while (WaitForSingleObject(quitEvent, 1000) == WAIT_TIMEOUT) {
            if (path.broken()) {  // the speakers were unplugged, or their settings changed
                keys.stop(); path.stop(); speakers = sendToCable();
                if (speakers.id.empty() || !path.start(exit ? cableOut() : cableIn().id, speakers.id, exit)) { std::puts("waiting for speakers"); path.stop(); }
                else keys.start(cableIn().id, speakers.id);
            }
            if (report) report(path);
        }
    }
    keys.stop();
    // Speakers first, then our sound stops: programs move over before the cable goes quiet.
    if (!giveBack()) rc = rc ? rc : 7;
    path.stop(); ResetEvent(ready); ReleaseMutex(one); CloseHandle(one);
    return rc;
}
}  // namespace hem::win
