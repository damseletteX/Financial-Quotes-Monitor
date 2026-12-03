#pragma once
#include <string>

namespace qm {

struct User {
    long long id = 0;
    std::string username;
    std::string passHash;  // hash only, never the plain password
};

// One watched quote of one user.
struct Quote {
    long long userId = 0;
    std::string name;  // exactly as the Binance API names it, e.g. "BTCUSDT"
    double lower = 0;  // lower price boundary
    double upper = 0;  // upper price boundary (always > lower)
};

}  // namespace qm
