// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#define NOMINMAX
#include <windows.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>
#include <atomic>
#include "volume.h"
using Microsoft::WRL::ComPtr;
namespace hem::win {
namespace {
// Lives as long as Windows holds on to it, apart from the link itself.
class Listener final : public IAudioEndpointVolumeCallback {
public:
    explicit Listener(ComPtr<IAudioEndpointVolume> to) : to_(std::move(to)) {}
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override { const ULONG n = --refs_; if (!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
        if (id != __uuidof(IUnknown) && id != __uuidof(IAudioEndpointVolumeCallback)) { *out = nullptr; return E_NOINTERFACE; }
        *out = this; AddRef(); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnNotify(AUDIO_VOLUME_NOTIFICATION_DATA* d) override {
        if (d) { to_->SetMasterVolumeLevelScalar(d->fMasterVolume, nullptr); to_->SetMute(d->bMuted, nullptr); }
        return S_OK;
    }
private:
    ~Listener() = default;
    std::atomic<ULONG> refs_{1}; ComPtr<IAudioEndpointVolume> to_;
};
ComPtr<IAudioEndpointVolume> volume(const std::wstring& id) {
    ComPtr<IMMDeviceEnumerator> l; ComPtr<IMMDevice> d; ComPtr<IAudioEndpointVolume> v;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&l))) && SUCCEEDED(l->GetDevice(id.c_str(), &d)))
        d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(v.GetAddressOf()));
    return v;
}
}  // namespace
struct VolumeLink::Impl { ComPtr<IAudioEndpointVolume> cable; ComPtr<Listener> ear; };
VolumeLink::VolumeLink() = default;
VolumeLink::~VolumeLink() { stop(); }
bool VolumeLink::start(const std::wstring& cable, const std::wstring& speakers) {
    stop(); auto from = volume(cable), to = volume(speakers); if (!from || !to) return false;
    float at = 1; BOOL mute = FALSE;
    if (FAILED(to->GetMasterVolumeLevelScalar(&at)) || FAILED(to->GetMute(&mute))) return false;
    from->SetMasterVolumeLevelScalar(at, nullptr); from->SetMute(mute, nullptr);
    impl_ = std::make_unique<Impl>(); impl_->cable = from; impl_->ear.Attach(new Listener(to));
    if (FAILED(from->RegisterControlChangeNotify(impl_->ear.Get()))) { impl_.reset(); return false; }
    return true;
}
void VolumeLink::stop() { if (impl_) { impl_->cable->UnregisterControlChangeNotify(impl_->ear.Get()); impl_.reset(); } }
}  // namespace hem::win
