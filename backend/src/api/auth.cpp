#include "hotel/api/auth.hpp"

#include <argon2.h>
#include <jwt-cpp/traits/open-source-parsers-jsoncpp/defaults.h>
#include <openssl/rand.h>
#include <pqxx/pqxx>

#include <array>
#include <chrono>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace hotel::api {
namespace {

constexpr std::string_view issuer = "hotel-management-api";
constexpr std::uint32_t argon_time_cost = 3;
constexpr std::uint32_t argon_memory_kib = 65536;
constexpr std::uint32_t argon_parallelism = 1;
constexpr std::size_t argon_salt_length = 16;
constexpr std::size_t argon_hash_length = 32;

std::string create_token_id()
{
    std::array<unsigned char, 16> random_bytes{};
    if (RAND_bytes(random_bytes.data(), static_cast<int>(random_bytes.size())) != 1) {
        throw std::runtime_error("Unable to generate token identifier");
    }

    std::ostringstream result;
    result << std::hex << std::setfill('0');
    for (const unsigned char byte : random_bytes) {
        result << std::setw(2) << static_cast<unsigned int>(byte);
    }
    return result.str();
}

Role role_from_database(const std::string& role)
{
    const auto parsed = parse_role(role);
    if (!parsed) {
        throw ApiError(403, "role_not_supported", "This employee role cannot use the API.");
    }
    return *parsed;
}

} // namespace

ApiError::ApiError(int status, std::string code, std::string message)
    : std::runtime_error(std::move(message)),
      status_(status),
      code_(std::move(code))
{
}

int ApiError::status() const noexcept
{
    return status_;
}

const std::string& ApiError::code() const noexcept
{
    return code_;
}

JwtService::JwtService(std::string secret, std::chrono::minutes lifetime)
    : secret_(std::move(secret)),
      lifetime_(lifetime)
{
    if (secret_.size() < 32 || lifetime_ <= std::chrono::minutes::zero()) {
        throw std::invalid_argument("Invalid JWT configuration");
    }
}

std::chrono::system_clock::time_point JwtService::expiryFromNow() const
{
    return std::chrono::system_clock::now() + lifetime_;
}

std::string JwtService::issue(const Principal& principal) const
{
    const auto now = std::chrono::system_clock::now();
    const auto expiry = now + lifetime_;
    return jwt::create()
        .set_type("JWT")
        .set_issuer(std::string{issuer})
        .set_subject(std::to_string(principal.employee_id))
        .set_issued_at(now)
        .set_expires_at(expiry)
        .set_id(create_token_id())
        .set_payload_claim("role", jwt::claim(role_name(principal.role)))
        .set_payload_claim("hotel_id", jwt::claim(principal.hotel_id))
        .sign(jwt::algorithm::hs256{secret_});
}

Principal JwtService::verify(std::string_view token) const
{
    try {
        const auto decoded = jwt::decode(std::string{token});
        jwt::verify()
            .allow_algorithm(jwt::algorithm::hs256{secret_})
            .with_issuer(std::string{issuer})
            .verify(decoded);

        const std::string subject = decoded.get_subject();
        int employee_id{};
        const auto subject_result = std::from_chars(
            subject.data(), subject.data() + subject.size(), employee_id);
        if (subject.empty() || subject_result.ec != std::errc{}
            || subject_result.ptr != subject.data() + subject.size()) {
            throw std::runtime_error("Invalid token subject");
        }
        const int hotel_id = decoded.get_payload_claim("hotel_id").as_integer();
        const std::string role_text = decoded.get_payload_claim("role").as_string();
        const std::string token_id = decoded.get_id();
        const auto issued_at = decoded.get_issued_at();
        const auto now = std::chrono::system_clock::now();

        if (employee_id <= 0 || hotel_id <= 0 || token_id.empty()
            || issued_at > now + std::chrono::seconds{60}) {
            throw std::runtime_error("Invalid token claims");
        }

        return {employee_id, hotel_id, role_from_database(role_text), token_id};
    } catch (const ApiError&) {
        throw;
    } catch (const std::exception&) {
        throw ApiError(401, "invalid_token", "Authentication is required.");
    }
}

std::string PasswordHasher::hash(std::string_view password)
{
    if (password.size() < 12 || password.size() > 1024) {
        throw ApiError(400, "invalid_password", "Password must be 12 to 1024 bytes.");
    }

    std::array<unsigned char, argon_salt_length> salt{};
    if (RAND_bytes(salt.data(), static_cast<int>(salt.size())) != 1) {
        throw std::runtime_error("Unable to generate password salt");
    }

    std::vector<char> encoded(argon2_encodedlen(
        argon_time_cost,
        argon_memory_kib,
        argon_parallelism,
        static_cast<std::uint32_t>(salt.size()),
        static_cast<std::uint32_t>(argon_hash_length),
        Argon2_id));
    const int result = argon2id_hash_encoded(
        argon_time_cost,
        argon_memory_kib,
        argon_parallelism,
        password.data(),
        password.size(),
        salt.data(),
        salt.size(),
        argon_hash_length,
        encoded.data(),
        encoded.size());
    if (result != ARGON2_OK) {
        throw std::runtime_error("Unable to hash password");
    }
    return std::string{encoded.data()};
}

