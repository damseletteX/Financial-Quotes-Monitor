#include "db/Database.h"

#include "db/Statement.h"

namespace qm {

namespace {

// Schema version 1. To change the schema later, add a new block in migrate()
// (version < 2, ...) instead of editing this one, so existing quotes.db files upgrade.
const char* kSchemaV1 = R"SQL(
CREATE TABLE IF NOT EXISTS users(
    user_id   INTEGER PRIMARY KEY,
    username  TEXT NOT NULL UNIQUE COLLATE NOCASE,
    pass_hash TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS quotes(
    user_id        INTEGER NOT NULL REFERENCES users(user_id) ON DELETE CASCADE,
    quote_name     TEXT NOT NULL,            -- exactly as Binance names it, e.g. BTCUSDT
    lower_boundary REAL NOT NULL,
    upper_boundary REAL NOT NULL,
    PRIMARY KEY (user_id, quote_name),       -- one rule per symbol per user
    CHECK (lower_boundary < upper_boundary)
);

CREATE INDEX IF NOT EXISTS idx_quotes_name ON quotes(quote_name);
)SQL";

}  // namespace

Database::Database(const std::string& path) {
    int rc = sqlite3_open_v2(path.c_str(), &db_,
                             SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
                             nullptr);
    if (rc != SQLITE_OK) {
        std::string msg = db_ ? sqlite3_errmsg(db_) : "out of memory";
        sqlite3_close(db_);
        db_ = nullptr;
        throw DbError("cannot open database '" + path + "': " + msg, rc);
    }
    try {
        applyPragmas();
        migrate();
    } catch (...) {
        sqlite3_close(db_);
        db_ = nullptr;
        throw;
    }
}

Database::~Database() {
    if (db_) sqlite3_close(db_);
}

void Database::applyPragmas() {
    sqlite3_extended_result_codes(db_, 1);  // e.g. SQLITE_CONSTRAINT_UNIQUE instead of the generic code
    sqlite3_busy_timeout(db_, 5000);        // wait up to 5 s if another connection is writing
    exec("PRAGMA foreign_keys = ON;");      // must be set on every connection
    exec("PRAGMA journal_mode = WAL;");
}

void Database::migrate() {
    int version = 0;
    {
        Statement s(*this, "PRAGMA user_version");
        if (s.step()) version = static_cast<int>(s.columnInt64(0));
    }

    if (version < 1) {
        exec("BEGIN");
        try {
            exec(kSchemaV1);
            exec("PRAGMA user_version = 1");
            exec("COMMIT");
        } catch (...) {
            sqlite3_exec(db_, "ROLLBACK", nullptr, nullptr, nullptr);
            throw;
        }
    }
}

void Database::exec(const std::string& sql) {
    char* err = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err);
    if (rc != SQLITE_OK) {
        std::string msg = err ? err : "unknown error";
        sqlite3_free(err);
        throw DbError("exec failed: " + msg, rc);
    }
}

long long Database::lastInsertId() const { return sqlite3_last_insert_rowid(db_); }

int Database::changes() const { return sqlite3_changes(db_); }

} 
