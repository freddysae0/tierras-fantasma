// Thin, readable wrapper over SQLite (docs/sistemas/24-persistencia.md).
// One Database = one connection. Not thread-safe: each thread owns its own
// connection (the world thread never touches a connection of a DbWorker).
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct sqlite3;
struct sqlite3_stmt;

namespace tf::db {

class Statement {
public:
    Statement(sqlite3* db, sqlite3_stmt* stmt) : db_(db), stmt_(stmt) {}
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;
    Statement(Statement&& other) noexcept;
    ~Statement();

    // Parameters are 1-based, like SQLite (?1, ?2...). Return *this to chain.
    Statement& bind(int index, std::int64_t value);
    Statement& bind(int index, int value) { return bind(index, static_cast<std::int64_t>(value)); }
    Statement& bind(int index, std::uint32_t value) { return bind(index, static_cast<std::int64_t>(value)); }
    Statement& bind(int index, double value);
    Statement& bind(int index, std::string_view value);
    Statement& bind(int index, const char* value) { return bind(index, std::string_view(value)); }
    Statement& bind_blob(int index, std::span<const std::uint8_t> value);
    Statement& bind_null(int index);

    // Runs one step. Returns true while there is a row to read.
    // Throws DbError on failure (constraint violations included).
    bool step();
    // Runs to completion (for INSERT/UPDATE/DELETE).
    void run();
    void reset();

    // Columns are 0-based.
    std::int64_t column_int(int index) const;
    double column_double(int index) const;
    std::string column_text(int index) const;
    std::vector<std::uint8_t> column_blob(int index) const;
    bool column_is_null(int index) const;

private:
    sqlite3* db_;
    sqlite3_stmt* stmt_;
};

struct DbError : std::runtime_error {
    using std::runtime_error::runtime_error;
    int code = 0;
};

class Database {
public:
    // path ":memory:" opens a private in-memory database (tests).
    static std::unique_ptr<Database> open(const std::string& path);
    ~Database();

    void exec(std::string_view sql);  // one or more statements, no results
    Statement prepare(std::string_view sql);
    std::int64_t last_insert_id() const;
    int changes() const;  // rows changed by the last statement
    const std::string& path() const { return path_; }

    // --- SQLite-only maintenance (docs/sistemas/24-persistencia.md) ---
    // Hot copy of the whole database into the file `dest_path` (created or
    // overwritten) with the online backup API: other connections may keep
    // writing meanwhile. Throws DbError. See common/db/backup.hpp for the
    // safe wrapper (temporary file, naming, retention).
    void backup_to(const std::string& dest_path);
    // PRAGMA integrity_check: {"ok"} when healthy, otherwise one line per problem.
    std::vector<std::string> integrity_check();

private:
    Database(sqlite3* db, std::string path) : db_(db), path_(std::move(path)) {}
    sqlite3* db_;
    std::string path_;
};

// RAII transaction: rolls back unless commit() is called.
class Transaction {
public:
    explicit Transaction(Database& db);
    ~Transaction();
    void commit();

private:
    Database& db_;
    bool done_ = false;
};

// Seconds since the Unix epoch (all timestamps in the databases are UTC seconds).
std::int64_t unix_now();

}  // namespace tf::db