bool PasswordHasher::verify(std::string_view password, std::string_view encoded_hash)
{
    if (password.empty() || password.size() > 1024 || encoded_hash.empty()) {
        return false;
    }
    const std::string encoded{encoded_hash};
    return argon2id_verify(encoded.c_str(), password.data(), password.size()) == ARGON2_OK;
}

AuthService::AuthService(JwtService jwt)
    : jwt_(std::move(jwt))
{
}

LoginResult AuthService::login(
    pqxx::transaction_base& transaction,
    std::string_view email,
    std::string_view password) const
{
    if (email.empty() || email.size() > 100 || password.empty() || password.size() > 1024) {
        throw ApiError(401, "invalid_credentials", "Email or password is incorrect.");
    }

    const auto result = transaction.exec(
        "SELECT e.employee_id, e.hotel_id, e.password_hash, e.is_active, r.role_name "
        "FROM employees e "
        "JOIN roles r ON r.role_id = e.role_id "
        "JOIN hotels h ON h.hotel_id = e.hotel_id "
        "WHERE e.email = $1",
        pqxx::params{std::string{email}});
    if (result.size() != 1 || result[0]["hotel_id"].is_null()
        || result[0]["password_hash"].is_null() || !result[0]["is_active"].as<bool>()) {
        throw ApiError(401, "invalid_credentials", "Email or password is incorrect.");
    }

    const std::string encoded_hash = result[0]["password_hash"].as<std::string>();
    if (!PasswordHasher::verify(password, encoded_hash)) {
        throw ApiError(401, "invalid_credentials", "Email or password is incorrect.");
    }

    const Role role = role_from_database(result[0]["role_name"].as<std::string>());
    Principal principal{
        result[0]["employee_id"].as<int>(),
        result[0]["hotel_id"].as<int>(),
        role,
        {}
    };
    const std::string token = jwt_.issue(principal);
    return {token, jwt_.expiryFromNow(), principal};
}

bool AuthService::validatePrincipal(
    pqxx::transaction_base& transaction, const Principal& principal) const
{
    const auto result = transaction.exec(
        "SELECT e.hotel_id, e.is_active, h.is_active AS hotel_is_active, r.role_name "
        "FROM employees e "
        "JOIN roles r ON r.role_id = e.role_id "
        "JOIN hotels h ON h.hotel_id = e.hotel_id "
        "WHERE e.employee_id = $1",
        pqxx::params{principal.employee_id});
    if (result.size() != 1 || result[0]["hotel_id"].is_null()
        || !result[0]["is_active"].as<bool>()) {
        throw ApiError(401, "invalid_token", "Authentication is required.");
    }

    const auto current_role = parse_role(result[0]["role_name"].as<std::string>());
    if (result[0]["hotel_id"].as<int>() != principal.hotel_id || !current_role
        || *current_role != principal.role) {
        throw ApiError(401, "invalid_token", "Authentication is required.");
    }
    return result[0]["hotel_is_active"].as<bool>();
}

AuthMiddleware::AuthMiddleware(JwtService jwt)
    : jwt_(std::move(jwt))
{
}

Principal AuthMiddleware::authenticate(std::string_view authorization_header) const
{
    constexpr std::string_view prefix = "Bearer ";
    if (!authorization_header.starts_with(prefix) || authorization_header.size() <= prefix.size()) {
        throw ApiError(401, "unauthorized", "Authentication is required.");
    }
    return jwt_.verify(authorization_header.substr(prefix.size()));
}

std::string role_name(Role role)
{
    switch (role) {
    case Role::Admin: return "admin";
    case Role::Manager: return "manager";
    case Role::Receptionist: return "receptionist";
    case Role::Accountant: return "accountant";
    case Role::ServiceStaff: return "service_staff";
    }
    throw std::invalid_argument("Unknown role");
}

std::optional<Role> parse_role(std::string_view role)
{
    if (role == "Admin" || role == "admin") return Role::Admin;
    if (role == "Manager" || role == "manager") return Role::Manager;
    if (role == "Receptionist" || role == "receptionist") return Role::Receptionist;
    if (role == "Accountant" || role == "accountant") return Role::Accountant;
    if (role == "Service Staff" || role == "service_staff") return Role::ServiceStaff;
    return std::nullopt;
}

bool role_has_access(Role role, std::string_view resource, std::string_view action)
{
    const bool read = action == "GET";
    const bool create = action == "POST";
    const bool update = action == "PUT";
    const bool remove = action == "DELETE";

    if (role == Role::Admin) {
        return resource != "hotels" || read || update || remove;
    }
    if (role == Role::Manager) {
        return resource != "hotels" && resource != "auth"
            ? true
            : resource == "hotels" && read;
    }
    if (role == Role::Receptionist) {
        if (resource == "hotels" || resource == "rooms" || resource == "payments") return read;
        if (resource == "guests" || resource == "reservations") return read || create || update;
        return false;
    }
    if (role == Role::Accountant) {
        if (resource == "hotels" || resource == "rooms" || resource == "guests"
            || resource == "reservations") return read;
        if (resource == "payments") return read || create || update || remove;
        return false;
    }
    if (role == Role::ServiceStaff) {
        return (resource == "rooms" || resource == "reservations") && read;
    }
    return false;
}

} // namespace hotel::api
