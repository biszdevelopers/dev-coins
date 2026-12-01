#pragma once

#include <json/json.h>

#include <cstdint>
#include <string>
#include <vector>

namespace dcms::application {

struct PublicOrganization
{
    std::string id;
    std::string slug;
    std::string name;
    std::string deploymentProfile;
};

// Resolves DCMS_PUBLIC_ORG_SLUG, falling back to the sole organisation.
// Throws a 404 ApiError when the public organisation cannot be determined.
PublicOrganization resolvePublicOrganization();

struct BasketItemInput
{
    std::string marketId;
    std::int64_t weightBps{0};
};

// Latest snapshot for the active basket, the basket itself, and the current
// window's observation summary. Never fabricates a value.
Json::Value currentIndex(const PublicOrganization& organization);

Json::Value indexHistory(const std::string& organizationId, int limit);

Json::Value listBaskets(const std::string& organizationId);

Json::Value createBasket(const std::string& organizationId,
                         const std::string& actorMemberId,
                         const std::string& name,
                         const std::vector<BasketItemInput>& items);

Json::Value computeSnapshot(const std::string& organizationId,
                            const std::string& actorMemberId);

}  // namespace dcms::application
