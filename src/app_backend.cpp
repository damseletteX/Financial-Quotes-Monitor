#include "app_backend.hpp"

#include <algorithm>
#include <cctype>
#include <functional>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace ui {

AppBackend::AppBackend(qm::Database& db,
                       ThreadSafeQueue<Quote>& quoteQueue,
                       NetworkWorker& networkWorker)
    : db_(db),
      userRepo_(db_),
      quoteRepo_(db_),
      quoteQueue_(quoteQueue),
      networkWorker_(networkWorker) {}

AppBackend::~AppBackend() {
    stopConsumer();
}

std::string AppBackend::normalizeSymbol(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (unsigned char ch : raw) {
        if (std::isalnum(ch)) {
            out.push_back(static_cast<char>(std::toupper(ch)));
        }
    }
    return out;
}

std::string AppBackend::hashPassword(const std::string& plain) {
    const std::size_t h1 = std::hash<std::string>{}(plain);
    const std::size_t h2 = std::hash<std::string>{}("fqm_salt_v1:" + plain);
    std::ostringstream oss;
    oss << std::hex << std::setfill('0') << std::setw(16) << h1 << std::setw(16) << h2;
    return oss.str();
}

AuthResult AppBackend::login(const std::string& username, const std::string& password) {
    if (username.empty() || password.empty()) {
        return {false, "Enter both username and password.", std::nullopt};
    }

    try {
        auto user = userRepo_.findByUsername(username);
        if (!user.has_value()) {
            return {false, "User not found.", std::nullopt};
        }
        if (user->passHash != hashPassword(password)) {
            return {false, "Invalid password.", std::nullopt};
        }

        std::vector<std::string> distinct;
        {
            std::lock_guard<std::mutex> lock(stateMtx_);
            activeUserId_ = user->id;
            activeUsername_ = user->username;
            distinct = quoteRepo_.distinctNames();
        }
        networkWorker_.updateSymbols(distinct);
        return {true, "Logged in as " + user->username + ".", user->id};
    } catch (const std::exception& ex) {
        return {false, std::string("Login error: ") + ex.what(), std::nullopt};
    }
}

AuthResult AppBackend::registerUser(const std::string& username, const std::string& password) {
    if (username.empty() || password.empty()) {
        return {false, "Enter both username and password.", std::nullopt};
    }

    try {
        auto createdId = userRepo_.create(username, hashPassword(password));
        if (!createdId.has_value()) {
            return {false, "Username is already taken.", std::nullopt};
        }

        std::vector<std::string> distinct;
        {
            std::lock_guard<std::mutex> lock(stateMtx_);
            activeUserId_ = *createdId;
            activeUsername_ = username;
            distinct = quoteRepo_.distinctNames();
        }
        networkWorker_.updateSymbols(distinct);
        return {true, "Account created for " + username + ".", *createdId};
    } catch (const std::exception& ex) {
        return {false, std::string("Registration error: ") + ex.what(), std::nullopt};
    }
}

void AppBackend::logout() {
    std::lock_guard<std::mutex> lock(stateMtx_);
    activeUserId_.reset();
    activeUsername_.reset();
}

std::optional<long long> AppBackend::currentUserId() const {
    std::lock_guard<std::mutex> lock(stateMtx_);
    return activeUserId_;
}

std::optional<std::string> AppBackend::currentUsername() const {
    std::lock_guard<std::mutex> lock(stateMtx_);
    return activeUsername_;
}

AuthResult AppBackend::upsertAsset(const std::string& symbol,
                                   double lowerBoundary,
                                   double upperBoundary) {
    const std::string norm = normalizeSymbol(symbol);
    if (norm.size() < 2) {
        return {false, "Symbol must be at least 2 alphanumeric characters (e.g. BTCUSDT).", std::nullopt};
    }
    if (!(lowerBoundary > 0.0) || !(upperBoundary > 0.0) || !(lowerBoundary < upperBoundary)) {
        return {false, "Boundaries must be positive and lower must be strictly less than upper.", std::nullopt};
    }

    std::vector<std::string> distinct;
    {
        std::lock_guard<std::mutex> lock(stateMtx_);
        if (!activeUserId_.has_value()) {
            return {false, "Please log in or register first.", std::nullopt};
        }

        try {
            qm::Quote q{*activeUserId_, norm, lowerBoundary, upperBoundary};
            if (!quoteRepo_.addOrUpdate(q)) {
                return {false, "Active user does not exist in database.", std::nullopt};
            }
            distinct = quoteRepo_.distinctNames();
        } catch (const std::exception& ex) {
            return {false, std::string("Failed to save asset: ") + ex.what(), std::nullopt};
        }
    }

    networkWorker_.updateSymbols(distinct);
    return {true, "Saved " + norm + " boundaries.", std::nullopt};
}

