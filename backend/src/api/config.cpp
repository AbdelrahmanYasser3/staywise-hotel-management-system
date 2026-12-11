#include "hotel/api/config.hpp"

#include <charconv>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <system_error>

namespace hotel::api {
namespace {

std::string environment(const char* name, bool required = false)
{
#ifdef _MSC_VER
    char* value = nullptr;
    std::size_t length = 0;
    const errno_t error = _dupenv_s(&value, &length, name);
    if (error != 0) {
        std::free(value);
        throw std::runtime_error(std::string("Unable to read environment variable: ") + name);
    }

    std::string result = value == nullptr ? std::string{} : std::string{value};
    std::free(value);
#else
    const char* raw = std::getenv(name);
    std::string result = raw == nullptr ? std::string{} : std::string{raw};
#endif

    if (required && result.empty()) {
        throw std::runtime_error(std::string("Required environment variable is not set: ") + name);
    }
    return result;
}

template <typename Integer>
Integer parse_integer(const std::string& text, const char* name, Integer minimum, Integer maximum)
{
    Integer result{};
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()
        || result < minimum || result > maximum) {
        throw std::runtime_error(std::string("Invalid integer environment variable: ") + name);
    }
    return result;
}

} // namespace

Config Config::fromEnvironment()
{
    Config config;
    config.bind_address = environment("HOTEL_API_ADDRESS");
    if (config.bind_address.empty()) {
        config.bind_address = "127.0.0.1";
    }

    const std::string render_port = environment("PORT");
    const std::string port = render_port.empty()
        ? environment("HOTEL_API_PORT")
        : render_port;
    if (!port.empty()) {
        config.port = parse_integer<std::uint16_t>(
            port, render_port.empty() ? "HOTEL_API_PORT" : "PORT", 1, 65535);
    }

    config.cors_origin = environment("HOTEL_CORS_ORIGIN", true);
    config.jwt_secret = environment("HOTEL_JWT_SECRET", true);
    if (config.jwt_secret.size() < 32) {
        throw std::runtime_error("HOTEL_JWT_SECRET must contain at least 32 bytes");
    }

    const std::string lifetime = environment("HOTEL_JWT_LIFETIME_MINUTES");
    if (!lifetime.empty()) {
        config.token_lifetime = std::chrono::minutes{
            parse_integer<int>(lifetime, "HOTEL_JWT_LIFETIME_MINUTES", 1, 1440)
        };
    }

    const std::string workers = environment("HOTEL_API_DATABASE_WORKERS");
    if (!workers.empty()) {
        config.database_workers = parse_integer<std::size_t>(
            workers, "HOTEL_API_DATABASE_WORKERS", 1, 64);
    }
    return config;
}

} // namespace hotel::api
