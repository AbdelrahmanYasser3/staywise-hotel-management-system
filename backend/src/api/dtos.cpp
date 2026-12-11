#include "hotel/api/dtos.hpp"

namespace hotel::api {

Json::Value ErrorDto::toJson() const
{
    Json::Value body;
    body["error"]["code"] = code;
    body["error"]["message"] = message;
    return body;
}

Json::Value LoginResponseDto::toJson() const
{
    Json::Value body;
    body["access_token"] = access_token;
    body["token_type"] = "Bearer";
    body["expires_in"] = static_cast<Json::Int64>(expires_in);
    body["user"]["employee_id"] = user.employee_id;
    body["user"]["hotel_id"] = user.hotel_id;
    body["user"]["role"] = role_name(user.role);
    return body;
}

} // namespace hotel::api
