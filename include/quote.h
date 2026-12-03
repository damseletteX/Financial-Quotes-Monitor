#pragma once
#include <string>
#include <cstdint>

enum class QuoteStatus {
    OK,
    NOT_FOUND,
    RATE_LIMIT,
    NETWORK_ERROR
};

// class containing a quote and its price, which is got from an external resource
class Quote {
public:
    long double price = 0.0L;
    std::string tokenName;
    uint64_t ts = 0;
    QuoteStatus status = QuoteStatus::OK;

    Quote() = default;
    Quote(std::string name, long double price_, QuoteStatus status_ = QuoteStatus::OK, uint64_t ts_ = 0)
        : price(price_), tokenName(std::move(name)), ts(ts_), status(status_) {}

    void parsePrice();
    long double getPrice();
};