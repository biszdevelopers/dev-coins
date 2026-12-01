#include "web/controllers/IndexController.h"

#include <vector>

#include "application/index/IndexService.h"
#include "web/HttpSupport.h"

namespace dcms::web {
namespace {

std::vector<application::BasketItemInput> basketItemsFrom(
    const Json::Value& body)
{
    if (!body.isMember("items") || !body["items"].isArray() ||
        body["items"].empty())
        throw ApiError(400,
                       "INVALID_FIELD",
                       "items must be a non-empty array");
    std::vector<application::BasketItemInput> items;
    for (const auto& item : body["items"])
    {
        if (!item.isObject())
            throw ApiError(400, "INVALID_FIELD",
                           "Each basket item must be an object");
        items.push_back(
            {requireString(item, "market_id", 64),
             requireInt64(item, "weight_bps", 1)});
    }
    return items;
}

}  // namespace

void IndexController::getCurrentIndex(
    const drogon::HttpRequestPtr&,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guardedPublic([] {
        const auto organization = application::resolvePublicOrganization();
        return jsonResponse(application::currentIndex(organization));
    }));
}

void IndexController::getHistory(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    const int limit = limitParameter(request, 30);
    callback(guardedPublic([limit] {
        const auto organization = application::resolvePublicOrganization();
        return jsonResponse(
            application::indexHistory(organization.id, limit));
    }));
}

void IndexController::getBaskets(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [](const application::AuthContext& context) {
        return jsonResponse(
            application::listBaskets(context.member.organizationId));
    }));
}

void IndexController::createBasket(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [request](const application::AuthContext& context) {
        requireRole(context, "DMC_MEMBER");
        requireVerifiedMfa(context);
        requireJsonContentType(request);
        const Json::Value body = jsonBody(request);
        const std::string name = requireString(body, "name", 200);
        const auto items = basketItemsFrom(body);
        return jsonResponse(application::createBasket(
                                context.member.organizationId,
                                context.member.id,
                                name,
                                items),
                            201);
    }));
}

void IndexController::createSnapshot(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request,
                     true,
                     [](const application::AuthContext& context) {
        requireAnyRole(context, {"DMC_MEMBER", "EVALUATOR"});
        if (context.member.hasRole("DMC_MEMBER"))
            requireVerifiedMfa(context);
        return jsonResponse(
            application::computeSnapshot(context.member.organizationId,
                                         context.member.id),
            201);
    }));
}

}  // namespace dcms::web
