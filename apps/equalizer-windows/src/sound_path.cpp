// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#define NOMINMAX
#include <windows.h>
#include <audioclient.h>
#include <avrt.h>
#include <ksmedia.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include <cstdio>
#include <vector>
#include "sound_path.h"

using Microsoft::WRL::ComPtr;

namespace hem::win {
namespace {
double now() noexcept { static const double f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return double(q.QuadPart); }(); LARGE_INTEGER t; QueryPerformanceCounter(&t); return double(t.QuadPart) / f; }

struct End {
    ComPtr<IAudioClient> client; HANDLE wake = nullptr; UINT32 step = 0, size = 0; int channels = 0; double rate = 0;
    ~End() { if (wake) CloseHandle(wake); }
};
// Shared mode, woken by Windows, with the shortest step the device's driver offers.
HRESULT open(const std::wstring& id, End& e, DWORD how = 0) {
    ComPtr<IMMDeviceEnumerator> list; ComPtr<IMMDevice> d; HRESULT h;
    if (FAILED(h = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&list)))) return h;
    if (FAILED(h = list->GetDevice(id.c_str(), &d))) return h;
    if (FAILED(h = d->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(e.client.GetAddressOf())))) return h;
    WAVEFORMATEX* f = nullptr; if (FAILED(h = e.client->GetMixFormat(&f))) return h;
    const bool isFloat = f->wFormatTag == WAVE_FORMAT_IEEE_FLOAT || (f->wFormatTag == WAVE_FORMAT_EXTENSIBLE && reinterpret_cast<WAVEFORMATEXTENSIBLE*>(f)->SubFormat.Data1 == WAVE_FORMAT_IEEE_FLOAT);
    e.channels = f->nChannels; e.rate = f->nSamplesPerSec;
    if (!isFloat || f->wBitsPerSample != 32) { CoTaskMemFree(f); return AUDCLNT_E_UNSUPPORTED_FORMAT; }
    ComPtr<IAudioClient3> c3; UINT32 usual = 0, unit = 0, least = 0, most = 0; h = E_FAIL;
    if (!how && SUCCEEDED(e.client.As(&c3)) && SUCCEEDED(c3->GetSharedModeEnginePeriod(f, &usual, &unit, &least, &most))) {
        h = c3->InitializeSharedAudioStream(AUDCLNT_STREAMFLAGS_EVENTCALLBACK, least, f, nullptr);
        if (SUCCEEDED(h)) e.step = least;
    }
    if (FAILED(h)) {
        e.client.Reset(); REFERENCE_TIME step = 0;
        if (SUCCEEDED(h = d->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(e.client.GetAddressOf()))) && SUCCEEDED(h = e.client->GetDevicePeriod(&step, nullptr)))
            h = e.client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK | how, 0, 0, f, nullptr);
        e.step = UINT32(step * e.rate / 1e7 + .5);
    }
    CoTaskMemFree(f); if (FAILED(h)) return h;
    e.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (FAILED(h = e.client->SetEventHandle(e.wake))) return h;
    return e.client->GetBufferSize(&e.size);
}
struct Urgent {  // Windows' own arrangement for sound threads
    DWORD n = 0; HANDLE h;
    Urgent() : h(AvSetMmThreadCharacteristicsW(L"Pro Audio", &n)) {}
    ~Urgent() { if (h) AvRevertMmThreadCharacteristics(h); }
};
}  // namespace

struct SoundPath::Io { End in, out; ComPtr<IAudioCaptureClient> from; ComPtr<IAudioRenderClient> to; std::vector<float> work; };

