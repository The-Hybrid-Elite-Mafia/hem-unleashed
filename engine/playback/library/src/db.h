// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// A thin, checked layer over SQLite.
#include <sqlite3.h>

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace hem::library {

struct DbError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

class Statement {
public:
    template <class... A>
    Statement(sqlite3* db, sqlite3_stmt* s, const A&... a) : db_(db), s_(s) {
        (bind(a), ...);
    }
    ~Statement() {
        sqlite3_reset(s_);
        sqlite3_clear_bindings(s_);
    }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    template <class... A>
    Statement& with(const A&... a) {
        (bind(a), ...);
        return *this;
    }
    bool next() {
        const int r = sqlite3_step(s_);
        if (r == SQLITE_ROW) return true;
        if (r == SQLITE_DONE) return false;
        throw DbError(sqlite3_errmsg(db_));
    }
    void run() {
        while (next()) {}
    }
    int64_t num(int c) const { return sqlite3_column_int64(s_, c); }
    int small(int c) const { return sqlite3_column_int(s_, c); }
    double real(int c) const { return sqlite3_column_double(s_, c); }
    bool null(int c) const { return sqlite3_column_type(s_, c) == SQLITE_NULL; }
    std::string text(int c) const {
        const void* p = sqlite3_column_blob(s_, c);
        return p ? std::string(static_cast<const char*>(p), size_t(sqlite3_column_bytes(s_, c))) : std::string();
    }

private:
    void ok(int r) {
        if (r != SQLITE_OK) throw DbError(sqlite3_errmsg(db_));
    }
    void bind(std::string_view v) { ok(sqlite3_bind_text64(s_, ++n_, v.data() ? v.data() : "", v.size(), SQLITE_TRANSIENT, SQLITE_UTF8)); }
    void bind(const std::string& v) { bind(std::string_view(v)); }
    void bind(const char* v) { bind(std::string_view(v)); }
    void bind(int v) { ok(sqlite3_bind_int(s_, ++n_, v)); }
    void bind(int64_t v) { ok(sqlite3_bind_int64(s_, ++n_, v)); }
    void bind(double v) { ok(sqlite3_bind_double(s_, ++n_, v)); }
    void bind(const std::optional<double>& v) { v ? bind(*v) : ok(sqlite3_bind_null(s_, ++n_)); }
    sqlite3* db_;
    sqlite3_stmt* s_;
    int n_ = 0;
};

class Db {
public:
    explicit Db(const std::string& path) {
        if (sqlite3_open_v2(path.c_str(), &db_, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr) != SQLITE_OK) {
            const std::string why = db_ ? sqlite3_errmsg(db_) : "no memory";
            sqlite3_close(db_);
            throw DbError(why);
        }
        sqlite3_busy_timeout(db_, 5000);
    }
    ~Db() {
        for (auto& [k, s] : ready_) sqlite3_finalize(s);
        sqlite3_close(db_);
    }
    Db(const Db&) = delete;
    Db& operator=(const Db&) = delete;

    void run(const char* sql) {
        if (sqlite3_exec(db_, sql, nullptr, nullptr, nullptr) != SQLITE_OK) throw DbError(sqlite3_errmsg(db_));
    }
    // Prepared once, then kept. One live Statement per text at a time.
    template <class... A>
    Statement operator()(const std::string& sql, const A&... a) {
        auto it = ready_.find(sql);
        if (it == ready_.end()) {
            if (ready_.size() > 300) {
                for (auto& [k, s] : ready_)
                    if (!sqlite3_stmt_busy(s)) sqlite3_finalize(s), s = nullptr;
                std::erase_if(ready_, [](const auto& e) { return !e.second; });
            }
            sqlite3_stmt* s = nullptr;
            if (sqlite3_prepare_v2(db_, sql.c_str(), int(sql.size()), &s, nullptr) != SQLITE_OK) throw DbError(sqlite3_errmsg(db_));
            it = ready_.emplace(sql, s).first;
        }
        return Statement(db_, it->second, a...);
    }
    int64_t lastId() const { return sqlite3_last_insert_rowid(db_); }

private:
    sqlite3* db_ = nullptr;
    std::map<std::string, sqlite3_stmt*> ready_;
};

// All or nothing.
class Transaction {
public:
    explicit Transaction(Db& db) : db_(db) { db_.run("BEGIN IMMEDIATE"); }
    ~Transaction() {
        if (open_) try { db_.run("ROLLBACK"); } catch (const DbError&) {}
    }
    void commit() {
        db_.run("COMMIT");
        open_ = false;
    }

private:
    Db& db_;
    bool open_ = true;
};

}  // namespace hem::library
