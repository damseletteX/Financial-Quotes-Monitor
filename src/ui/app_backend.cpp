#include "app_backend.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cpr/cpr.h>
#include <ctime>
#include <iomanip>
#include <nlohmann/json.hpp>
#include <sstream>

namespace qm::ui {

namespace {
constexpr size_t kMaxHistoryPoints = 60;
constexpr size_t kMaxLogEntries = 50;
constexpr double kUpperMarginMultiplier = 1000.0;
constexpr double kMinUpperBoundary = 1000000.0;
}  // namespace

AppBackend::AppBackend(const std::string& dbPath, std::chrono::seconds pollInterval)
    : db_(dbPath),
      users_(db_),
      quotes_(db_),
      worker_(std::make_unique<NetworkWorker>(queue_, pollInterval)) {
    ensureDemoUser();
    loadUserQuotes();
    worker_->start();
    syncWorkerSymbols();
}

AppBackend::~AppBackend() {
    if (worker_) {
        worker_->stop();
    }
    queue_.shutdown();
}

void AppBackend::ensureDemoUser() {
    auto demo = users_.findByUsername("demo");
    if (demo) {
        currentUserId_ = demo->id;
        currentUsername_ = demo->username;
        return;
    }
    auto createdId = users_.create("demo", simpleHash("demo"));
    if (createdId) {
        currentUserId_ = *createdId;
        currentUsername_ = "demo";
        quotes_.addOrUpdate({currentUserId_, "BTCUSDT", 68850.0, 1000000.0});
        quotes_.addOrUpdate({currentUserId_, "ETHUSDT", 3492.0, 1000000.0});
        quotes_.addOrUpdate({currentUserId_, "SOLUSDT", 160.30, 1000000.0});
        quotes_.addOrUpdate({currentUserId_, "BNBUSDT", 585.0, 1000000.0});
        quotes_.addOrUpdate({currentUserId_, "ADAUSDT", 0.440000, 1000000.0});
    }
}

void AppBackend::loadUserQuotes() {
    rows_.clear();
    if (currentUserId_ <= 0) {
        return;
    }
    for (const auto& q : quotes_.listByUser(currentUserId_)) {
        AlertRow row;
        row.symbol = q.name;
        row.targetPrice = q.lower;
        row.active = true;
        row.triggered = false;
        rows_.push_back(std::move(row));
    }
}

void AppBackend::syncWorkerSymbols() {
    if (!worker_) {
        return;
    }
    std::vector<std::string> activeSymbols;
    activeSymbols.reserve(rows_.size());
    for (const auto& r : rows_) {
        if (r.active) {
            activeSymbols.push_back(r.symbol);
        }
    }
    worker_->updateSymbols(activeSymbols);
}

std::string AppBackend::currentUsername() const {
    return currentUsername_;
}

bool AppBackend::login(const std::string& username, const std::string& password, std::string& error) {
    if (username.empty() || password.empty()) {
        error = "Введите логин и пароль";
        return false;
    }
    auto user = users_.findByUsername(username);
    if (!user || user->passHash != simpleHash(password)) {
        error = "Неверный логин или пароль";
        return false;
    }
    currentUserId_ = user->id;
    currentUsername_ = user->username;
    logs_.clear();
    history_.clear();
    loadUserQuotes();
    syncWorkerSymbols();
    return true;
}

bool AppBackend::registerUser(const std::string& username, const std::string& password, std::string& error) {
    if (username.empty() || password.empty()) {
        error = "Заполните логин и пароль";
        return false;
    }
    auto createdId = users_.create(username, simpleHash(password));
    if (!createdId) {
        error = "Пользователь с таким именем уже существует";
        return false;
    }
    currentUserId_ = *createdId;
    currentUsername_ = username;
    logs_.clear();
    history_.clear();
    loadUserQuotes();
    syncWorkerSymbols();
    return true;
}
    void AppBackend::logout() {
    currentUserId_ = 0;
    currentUsername_.clear();
    rows_.clear();
    history_.clear();
    logs_.clear();
    syncWorkerSymbols();
}

AddTickerResult AppBackend::addOrUpdateTicker(const std::string& rawSymbol, double targetPrice) {
    if (currentUserId_ <= 0) {
        return {false, "Сначала выполните вход"};
    }
    std::string symbol = normalizeSymbol(rawSymbol);
    if (symbol.empty()) {
        return {false, "Укажите тикер, например BTCUSDT"};
    }
    if (!(targetPrice > 0.0) || !std::isfinite(targetPrice)) {
        return {false, "Укажите корректную целевую цену > 0"};
    }

    const double upper = std::max(targetPrice * kUpperMarginMultiplier, kMinUpperBoundary);
    if (!quotes_.addOrUpdate({currentUserId_, symbol, targetPrice, upper})) {
        return {false, "Не удалось сохранить тикер в БД"};
    }

    auto it = std::find_if(rows_.begin(), rows_.end(),
                           [&symbol](const AlertRow& r) { return r.symbol == symbol; });
    if (it == rows_.end()) {
        AlertRow row;
        row.symbol = symbol;
        row.targetPrice = targetPrice;
        row.active = true;
        row.triggered = false;
        rows_.push_back(std::move(row));
    } else {
        it->targetPrice = targetPrice;
        it->active = true;
        it->triggered = false;
    }

    syncWorkerSymbols();

    if (auto immediatePrice = fetchImmediatePrice(symbol)) {
        ::Quote q(symbol, static_cast<long double>(*immediatePrice), QuoteStatus::OK, 0);
        if (auto entry = applyQuoteUpdate(q)) {
            logs_.push_front(*entry);
            while (logs_.size() > kMaxLogEntries) {
                logs_.pop_back();
            }
        }
    }

    return {true, symbol + " добавлен"};
}

bool AppBackend::removeTicker(const std::string& symbol) {
    if (currentUserId_ <= 0 || symbol.empty()) {
        return false;
    }
    quotes_.remove(currentUserId_, symbol);
    const auto oldSize = rows_.size();
    rows_.erase(std::remove_if(rows_.begin(), rows_.end(),
                               [&symbol](const AlertRow& r) { return r.symbol == symbol; }),
                rows_.end());
    history_.erase(symbol);
    syncWorkerSymbols();
    return rows_.size() != oldSize;
}

bool AppBackend::toggleTickerActive(const std::string& symbol) {
    auto it = std::find_if(rows_.begin(), rows_.end(),
                           [&symbol](const AlertRow& r) { return r.symbol == symbol; });
    if (it == rows_.end()) {
        return false;
    }
    it->active = !it->active;
    if (it->active) {
        it->triggered = false;
    }
    syncWorkerSymbols();
    return true;
}

std::vector<AlertRow> AppBackend::rows() const {
    return rows_;
}

std::vector<PricePoint> AppBackend::historyFor(const std::string& symbol) const {
    auto it = history_.find(symbol);
    if (it == history_.end()) {
        return {};
    }
    return {it->second.begin(), it->second.end()};
}

std::vector<AlertLogEntry> AppBackend::alertLogs() const {
    return {logs_.begin(), logs_.end()};
}

std::vector<AlertLogEntry> AppBackend::pollUpdates() {
    std::vector<AlertLogEntry> freshAlerts;
    while (auto item = queue_.try_pop()) {
        if (item->status != QuoteStatus::OK) {
            continue;
        }
        if (auto alert = applyQuoteUpdate(*item)) {
            logs_.push_front(*alert);
            while (logs_.size() > kMaxLogEntries) {
                logs_.pop_back();
            }
            freshAlerts.push_back(std::move(*alert));
        }
    }
    return freshAlerts;
}

std::optional<AlertLogEntry> AppBackend::applyQuoteUpdate(const ::Quote& q) {
    auto it = std::find_if(rows_.begin(), rows_.end(),
                           [&q](const AlertRow& r) { return r.symbol == q.tokenName; });
    if (it == rows_.end()) {
        return std::nullopt;
    }

    const double price = static_cast<double>(q.price);
    it->currentPrice = price;

    uint64_t ts = q.ts;
    if (ts == 0) {
        using namespace std::chrono;
        ts = static_cast<uint64_t>(
            duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count());
    }

    auto& series = history_[q.tokenName];
    series.push_back(PricePoint{ts, price});
    while (series.size() > kMaxHistoryPoints) {
        series.pop_front();
    }

    if (it->active && price <= it->targetPrice) {
        const bool wasTriggered = it->triggered;
        it->triggered = true;
        if (!wasTriggered) {
            AlertLogEntry entry;
            entry.timeText = formatTimeNow();
            entry.symbol = it->symbol;
            entry.conditionText = formatNumber(price) + " <= " + formatNumber(it->targetPrice);
            return entry;
        }
    } else {
        it->triggered = false;
    }

    return std::nullopt;
}

std::optional<double> AppBackend::fetchImmediatePrice(const std::string& symbol) const {
    cpr::Response r = cpr::Get(
        cpr::Url{"https://api.binance.com/api/v3/ticker/price"},
        cpr::Parameters{{"symbol", symbol}},
        cpr::Timeout{3000});

    if (r.error || r.status_code != 200) {
        return std::nullopt;
    }
    try {
        auto parsed = nlohmann::json::parse(r.text);
        return std::stod(parsed.at("price").get<std::string>());
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

std::string AppBackend::normalizeSymbol(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (unsigned char ch : raw) {
        if (std::isalnum(ch) != 0) {
            out.push_back(static_cast<char>(std::toupper(ch)));
        }
    }
    return out;
}

std::string AppBackend::simpleHash(const std::string& password) {
    return "sha256:" + std::to_string(std::hash<std::string>{}(password));
}

std::string AppBackend::formatTimeNow() {
    const std::time_t now = std::time(nullptr);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &now);
#else
    localtime_r(&now, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%H:%M:%S");
    return oss.str();
}

std::string AppBackend::formatNumber(double value) {
    const int decimals = value < 1.0 ? 6 : 2;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(decimals) << value;
    std::string raw = oss.str();

    const auto dotPos = raw.find('.');
    std::string intPart = dotPos == std::string::npos ? raw : raw.substr(0, dotPos);
    std::string fracPart = dotPos == std::string::npos ? "" : raw.substr(dotPos + 1);

    std::string grouped;
    int count = 0;
    for (int i = static_cast<int>(intPart.size()) - 1; i >= 0; --i) {
        if (count > 0 && count % 3 == 0 && intPart[static_cast<size_t>(i)] != '-') {
            grouped.push_back(' ');
        }
        grouped.push_back(intPart[static_cast<size_t>(i)]);
        ++count;
    }
    std::reverse(grouped.begin(), grouped.end());

    if (fracPart.empty()) {
        return grouped;
    }
    return grouped + "," + fracPart;
}

}  // namespace qm::ui