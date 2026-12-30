// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#define NOMINMAX
#include <initguid.h>
#include <windows.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <propvarutil.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <wrl/client.h>
#include <fstream>
#include "route.h"

using Microsoft::WRL::ComPtr;

// Windows has no public call to choose the default speakers. This is the one its own sound panel uses; only one entry of it is used here.
MIDL_INTERFACE("f8679f50-850a-41cf-9c72-430f290290c8") IPolicyConfig : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE unused1() = 0; virtual HRESULT STDMETHODCALLTYPE unused2() = 0; virtual HRESULT STDMETHODCALLTYPE unused3() = 0;
    virtual HRESULT STDMETHODCALLTYPE unused4() = 0; virtual HRESULT STDMETHODCALLTYPE unused5() = 0; virtual HRESULT STDMETHODCALLTYPE unused6() = 0;
    virtual HRESULT STDMETHODCALLTYPE unused7() = 0; virtual HRESULT STDMETHODCALLTYPE unused8() = 0; virtual HRESULT STDMETHODCALLTYPE unused9() = 0;
    virtual HRESULT STDMETHODCALLTYPE unused10() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR id, ERole role) = 0;
};
static const CLSID kPolicyConfig = {0x870af99c, 0x171d, 0x4f9e, {0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9}};
static const IID kIPolicyConfig = {0xf8679f50, 0x850a, 0x41cf, {0x9c, 0x72, 0x43, 0x0f, 0x29, 0x02, 0x90, 0xc8}};

namespace hem::win {
namespace {
constexpr wchar_t kOnce[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", kOnceName[] = L"HEM Unleashed EQ speakers";

ComPtr<IMMDeviceEnumerator> list() {
    ComPtr<IMMDeviceEnumerator> e;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&e));
    return e;
}
Device describe(IMMDevice* d) {
    Device out; LPWSTR id = nullptr;
    if (SUCCEEDED(d->GetId(&id))) { out.id = id; CoTaskMemFree(id); }
    ComPtr<IPropertyStore> p; PROPVARIANT v; PropVariantInit(&v);
    if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, &p)) && SUCCEEDED(p->GetValue(PKEY_Device_FriendlyName, &v)) && v.vt == VT_LPWSTR) out.name = v.pwszVal;
    PropVariantClear(&v);
    return out;
}
std::vector<Device> all(EDataFlow flow) {
    std::vector<Device> out; auto e = list(); ComPtr<IMMDeviceCollection> c; UINT n = 0;
    if (!e || FAILED(e->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &c)) || FAILED(c->GetCount(&n))) return out;
    for (UINT i = 0; i < n; ++i) { ComPtr<IMMDevice> d; if (SUCCEEDED(c->Item(i, &d))) out.push_back(describe(d.Get())); }
    return out;
}
std::wstring exePath() { std::wstring p(32768, 0); p.resize(GetModuleFileNameW(nullptr, p.data(), DWORD(p.size()))); return p; }

// Three lines, one for each kind of sound. The file is put in place in one step, so it is never half written.
bool writeNote(const std::wstring (&ids)[3]) {
    const auto path = notePath(), fresh = path + L".new";
    std::string text; for (auto& id : ids) { for (wchar_t c : id) text += char(c); text += '\n'; }
    HANDLE f = CreateFileW(fresh.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0; const bool ok = WriteFile(f, text.data(), DWORD(text.size()), &n, nullptr) && n == text.size() && FlushFileBuffers(f);
    CloseHandle(f);
    return ok && MoveFileExW(fresh.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
bool readNote(std::wstring (&ids)[3]) {
    std::ifstream f(notePath().c_str()); if (!f) return false;
    for (auto& id : ids) { std::string line; std::getline(f, line); id.assign(line.begin(), line.end()); }
    return true;
}
void askForUndo(bool on) {
    HKEY k; if (RegCreateKeyExW(HKEY_CURRENT_USER, kOnce, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr)) return;
    if (on) { const auto line = L"\"" + exePath() + L"\" give-back"; RegSetValueExW(k, kOnceName, 0, REG_SZ, reinterpret_cast<const BYTE*>(line.c_str()), DWORD((line.size() + 1) * 2)); }
    else RegDeleteValueW(k, kOnceName);
    RegCloseKey(k);
}
Device pick(const std::wstring& id) {  // that device, or any other real one
    auto have = outputs(); Device other;
    for (auto& d : have) { if (d.id == id && !isCable(d)) return d; if (other.id.empty() && !isCable(d)) other = d; }
    return other;
}
}  // namespace

std::wstring notePath() {
    PWSTR p = nullptr; std::wstring dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) dir = p;
    CoTaskMemFree(p);
    dir += L"\\HEM Unleashed EQ"; CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\speakers.txt";
}
bool isCable(const Device& d) { return d.name.find(L"VB-Audio Virtual Cable") != std::wstring::npos; }
std::vector<Device> outputs() { return all(eRender); }
// The cable has two entrances, an ordinary one and one with 16 channels. Ours is the ordinary one.
Device cableIn() { Device other; for (auto& d : all(eRender)) if (isCable(d)) { if (d.name.find(L"16") == std::wstring::npos) return d; other = d; } return other; }
static bool toCable(const std::wstring& id) { for (auto& d : all(eRender)) if (d.id == id) return isCable(d); return false; }
std::wstring cableOut() { for (auto& d : all(eCapture)) if (isCable(d)) return d.id; return {}; }
std::wstring defaultOutput(int role) {
    auto e = list(); ComPtr<IMMDevice> d;
    return e && SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, ERole(role), &d)) ? describe(d.Get()).id : std::wstring{};
}
bool setDefault(const std::wstring& id, int role) {
    ComPtr<IPolicyConfig> p;
    return SUCCEEDED(CoCreateInstance(kPolicyConfig, nullptr, CLSCTX_ALL, kIPolicyConfig, reinterpret_cast<void**>(p.GetAddressOf()))) && SUCCEEDED(p->SetDefaultEndpoint(id.c_str(), ERole(role)));
}
bool owing() { return GetFileAttributesW(notePath().c_str()) != INVALID_FILE_ATTRIBUTES; }

Device sendToCable() {
    const auto cable = cableIn(); if (cable.id.empty()) return {};
    std::wstring was[3], old[3]; const bool note = readNote(old);
    for (int r = 0; r < 3; ++r) {
        was[r] = defaultOutput(r);
        if (was[r].empty() || toCable(was[r])) was[r] = pick(note ? old[r] : L"").id;  // we were cut off before, or the cable was already chosen
    }
    const auto speakers = pick(was[1]);
    if (speakers.id.empty() || !writeNote(was)) return {};
    askForUndo(true);
    for (int r = 0; r < 3; ++r) if (!setDefault(cable.id, r)) { giveBack(); return {}; }
    return speakers;
}

bool giveBack() {
    std::wstring was[3]; if (!readNote(was)) { askForUndo(false); return true; }
    bool ok = true;
    for (int r = 0; r < 3; ++r) {
        if (const auto at = defaultOutput(r); !at.empty() && !toCable(at)) continue;
        const auto to = pick(was[r]);
        ok = !to.id.empty() && setDefault(to.id, r) && defaultOutput(r) == to.id && ok;
    }
    if (ok) { DeleteFileW(notePath().c_str()); askForUndo(false); }
    return ok;
}
}  // namespace hem::win
