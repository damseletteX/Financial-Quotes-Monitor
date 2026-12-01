#pragma once
#include <sqlite3.h>

#include <string>

#include "db/Database.h"

namespace qm {

class Statement {
public:
    Statement(Database& db, const std::string& sql);
    ~Statement();

    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    Statement& bind(int index, int value);
    Statement& bind(int index, long long value);
    Statement& bind(int index, double value);
    Statement& bind(int index, const std::string& value);

    // true  -> a row is available (read it with the column* functions)
    // false -> finished (INSERT/UPDATE/DELETE done, or no more rows)
    // throws DbError on failure (including constraint violations)
    bool step();

    long long columnInt64(int col) const;
    double columnDouble(int col) const;
    std::string columnText(int col) const;

private:
    void check(int rc) const;

    sqlite3* db_;
    sqlite3_stmt* stmt_ = nullptr;
};

}  // namespace qm
