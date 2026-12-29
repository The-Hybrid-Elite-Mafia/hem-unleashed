// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
#include <mutex>

#include "db.h"
#include "hem/library/library.h"

namespace hem::library {

struct Library::Impl {
    explicit Impl(const std::string& path) : db(path) {}
    mutable std::recursive_mutex m;
    mutable Db db;
    Limits limits;
    NameRules rules;
    std::mutex scanning;  // one scan at a time

    std::vector<int64_t> ids(const ListRef&) const;
    Result<ScanReport> scan(FileTree&, const std::vector<std::string>& roots, const ScanOptions&, const std::atomic<bool>*,
                            const std::function<void(const ScanProgress&)>&);
    void addItems(int64_t list, const std::vector<int64_t>& all);
    std::vector<int64_t> allItems(int64_t list) const;
    int64_t find(const std::string& location, const std::string& nextTo) const;  // playlist line to song, 0 = no
    void nameSong(int64_t song, const std::string& artist, const std::string& albumArtist, const std::string& genre, const std::string& composer);
    void link(int64_t list);  // fills in playlist lines whose song turned up later
};

std::string folderOf(const std::string& uri);  // everything before the last / or its phone spelling
std::string lastPart(const std::string& path);

}  // namespace hem::library
