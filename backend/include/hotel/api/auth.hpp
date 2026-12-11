#pragma once

#include <pqxx/transaction_base>

#include <chrono>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace hotel::api {

enum class Role {
    Admin,
    Manager,
    Receptionist,
    Accountant,
    ServiceStaff
};

struct Principal {
    int employee_id{};
    int hotel_id{};
    Role role{Role::Receptionist};
    std::string token_id;
};

struct LoginResult {
    std::string access_token;
    std::chrono::system_clock::time_point expires_at;
    Principal principal;
};

class ApiError final : public std::runtime_error {
public:
    ApiError(int status, std::string code, std::string message);

    int status() const noexcept;
    const std::string& code() const noexcept;

private:
    int status_;
    std::string code_;
};

class JwtService {
public:
    JwtService(std::string secret, std::chrono::minutes lifetime);

    std::string issue(const Principal& principal) const;
    Principal verify(std::string_view token) const;
    std::chrono::system_clock::time_point expiryFromNow() const;

private:
    std::string secret_;
    std::chrono::minutes lifetime_;
};

class PasswordHasher {
public:
    static std::string hash(std::string_view password);
    static bool verify(std::string_view password, std::string_view encoded_hash);
};

class AuthService {
public:
    explicit AuthService(JwtService jwt);

    LoginResult login(
        pqxx::transaction_base& transaction,
        std::string_view email,
        std::string_view password) const;
    bool validatePrincipal(
        pqxx::transaction_base& transaction,
        const Principal& principal) const;

private:
    JwtService jwt_;
};

class AuthMiddleware {
public:
    explicit AuthMiddleware(JwtService jwt);

    Principal authenticate(std::string_view authorization_header) const;

private:
    JwtService jwt_;
};

std::string role_name(Role role);
std::optional<Role> parse_role(std::string_view role);
bool role_has_access(Role role, std::string_view resource, std::string_view action);

} // namespace hotel::api
