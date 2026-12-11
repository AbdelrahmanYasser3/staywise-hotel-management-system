#include "hotel/api/auth_middleware.hpp"

namespace hotel::api {

AuthorizationMiddleware::AuthorizationMiddleware(AuthMiddleware authentication)
    : authentication_(std::move(authentication))
{
}

Principal AuthorizationMiddleware::authorize(
    std::string_view authorization_header,
    std::string_view resource,
    std::string_view action) const
{
    const Principal principal = authentication_.authenticate(authorization_header);
    if (!role_has_access(principal.role, resource, action)) {
        throw ApiError(403, "forbidden", "You do not have permission to perform this action.");
    }
    return principal;
}

} // namespace hotel::api
