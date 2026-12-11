#include "hotel/api/config.hpp"
#include "hotel/api/controllers.hpp"

#include <drogon/HttpAppFramework.h>
#include <drogon/HttpResponse.h>

#include <exception>
#include <iostream>
#include <string>

namespace {

bool is_allowed_preflight_method(const std::string& method)
{
    return method == "GET" || method == "POST"
        || method == "PUT" || method == "DELETE";
}

void register_cors(const std::string& allowed_origin)
{
    auto& app = drogon::app();
    app.registerPreRoutingAdvice(
        [allowed_origin](const drogon::HttpRequestPtr& request,
                         drogon::AdviceCallback&& callback,
                         drogon::AdviceChainCallback&& chain) {
            if (request->method() != drogon::Options) {
                chain();
                return;
            }

            const std::string origin = request->getHeader("origin");
            const std::string method =
                request->getHeader("access-control-request-method");
            if (origin != allowed_origin || !is_allowed_preflight_method(method)) {
                auto response = drogon::HttpResponse::newHttpResponse();
                response->setStatusCode(drogon::k403Forbidden);
                callback(response);
                return;
            }

            auto response = drogon::HttpResponse::newHttpResponse();
            response->setStatusCode(drogon::k204NoContent);
            response->addHeader("Access-Control-Allow-Origin", allowed_origin);
            response->addHeader(
                "Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
            response->addHeader(
                "Access-Control-Allow-Headers", "Accept, Authorization, Content-Type");
            response->addHeader("Access-Control-Max-Age", "600");
            response->addHeader("Vary", "Origin");
            callback(response);
        });

    app.registerPreSendingAdvice(
        [allowed_origin](const drogon::HttpRequestPtr& request,
                         const drogon::HttpResponsePtr& response) {
            if (request->getHeader("origin") == allowed_origin) {
                response->addHeader("Access-Control-Allow-Origin", allowed_origin);
                response->addHeader("Vary", "Origin");
            }
        });
}

} // namespace

int main()
{
    try {
        const hotel::api::Config config = hotel::api::Config::fromEnvironment();
        hotel::api::ApiController controller(
            config.jwt_secret, config.token_lifetime, config.database_workers);
        controller.registerRoutes();

        register_cors(config.cors_origin);
        drogon::app().addListener(config.bind_address, config.port)
            .setThreadNum(config.database_workers)
            .run();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Hotel API startup failed: " << error.what() << '\n';
        return 1;
    }
}
