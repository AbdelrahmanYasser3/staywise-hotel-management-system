#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>

namespace hotel::api {

struct Config {
    std::string bind_address{"127.0.0.1"};
    std::uint16_t port{8080};
    std::string cors_origin;
    std::string jwt_secret;
    std::chrono::minutes token_lifetime{30};
    std::size_t database_workers{4};

    static Config fromEnvironment();
};

} // namespace hotel::api