bool SoundPath::start(const std::wstring& cable, const std::wstring& speakerId, bool exit) {
    stop(); broken_ = false; gaps_ = 0; error_.clear(); io_ = new Io;
    const auto fail = [&](const char* what, HRESULT h) { char t[96]; std::snprintf(t, sizeof t, "%s, Windows says %08lX", what, static_cast<unsigned long>(h)); error_ = t; broken_ = true; delete io_; io_ = nullptr; return false; };
    HRESULT h;
    if (FAILED(h = open(cable, io_->in, exit ? 0 : AUDCLNT_STREAMFLAGS_LOOPBACK))) return fail("the cable could not be opened", h);
    if (FAILED(h = open(speakerId, io_->out))) return fail("the speakers could not be opened", h);
    if (FAILED(h = io_->in.client->GetService(IID_PPV_ARGS(&io_->from)))) return fail("the cable gives no sound", h);
    if (FAILED(h = io_->out.client->GetService(IID_PPV_ARGS(&io_->to)))) return fail("the speakers take no sound", h);
    inRate_ = io_->in.rate; outRate_ = io_->out.rate; inFrames_ = int(io_->in.step); outFrames_ = int(io_->out.step);
    io_->work.assign(std::size_t(io_->out.size) * 2, 0.f);
    // Windows hands sound over up to two steps at a time. One and a half steps and 3 ms is where test machines settled; it grows if that is too short.
    drift_.prepare(inRate_, outRate_, int(std::max(inFrames_ / inRate_, outFrames_ / outRate_) * inRate_ * 1.5 + inRate_ * .003));
    engine_.prepare(outRate_);
    BYTE* p = nullptr;  // begin with one step of silence, so the first wake-up is not already late
    if (SUCCEEDED(io_->to->GetBuffer(io_->out.step, &p))) io_->to->ReleaseBuffer(io_->out.step, AUDCLNT_BUFFERFLAGS_SILENT);
    if (FAILED(h = io_->in.client->Start())) return fail("the cable did not start", h);
    if (FAILED(h = io_->out.client->Start())) return fail("the speakers did not start", h);
    stop_ = false;
    inThread_ = std::thread([this] { in(); }); outThread_ = std::thread([this] { out(); });
    return true;
}
void SoundPath::stop() {
    if (!io_) return;
    stop_ = true; SetEvent(io_->in.wake); SetEvent(io_->out.wake);
    if (inThread_.joinable()) inThread_.join();
    if (outThread_.joinable()) outThread_.join();
    io_->in.client->Stop(); io_->out.client->Stop();
    delete io_; io_ = nullptr;
}
void SoundPath::in() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); { Urgent u;
    auto& e = io_->in; bool first = true;
    while (!stop_.load(std::memory_order_relaxed)) {
        WaitForSingleObject(e.wake, 200);
        for (;;) {
            BYTE* p; UINT32 n = 0; DWORD how = 0; const HRESULT h = io_->from->GetBuffer(&p, &n, &how, nullptr, nullptr);
            if (h == AUDCLNT_S_BUFFER_EMPTY) break;
            if (FAILED(h)) { broken_ = true; break; }
            if ((how & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) && !first) gaps_.fetch_add(1, std::memory_order_relaxed);
            first = false;
            drift_.put((how & AUDCLNT_BUFFERFLAGS_SILENT) ? nullptr : reinterpret_cast<const float*>(p), e.channels, int(n), now());
            io_->from->ReleaseBuffer(n);
        }
        if (broken_.load(std::memory_order_relaxed)) break;
    } } CoUninitialize();
}
void SoundPath::out() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); { Urgent u;
    auto& e = io_->out; float* w = io_->work.data();
    while (!stop_.load(std::memory_order_relaxed)) {
        if (WaitForSingleObject(e.wake, 200) != WAIT_OBJECT_0) { UINT32 q; if (FAILED(e.client->GetCurrentPadding(&q))) { broken_ = true; break; } continue; }
        UINT32 full = 0; if (FAILED(e.client->GetCurrentPadding(&full))) { broken_ = true; break; }
        // Keep two steps in Windows' hands, not the whole buffer: less waiting.
        const UINT32 want = std::min(e.size, e.step * 2), n = want > full ? want - full : 0;
        if (!n) continue;
        BYTE* p; if (FAILED(io_->to->GetBuffer(n, &p))) { broken_ = true; break; }
        drift_.take(w, int(n), now()); engine_.process(w, int(n));
        auto* o = reinterpret_cast<float*>(p); const int c = e.channels;
        for (UINT32 i = 0; i < n; ++i, o += c) {
            if (c == 1) { o[0] = (w[i * 2] + w[i * 2 + 1]) * .5f; continue; }
            o[0] = w[i * 2]; o[1] = w[i * 2 + 1]; for (int k = 2; k < c; ++k) o[k] = 0;
        }
        io_->to->ReleaseBuffer(n, 0);
    } } CoUninitialize();
}
}  // namespace hem::win
