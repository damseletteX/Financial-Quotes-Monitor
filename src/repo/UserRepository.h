#pragma once
#include <optional>
#include <string>

#include "db/Database.h"
#include "model/Models.h"

namespace qm {

// All SQL about the `users` table lives here (and only here).
// The database stores pass_hash as given: hashing the password (argon2 / bcrypt /
// libsodium) and checking it at login is the API developer's job.
class UserRepository {
public:
    explicit UserRepository(Database& db) : db_(db) {}

    // Returns the new user's id, or std::nullopt if the username is already taken
    // (case-insensitive). Throws std::invalid_argument for empty arguments.
    std::optional<long long> create(const std::string& username, const std::string& passHash);

    std::optional<User> findById(long long userId);
    std::optional<User> findByUsername(const std::string& username);

    // false if the user does not exist.
    bool updatePasswordHash(long long userId, const std::string& newHash);

    // Deletes the user AND all of their quotes (ON DELETE CASCADE).
    // false if the user does not exist.
    bool remove(long long userId);

private:
    Database& db_;
};

}  // namespace qm
