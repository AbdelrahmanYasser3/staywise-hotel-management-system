#include "hotel/api/auth.hpp"
#include "hotel/database/connection.hpp"

#include <pqxx/pqxx>

#include <charconv>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>

#ifdef _WIN32
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

namespace {

int parse_positive_id(std::string_view text, const char* label)
{
    int value{};
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()
        || value <= 0) {
        throw std::invalid_argument(std::string(label) + " must be a positive integer.");
    }
    return value;
}

std::string read_password(const char* prompt)
{
    std::cout << prompt;
    std::string password;
#ifdef _WIN32
    for (;;) {
        const int character = _getch();
        if (character == 0 || character == 0xE0) {
            static_cast<void>(_getch());
            continue;
        }
        if (character == '\r' || character == '\n') {
            std::cout << '\n';
            break;
        }
        if (character == '\b') {
            if (!password.empty()) {
                password.pop_back();
            }
            continue;
        }
        if (character >= 32 && character <= 126) {
            password.push_back(static_cast<char>(character));
        }
    }
#else
    termios previous{};
    if (tcgetattr(STDIN_FILENO, &previous) != 0) {
        throw std::runtime_error("Unable to configure hidden password input.");
    }
    termios hidden = previous;
    hidden.c_lflag &= static_cast<tcflag_t>(~ECHO);
    if (tcsetattr(STDIN_FILENO, TCSANOW, &hidden) != 0) {
        throw std::runtime_error("Unable to configure hidden password input.");
    }
    std::getline(std::cin, password);
    if (tcsetattr(STDIN_FILENO, TCSANOW, &previous) != 0) {
        throw std::runtime_error("Unable to restore terminal settings.");
    }
    std::cout << '\n';
#endif
    return password;
}

} // namespace

int main(int argc, char* argv[])
{
    try {
        if (argc != 4) {
            std::cerr << "Usage: hotel_admin_provision <employee_id> <hotel_id> <role_name>\n"
                      << "Role names: Admin, Manager, Receptionist, Accountant, Service Staff\n";
            return 2;
        }

        const int employee_id = parse_positive_id(argv[1], "employee_id");
        const int hotel_id = parse_positive_id(argv[2], "hotel_id");
        const std::string role = argv[3];
        if (role != "Admin" && role != "Manager" && role != "Receptionist"
            && role != "Accountant" && role != "Service Staff") {
            throw std::invalid_argument("role_name is not supported.");
        }

        const std::string password = read_password("New password (12-1024 bytes): ");
        const std::string confirmation = read_password("Confirm password: ");
        if (password != confirmation) {
            throw std::invalid_argument("Passwords do not match.");
        }
        const std::string password_hash = hotel::api::PasswordHasher::hash(password);

        hotel::database::Connection database;
        pqxx::work transaction{database.get()};
        const auto result = transaction.exec(
            "UPDATE employees AS e "
            "SET password_hash = $1, hotel_id = $2, "
            "    role_id = (SELECT role_id FROM roles WHERE role_name = $3) "
            "WHERE e.employee_id = $4 AND e.is_active = TRUE "
            "  AND EXISTS (SELECT 1 FROM hotels WHERE hotel_id = $2 AND is_active = TRUE) "
            "  AND EXISTS (SELECT 1 FROM roles WHERE role_name = $3) "
            "RETURNING e.employee_id",
            pqxx::params{password_hash, hotel_id, role, employee_id});
        if (result.empty()) {
            throw std::runtime_error(
                "No active employee, active hotel, and supported role matched the supplied IDs.");
        }
        transaction.commit();
        std::cout << "Employee " << employee_id << " was provisioned for hotel "
                  << hotel_id << " with role " << role << ".\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Employee provisioning failed: " << error.what() << '\n';
        return 1;
    }
}
