#include "hotel/api/controllers.hpp"

#include "hotel/api/dtos.hpp"
#include "hotel/database/connection.hpp"

#include <drogon/HttpResponse.h>
#include <drogon/HttpAppFramework.h>
#include <pqxx/pqxx>

#include <iostream>
#include <memory>
#include <string>
#include <utility>

namespace hotel::api {
namespace {

using Callback = std::function<void(const drogon::HttpResponsePtr&)>;

drogon::HttpResponsePtr make_response(const ServiceResponse& result)
{
    if (result.status == 204) {
        auto response = drogon::HttpResponse::newHttpResponse();
        response->setStatusCode(drogon::k204NoContent);
        return response;
    }

    auto response = drogon::HttpResponse::newHttpJsonResponse(result.body);
    response->setStatusCode(static_cast<drogon::HttpStatusCode>(result.status));
    return response;
}

drogon::HttpResponsePtr make_error_response(const ApiError& error)
{
    auto response = drogon::HttpResponse::newHttpJsonResponse(
        ErrorDto{error.code(), error.what()}.toJson());
    response->setStatusCode(static_cast<drogon::HttpStatusCode>(error.status()));
    return response;
}

drogon::HttpResponsePtr internal_error_response()
{
    auto response = drogon::HttpResponse::newHttpJsonResponse(
        ErrorDto{"internal_error", "The request could not be completed."}.toJson());
    response->setStatusCode(drogon::k500InternalServerError);
    return response;
}

std::string action_name(drogon::HttpMethod method)
{
    switch (method) {
    case drogon::Get: return "GET";
    case drogon::Post: return "POST";
    case drogon::Put: return "PUT";
    case drogon::Delete: return "DELETE";
    default: return "UNSUPPORTED";
    }
}

Json::Value request_json(const drogon::HttpRequestPtr& request, bool required)
{
    const auto json = request->getJsonObject();
    if (!json) {
        if (required) {
            throw ApiError(400, "invalid_json", "A valid JSON object is required.");
        }
        return Json::Value{Json::objectValue};
    }
    if (!json->isObject()) {
        throw ApiError(400, "invalid_json", "The JSON request body must be an object.");
    }
    return *json;
}

void queue_response(Callback callback, drogon::HttpResponsePtr response)
{
    auto* loop = drogon::app().getLoop();
    if (loop == nullptr) {
        callback(response);
        return;
    }
    loop->queueInLoop([callback = std::move(callback), response = std::move(response)]() mutable {
        callback(response);
    });
}

} // namespace

ApiController::ApiController(
    std::string jwt_secret,
    std::chrono::minutes token_lifetime,
    std::size_t database_workers)
    : jwt_(std::move(jwt_secret), token_lifetime),
      authorization_(AuthMiddleware{jwt_}),
      service_(AuthService{jwt_}),
      database_executor_(database_workers)
{
}

void ApiController::registerRoutes()
{
    drogon::app().registerHandler(
        "/health",
        [](const drogon::HttpRequestPtr&, ResponseCallback&& callback) {
            Json::Value body;
            body["status"] = "ok";
            callback(drogon::HttpResponse::newHttpJsonResponse(body));
        },
        {drogon::Get});

    auto register_collection = [this](const std::string& resource) {
        drogon::app().registerHandler(
            "/api/" + resource,
            [this, resource](const drogon::HttpRequestPtr& request,
                             ResponseCallback&& callback) {
                dispatch(request, std::move(callback), resource, {});
            },
            {drogon::Get, drogon::Post});
    };
    auto register_item = [this](const std::string& resource) {
        drogon::app().registerHandler(
            "/api/" + resource + "/{1}",
            [this, resource](const drogon::HttpRequestPtr& request,
                             ResponseCallback&& callback,
                             const std::string& id) {
                dispatch(request, std::move(callback), resource, id);
            },
            {drogon::Get, drogon::Put, drogon::Delete});
    };

    drogon::app().registerHandler(
        "/api/auth/login",
        [this](const drogon::HttpRequestPtr& request, ResponseCallback&& callback) {
            login(request, std::move(callback));
        },
        {drogon::Post});

    for (const std::string resource :
         {"hotels", "rooms", "guests", "reservations", "payments"}) {
        register_collection(resource);
        register_item(resource);
    }
}

void ApiController::dispatch(
    const drogon::HttpRequestPtr& request,
    ResponseCallback&& callback,
    std::string resource,
    std::string resource_id)
{
    std::string action;
    Principal principal;
    Json::Value payload;
    try {
        action = action_name(request->method());
        principal = authorization_.authorize(
            request->getHeader("authorization"), resource, action);
        payload = request_json(
            request, action == "POST" || action == "PUT");
    } catch (const ApiError& error) {
        sendError(std::move(callback), error);
        return;
    } catch (const std::exception&) {
        std::cerr << "Unexpected request dispatch error.\n";
        callback(internal_error_response());
        return;
    }

    enqueue(
        std::move(callback),
        [this, principal, resource = std::move(resource), action,
         resource_id = std::move(resource_id), payload = std::move(payload)]
        (pqxx::transaction_base& transaction) {
            return service_.handle(
                transaction, principal, resource, action, resource_id, payload);
        });
}

void ApiController::login(
    const drogon::HttpRequestPtr& request,
    ResponseCallback&& callback)
{
    Json::Value payload;
    try {
        payload = request_json(request, true);
    } catch (const ApiError& error) {
        sendError(std::move(callback), error);
        return;
    } catch (const std::exception&) {
        std::cerr << "Unexpected login dispatch error.\n";
        callback(internal_error_response());
        return;
    }

    enqueue(
        std::move(callback),
        [this, payload = std::move(payload)](pqxx::transaction_base& transaction) {
            const LoginResult result = service_.login(transaction, payload);
            const auto expires_in = std::chrono::duration_cast<std::chrono::seconds>(
                result.expires_at - std::chrono::system_clock::now()).count();
            return ServiceResponse{
                200,
                LoginResponseDto{
                    result.access_token, expires_in, result.principal
                }.toJson()
            };
        });
}

void ApiController::enqueue(
    ResponseCallback&& callback,
    std::function<ServiceResponse(pqxx::transaction_base&)> operation)
{
    auto callback_holder = std::make_shared<ResponseCallback>(std::move(callback));
    const bool queued = database_executor_.submit(
        [callback_holder, operation = std::move(operation)]() mutable {
            drogon::HttpResponsePtr response;
            try {
                hotel::database::Connection database;
                pqxx::work transaction{database.get()};
                const ServiceResponse result = operation(transaction);
                transaction.commit();
                response = make_response(result);
            } catch (const ApiError& error) {
                response = make_error_response(error);
            } catch (const pqxx::sql_error& error) {
                const std::string state{error.sqlstate()};
                if (state == "23503" || state == "23505" || state == "23P01"
                    || state == "23514") {
                    const ApiError conflict(
                        409, "conflict", "The requested change conflicts with database rules.");
                    response = make_error_response(conflict);
                } else if (state == "22P02" || state == "22007" || state == "22008") {
                    const ApiError invalid(
                        400, "invalid_request", "A supplied value has an invalid format.");
                    response = make_error_response(invalid);
                } else {
                    std::cerr << "Database request failed; SQLSTATE=" << state << '\n';
                    response = internal_error_response();
                }
            } catch (const std::out_of_range&) {
                const ApiError missing(404, "not_found", "Resource was not found.");
                response = make_error_response(missing);
            } catch (const std::exception&) {
                std::cerr << "Internal API service error.\n";
                response = internal_error_response();
            }
            queue_response(std::move(*callback_holder), std::move(response));
        });

    if (!queued) {
        const ApiError busy(503, "server_busy", "The server is temporarily busy.");
        sendError(std::move(*callback_holder), busy);
    }
}

void ApiController::sendError(ResponseCallback&& callback, const ApiError& error) const
{
    callback(make_error_response(error));
}

} // namespace hotel::api
