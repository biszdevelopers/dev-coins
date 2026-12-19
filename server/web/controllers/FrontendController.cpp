#include "web/controllers/FrontendController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "web/HttpSupport.h"

namespace dcms::web
{

void FrontendController::appBundle(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    (void)request;
    callback(guardedPublic([]() -> drogon::HttpResponsePtr {
        const char* configured = std::getenv("DCMS_STATIC_DIR");
        const std::filesystem::path root =
            std::filesystem::absolute(configured && *configured
                                          ? configured
                                          : "frontend/public");
        const auto path = root / "assets" / "app.js";
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return errorResponse(404, "NOT_FOUND", "Asset not found");
        std::string bytes((std::istreambuf_iterator<char>(input)),
                          std::istreambuf_iterator<char>());
        auto response = drogon::HttpResponse::newHttpResponse();
        response->setStatusCode(drogon::k200OK);
        response->setContentTypeString("application/javascript; charset=utf-8");
        response->addHeader("Cache-Control", "no-transform");
        response->setBody(std::move(bytes));
        return response;
    }));
}

}  // namespace dcms::web
