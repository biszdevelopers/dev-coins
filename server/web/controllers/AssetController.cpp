#include "web/controllers/AssetController.h"

#include "application/treasury/AssetService.h"
#include "web/HttpSupport.h"

namespace dcms::web {

void AssetController::list(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context) {
        const auto result = application::listAssets(context,
                                                    optionalQuery(request,
                                                                  "status"),
                                                    optionalQuery(request,
                                                                  "category"),
                                                    limitParameter(request),
                                                    offsetParameter(request));
        return jsonResponse(result);
    }));
}

void AssetController::detail(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context) {
        const auto result = application::getAsset(
            context, pathParameter(request, "id"));
        return jsonResponse(result);
    }));
}

void AssetController::create(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true, [&](const application::AuthContext& context) {
        requireAnyRole(context, {"ADMIN", "DMC_MEMBER"});
        requireJsonContentType(request);
        const Json::Value body = jsonBody(request);

        application::AssetRegistrationInput input;
        input.name = requireString(body, "name", 200);
        input.description = optionalString(body, "description");
        input.category = requireString(body, "category", 100);
        input.conditionGrade =
            optionalString(body, "condition_grade", "USED_GOOD");
        input.quantity = optionalInt64(body, "quantity", 1);
        input.custodian = optionalString(body, "custodian");
        input.location = optionalString(body, "location");
        input.acquisitionCostUsdCents =
            optionalInt64(body, "acquisition_cost_usd_cents", 0);
        input.fairMarketValueUsdCents =
            requireInt64(body, "fair_market_value_usd_cents", 0);
        input.liquidationValueUsdCents =
            optionalInt64(body, "liquidation_value_usd_cents", -1);

        return jsonResponse(application::registerAsset(context, input), 201);
    }));
}

void AssetController::valuations(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true, [&](const application::AuthContext& context) {
        requireAnyRole(context, {"DMC_MEMBER", "EVALUATOR"});
        requireJsonContentType(request);
        const Json::Value body = jsonBody(request);

        application::AssetValuationInput input;
        input.usdValueCents = requireInt64(body, "usd_value_cents", 0);
        input.method = requireString(body, "method", 50);
        input.conditionGrade = optionalString(body, "condition_grade");
        input.evidence = requireString(body, "evidence", 8000);

        return jsonResponse(application::recordValuation(
            context, pathParameter(request, "id"), input));
    }));
}

void AssetController::acquisitions(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, true, [&](const application::AuthContext& context) {
        requireRole(context, "DMC_MEMBER");
        if (!context.member.mfaEnabled)
            throw ApiError(403, "MFA_REQUIRED",
                           "MFA must be enabled for asset acquisitions");
        requireJsonContentType(request);
        const Json::Value body = jsonBody(request);

        if (!body.isMember("asset") || !body["asset"].isObject())
            throw ApiError(400, "INVALID_FIELD",
                           "asset must be an object");
        const Json::Value& asset = body["asset"];

        application::AssetAcquisitionInput input;
        input.sellerUsername =
            requireString(body, "seller_username", 100);
        input.asset.name = requireString(asset, "name", 200);
        input.asset.description = optionalString(asset, "description");
        input.asset.category = requireString(asset, "category", 100);
        input.asset.conditionGrade =
            optionalString(asset, "condition_grade", "USED_GOOD");
        input.asset.quantity = optionalInt64(asset, "quantity", 1);
        input.asset.custodian = optionalString(asset, "custodian");
        input.asset.location = optionalString(asset, "location");
        input.usdValueCents = requireInt64(body, "usd_value_cents", 1);
        const auto haircutBps = requireInt64(body, "haircut_bps", 0);
        if (haircutBps > 5000)
            throw ApiError(400, "INVALID_FIELD",
                           "haircut_bps must be between 0 and 5000");
        input.haircutBps = static_cast<int>(haircutBps);
        input.evidence = requireString(body, "evidence", 8000);
        if (body.isMember("reference_price_usd_cents_per_dc") &&
            !body["reference_price_usd_cents_per_dc"].isNull())
            input.referencePriceUsdCentsPerDc =
                requireInt64(body, "reference_price_usd_cents_per_dc", 1);

        input.procurement = false;
        if (body.isMember("procurement") && !body["procurement"].isNull())
        {
            if (!body["procurement"].isBool())
                throw ApiError(400, "INVALID_FIELD",
                               "procurement must be a boolean");
            input.procurement = body["procurement"].asBool();
        }

        return jsonResponse(application::acquireAsset(context, input), 201);
    }));
}

void AssetController::inventory(
    const drogon::HttpRequestPtr& request,
    std::function<void(const drogon::HttpResponsePtr&)>&& callback)
{
    callback(guarded(request, false, [&](const application::AuthContext& context) {
        return jsonResponse(application::inventorySummary(context));
    }));
}

}  // namespace dcms::web
