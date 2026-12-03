#pragma once
#include "quote.h"
#include "thread_safe_queue.h"
#include <vector>
#include <string>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>

class NetworkWorker {
public:
    NetworkWorker(ThreadSafeQueue<Quote>& out_queue,
                  std::chrono::seconds poll_interval = std::chrono::seconds(60));
    ~NetworkWorker();

    void start();
    void stop();
    void updateSymbols(const std::vector<std::string>& new_symbols);

private:
    void runLoop();
    Quote fetchBinancePrice(const std::string& symbol);
    static uint64_t currentTimestampMs();

    ThreadSafeQueue<Quote>& out_queue_;
    std::chrono::seconds poll_interval_;

    std::vector<std::string> symbols_;
    std::mutex symbols_mtx_;

    std::thread worker_thread_;
    std::atomic<bool> running_{false};
    std::mutex sleep_mtx_;
    std::condition_variable sleep_cv_;
};