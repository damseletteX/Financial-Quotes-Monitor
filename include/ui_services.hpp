#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace app::ui {

    struct User {
        std::int64_t id{};
        std::string username;
        std::string email;
    };

    struct AssetConfig {
        std::int64_t id{};
        std::string symbol;
        double target_price{};
        bool enabled{true};
    };

    struct AssetSnapshot {
        AssetConfig config;
        double last_price{};
        std::int64_t updated_ts{};
    };

    struct Alert {
        std::string symbol;
        double price{};
        double threshold{};
        std::int64_t ts{};
    };

    enum class AuthResult {
        Ok,
        NeedCode,
        BadCredentials,
        UserExists,
        InvalidInput,
        Error
    };

    class IAuthService {
    public:
        virtual ~IAuthService() = default;

        virtual AuthResult registerUser(const std::string& username,
                                        const std::string& email,
                                        const std::string& password) = 0;

        virtual AuthResult login(const std::string& username,
                                 const std::string& password) = 0;

        virtual AuthResult verifyCode(const std::string& username,
                                      const std::string& code) = 0;

        virtual void logout() = 0;

        virtual std::optional<User> currentUser() const = 0;
    };

    class IPortfolioService {
    public:
        virtual ~IPortfolioService() = default;

        using AlertCallback = std::function<void(const Alert&)>;

        virtual bool addAsset(const std::string& symbol, double target_price) = 0;
        virtual bool removeAsset(std::int64_t id) = 0;
        virtual bool setThreshold(std::int64_t id, double price) = 0;
        virtual bool setAssetEnabled(std::int64_t id, bool enabled) = 0;

        virtual std::vector<AssetSnapshot> snapshot() const = 0;

        virtual void onAlert(AlertCallback callback) = 0;
    };

}