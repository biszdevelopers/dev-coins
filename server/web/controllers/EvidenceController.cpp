#include "web/controllers/EvidenceController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <charconv>
#include <string>

#include "application/evidence/EvidenceService.h"
#include "web/HttpSupport.h"

namespace dcms::web
{

void EvidenceController::createUpload(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            return jsonResponse(
                application::EvidenceService::createUpload(context,
                                                           jsonBody(request)),
                201);
        });
    callback(response);
}

void EvidenceController::uploadChunk(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            const std::string indexText =
                std::string(request->getHeader("x-dcms-chunk-index"));
            int index = -1;
            const char* begin = indexText.data();
            const char* end = begin + indexText.size();
            const auto parsed = std::from_chars(begin, end, index);
            if (indexText.empty() || parsed.ec != std::errc() ||
                parsed.ptr != end)
                throw ApiError(400, "INVALID_FIELD", "invalid chunk index");
            const auto body = request->body();
            return jsonResponse(application::EvidenceService::uploadChunk(
                context, pathParameter(request, "id"), index,
                std::string(body.data(), body.size())));
        });
    callback(response);
}

void EvidenceController::completeUpload(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            return jsonResponse(application::EvidenceService::completeUpload(
                                   context, pathParameter(request, "id")),
                               201);
        });
    callback(response);
}

void EvidenceController::cancelUpload(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            return jsonResponse(application::EvidenceService::cancelUpload(
                context, pathParameter(request, "id")));
        });
    callback(response);
}

void EvidenceController::list(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(application::EvidenceService::list(
                context,
                optionalQuery(request, "association_type"),
                optionalQuery(request, "association_id"),
                limitParameter(request, 100)));
        });
    callback(response);
}

void EvidenceController::download(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            const auto file = application::EvidenceService::download(
                context, pathParameter(request, "id"));
            auto result = drogon::HttpResponse::newHttpResponse();
            result->setStatusCode(drogon::k200OK);
            result->setContentTypeString(file.contentType);
            result->addHeader("Content-Disposition",
                              (request->getParameter("inline") == "1"
                                   ? "inline"
                                   : "attachment") +
                                  std::string("; filename=\"") + file.filename +
                                  "\"");
            result->addHeader("X-Content-Type-Options", "nosniff");
            result->setBody(file.bytes);
            return result;
        });
    callback(response);
}

void EvidenceController::review(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            return jsonResponse(application::EvidenceService::review(
                context, pathParameter(request, "id"), jsonBody(request)));
        });
    callback(response);
}

void EvidenceController::setRetention(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            return jsonResponse(application::EvidenceService::setRetention(
                context, pathParameter(request, "id"), jsonBody(request)));
        });
    callback(response);
}

}  // namespace dcms::web
