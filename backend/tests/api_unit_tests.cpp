#include "hotel/api/auth.hpp"

#include <chrono>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void require(bool condition, const char* message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

template <typename Operation>
void require_api_error(Operation operation, int expected_status, const char* message)
{
    try {
        operation();
    } catch (const hotel::api::ApiError& error) {
        require(error.status() == expected_status, message);
        return;
    }
    throw std::runtime_error(message);
}

void test_role_access()
{
    using hotel::api::Role;
    using hotel::api::role_has_access;
    require(role_has_access(Role::Admin, "rooms", "DELETE"), "Admin room access");
    require(!role_has_access(Role::Admin, "hotels", "POST"), "Admin cannot provision hotels");
    require(role_has_access(Role::Manager, "payments", "PUT"), "Manager payment access");
    require(!role_has_access(Role::Receptionist, "payments", "POST"),
            "Receptionist cannot create payments");
    require(role_has_access(Role::Accountant, "payments", "PUT"),
            "Accountant can update payment status");
    require(!role_has_access(Role::ServiceStaff, "reservations", "POST"),
            "Service staff cannot create reservations");
}

void test_jwt_validation()
{
    using namespace std::chrono_literals;
    const std::string secret(48, 's');
    const hotel::api::JwtService jwt{secret, 5min};
    const hotel::api::Principal principal{42, 7, hotel::api::Role::Manager, {}};
    const auto verified = jwt.verify(jwt.issue(principal));
    require(verified.employee_id == principal.employee_id, "JWT employee ID");
    require(verified.hotel_id == principal.hotel_id, "JWT hotel ID");
    require(verified.role == principal.role, "JWT role");
    require(!verified.token_id.empty(), "JWT token ID");

    require_api_error(
        [&] { jwt.verify("not.a.jwt"); }, 401, "Malformed token must be unauthorized");
}

void test_password_hashing()
{
    const std::string password = "correct horse battery staple";
    const std::string encoded = hotel::api::PasswordHasher::hash(password);
    require(hotel::api::PasswordHasher::verify(password, encoded), "Password hash verifies");
    require(!hotel::api::PasswordHasher::verify("wrong password", encoded),
            "Wrong password must not verify");
    require_api_error(
        [] { hotel::api::PasswordHasher::hash("short"); },
        400,
        "Short passwords must be rejected");
}

} // namespace

int main()
{
    try {
        test_role_access();
        test_jwt_validation();
        test_password_hashing();
        std::cout << "API unit tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "API unit tests failed: " << error.what() << '\n';
        return 1;
    }
}
