#pragma once

#include <json/json.h>

#include <cstdint>
#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application {

struct AssetRegistrationInput
{
    std::string name;
    std::string description;
    std::string category;
    std::string conditionGrade;
    std::int64_t quantity{1};
    std::string custodian;
    std::string location;
    std::int64_t acquisitionCostUsdCents{0};
    std::int64_t fairMarketValueUsdCents{0};
    std::int64_t liquidationValueUsdCents{-1};
};

struct AssetValuationInput
{
    std::int64_t usdValueCents{0};
    std::string method;
    std::string conditionGrade;
    std::string evidence;
};

struct AcquiredAssetInput
{
    std::string name;
    std::string description;
    std::string category;
    std::string conditionGrade;
    std::int64_t quantity{1};
    std::string custodian;
    std::string location;
};

struct AssetAcquisitionInput
{
    std::string proposalId;
    std::string sellerUsername;
    AcquiredAssetInput asset;
    std::int64_t usdValueCents{0};
    int haircutBps{0};
    bool procurement{false};
    std::string evidence;
};

Json::Value listAssets(const AuthContext& context,
                       const std::string& status,
                       const std::string& category,
                       int limit,
                       int offset);
Json::Value getAsset(const AuthContext& context, const std::string& assetId);
Json::Value registerAsset(const AuthContext& context,
                          const AssetRegistrationInput& input);
Json::Value recordValuation(const AuthContext& context,
                            const std::string& assetId,
                            const AssetValuationInput& input);

// Records a completed DMC-authorised acquisition after the member has
// accepted the club's offer. The club buys the asset and DC is issued to the
// seller, so the whole operation is one database transaction.
Json::Value acquireAsset(const AuthContext& context,
                         const AssetAcquisitionInput& input,
                         const std::string& idempotencyKey);

Json::Value inventorySummary(const AuthContext& context);

}  // namespace dcms::application
