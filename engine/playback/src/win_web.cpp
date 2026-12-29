// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
// Web audio on Windows, through the system's own web client: its certificates, its proxy settings.
#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <mutex>

#include "hem/playback/byte_source.h"

namespace hem::playback {
namespace {
std::wstring widen(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(size_t(std::max(n, 1)), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    w.pop_back();
    return w;
}

class Web : public ByteSource {
public:
    ~Web() override {
        interrupt();
        if (con_) WinHttpCloseHandle(con_);
        if (net_) WinHttpCloseHandle(net_);
    }
    Result<void> open(const WebRequest& q) {
        const auto url = widen(q.url);
        URL_COMPONENTS u{};
        u.dwStructSize = sizeof u;
        u.dwHostNameLength = u.dwUrlPathLength = u.dwExtraInfoLength = DWORD(-1);
        if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) return fail("That is not a web address");
        const std::wstring host(u.lpszHostName, u.dwHostNameLength);
        std::wstring path(u.lpszUrlPath, u.dwUrlPathLength + u.dwExtraInfoLength);
        if (const auto h = path.find(L'#'); h != std::wstring::npos) path.resize(h);
        if (path.empty() || path[0] != L'/') path = L"/" + path;
        net_ = WinHttpOpen(widen(q.userAgent).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!net_) return fail("No web access");
        WinHttpSetTimeouts(net_, q.timeoutMs, q.timeoutMs, q.timeoutMs, q.timeoutMs);
        con_ = WinHttpConnect(net_, host.c_str(), u.nPort, 0);
        req_ = con_ ? WinHttpOpenRequest(con_, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                         u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)
                    : nullptr;
        if (!req_) return fail("Can not reach this address");
        std::wstring head = L"Icy-MetaData: 1\r\n";
        if (q.offset > 0) head += L"Range: bytes=" + std::to_wstring(q.offset) + L"-\r\n";
        if (!WinHttpSendRequest(req_, head.c_str(), DWORD(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(req_, nullptr))
            return fail("No answer from this address");
        DWORD code = 0, n = sizeof code;
        WinHttpQueryHeaders(req_, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n, nullptr);
        if (code != 200 && code != 206) return fail("The address answered with error " + std::to_string(code));
        const auto len = header("content-length");
        if (!len.empty()) size_ = std::strtoll(len.c_str(), nullptr, 10) + (code == 206 ? q.offset : 0);
        // A server that ignores the start point sends everything: skip up to it ourselves.
        for (int64_t skip = code == 200 ? q.offset : 0; skip > 0;) {
            char b[8192];
            const auto g = read(b, std::min<int64_t>(skip, sizeof b));
            if (g <= 0) return fail("The connection ended early");
            skip -= g;
        }
        return {};
    }
    int64_t read(void* d, int64_t n) override {
        HINTERNET r = nullptr;
        {
            std::lock_guard g(m_);
            r = req_;
        }
        DWORD got = 0;
        if (!r || !WinHttpReadData(r, d, DWORD(std::min<int64_t>(n, 1 << 20)), &got)) return -1;
        return got;
    }
    int64_t size() const override { return size_; }
    std::string header(const std::string& k) const override {
        std::lock_guard g(m_);
        const auto name = widen(k);
        DWORD n = 0;
        if (!req_) return {};
        WinHttpQueryHeaders(req_, WINHTTP_QUERY_CUSTOM, name.c_str(), nullptr, &n, nullptr);
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || !n) return {};
        std::wstring w(n / sizeof(wchar_t), 0);
        if (!WinHttpQueryHeaders(req_, WINHTTP_QUERY_CUSTOM, name.c_str(), w.data(), &n, nullptr)) return {};
        w.resize(n / sizeof(wchar_t));
        // Header bytes arrive widened one by one; put them back.
        std::string s;
        for (wchar_t c : w) s += char(c);
        return s;
    }
    void interrupt() override {
        std::lock_guard g(m_);
        if (req_) WinHttpCloseHandle(req_);  // makes a waiting read come back
        req_ = nullptr;
    }

private:
    mutable std::mutex m_;
    HINTERNET net_ = nullptr, con_ = nullptr, req_ = nullptr;
    int64_t size_ = -1;
};
}  // namespace

WebOpener systemWebOpener() {
    return [](const WebRequest& q) -> Result<SourcePtr> {
        auto w = std::make_shared<Web>();
        if (auto r = w->open(q); !r) return std::unexpected(r.error());
        return w;
    };
}

}  // namespace hem::playback
