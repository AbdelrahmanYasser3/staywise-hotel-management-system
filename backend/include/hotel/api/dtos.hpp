#pragma once

#include "hotel/api/auth.hpp"

#include <json/value.h>

#include <cstdint>
#include <string>

namespace hotel::api {

struct ErrorDto {
    std::string code;
    std::string message;

    Json::Value toJson() const;
};

struct LoginResponseDto {
    std::string access_token;
    std::int64_t expires_in{};
    Principal user;

    Json::Value toJson() const;
};

} // namespace hotel::api