AuthResult AppBackend::removeAsset(const std::string& symbol) {
    const std::string norm = normalizeSymbol(symbol);
    if (norm.empty()) {
        return {false, "Select or enter a valid symbol.", std::nullopt};
    }

    std::vector<std::string> distinct;
    {
        std::lock_guard<std::mutex> lock(stateMtx_);
        if (!activeUserId_.has_value()) {
            return {false, "Please log in first.", std::nullopt};
        }

        try {
            if (!quoteRepo_.remove(*activeUserId_, norm)) {
                return {false, "Asset not found in your portfolio.", std::nullopt};
            }
            distinct = quoteRepo_.distinctNames();
        } catch (const std::exception& ex) {
            return {false, std::string("Failed to remove asset: ") + ex.what(), std::nullopt};
        }
    }

    networkWorker_.updateSymbols(distinct);
    return {true, "Removed " + norm + ".", std::nullopt};
}

std::vector<PortfolioRow> AppBackend::snapshot() {
    std::lock_guard<std::mutex> lock(stateMtx_);
    std::vector<PortfolioRow> rows;
    if (!activeUserId_.has_value()) {
        return rows;
    }

    std::vector<qm::Quote> userQuotes;
    try {
        userQuotes = quoteRepo_.listByUser(*activeUserId_);
    } catch (const std::exception&) {
        return rows;
    }

    rows.reserve(userQuotes.size());
    for (const auto& uq : userQuotes) {
        PortfolioRow row;
        row.symbol = uq.name;
        row.lowerBoundary = uq.lower;
        row.upperBoundary = uq.upper;

        auto it = latestQuotes_.find(uq.name);
        if (it != latestQuotes_.end()) {
            row.lastPrice = it->second.price;
            row.status = it->second.status;
            row.timestampMs = it->second.ts;
        }
        rows.push_back(row);
    }

    return rows;
}

void AppBackend::applyMarketQuote(const Quote& quote) {
    const std::string norm = normalizeSymbol(quote.tokenName);
    if (norm.empty()) {
        return;
    }

    std::vector<PriceAlert> triggered;
    std::function<void(const PriceAlert&)> cbCopy;

    {
        std::lock_guard<std::mutex> lock(stateMtx_);
        Quote stored = quote;
        stored.tokenName = norm;
        latestQuotes_[norm] = stored;
        cbCopy = alertCallback_;

        if (quote.status == QuoteStatus::OK && activeUserId_.has_value()) {
            try {
                auto rules = quoteRepo_.listByName(norm);
                for (const auto& rule : rules) {
                    if (rule.userId != *activeUserId_) {
                        continue;
                    }
                    const double priceD = static_cast<double>(quote.price);
                    if (priceD <= rule.lower) {
                        triggered.push_back(PriceAlert{
                            norm, quote.price, rule.lower, true, quote.ts});
                    } else if (priceD >= rule.upper) {
                        triggered.push_back(PriceAlert{
                            norm, quote.price, rule.upper, false, quote.ts});
                    }
                }
            } catch (const std::exception&) {
                // Ignore transient DB errors inside background consumer loop
            }
        }
    }

    if (cbCopy) {
        for (const auto& alert : triggered) {
            cbCopy(alert);
        }
    }
}

void AppBackend::onAlert(std::function<void(const PriceAlert&)> callback) {
    std::lock_guard<std::mutex> lock(stateMtx_);
    alertCallback_ = std::move(callback);
}

void AppBackend::startConsumer() {
    if (consumerRunning_.exchange(true)) {
        return;
    }
    consumerThread_ = std::thread(&AppBackend::consumerLoop, this);
}

void AppBackend::stopConsumer() {
    if (!consumerRunning_.exchange(false)) {
        return;
    }
    if (consumerThread_.joinable()) {
        consumerThread_.join();
    }
}

void AppBackend::consumerLoop() {
    while (consumerRunning_) {
        auto item = quoteQueue_.wait_and_pop();
        if (!item.has_value()) {
            break;
        }
        applyMarketQuote(*item);
    }
}

}  // namespace ui