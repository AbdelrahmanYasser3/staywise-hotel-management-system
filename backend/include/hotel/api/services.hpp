#pragma once

#include "hotel/api/auth.hpp"

#include <pqxx/transaction_base>
#include <json/value.h>

#include <string_view>

namespace hotel::api {

struct ServiceResponse {
    int status{200};
    Json::Value body;
};

class ApiService {
public:
    explicit ApiService(AuthService authentication);

    LoginResult login(
        pqxx::transaction_base& transaction,
        const Json::Value& request) const;

    ServiceResponse handle(
        pqxx::transaction_base& transaction,
        const Principal& principal,
        std::string_view resource,
        std::string_view action,
        std::string_view resource_id,
        const Json::Value& request) const;

private:
    AuthService authentication_;
};

} // namespace hotel::api
