// HEM Unleashed. GPL-3.0-or-later. Runs the real sound path on a real Windows with two pretend sound devices and measures it.
//   path_test <hem_eq_path.exe> <part of the stand-in speakers' name>
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <endpointvolume.h>
#include <ksmedia.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <string>
#include <thread>
#include <vector>
#include "../src/route.h"
#include "../src/run.h"
#include "hem/dsp/engine.h"
using Microsoft::WRL::ComPtr; using namespace hem::win;

static int bad = 0;
static void check(bool ok, const char* what, double got = 0) { std::printf("%s  %s  (%.4g)\n", ok ? "ok  " : "FAIL", what, got); std::fflush(stdout); bad += !ok; }
static void must(HRESULT h, const char* what) { if (FAILED(h)) { std::printf("FAIL  %s: %08lX\n", what, (unsigned long)h); std::fflush(stdout); std::exit(2); } }
static double now() { LARGE_INTEGER f, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return double(t.QuadPart) / double(f.QuadPart); }

// Windows' other way to listen: to programs instead of to a device. Here: to this test itself.
struct Got final : IActivateAudioInterfaceCompletionHandler, IAgileObject {
    HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr); ComPtr<IAudioClient> c; HRESULT h = E_FAIL;
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; } ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i, void** o) override { if (i == __uuidof(IUnknown) || i == __uuidof(IActivateAudioInterfaceCompletionHandler)) *o = static_cast<IActivateAudioInterfaceCompletionHandler*>(this); else if (i == __uuidof(IAgileObject)) *o = static_cast<IAgileObject*>(this); else { *o = nullptr; return E_NOINTERFACE; } return S_OK; }
    HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation* op) override { HRESULT r = E_FAIL; ComPtr<IUnknown> u; h = op->GetActivateResult(&r, &u); if (SUCCEEDED(h)) h = r; if (SUCCEEDED(h)) h = u.As(&c); SetEvent(done); return S_OK; }
};
struct Open { ComPtr<IAudioClient> c; HANDLE wake; int ch; double rate; UINT32 size; };
static Open open(const std::wstring& id, DWORD how = 0) {
    ComPtr<IMMDeviceEnumerator> l; ComPtr<IMMDevice> d; Open o; WAVEFORMATEX* f;
    must(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&l)), "device list"); must(l->GetDevice(id.c_str(), &d), "device");
    must(d->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)o.c.GetAddressOf()), "activate"); must(o.c->GetMixFormat(&f), "format");
    o.ch = f->nChannels; o.rate = f->nSamplesPerSec;
    must(o.c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | how, 0, 0, f, nullptr), "initialize"); CoTaskMemFree(f);
    o.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr); must(o.c->SetEventHandle(o.wake), "event"); must(o.c->GetBufferSize(&o.size), "size");
    return o;
}
static Open byProgram() {
    static Got got; ResetEvent(got.done); AUDIOCLIENT_ACTIVATION_PARAMS a{}; a.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK; a.ProcessLoopbackParams.TargetProcessId = GetCurrentProcessId(); a.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
    PROPVARIANT v{}; v.vt = VT_BLOB; v.blob.cbSize = sizeof a; v.blob.pBlobData = reinterpret_cast<BYTE*>(&a); ComPtr<IActivateAudioInterfaceAsyncOperation> op;
    must(ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient), &v, &got, &op), "by program"); WaitForSingleObject(got.done, 5000); must(got.h, "by program");
    WAVEFORMATEX f{WAVE_FORMAT_IEEE_FLOAT, 2, 48000, 384000, 8, 32, 0}; Open o; o.c = got.c; o.ch = 2; o.rate = 48000; must(o.c->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 0, 0, &f, nullptr), "by program, start");
    o.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr); must(o.c->SetEventHandle(o.wake), "event"); o.size = 0; return o;
}
static bool inHand = false;  // time sound by when a program gets it, not by when Windows says it plays
struct Heard { std::vector<float> x; std::vector<double> at; double rate = 0; int lost = 0; };  // at: when each sample was caught

