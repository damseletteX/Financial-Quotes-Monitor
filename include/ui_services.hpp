#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "model/Models.h"
#include "quote.h"

namespace ui {

    struct AuthResult {
        bool ok = false;
        std::string message;
        std::optional<long long> userId;
    };

    struct PortfolioRow {
        std::string symbol;
        double lowerBoundary = 0.0;
        double upperBoundary = 0.0;
        std::optional<long double> lastPrice;
        QuoteStatus status = QuoteStatus::OK;
        std::uint64_t timestampMs = 0;
    };

    struct PriceAlert {
        std::string symbol;
        long double price = 0.0L;
        double boundary = 0.0;
        bool isLowerBreach = true;  // true: price <= lower, false: price >= upper
        std::uint64_t timestampMs = 0;
    };

    class IAuthService {
    public:
        virtual ~IAuthService() = default;

        virtual AuthResult login(const std::string& username, const std::string& password) = 0;
        virtual AuthResult registerUser(const std::string& username, const std::string& password) = 0;
        virtual void logout() = 0;
        virtual std::optional<long long> currentUserId() const = 0;
        virtual std::optional<std::string> currentUsername() const = 0;
    };

    class IPortfolioService {
    public:
        virtual ~IPortfolioService() = default;

        virtual AuthResult upsertAsset(const std::string& symbol, double lowerBoundary, double upperBoundary) = 0;
        virtual AuthResult removeAsset(const std::string& symbol) = 0;
        virtual std::vector<PortfolioRow> snapshot() = 0;
        virtual void applyMarketQuote(const Quote& quote) = 0;
        virtual void onAlert(std::function<void(const PriceAlert&)> callback) = 0;
    };

}  // namespace ui