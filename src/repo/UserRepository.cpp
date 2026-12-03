#include "repo/UserRepository.h"

#include <stdexcept>

#include "db/Statement.h"

namespace qm {

namespace {
User readUser(const Statement& s) {
    return User{s.columnInt64(0), s.columnText(1), s.columnText(2)};
}
}  // namespace

std::optional<long long> UserRepository::create(const std::string& username,
                                                const std::string& passHash) {
    if (username.empty()) throw std::invalid_argument("username must not be empty");
    if (passHash.empty()) throw std::invalid_argument("password hash must not be empty");

    Statement s(db_, "INSERT INTO users(username, pass_hash) VALUES(?, ?)");
    s.bind(1, username).bind(2, passHash);
    try {
        s.step();
    } catch (const DbError& e) {
        if (e.isConstraintViolation()) return std::nullopt;  // username taken
        throw;
    }
    return db_.lastInsertId();
}

std::optional<User> UserRepository::findById(long long userId) {
    Statement s(db_, "SELECT user_id, username, pass_hash FROM users WHERE user_id = ?");
    s.bind(1, userId);
    if (!s.step()) return std::nullopt;
    return readUser(s);
}

std::optional<User> UserRepository::findByUsername(const std::string& username) {
    Statement s(db_, "SELECT user_id, username, pass_hash FROM users WHERE username = ?");
    s.bind(1, username);
    if (!s.step()) return std::nullopt;
    return readUser(s);
}

bool UserRepository::updatePasswordHash(long long userId, const std::string& newHash) {
    if (newHash.empty()) throw std::invalid_argument("password hash must not be empty");
    Statement s(db_, "UPDATE users SET pass_hash = ? WHERE user_id = ?");
    s.bind(1, newHash).bind(2, userId);
    s.step();
    return db_.changes() > 0;
}

bool UserRepository::remove(long long userId) {
    Statement s(db_, "DELETE FROM users WHERE user_id = ?");
    s.bind(1, userId);
    s.step();
    return db_.changes() > 0;
}

}  // namespace qm