// Plays wave(sample number, rate) like any music program would, and records what Windows hands to the stand-in speakers.
static Heard listen(const std::wstring& playId, const std::wstring& recId, double seconds, const std::function<float(long, double)>& wave, const std::function<void(long, int, double)>& handed = {}, DWORD how = AUDCLNT_STREAMFLAGS_LOOPBACK) {
    Heard h; bool stop = false; HANDLE set = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::thread rec([&] {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED); { Open o = recId.empty() ? byProgram() : open(recId, how); ComPtr<IAudioCaptureClient> c; must(o.c->GetService(IID_PPV_ARGS(&c)), "capture"); h.rate = o.rate; h.x.reserve(size_t(o.rate * (seconds + 3))); h.at.reserve(h.x.capacity()); must(o.c->Start(), "start"); SetEvent(set); bool first = true;
        while (!stop) { WaitForSingleObject(o.wake, 100); BYTE* p; UINT32 n; DWORD say; UINT64 q;
            while (c->GetBuffer(&p, &n, &say, nullptr, &q) == S_OK) { const double t = now(); if ((say & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) && !first) ++h.lost; first = false; for (UINT32 i = 0; i < n; ++i) { h.x.push_back(say & AUDCLNT_BUFFERFLAGS_SILENT ? 0.f : ((float*)p)[i * o.ch]); h.at.push_back(inHand ? t : q / 1e7 + i / o.rate); } c->ReleaseBuffer(n); } }
        o.c->Stop(); } CoUninitialize();
    });
    WaitForSingleObject(set, 5000); Sleep(200);
    { Open o = open(playId); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); ComPtr<IAudioRenderClient> r; must(o.c->GetService(IID_PPV_ARGS(&r)), "render"); long at = 0; bool on = false; const UINT32 keep = std::min<UINT32>(o.size, UINT32(o.rate / 50));
      while (at < seconds * o.rate) { UINT32 full; must(o.c->GetCurrentPadding(&full), "padding"); const UINT32 n = keep > full ? keep - full : 0; if (n) { BYTE* p; must(r->GetBuffer(n, &p), "buffer"); for (UINT32 i = 0; i < n; ++i) for (int k = 0; k < o.ch; ++k) ((float*)p)[i * o.ch + k] = k < 2 ? wave(at + i, o.rate) : 0; r->ReleaseBuffer(n, 0); if (handed) handed(at, int(n), now()); at += n; } if (!on) { o.c->Start(); on = true; } WaitForSingleObject(o.wake, 100); }
      Sleep(400); o.c->Stop(); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL); }
    stop = true; rec.join(); return h;
}
struct Delay { double middle, low, high; int found; };
static Delay delay(const std::wstring& play, const std::wstring& rec, DWORD how = AUDCLNT_STREAMFLAGS_LOOPBACK) {
    // Clicks at uneven times, so they fall anywhere inside Windows' own steps.
    std::vector<long> clicks; std::vector<double> gave; double rate = 0;
    { long at = 24000; for (int i = 0; i < 40; ++i) { clicks.push_back(at); at += 14400 + (i * 7919) % 4801; } }
    gave.assign(clicks.size(), 0);
    auto h = listen(play, rec, (clicks.back() + 24000) / 48000. , [&](long n, double r) { rate = r; return std::binary_search(clicks.begin(), clicks.end(), n) ? .5f : 0.f; },
        [&](long at, int n, double t) { for (size_t i = 0; i < clicks.size(); ++i) if (clicks[i] >= at && clicks[i] < at + n) gave[i] = t; }, how);
    std::vector<double> d;
    for (size_t i = 0; i < clicks.size(); ++i) { if (gave[i] == 0) continue; double top = .02, when = -1; for (size_t k = 0; k < h.x.size(); ++k) if (h.at[k] > gave[i] - .002 && h.at[k] < gave[i] + .28 && std::fabs(h.x[k]) > top) { top = std::fabs(h.x[k]); when = h.at[k]; } if (when > 0) d.push_back((when - gave[i]) * 1000); }
    std::sort(d.begin(), d.end()); if (d.empty()) return {0, 0, 0, 0};
    return {d[d.size() / 2], d.front(), d.back(), int(d.size())};
}
static double level(const std::vector<float>& x) {  // loudness of the middle third, dB of a sine's top
    const size_t from = x.size() / 3, n = x.size() / 3; double e = 0; for (size_t i = 0; i < n; ++i) e += double(x[from + i]) * x[from + i];
    return 10 * std::log10(2 * e / double(n) + 1e-12);
}
static double wobble(const Heard& h, double hz) {  // how far the pitch strays, in cents (100 cents = one piano key), from the time 50 waves take
    std::vector<double> up; for (size_t i = size_t(h.rate * 2) + 1; i + size_t(h.rate) < h.x.size(); ++i) if (h.x[i - 1] < 0 && h.x[i] >= 0) up.push_back(double(i) - h.x[i] / (h.x[i] - h.x[i - 1]));
    double most = 0; for (size_t i = 50; i < up.size(); i += 25) most = std::max(most, std::fabs(1200 * std::log2(50 * h.rate / hz / (up[i] - up[i - 50])))); return most;
}
static auto tone(double hz, double loud = .1) { return [=](long n, double r) { return float(loud * std::sin(2 * 3.14159265358979 * hz * n / r)); }; }
static int breaks(const Heard& h, double hz) {
    if (level(h.x) < -23) return -1;  // the tone is not even there  // places where a steady tone is torn: a sine always follows from its last two samples
    const double c = 2 * std::cos(2 * 3.14159265358979 * hz / h.rate); int n = 0; long last = -100000; const long a = long(h.rate), b = long(h.x.size() - h.rate);
    for (long i = a; i < b; ++i) if (std::fabs(h.x[i] - c * h.x[i - 1] + h.x[i - 2]) > .004 && i - last > h.rate / 100) { ++n; last = i; }
    return n;
}

