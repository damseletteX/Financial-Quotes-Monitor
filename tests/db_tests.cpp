#include <cstdlib>
#include <iostream>
#include <stdexcept>

#include "db/Database.h"
#include "repo/QuoteRepository.h"
#include "repo/UserRepository.h"

static int failures = 0;
#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::cerr << "FAILED line " << __LINE__ << ": " #cond << "\n";   \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

int main() {
    using namespace qm;
    Database db(":memory:");
    UserRepository users(db);
    QuoteRepository quotes(db);

    // users
    auto anna = users.create("Anna", "hash1");
    auto bob = users.create("bob", "hash2");
    CHECK(anna && bob && *anna != *bob);
    CHECK(!users.create("anna", "x"));  // duplicate, case-insensitive
    CHECK(users.findByUsername("ANNA")->id == *anna);
    CHECK(users.findById(*bob)->passHash == "hash2");
    CHECK(!users.findById(9999));
    CHECK(users.updatePasswordHash(*bob, "hash3") && users.findById(*bob)->passHash == "hash3");

    // quotes
    CHECK(quotes.addOrUpdate({*anna, "BTCUSDT", 60000, 70000}));
    CHECK(quotes.addOrUpdate({*anna, "ETHUSDT", 2500, 3500}));
    CHECK(quotes.addOrUpdate({*bob, "BTCUSDT", 55000, 65000}));
    CHECK(quotes.addOrUpdate({*anna, "BTCUSDT", 61000, 71000}));  // update, not duplicate
    CHECK(quotes.listByUser(*anna).size() == 2);
    CHECK(quotes.find(*anna, "BTCUSDT")->lower == 61000);
    CHECK(!quotes.find(*anna, "DOGEUSDT"));
    CHECK(quotes.distinctNames().size() == 2);
    CHECK(quotes.listByName("BTCUSDT").size() == 2);
    CHECK(!quotes.addOrUpdate({9999, "BTCUSDT", 1, 2}));  // unknown user

    bool threw = false;
    try { quotes.addOrUpdate({*anna, "BNBUSDT", 10, 5}); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    CHECK(quotes.remove(*anna, "ETHUSDT") && !quotes.remove(*anna, "ETHUSDT"));

    // deleting a user removes their quotes too
    CHECK(users.remove(*anna));
    CHECK(quotes.listByUser(*anna).empty());
    CHECK(quotes.listByName("BTCUSDT").size() == 1);
    CHECK(!users.remove(*anna));

    if (failures == 0) std::cout << "all database tests passed\n";
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
