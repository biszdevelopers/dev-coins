#include "domain/ai/AiSubsidy.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dcms::domain {
namespace {

constexpr std::int64_t kMillion = 1000000;
constexpr std::int64_t kMinorPerDc = 100;

std::int64_t checkedToInt64(__int128 value, const char* context)
{
    if (value < 0)
        return 0;
    if (value > static_cast<__int128>(9223372036854775807LL))
        throw std::overflow_error(context);
    return static_cast<std::int64_t>(value);
}

__int128 tokenCost(std::int64_t tokens, std::int64_t priceMicroPerMtok)
{
    return static_cast<__int128>(tokens) * priceMicroPerMtok / kMillion;
}

__int128 rawCost(const AiUsage& usage, const AiPrice& price)
{
    if (usage.inputTokens < 0 || usage.outputTokens < 0 ||
        usage.cachedInputTokens < 0 || usage.reasoningUnits < 0 ||
        usage.toolUnits < 0 || usage.toolCostMicro < 0 ||
        usage.discountMicro < 0)
        throw std::invalid_argument("AI usage values may not be negative");
    __int128 cost = tokenCost(usage.inputTokens, price.inputMicroPerMtok) +
                    tokenCost(usage.outputTokens, price.outputMicroPerMtok) +
                    tokenCost(usage.cachedInputTokens,
                              price.cachedInputMicroPerMtok) +
                    static_cast<__int128>(usage.reasoningUnits) *
                        price.reasoningMicroPerUnit +
                    static_cast<__int128>(usage.toolUnits) *
                        price.toolMicroPerUnit +
                    usage.toolCostMicro;
    if (price.discountBps < 0 || price.discountBps > 10000)
        throw std::invalid_argument("AI discount is outside 0-10000 bps");
    cost = cost * (10000 - price.discountBps) / 10000;
    cost -= price.creditMicro;
    cost -= usage.discountMicro;
    return std::max<__int128>(0, cost);
}

}  // namespace

std::int64_t actualAiCostMicro(const AiUsage& usage, const AiPrice& price)
{
    return checkedToInt64(rawCost(usage, price), "AI cost overflow");
}

std::int64_t comparatorAiCostMicro(const AiUsage& usage, const AiPrice& price)
{
    AiUsage comparable = usage;
    comparable.toolCostMicro = 0;
    comparable.toolUnits = 0;
    comparable.discountMicro = 0;
    AiPrice comparablePrice = price;
    comparablePrice.creditMicro = 0;
    comparablePrice.discountBps = 0;
    return checkedToInt64(rawCost(comparable, comparablePrice),
                          "AI comparator cost overflow");
}

double normalizedCoreQuality(int functionality,
                             int quality,
                             int understanding)
{
    if (functionality < 0 || functionality > 35 || quality < 0 ||
        quality > 25 || understanding < 0 || understanding > 25)
        throw std::invalid_argument("AI quality scores are out of range");
    return 100.0 *
           static_cast<double>(functionality + quality + understanding) / 85.0;
}

double qualitySubsidyCeiling(double normalizedQuality)
{
    if (normalizedQuality < 0.0 || normalizedQuality > 100.0)
        throw std::invalid_argument("normalized quality must be in [0, 100]");
    if (normalizedQuality < 70.0)
        return 0.0;
    return 0.03 + 0.17 * (normalizedQuality - 70.0) / 30.0;
}

std::int64_t aiSubsidyMinorUnits(std::int64_t baseMinor,
                                 double ceiling,
                                 std::int64_t recognizedCostMicro,
                                 std::int64_t referenceUsdMicroPerDc)
{
    if (baseMinor <= 0 || recognizedCostMicro < 0 ||
        referenceUsdMicroPerDc <= 0)
        throw std::invalid_argument("invalid AI subsidy inputs");
    if (ceiling <= 0.0)
        return 0;
    const long double byQuality =
        static_cast<long double>(baseMinor) * ceiling;
    const __int128 byCost =
        static_cast<__int128>(recognizedCostMicro) * 25 /
        referenceUsdMicroPerDc;
    const long double limit =
        std::min<long double>(byQuality, static_cast<long double>(byCost));
    if (limit <= 0.0)
        return 0;
    return static_cast<std::int64_t>(std::floor(limit));
}

std::int64_t aiSubsidyXp(std::int64_t subsidyMinor)
{
    if (subsidyMinor < 0)
        throw std::invalid_argument("AI subsidy may not be negative");
    return (subsidyMinor / kMinorPerDc) * 3;
}

}  // namespace dcms::domain