static ComPtr<IAudioEndpointVolume> volumeOf(const std::wstring& id) { ComPtr<IMMDeviceEnumerator> l; ComPtr<IMMDevice> d; ComPtr<IAudioEndpointVolume> v; must(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&l)), "list"); must(l->GetDevice(id.c_str(), &d), "device"); must(d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, (void**)v.GetAddressOf()), "volume"); return v; }
static std::wstring exe;
struct App { PROCESS_INFORMATION p{}; };
static App begin(const wchar_t* how, bool wait = true) {
    HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, kReady); ResetEvent(ready); App a; STARTUPINFOW s{}; s.cb = sizeof s; std::wstring line = L"\"" + exe + L"\" run " + how;
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &s, &a.p)) { std::puts("FAIL  could not start the app"); std::exit(2); }
    if (wait && WaitForSingleObject(ready, 15000) != WAIT_OBJECT_0) { DWORD c = 0; GetExitCodeProcess(a.p.hProcess, &c); check(false, "app came up", c); std::exit(2); }
    return a;
}
static void quit(App& a) { HANDLE q = CreateEventW(nullptr, TRUE, FALSE, kQuit); SetEvent(q); WaitForSingleObject(a.p.hProcess, 10000); CloseHandle(q); }
static bool allAt(const std::wstring& id) { for (int r = 0; r < 3; ++r) if (defaultOutput(r) != id) return false; return true; }
static double back(const std::wstring& id, double from, double most = 15) { while (now() - from < most) { if (allAt(id)) return (now() - from) * 1000; Sleep(2); } return -1; }
static std::vector<DWORD> copies() { std::vector<DWORD> v; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e{}; e.dwSize = sizeof e; const auto name = exe.substr(exe.find_last_of(L"\\/") + 1); for (BOOL ok = Process32FirstW(s, &e); ok; ok = Process32NextW(s, &e)) if (name == e.szExeFile) v.push_back(e.th32ProcessID); CloseHandle(s); return v; }
static bool alone(double most = 8) { const double t = now(); while (now() - t < most) { if (copies().empty()) return true; Sleep(20); } return false; }
static std::wstring onceLine() { wchar_t v[2048]{}; DWORD n = sizeof v; return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", L"HEM Unleashed EQ speakers", RRF_RT_REG_SZ, nullptr, v, &n) ? L"" : v; }

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) return 1;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); exe = argv[1]; const std::wstring want = argv[2];
    std::wstring speakers;
    for (auto& d : outputs()) { std::printf("output: %ls\n", d.name.c_str()); if (d.name.find(want) != std::wstring::npos) speakers = d.id; }
    const auto cable = cableIn();
    const auto exit = speakers;  // recorded at the very end of Windows, just before the driver
    check(!speakers.empty(), "stand-in speakers are there"); check(!cable.id.empty() && !cableOut().empty(), "the cable is there"); if (bad) return 1;
    giveBack(); for (int r = 0; r < 3; ++r) setDefault(speakers, r); check(allAt(speakers), "speakers chosen to begin with");

    std::puts("\n== delay");
    const auto plain = delay(speakers, exit); std::printf("straight to the speakers: %.1f ms (%.1f to %.1f, %d of 40 clicks)\n", plain.middle, plain.low, plain.high, plain.found);
    inHand = true; for (int k = 0; k < 4; ++k) { const auto d = k == 0 ? delay(speakers, speakers) : k == 1 ? delay(cable.id, cable.id) : k == 2 ? delay(cable.id, cableOut(), 0) : delay(cable.id, L"");
        const char* n[] = {"speakers, listening to the device", "cable, listening to what goes in", "cable, listening at its exit", "cable, listening to programs"}; std::printf("in our hands after: %5.1f ms (%.1f to %.1f, %d)  %s\n", d.middle, d.low, d.high, d.found, n[k]); }
    inHand = false;
    auto a = begin(L"flat"); check(allAt(cable.id), "everything goes to the cable"); check(owing() && !onceLine().empty(), "the way back is written down");
    Sleep(1500);
    quit(a); alone(); a = begin(L"flat exit"); Sleep(1500);
    const auto other = delay(defaultOutput(1), exit); std::printf("by the cable's exit:      %.1f ms (%.1f to %.1f, %d of 40 clicks)\n", other.middle, other.low, other.high, other.found);
    quit(a); alone(); a = begin(L"flat"); Sleep(1500);
    const auto ours = delay(defaultOutput(1), exit); std::printf("through the equalizer:    %.1f ms (%.1f to %.1f, %d of 40 clicks)\n", ours.middle, ours.low, ours.high, ours.found);
    std::printf("ADDED DELAY: %.1f ms\n", ours.middle - plain.middle); check(plain.found >= 36 && ours.found >= 36, "clicks found", ours.found);

    std::puts("\n== steady sound, 20 s");
    { const auto d = listen(speakers, exit, 20, tone(1000)); const int n = breaks(d, 1000); std::printf("straight: %d breaks, %d lost by the recorder, pitch strays %.2f cents\n", n, d.lost, wobble(d, 1000)); check(n >= 0, "tone heard", n); }
    { const auto d = listen(cable.id, exit, 20, tone(1000)); const int n = breaks(d, 1000); const double w = wobble(d, 1000); std::printf("through the equalizer: %d breaks, %d lost by the recorder, pitch strays %.2f cents\n", n, d.lost, w); check(w < 4, "pitch stays put, cents", w); check(n >= 0, "tone heard", n); }

    std::puts("\n== the curve");
    const double hz[] = {62.5, 250, 1000, 8000}; double straight[4], flat[4];
    for (int i = 0; i < 4; ++i) { auto h = listen(speakers, exit, 3, tone(hz[i])); straight[i] = level(h.x); h = listen(cable.id, exit, 3, tone(hz[i])); flat[i] = level(h.x); }
    for (int i = 0; i < 4; ++i) { char t[80]; std::snprintf(t, sizeof t, "flat changes nothing at %g Hz, dB", hz[i]); std::printf("(straight %.2f dB) ", straight[i]); check(std::fabs(flat[i] - straight[i]) < .3 && std::fabs(straight[i] + 20) < .5, t, flat[i] - straight[i]); }
    { auto keys = volumeOf(cable.id), real = volumeOf(speakers); float was = 0, got = 0; BOOL m = FALSE; real->GetMasterVolumeLevelScalar(&was);
      for (float to : {.3f, .75f}) { keys->SetMasterVolumeLevelScalar(to, nullptr); Sleep(300); real->GetMasterVolumeLevelScalar(&got); check(std::fabs(got - to) < .02, "Windows' volume reaches the speakers", got); }
      keys->SetMute(TRUE, nullptr); Sleep(300); real->GetMute(&m); check(m, "so does mute", m); keys->SetMute(FALSE, nullptr); Sleep(300); real->GetMute(&m); check(!m, "and mute off", m);
      keys->SetMasterVolumeLevelScalar(was, nullptr); Sleep(300); }

    std::puts("\n== the speakers come back");
    double t = now(); quit(a); check(allAt(speakers), "closed the normal way", (now() - t) * 1000); check(!owing() && onceLine().empty(), "nothing left over"); check(alone(), "no copy left running");
    a = begin(L"curve"); Sleep(1000);
    for (int i = 0; i < 4; ++i) {
        auto h = listen(cable.id, exit, 3, tone(hz[i])); const double got = level(h.x) - flat[i];
        hem::dsp::Engine e; e.prepare(h.rate); hem::dsp::Settings s; s.preampDb = -6; s.graphicGain[1] = 6; s.graphicGain[5] = -6; s.graphicGain[8] = 4; e.setSettings(s);
        std::vector<float> x(size_t(h.rate * 3) * 2); for (size_t k = 0; k < x.size() / 2; ++k) x[k * 2] = x[k * 2 + 1] = tone(hz[i])(long(k), h.rate); e.process(x.data(), int(x.size() / 2)); std::vector<float> m; for (size_t k = 0; k < x.size(); k += 2) m.push_back(x[k]);
        const double asked = level(m) + 20; char tx[80]; std::snprintf(tx, sizeof tx, "curve at %g Hz, asked %.2f dB, got", hz[i], asked); check(std::fabs(got - asked) < .3, tx, got);
    }
    t = now(); TerminateProcess(a.p.hProcess, 9); double ms = back(speakers, t); check(ms >= 0, "app ended by force, back after ms", ms); check(alone() && !owing(), "guard cleaned up and left");
    { auto h = listen(defaultOutput(1), exit, 3, tone(1000)); check(std::fabs(level(h.x) - straight[2]) < .3, "and sound plays there"); }

    a = begin(L"flat"); t = now(); CreateRemoteThread(a.p.hProcess, nullptr, 0, (LPTHREAD_START_ROUTINE)(void*)16, nullptr, 0, nullptr); ms = back(speakers, t); check(ms >= 0, "app really crashed, back after ms", ms);
    { DWORD c = 0; WaitForSingleObject(a.p.hProcess, 8000); GetExitCodeProcess(a.p.hProcess, &c); check(c != 0 && c != STILL_ACTIVE, "it was a crash", c); } alone();

    a = begin(L"flat"); for (DWORD id : copies()) { HANDLE p = OpenProcess(PROCESS_TERMINATE, FALSE, id); TerminateProcess(p, 9); CloseHandle(p); } alone();
    check(allAt(cable.id) && owing(), "app and guard both cut off, as when the power goes: still on the cable");
    { std::wstring line = onceLine(); std::printf("Windows will run at the next sign-in: %ls\n", line.c_str()); STARTUPINFOW s{}; s.cb = sizeof s; PROCESS_INFORMATION p{}; t = now(); if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) WaitForSingleObject(p.hProcess, 10000); ms = back(speakers, t); check(ms >= 0, "running that brings them back, ms", ms); }

    a = begin(L"flat"); for (DWORD id : copies()) { HANDLE p = OpenProcess(PROCESS_TERMINATE, FALSE, id); TerminateProcess(p, 9); CloseHandle(p); } alone();
    a = begin(L"flat"); quit(a); check(allAt(speakers), "cut off, started again, closed: the right speakers");  alone();

    a = begin(L"flat"); { std::ofstream f(notePath().c_str()); f << "gone\ngone\ngone\n"; } TerminateProcess(a.p.hProcess, 9); ms = back(speakers, now()); check(ms >= 0, "old speakers unplugged: goes to ones that are there, ms", ms); alone();

    a = begin(L"flat"); for (int r = 0; r < 3; ++r) setDefault(speakers, r); quit(a); check(allAt(speakers) && !owing(), "speakers the user picks meanwhile are kept"); alone();
    std::printf("\n%s: %d failed\n", bad ? "NOT GOOD" : "ALL GOOD", bad); return bad != 0;
}
