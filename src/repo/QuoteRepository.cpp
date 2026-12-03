#include "repo/QuoteRepository.h"

#include <stdexcept>

#include "db/Statement.h"

namespace qm {

namespace {

const char* kSelectQuote =
    "SELECT user_id, quote_name, lower_boundary, upper_boundary FROM quotes ";

Quote readQuote(const Statement& s) {
    return Quote{s.columnInt64(0), s.columnText(1), s.columnDouble(2), s.columnDouble(3)};
}

}  

bool QuoteRepository::addOrUpdate(const Quote& q) {
    if (q.name.empty()) throw std::invalid_argument("quote name must not be empty");
    if (!(q.lower < q.upper)) throw std::invalid_argument("lower boundary must be below upper");

    Statement s(db_,
                "INSERT INTO quotes(user_id, quote_name, lower_boundary, upper_boundary) "
                "VALUES(?, ?, ?, ?) "
                "ON CONFLICT(user_id, quote_name) DO UPDATE SET "
                "lower_boundary = excluded.lower_boundary, "
                "upper_boundary = excluded.upper_boundary");
    s.bind(1, q.userId).bind(2, q.name).bind(3, q.lower).bind(4, q.upper);
    try {
        s.step();
    } catch (const DbError& e) {
        //The only constraint left after the checks above is the foreign key: there is no such user.
        if (e.isConstraintViolation()) return false;
        throw;
    }
    return true;
}

bool QuoteRepository::remove(long long userId, const std::string& name) {
    Statement s(db_, "DELETE FROM quotes WHERE user_id = ? AND quote_name = ?");
    s.bind(1, userId).bind(2, name);
    s.step();
    return db_.changes() > 0;
}

std::optional<Quote> QuoteRepository::find(long long userId, const std::string& name) {
    Statement s(db_, std::string(kSelectQuote) + "WHERE user_id = ? AND quote_name = ?");
    s.bind(1, userId).bind(2, name);
    if (!s.step()) return std::nullopt;
    return readQuote(s);
}

std::vector<Quote> QuoteRepository::listByUser(long long userId) {
    Statement s(db_, std::string(kSelectQuote) + "WHERE user_id = ? ORDER BY quote_name");
    s.bind(1, userId);
    std::vector<Quote> result;
    while (s.step()) result.push_back(readQuote(s));
    return result;
}

std::vector<std::string> QuoteRepository::distinctNames() {
    Statement s(db_, "SELECT DISTINCT quote_name FROM quotes ORDER BY quote_name");
    std::vector<std::string> result;
    while (s.step()) result.push_back(s.columnText(0));
    return result;
}

std::vector<Quote> QuoteRepository::listByName(const std::string& name) {
    Statement s(db_, std::string(kSelectQuote) + "WHERE quote_name = ? ORDER BY user_id");
    s.bind(1, name);
    std::vector<Quote> result;
    while (s.step()) result.push_back(readQuote(s));
    return result;
}

}  
