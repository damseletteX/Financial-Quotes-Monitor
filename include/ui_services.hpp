cd ~/Desktop/Financial-Quotes-Monitor

cat << 'EOF' > include/ui_services.hpp
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace qm::ui {

    struct AlertRow {
        std::string symbol;
        double targetPrice = 0.0;
        std::optional<double> currentPrice;
        bool active = true;
        bool triggered = false;
    };

    struct AlertLogEntry {
        std::string timeText;
        std::string symbol;
        std::string conditionText;
    };

    struct PricePoint {
        uint64_t timestampMs = 0;
        double price = 0.0;
    };

    struct AddTickerResult {
        bool ok = false;
        std::string message;
    };

    class IQuoteBackend {
    public:
        virtual ~IQuoteBackend() = default;

        virtual std::string currentUsername() const = 0;
        virtual bool login(const std::string& username, const std::string& password, std::string& error) = 0;
        virtual bool registerUser(const std::string& username, const std::string& password, std::string& error) = 0;
        virtual void logout() = 0;

        virtual AddTickerResult addOrUpdateTicker(const std::string& rawSymbol, double targetPrice) = 0;
        virtual bool removeTicker(const std::string& symbol) = 0;
        virtual bool toggleTickerActive(const std::string& symbol) = 0;

        virtual std::vector<AlertRow> rows() const = 0;
        virtual std::vector<PricePoint> historyFor(const std::string& symbol) const = 0;
        virtual std::vector<AlertLogEntry> alertLogs() const = 0;

        virtual std::vector<AlertLogEntry> pollUpdates() = 0;
    };

}  // namespace qm::ui
