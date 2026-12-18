#pragma once

#include "db/Database.h"
#include "network_worker.h"
#include "quote.h"
#include "repo/QuoteRepository.h"
#include "repo/UserRepository.h"
#include "thread_safe_queue.h"
#include "ui_services.hpp"

#include <chrono>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace qm::ui {

class AppBackend final : public IQuoteBackend {
public:
    explicit AppBackend(const std::string& dbPath = "quotes.db",
                        std::chrono::seconds pollInterval = std::chrono::seconds(5));
    ~AppBackend() override;

    AppBackend(const AppBackend&) = delete;
    AppBackend& operator=(const AppBackend&) = delete;

    std::string currentUsername() const override;
    bool login(const std::string& username, const std::string& password, std::string& error) override;
    bool registerUser(const std::string& username, const std::string& password, std::string& error) override;
    void logout() override;

    AddTickerResult addOrUpdateTicker(const std::string& rawSymbol, double targetPrice) override;
    bool removeTicker(const std::string& symbol) override;
    bool toggleTickerActive(const std::string& symbol) override;

    std::vector<AlertRow> rows() const override;
    std::vector<PricePoint> historyFor(const std::string& symbol) const override;
    std::vector<AlertLogEntry> alertLogs() const override;

    std::vector<AlertLogEntry> pollUpdates() override;

private:
    static std::string normalizeSymbol(const std::string& raw);
    static std::string simpleHash(const std::string& password);
    static std::string formatTimeNow();
    static std::string formatNumber(double value);

    void ensureDemoUser();
    void loadUserQuotes();
    void syncWorkerSymbols();
    std::optional<double> fetchImmediatePrice(const std::string& symbol) const;
    std::optional<AlertLogEntry> applyQuoteUpdate(const ::Quote& q);

    qm::Database db_;
    qm::UserRepository users_;
    qm::QuoteRepository quotes_;

    long long currentUserId_ = 0;
    std::string currentUsername_;

    std::vector<AlertRow> rows_;
    std::map<std::string, std::deque<PricePoint>> history_;
    std::deque<AlertLogEntry> logs_;

    ThreadSafeQueue<::Quote> queue_;
    std::unique_ptr<NetworkWorker> worker_;
};

}  // namespace qm::ui