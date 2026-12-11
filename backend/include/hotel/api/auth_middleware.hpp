#pragma once

#include "hotel/api/auth.hpp"

#include <string_view>

namespace hotel::api {

class AuthorizationMiddleware {
public:
    explicit AuthorizationMiddleware(AuthMiddleware authentication);

    Principal authorize(
        std::string_view authorization_header,
        std::string_view resource,
        std::string_view action) const;

private:
    AuthMiddleware authentication_;
};

} // namespace hotel::api
