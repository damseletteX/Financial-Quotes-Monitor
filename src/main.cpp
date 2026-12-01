#include <iostream>

#include "db/Database.h"
#include "repo/QuoteRepository.h"
#include "repo/UserRepository.h"

int main(int argc, char** argv) {
    const std::string dbPath = argc > 1 ? argv[1] : "quotes.db";
    try {
        qm::Database db(dbPath);
        qm::UserRepository users(db);
        qm::QuoteRepository quotes(db);

        auto demo = users.findByUsername("demo");
        long long userId = demo ? demo->id : *users.create("demo", "not-a-real-hash");

        quotes.addOrUpdate({userId, "BTCUSDT", 60000.0, 70000.0});
        quotes.addOrUpdate({userId, "ETHUSDT", 2500.0, 3500.0});

        std::cout << "Quotes watched by 'demo' (" << dbPath << "):\n";
        for (const auto& q : quotes.listByUser(userId)) {
            std::cout << "  " << q.name << "  " << q.lower << " .. " << q.upper << "\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
