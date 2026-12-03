#pragma once
#include <optional>
#include <string>
#include <vector>

#include "db/Database.h"
#include "model/Models.h"

namespace qm {

class QuoteRepository {
public:
    explicit QuoteRepository(Database& db) : db_(db) {}

    // Adds the quote, or updates its boundaries if this user already watches it.
    // Returns false if the user does not exist.
    // Throws std::invalid_argument if the name is empty or lower >= upper.
    bool addOrUpdate(const Quote& quote);

    // false if the user was not watching that quote.
    bool remove(long long userId, const std::string& name);

    std::optional<Quote> find(long long userId, const std::string& name);

    // Everything one user watches (for the UI / API).
    std::vector<Quote> listByUser(long long userId);

    // For the price monitor: fetch each price from Binance ONCE...
    std::vector<std::string> distinctNames();
    // ...then check it against every user's boundaries.
    std::vector<Quote> listByName(const std::string& name);

private:
    Database& db_;
};

} 
