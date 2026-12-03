#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "db/Database.h"
#include "network_worker.h"
#include "quote.h"
#include "repo/QuoteRepository.h"
#include "repo/UserRepository.h"
#include "thread_safe_queue.h"
#include "ui_services.hpp"

namespace ui {

class AppBackend final : public IAuthService, public IPortfolioService {
public:
    AppBackend(qm::Database& db,
               ThreadSafeQueue<Quote>& quoteQueue,
               NetworkWorker& networkWorker);
    ~AppBackend() override;

    AppBackend(const AppBackend&) = delete;
    AppBackend& operator=(const AppBackend&) = delete;

    // IAuthService
    AuthResult login(const std::string& username, const std::string& password) override;
    AuthResult registerUser(const std::string& username, const std::string& password) override;
    void logout() override;
    std::optional<long long> currentUserId() const override;
    std::optional<std::string> currentUsername() const override;

    // IPortfolioService
    AuthResult upsertAsset(const std::string& symbol, double lowerBoundary, double upperBoundary) override;
    AuthResult removeAsset(const std::string& symbol) override;
    std::vector<PortfolioRow> snapshot() override;
    void applyMarketQuote(const Quote& quote) override;
    void onAlert(std::function<void(const PriceAlert&)> callback) override;

    void startConsumer();
    void stopConsumer();

private:
    static std::string normalizeSymbol(const std::string& raw);
    static std::string hashPassword(const std::string& plain);
    void syncNetworkSymbolsLocked();
    void consumerLoop();

    qm::Database& db_;
    qm::UserRepository userRepo_;
    qm::QuoteRepository quoteRepo_;
    ThreadSafeQueue<Quote>& quoteQueue_;
    NetworkWorker& networkWorker_;

    mutable std::mutex stateMtx_;
    std::optional<long long> activeUserId_;
    std::optional<std::string> activeUsername_;
    std::unordered_map<std::string, Quote> latestQuotes_;
    std::function<void(const PriceAlert&)> alertCallback_;

    std::thread consumerThread_;
    std::atomic<bool> consumerRunning_{false};
};

}  // namespace ui