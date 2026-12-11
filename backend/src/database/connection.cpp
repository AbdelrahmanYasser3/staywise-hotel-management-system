#include "hotel/database/connection.hpp"

#include <cstdlib>
#include <stdexcept>
#include <string>

namespace hotel::database {

namespace {

bool environment_value_is_set(const char* name)
{
#ifdef _MSC_VER
    char* value = nullptr;
    std::size_t length = 0;
    const errno_t error = _dupenv_s(&value, &length, name);
    if (error != 0) {
        std::free(value);
        throw std::runtime_error(std::string("Unable to read PostgreSQL environment variable: ") + name);
    }

    const bool is_set = value != nullptr && value[0] != '\0';
    std::free(value);
    return is_set;
#else
    const char* value = std::getenv(name);
    return value != nullptr && value[0] != '\0';
#endif
}

pqxx::connection connect_from_environment()
{
    if (!environment_value_is_set("PGDATABASE")) {
        throw std::runtime_error("Required PostgreSQL environment variable is not set: PGDATABASE");
    }

    if (!environment_value_is_set("PGUSER")) {
        throw std::runtime_error("Required PostgreSQL environment variable is not set: PGUSER");
    }

    return pqxx::connection{};
}

} // namespace

Connection::Connection()
    : connection_(connect_from_environment())
{
}

pqxx::connection& Connection::get() noexcept
{
    return connection_;
}

} // namespace hotel::database