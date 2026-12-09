#pragma once

#include <cstdint>

namespace dcms::domain {

struct AiUsage
{
    std::int64_t inputTokens{0};
    std::int64_t outputTokens{0};
    std::int64_t cachedInputTokens{0};
    std::int64_t reasoningUnits{0};
    std::int64_t toolUnits{0};
    std::int64_t toolCostMicro{0};
    std::int64_t discountMicro{0};
};

struct AiPrice
{
    std::int64_t inputMicroPerMtok{0};
    std::int64_t outputMicroPerMtok{0};
    std::int64_t cachedInputMicroPerMtok{0};
    std::int64_t reasoningMicroPerUnit{0};
    std::int64_t toolMicroPerUnit{0};
    int discountBps{0};
    std::int64_t creditMicro{0};
};

std::int64_t actualAiCostMicro(const AiUsage& usage, const AiPrice& price);

std::int64_t comparatorAiCostMicro(const AiUsage& usage, const AiPrice& price);

double normalizedCoreQuality(int functionality,
                             int quality,
                             int understanding);

double qualitySubsidyCeiling(double normalizedQuality);

// baseMinor is the individual base entitlement in DC minor units. The result
// is the permitted subsidy in DC minor units.
std::int64_t aiSubsidyMinorUnits(std::int64_t baseMinor,
                                 double ceiling,
                                 std::int64_t recognizedCostMicro,
                                 std::int64_t referenceUsdMicroPerDc);

// Automatic earned XP for an AI subsidy: three XP per whole DC.
std::int64_t aiSubsidyXp(std::int64_t subsidyMinor);

}  // namespace dcms::domain
