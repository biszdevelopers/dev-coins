#include "web/controllers/AccountController.h"

#include <drogon/HttpRequest.h>
#include <drogon/HttpResponse.h>
#include <json/json.h>

#include <cstdint>
#include <string>

#include "application/account/AccountService.h"
#include "web/HttpSupport.h"

namespace dcms::web {

void AccountController::listWallets(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(application::AccountService::listWallets(
                context, optionalQuery(request, "member_username")));
        });
    callback(response);
}

void AccountController::listWalletTransactions(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            const std::string walletId = pathParameter(request, "id");
            return jsonResponse(
                application::AccountService::listWalletTransactions(
                    context,
                    walletId,
                    limitParameter(request),
                    offsetParameter(request)));
        });
    callback(response);
}

void AccountController::createTransfer(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, true, [&](const application::AuthContext& context) {
            requireJsonContentType(request);
            const Json::Value body = jsonBody(request);
            const std::string idempotencyKey =
                requireIdempotencyKey(request);
            const std::string recipientUsername =
                requireString(body, "recipient_username", 100);
            const std::int64_t amount = requireInt64(body, "amount", 1);
            const std::string description =
                optionalString(body, "description", "");
            if (description.size() > 500)
                throw ApiError(400, "INVALID_FIELD",
                               "description is too long");
            return jsonResponse(application::AccountService::createTransfer(
                context,
                idempotencyKey,
                recipientUsername,
                amount,
                description));
        });
    callback(response);
}

void AccountController::getTransaction(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    auto response = guarded(
        request, false, [&](const application::AuthContext& context) {
            return jsonResponse(application::AccountService::getTransaction(
                context, pathParameter(request, "id")));
        });
    callback(response);
}

}  // namespace dcms::web
