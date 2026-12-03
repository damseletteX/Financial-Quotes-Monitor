#include "network_worker.h"
#include <cpr/cpr.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

NetworkWorker::NetworkWorker(ThreadSafeQueue<Quote>& out_queue, std::chrono::seconds poll_interval)
    : out_queue_(out_queue), poll_interval_(poll_interval) {}

NetworkWorker::~NetworkWorker() {
    stop();
}

void NetworkWorker::start() {
    if (running_.exchange(true)) {
        return;
    }
    worker_thread_ = std::thread(&NetworkWorker::runLoop, this);
}

void NetworkWorker::stop() {
    if (!running_.exchange(false)) {
        return;
    }
    sleep_cv_.notify_all();
    if (worker_thread_.joinable()) {
        worker_thread_.join();
    }
}

void NetworkWorker::updateSymbols(const std::vector<std::string>& new_symbols) {
    {
        std::lock_guard<std::mutex> lock(symbols_mtx_);
        symbols_ = new_symbols;
    }
    sleep_cv_.notify_all();
}

uint64_t NetworkWorker::currentTimestampMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

Quote NetworkWorker::fetchBinancePrice(const std::string& symbol) {
    Quote q(symbol, 0.0L, QuoteStatus::NETWORK_ERROR, currentTimestampMs());

    cpr::Response r = cpr::Get(
        cpr::Url{"https://api.binance.com/api/v3/ticker/price"},
        cpr::Parameters{{"symbol", symbol}},
        cpr::Timeout{5000}
    );

    if (r.error || r.status_code == 0) {
        q.status = QuoteStatus::NETWORK_ERROR;
        return q;
    }

    if (r.status_code == 429 || r.status_code == 418) {
        q.status = QuoteStatus::RATE_LIMIT;
        return q;
    }

    if (r.status_code == 400) {
        q.status = QuoteStatus::NOT_FOUND;
        return q;
    }

    if (r.status_code != 200) {
        q.status = QuoteStatus::NETWORK_ERROR;
        return q;
    }

    try {
        auto parsed = json::parse(r.text);
        q.price = std::stold(parsed.at("price").get<std::string>());
        q.status = QuoteStatus::OK;
    } catch (const std::exception&) {
        q.status = QuoteStatus::NETWORK_ERROR;
    }

    return q;
}

void NetworkWorker::runLoop() {
    while (running_) {
        std::vector<std::string> current_symbols;
        {
            std::lock_guard<std::mutex> lock(symbols_mtx_);
            current_symbols = symbols_;
        }

        for (const auto& sym : current_symbols) {
            if (!running_) break;

            Quote q = fetchBinancePrice(sym);
            out_queue_.push(std::move(q));

            if (q.status == QuoteStatus::RATE_LIMIT) {
                break;
            }
        }

        std::unique_lock<std::mutex> lock(sleep_mtx_);
        sleep_cv_.wait_for(lock, poll_interval_, [this] { return !running_; });
    }
}