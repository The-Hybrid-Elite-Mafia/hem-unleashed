// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// Where bytes come from: a file, a phone document, or an internet station.
#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include "types.h"

namespace hem::playback {

class ByteSource {
public:
    virtual ~ByteSource() = default;
    virtual int64_t read(void* dst, int64_t bytes) = 0;      // 0 = end, below 0 = error
    virtual bool seek(int64_t) { return false; }             // absolute
    virtual int64_t size() const { return -1; }              // -1 = unknown
    virtual bool seekable() const { return false; }
    virtual std::string header(const std::string&) const { return {}; }  // lower-case name, web sources only
    virtual void interrupt() {}                              // makes a blocked read return; any thread
};
using SourcePtr = std::shared_ptr<ByteSource>;

Result<SourcePtr> openFile(const std::string& utf8Path);
Result<SourcePtr> openFd(int fd);  // takes a copy of the descriptor; used for Android documents
Result<SourcePtr> openMemory(std::string bytes);

// Opens a web address starting at a byte. Each system supplies its own (WinHTTP on Windows, the
// phone's own web client on Android) so certificates are checked by the system.
struct WebRequest {
    std::string url;
    int64_t offset = 0;
    std::string userAgent = "HEM-Unleashed";
    int timeoutMs = 15000;
};
using WebOpener = std::function<Result<SourcePtr>(const WebRequest&)>;
WebOpener systemWebOpener();  // empty function where the app must supply one

// Buffered, reconnecting reader for web audio and radio stations. Strips the song names a station
// mixes into its sound and reports each one when the listener reaches it.
struct StreamOptions {
    WebOpener opener;
    std::string userAgent = "HEM-Unleashed";
    int timeoutMs = 15000;
    int bufferBytes = 1 << 20;
    int reconnects = 8;           // tries in a row before giving up
    int reconnectDelayMs = 250;   // doubles each try, up to 8 s
};
class StreamSource : public ByteSource {
public:
    virtual std::string title() const = 0;        // song name at the read point
    virtual std::string stationName() const = 0;
    virtual int bufferedBytes() const = 0;
    virtual int reconnectCount() const = 0;
};
Result<std::shared_ptr<StreamSource>> openStream(const std::string& url, const StreamOptions&);
bool isWebAddress(const std::string&);

}  // namespace hem::playback
