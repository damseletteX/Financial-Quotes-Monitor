#pragma once
#include <sqlite3.h>

#include <stdexcept>
#include <string>

namespace qm {


class DbError : public std::runtime_error {
public:
    DbError(const std::string& msg, int code) : std::runtime_error(msg), code_(code) {}
    int code() const noexcept { return code_; }
    bool isConstraintViolation() const noexcept { return (code_ & 0xFF) == SQLITE_CONSTRAINT; }

private:
    int code_;
};


class Database {
public:
    explicit Database(const std::string& path); 
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    long long lastInsertId() const;

    sqlite3* handle() const noexcept { return db_; }

    void exec(const std::string& sql);
    int changes() const;               

private:
    void applyPragmas();
    void migrate();

    sqlite3* db_ = nullptr;
};

}  
