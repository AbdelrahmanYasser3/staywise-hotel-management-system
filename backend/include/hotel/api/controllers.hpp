#pragma once

#include "hotel/api/auth_middleware.hpp"
#include "hotel/api/database_executor.hpp"
#include "hotel/api/services.hpp"

#include <drogon/HttpAppFramework.h>

#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>

namespace hotel::api {

class ApiController {
public:
    ApiController(
        std::string jwt_secret,
        std::chrono::minutes token_lifetime,
        std::size_t database_workers);

    void registerRoutes();

private:
    using ResponseCallback = std::function<void(const drogon::HttpResponsePtr&)>;

    void dispatch(
        const drogon::HttpRequestPtr& request,
        ResponseCallback&& callback,
        std::string resource,
        std::string resource_id);
    void login(
        const drogon::HttpRequestPtr& request,
        ResponseCallback&& callback);
    void enqueue(
        ResponseCallback&& callback,
        std::function<ServiceResponse(pqxx::transaction_base&)> operation);
    void sendError(ResponseCallback&& callback, const ApiError& error) const;

    JwtService jwt_;
    AuthorizationMiddleware authorization_;
    ApiService service_;
    DatabaseExecutor database_executor_;
};

} // namespace hotel::api
