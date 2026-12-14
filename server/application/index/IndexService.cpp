#include "application/index/IndexService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>

#include "domain/common/Serialization.h"
#include "domain/index/PriceIndex.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

constexpr int kMaximumBasketItems = 24;
constexpr int kRecommendedBasketItems = 8;
constexpr int kObservationListLimit = 100;
constexpr int kDefaultWindowDays = 30;

const char* kIndexDisclaimer =
    "Indicative purchasing-power index derived from settled DevCoin trades. "
    "It is not an exchange rate, a redemption promise, or a settlement price.";

std::string formatFixed(long double value, int places)
{
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*Lf", places, value);
    return std::string(buffer);
}

double roundTo(double value, int places)
{
    const double factor = std::pow(10.0, places);
    return std::round(value * factor) / factor;
}

double medianOf(std::vector<double> values)
{
    if (values.empty())
        return 0.0;
    std::sort(values.begin(), values.end());
    const std::size_t middle = values.size() / 2;
    if (values.size() % 2 == 1)
        return values[middle];
    return (values[middle - 1] + values[middle]) / 2.0;
}

Json::Value parseJsonObject(const std::string& text)
{
    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    Json::Value value;
    std::string errors;
    std::istringstream stream(text);
    if (!Json::parseFromStream(builder, stream, &value, &errors) ||
        !value.isObject())
        return Json::Value(Json::objectValue);
    return value;
}

Json::Value optionalText(const drogon::orm::Row& row, const char* column)
{
    if (row[column].isNull())
        return Json::Value::null;
    return Json::Value(row[column].as<std::string>());
}

Json::Value optionalInt(const drogon::orm::Row& row, const char* column)
{
    if (row[column].isNull())
        return Json::Value::null;
    return Json::Value(static_cast<Json::Int64>(row[column].as<std::int64_t>()));
}

Json::Value snapshotRow(const drogon::orm::Row& row)
{
    Json::Value snapshot;
    snapshot["id"] = row["id"].as<std::string>();
    snapshot["computed_at"] = row["computed_at"].as<std::string>();
    snapshot["observation_count"] = static_cast<Json::Int64>(
        row["observation_count"].as<std::int64_t>());
    snapshot["category_count"] = static_cast<Json::Int64>(
        row["category_count"].as<std::int64_t>());
    snapshot["member_count"] = static_cast<Json::Int64>(
        row["member_count"].as<std::int64_t>());
    snapshot["stale"] = row["stale"].as<bool>();
    snapshot["dcpi_usd_cents_per_dc"] =
        optionalText(row, "dcpi_usd_cents_per_dc");
    snapshot["fisher_index_bps"] = optionalInt(row, "fisher_index_bps");
    snapshot["vwap_minor"] = optionalText(row, "vwap_minor");
    snapshot["twap_minor"] = optionalText(row, "twap_minor");
    snapshot["indicative"] = true;
    return snapshot;
}

Json::Value makeSnapshotJson(const std::string& id,
                             const std::string& computedAt,
                             int observationCount,
                             int categoryCount,
                             int memberCount,
                             bool stale,
                             const Json::Value& dcpi,
                             const Json::Value& fisher,
                             const Json::Value& vwap,
                             const Json::Value& twap,
                             const Json::Value& details)
{
    Json::Value snapshot;
    snapshot["id"] = id;
    snapshot["computed_at"] = computedAt;
    snapshot["observation_count"] = observationCount;
    snapshot["category_count"] = categoryCount;
    snapshot["member_count"] = memberCount;
    snapshot["stale"] = stale;
    snapshot["dcpi_usd_cents_per_dc"] = dcpi;
    snapshot["fisher_index_bps"] = fisher;
    snapshot["vwap_minor"] = vwap;
    snapshot["twap_minor"] = twap;
    snapshot["details"] = details;
    snapshot["indicative"] = true;
    snapshot["disclaimer"] = kIndexDisclaimer;
    return snapshot;
}

struct BasketItem
{
    std::string marketId;
    std::string marketTitle;
    std::string category;
    int weightBps{0};
    std::int64_t referenceUsdCents{0};
};

struct Basket
{
    std::string id;
    std::string name;
    int version{0};
    std::string effectiveFrom;
    bool active{false};
    std::vector<BasketItem> items;
};

Json::Value basketJson(const Basket& basket)
{
    Json::Value value;
    value["id"] = basket.id;
    value["version"] = basket.version;
    value["name"] = basket.name;
    value["effective_from"] = basket.effectiveFrom;
    value["active"] = basket.active;
    value["below_recommended_size"] =
        static_cast<int>(basket.items.size()) < kRecommendedBasketItems;

    Json::Value items(Json::arrayValue);
    for (const auto& item : basket.items)
    {
        Json::Value entry;
        entry["market_id"] = item.marketId;
        entry["market_title"] = item.marketTitle;
        entry["category"] = item.category;
        entry["weight_bps"] = item.weightBps;
        entry["reference_usd_cents"] =
            static_cast<Json::Int64>(item.referenceUsdCents);
        items.append(entry);
    }
    value["items"] = items;
    return value;
}

std::optional<Basket> loadActiveBasket(const std::string& organizationId)
{
    const auto client = infrastructure::Database::client();
    auto rows = client.execSqlSync(
        "SELECT id::text AS id, version, name, active, " +
            web::sqlUtc("effective_from") +
            " AS effective_from FROM index_baskets "
            "WHERE organization_id = $1 AND active "
            "ORDER BY version DESC LIMIT 1",
        organizationId);
    if (rows.empty())
        return std::nullopt;

    Basket basket;
    basket.id = rows[0]["id"].as<std::string>();
    basket.version = rows[0]["version"].as<int>();
    basket.name = rows[0]["name"].as<std::string>();
    basket.active = rows[0]["active"].as<bool>();
    basket.effectiveFrom = rows[0]["effective_from"].as<std::string>();

    auto itemRows = client.execSqlSync(
        "SELECT i.market_id::text AS market_id, m.title AS market_title, "
        "       m.category, i.weight_bps, i.reference_usd_cents "
        "FROM index_basket_items i JOIN markets m ON m.id = i.market_id "
        "WHERE i.basket_id = $1 ORDER BY m.category, m.title",
        basket.id);
    for (const auto& row : itemRows)
    {
        BasketItem item;
        item.marketId = row["market_id"].as<std::string>();
        item.marketTitle = row["market_title"].as<std::string>();
        item.category = row["category"].as<std::string>();
        item.weightBps = row["weight_bps"].as<int>();
        item.referenceUsdCents = row["reference_usd_cents"].as<std::int64_t>();
        basket.items.push_back(item);
    }
    return basket;
}

int windowDaysFor(const std::string& organizationId)
{
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT index_window_days FROM organization_settings "
        "WHERE organization_id = $1",
        organizationId);
    if (rows.empty())
        return kDefaultWindowDays;
    return rows[0]["index_window_days"].as<int>();
}

struct CandidateObservation
{
    std::string tradeId;
    std::string marketId;
    std::string buyerId;
    std::string sellerId;
    std::string category;
    std::int64_t priceMinor{0};
    std::int64_t quantity{0};
    std::int64_t usdValueCents{0};
    int weightBps{0};
    double epoch{0.0};
    double ratio{0.0};
    bool included{true};
    std::string exclusionReason;
};

struct CategoryAggregate
{
    int weightBps{0};
    std::int64_t volumeQuantity{0};
    long double ratioVolume{0.0L};
    int tradeCount{0};
};

void markMadOutliers(std::vector<CandidateObservation>& observations)
{
    std::vector<double> ratios;
    ratios.reserve(observations.size());
    for (const auto& observation : observations)
        ratios.push_back(observation.ratio);

    const double medianRatio = medianOf(ratios);
    std::vector<double> deviations;
    deviations.reserve(ratios.size());
    for (double ratio : ratios)
        deviations.push_back(std::abs(ratio - medianRatio));

    const double mad = medianOf(deviations);
    if (mad <= 0.0)
        return;

    const double threshold = 3.0 * 1.4826 * mad;
    for (auto& observation : observations)
    {
        if (std::abs(observation.ratio - medianRatio) > threshold)
        {
            observation.included = false;
            observation.exclusionReason = "OUTLIER_MAD";
        }
    }
}

double categoryIndexMedian(
    const std::vector<BasketItem>& basketItems,
    const std::vector<const CandidateObservation*>& observations,
    Json::Value& categoryDetails)
{
    std::map<std::string, CategoryAggregate> aggregates;
    for (const auto& item : basketItems)
        aggregates[item.category].weightBps += item.weightBps;
    for (const auto* observation : observations)
    {
        auto& aggregate = aggregates[observation->category];
        aggregate.volumeQuantity += observation->quantity;
        aggregate.ratioVolume +=
            static_cast<long double>(observation->ratio) *
            static_cast<long double>(observation->quantity);
        ++aggregate.tradeCount;
    }

    std::vector<domain::WeightedObservation> weighted;
    for (const auto& entry : aggregates)
    {
        if (entry.second.tradeCount == 0 || entry.second.volumeQuantity <= 0)
            continue;
        const double ratio = roundTo(
            static_cast<double>(entry.second.ratioVolume /
                                static_cast<long double>(
                                    entry.second.volumeQuantity)),
            8);
        weighted.push_back(
            {ratio, static_cast<double>(entry.second.weightBps)});

        Json::Value category;
        category["category"] = entry.first;
        category["ratio"] = formatFixed(ratio, 8);
        category["weight_bps"] = entry.second.weightBps;
        category["trade_count"] = entry.second.tradeCount;
        category["volume_quantity"] =
            static_cast<Json::Int64>(entry.second.volumeQuantity);
        categoryDetails.append(category);
    }
    return domain::weightedMedian(weighted);
}

double vwapOf(const std::vector<const CandidateObservation*>& observations)
{
    long double priceQuantity = 0.0L;
    long double quantity = 0.0L;
    for (const auto* observation : observations)
    {
        priceQuantity +=
            static_cast<long double>(observation->priceMinor) *
            static_cast<long double>(observation->quantity);
        quantity += static_cast<long double>(observation->quantity);
    }
    if (quantity <= 0.0L)
        return 0.0;
    return static_cast<double>(priceQuantity / quantity);
}

double twapOf(const std::vector<const CandidateObservation*>& observations,
              double nowEpoch)
{
    if (observations.empty())
        return 0.0;
    if (observations.size() == 1)
        return static_cast<double>(observations[0]->priceMinor);

    long double timeWeighted = 0.0L;
    long double durationTotal = 0.0L;
    for (std::size_t index = 0; index < observations.size(); ++index)
    {
        const double nextTime = index + 1 < observations.size()
            ? observations[index + 1]->epoch
            : nowEpoch;
        double duration = nextTime - observations[index]->epoch;
        if (duration < 0.0)
            duration = 0.0;
        timeWeighted +=
            static_cast<long double>(observations[index]->priceMinor) *
            static_cast<long double>(duration);
        durationTotal += static_cast<long double>(duration);
    }
    if (durationTotal > 0.0L)
        return static_cast<double>(timeWeighted / durationTotal);

    long double priceTotal = 0.0L;
    for (const auto* observation : observations)
        priceTotal += static_cast<long double>(observation->priceMinor);
    return static_cast<double>(
        priceTotal / static_cast<long double>(observations.size()));
}

std::map<std::string, double> marketVwapsOf(
    const std::vector<const CandidateObservation*>& observations)
{
    struct MarketPrice
    {
        long double value{0.0L};
        long double quantity{0.0L};
    };
    std::map<std::string, MarketPrice> prices;
    for (const auto* observation : observations)
    {
        auto& price = prices[observation->marketId];
        price.value +=
            static_cast<long double>(observation->priceMinor) *
            static_cast<long double>(observation->quantity);
        price.quantity +=
            static_cast<long double>(observation->quantity);
    }

    std::map<std::string, double> result;
    for (const auto& entry : prices)
    {
        result[entry.first] = roundTo(
            static_cast<double>(entry.second.value / entry.second.quantity),
            4);
    }
    return result;
}

}  // namespace

PublicOrganization resolvePublicOrganization()
{
    const auto client = infrastructure::Database::client();
    const char* configured = std::getenv("DCMS_PUBLIC_ORG_SLUG");
    if (configured != nullptr && *configured != '\0')
    {
        auto rows = client.execSqlSync(
            "SELECT id::text AS id, slug, name, deployment_profile "
            "FROM organizations WHERE slug = $1",
            std::string(configured));
        if (rows.empty())
            throw web::ApiError(
                404,
                "PUBLIC_ORGANIZATION_NOT_FOUND",
                "The organisation configured by DCMS_PUBLIC_ORG_SLUG does not "
                "exist");
        PublicOrganization organization;
        organization.id = rows[0]["id"].as<std::string>();
        organization.slug = rows[0]["slug"].as<std::string>();
        organization.name = rows[0]["name"].as<std::string>();
        organization.deploymentProfile =
            rows[0]["deployment_profile"].as<std::string>();
        return organization;
    }

    auto rows = client.execSqlSync(
        "SELECT id::text AS id, slug, name, deployment_profile "
        "FROM organizations ORDER BY created_at ASC LIMIT 2");
    if (rows.size() != 1)
        throw web::ApiError(
            404,
            "PUBLIC_ORGANIZATION_UNAVAILABLE",
            "Public statistics are unavailable: set DCMS_PUBLIC_ORG_SLUG or "
            "run a single-organisation deployment");
    PublicOrganization organization;
    organization.id = rows[0]["id"].as<std::string>();
    organization.slug = rows[0]["slug"].as<std::string>();
    organization.name = rows[0]["name"].as<std::string>();
    organization.deploymentProfile =
        rows[0]["deployment_profile"].as<std::string>();
    return organization;
}

Json::Value currentIndex(const PublicOrganization& organization)
{
    Json::Value response;
    response["snapshot"] = Json::Value::null;
    response["basket"] = Json::Value::null;
    response["observations"] = Json::Value(Json::arrayValue);
    response["reason"] =
        "No active index basket is configured for this organisation.";
    response["indicative"] = true;
    response["disclaimer"] = kIndexDisclaimer;

    const auto basket = loadActiveBasket(organization.id);
    if (!basket)
        return response;

    response["basket"] = basketJson(*basket);
    response["reason"] = "No index snapshot has been computed for the active basket.";

    const auto client = infrastructure::Database::client();
    const int windowDays = windowDaysFor(organization.id);

    auto snapshotRows = client.execSqlSync(
        "SELECT id::text AS id, " + web::sqlUtc("computed_at") +
            " AS computed_at, observation_count, category_count, member_count, "
            "       stale, dcpi_usd_cents_per_dc::text AS dcpi_usd_cents_per_dc, "
            "       fisher_index_bps, vwap_minor::text AS vwap_minor, "
            "       twap_minor::text AS twap_minor, details::text AS details "
            "FROM index_snapshots WHERE organization_id = $1 AND basket_id = $2 "
            "ORDER BY computed_at DESC LIMIT 1",
        organization.id,
        basket->id);
    if (!snapshotRows.empty())
    {
        const auto& row = snapshotRows[0];
        Json::Value snapshot = snapshotRow(row);
        const Json::Value details =
            parseJsonObject(row["details"].as<std::string>());
        if (row["stale"].as<bool>() && details.isMember("reason"))
            snapshot["stale_reason"] = details["reason"];
        snapshot["details"] = details;
        response["snapshot"] = snapshot;
        response["reason"] = Json::Value::null;
    }

    Json::Value summary;
    summary["window_days"] = windowDays;
    summary["included"] = Json::Int64{0};
    summary["excluded"] = Json::Int64{0};
    Json::Value reasons(Json::objectValue);

    auto countRows = client.execSqlSync(
        "SELECT SUM(CASE WHEN included THEN 1 ELSE 0 END) AS included_count, "
        "       SUM(CASE WHEN NOT included THEN 1 ELSE 0 END) AS excluded_count "
        "FROM index_observations WHERE organization_id = $1 "
        "AND basket_id = $2 "
        "AND observed_at >= now() - make_interval(days => $3::int)",
        organization.id,
        basket->id,
        windowDays);
    if (!countRows.empty())
    {
        summary["included"] = static_cast<Json::Int64>(
            countRows[0]["included_count"].as<std::int64_t>());
        summary["excluded"] = static_cast<Json::Int64>(
            countRows[0]["excluded_count"].as<std::int64_t>());
    }

    auto reasonRows = client.execSqlSync(
        "SELECT exclusion_reason, COUNT(*) AS count FROM index_observations "
        "WHERE organization_id = $1 AND basket_id = $2 "
        "AND observed_at >= now() - make_interval(days => $3::int) "
        "AND NOT included GROUP BY exclusion_reason",
        organization.id,
        basket->id,
        windowDays);
    for (const auto& row : reasonRows)
        reasons[row["exclusion_reason"].as<std::string>()] =
            static_cast<Json::Int64>(row["count"].as<std::int64_t>());
    summary["exclusion_reasons"] = reasons;
    response["observation_summary"] = summary;

    Json::Value observations(Json::arrayValue);
    auto observationRows = client.execSqlSync(
        "SELECT t.market_id::text AS market_id, "
        "       m.title AS market_title, m.category, o.usd_value_cents, "
        "       o.dc_price_minor, o.ratio::text AS ratio, o.weight_bps, "
        "       o.included, o.exclusion_reason, " +
            web::sqlUtc("o.observed_at") +
            " AS observed_at "
            "FROM index_observations o "
            "JOIN trades t ON t.id = o.trade_id "
            "JOIN index_basket_items i ON i.market_id = t.market_id "
            "AND i.basket_id = o.basket_id "
            "JOIN markets m ON m.id = i.market_id "
            "WHERE o.organization_id = $1 AND o.basket_id = $2 "
            "AND o.observed_at >= now() - make_interval(days => $3::int) "
            "ORDER BY o.observed_at DESC LIMIT $4::int",
        organization.id,
        basket->id,
        windowDays,
        kObservationListLimit);
    for (const auto& row : observationRows)
    {
        Json::Value observation;
        observation["market_id"] = row["market_id"].as<std::string>();
        observation["market_title"] = row["market_title"].as<std::string>();
        observation["category"] = row["category"].as<std::string>();
        observation["usd_value_cents"] = static_cast<Json::Int64>(
            row["usd_value_cents"].as<std::int64_t>());
        observation["dc_price_minor"] = static_cast<Json::Int64>(
            row["dc_price_minor"].as<std::int64_t>());
        observation["ratio"] = row["ratio"].as<std::string>();
        observation["weight_bps"] = row["weight_bps"].as<int>();
        observation["included"] = row["included"].as<bool>();
        observation["exclusion_reason"] =
            row["exclusion_reason"].as<std::string>();
        observation["observed_at"] = row["observed_at"].as<std::string>();
        observations.append(observation);
    }
    response["observations"] = observations;
    return response;
}

Json::Value indexHistory(const std::string& organizationId, int limit)
{
    const int boundedLimit = limit < 1 ? 30 : (limit > 200 ? 200 : limit);
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT s.id::text AS id, b.version AS basket_version, " +
            web::sqlUtc("s.computed_at") +
            " AS computed_at, s.observation_count, s.category_count, "
            "       s.member_count, s.stale, "
            "       s.dcpi_usd_cents_per_dc::text AS dcpi_usd_cents_per_dc, "
            "       s.fisher_index_bps, s.vwap_minor::text AS vwap_minor, "
            "       s.twap_minor::text AS twap_minor "
            "FROM index_snapshots s "
            "JOIN index_baskets b ON b.id = s.basket_id "
            "WHERE s.organization_id = $1 "
            "ORDER BY s.computed_at DESC LIMIT $2::int",
        organizationId,
        boundedLimit);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value snapshot = snapshotRow(row);
        snapshot["basket_version"] = row["basket_version"].as<int>();
        items.append(snapshot);
    }

    Json::Value response;
    response["items"] = items;
    response["limit"] = boundedLimit;
    response["indicative"] = true;
    response["disclaimer"] = kIndexDisclaimer;
    return response;
}

Json::Value listBaskets(const std::string& organizationId)
{
    const auto client = infrastructure::Database::client();
    auto rows = client.execSqlSync(
        "SELECT id::text AS id, version, name, active, " +
            web::sqlUtc("effective_from") +
            " AS effective_from FROM index_baskets "
            "WHERE organization_id = $1 ORDER BY version DESC",
        organizationId);

    std::map<std::string, Json::Value> itemsByBasket;
    auto itemRows = client.execSqlSync(
        "SELECT b.id::text AS basket_id, i.market_id::text AS market_id, "
        "       m.title AS market_title, m.category, i.weight_bps, "
        "       i.reference_usd_cents "
        "FROM index_baskets b "
        "JOIN index_basket_items i ON i.basket_id = b.id "
        "JOIN markets m ON m.id = i.market_id "
        "WHERE b.organization_id = $1 ORDER BY b.version DESC, m.title",
        organizationId);
    for (const auto& row : itemRows)
    {
        const std::string basketId = row["basket_id"].as<std::string>();
        auto position = itemsByBasket.find(basketId);
        if (position == itemsByBasket.end())
        {
            itemsByBasket[basketId] = Json::Value(Json::arrayValue);
            position = itemsByBasket.find(basketId);
        }
        Json::Value item;
        item["market_id"] = row["market_id"].as<std::string>();
        item["market_title"] = row["market_title"].as<std::string>();
        item["category"] = row["category"].as<std::string>();
        item["weight_bps"] = row["weight_bps"].as<int>();
        item["reference_usd_cents"] = static_cast<Json::Int64>(
            row["reference_usd_cents"].as<std::int64_t>());
        position->second.append(item);
    }

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Basket basket;
        basket.id = row["id"].as<std::string>();
        basket.version = row["version"].as<int>();
        basket.name = row["name"].as<std::string>();
        basket.active = row["active"].as<bool>();
        basket.effectiveFrom = row["effective_from"].as<std::string>();
        Json::Value value = basketJson(basket);
        auto position = itemsByBasket.find(basket.id);
        value["items"] = position == itemsByBasket.end()
            ? Json::Value(Json::arrayValue)
            : position->second;
        value["item_count"] = static_cast<int>(value["items"].size());
        value["below_recommended_size"] =
            value["item_count"].asInt() < kRecommendedBasketItems;
        items.append(value);
    }

    Json::Value response;
    response["items"] = items;
    return response;
}

Json::Value createBasket(const std::string& organizationId,
                         const std::string& actorMemberId,
                         const std::string& name,
                         const std::vector<BasketItemInput>& items)
{
    if (items.empty())
        throw web::ApiError(422, "INVALID_BASKET",
                            "A basket needs at least one market");
    if (items.size() > static_cast<std::size_t>(kMaximumBasketItems))
        throw web::ApiError(422, "BASKET_TOO_LARGE",
                            "A basket may contain at most " +
                                std::to_string(kMaximumBasketItems) +
                                " markets");
    if (name.empty())
        throw web::ApiError(400, "INVALID_FIELD", "name is required");

    std::set<std::string> seenMarkets;
    std::int64_t weightSum = 0;
    for (const auto& item : items)
    {
        if (item.marketId.empty())
            throw web::ApiError(400, "INVALID_FIELD",
                                "market_id is required");
        if (!seenMarkets.insert(item.marketId).second)
            throw web::ApiError(422, "DUPLICATE_MARKET",
                                "A market may appear only once in a basket");
        if (item.weightBps <= 0 || item.weightBps > 10000)
            throw web::ApiError(400, "INVALID_FIELD",
                                "weight_bps must be between 1 and 10000");
        weightSum += item.weightBps;
    }
    if (weightSum != 10000)
        throw web::ApiError(422, "INVALID_WEIGHTS",
                            "Basket weights must sum to exactly 10000 bps");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto organization = transaction.execSqlSync(
                "SELECT id FROM organizations WHERE id = $1 FOR UPDATE",
                organizationId);
            if (organization.empty())
                throw std::runtime_error("organisation not found");

            auto versionRows = transaction.execSqlSync(
                "SELECT COALESCE(MAX(version), 0) + 1 AS version "
                "FROM index_baskets WHERE organization_id = $1",
                organizationId);
            const int version = versionRows[0]["version"].as<int>();

            std::vector<BasketItem> resolved;
            resolved.reserve(items.size());
            for (const auto& item : items)
            {
                auto markets = transaction.execSqlSync(
                    "SELECT title, category, reference_usd_cents, active "
                    "FROM markets WHERE id = $1 AND organization_id = $2",
                    item.marketId,
                    organizationId);
                if (markets.empty())
                    throw web::ApiError(
                        422,
                        "MARKET_NOT_FOUND",
                        "A basket market does not exist in this organisation",
                        Json::Value(item.marketId));
                if (!markets[0]["active"].as<bool>())
                    throw web::ApiError(
                        422,
                        "MARKET_INACTIVE",
                        "A basket market is not active",
                        Json::Value(item.marketId));
                const auto reference =
                    markets[0]["reference_usd_cents"].as<std::int64_t>();
                if (reference <= 0)
                    throw web::ApiError(
                        422,
                        "MARKET_WITHOUT_REFERENCE",
                        "A basket market has no USD reference value",
                        Json::Value(item.marketId));

                BasketItem basketItem;
                basketItem.marketId = item.marketId;
                basketItem.marketTitle =
                    markets[0]["title"].as<std::string>();
                basketItem.category =
                    markets[0]["category"].as<std::string>();
                basketItem.weightBps = static_cast<int>(item.weightBps);
                basketItem.referenceUsdCents = reference;
                resolved.push_back(basketItem);
            }

            transaction.execSqlSync(
                "UPDATE index_baskets SET active = false "
                "WHERE organization_id = $1 AND active",
                organizationId);

            auto inserted = transaction.execSqlSync(
                "INSERT INTO index_baskets "
                "(organization_id, version, name, active, created_by) "
                "VALUES ($1, $2, $3, true, $4) "
                "RETURNING id::text AS id, " +
                    web::sqlUtc("effective_from") + " AS effective_from",
                organizationId,
                version,
                name,
                actorMemberId);
            if (inserted.empty())
                throw std::runtime_error("basket insert failed");

            Basket basket;
            basket.id = inserted[0]["id"].as<std::string>();
            basket.name = name;
            basket.version = version;
            basket.active = true;
            basket.effectiveFrom =
                inserted[0]["effective_from"].as<std::string>();
            basket.items = resolved;

            for (const auto& item : resolved)
            {
                transaction.execSqlSync(
                    "INSERT INTO index_basket_items "
                    "(basket_id, market_id, weight_bps, reference_usd_cents) "
                    "VALUES ($1, $2, $3, $4)",
                    basket.id,
                    item.marketId,
                    item.weightBps,
                    item.referenceUsdCents);
            }

            Json::Value payload;
            payload["version"] = version;
            payload["name"] = name;
            payload["item_count"] = static_cast<int>(resolved.size());
            payload["weight_sum_bps"] = 10000;
            payload["below_recommended_size"] =
                static_cast<int>(resolved.size()) < kRecommendedBasketItems;
            infrastructure::appendAuditEvent(transaction,
                                             organizationId,
                                             actorMemberId,
                                             "INDEX_BASKET_CREATED",
                                             "index_basket",
                                             basket.id,
                                             payload);
            return basketJson(basket);
        });
}

Json::Value computeSnapshot(const std::string& organizationId,
                            const std::string& actorMemberId)
{
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto basketRows = transaction.execSqlSync(
                "SELECT id::text AS id, version, name FROM index_baskets "
                "WHERE organization_id = $1 AND active "
                "ORDER BY version DESC LIMIT 1 FOR UPDATE",
                organizationId);
            if (basketRows.empty())
                throw web::ApiError(422, "NO_ACTIVE_BASKET",
                                    "No active index basket is configured");
            const std::string basketId =
                basketRows[0]["id"].as<std::string>();

            auto settingsRows = transaction.execSqlSync(
                "SELECT index_window_days, index_min_trades, "
                "       index_min_categories, index_min_members "
                "FROM organization_settings WHERE organization_id = $1",
                organizationId);
            int windowDays = kDefaultWindowDays;
            int minTrades = 5;
            int minCategories = 3;
            int minMembers = 3;
            if (!settingsRows.empty())
            {
                windowDays =
                    settingsRows[0]["index_window_days"].as<int>();
                minTrades = settingsRows[0]["index_min_trades"].as<int>();
                minCategories =
                    settingsRows[0]["index_min_categories"].as<int>();
                minMembers = settingsRows[0]["index_min_members"].as<int>();
            }

            auto itemRows = transaction.execSqlSync(
                "SELECT i.market_id::text AS market_id, m.title AS market_title, "
                "       m.category, i.weight_bps, i.reference_usd_cents "
                "FROM index_basket_items i "
                "JOIN markets m ON m.id = i.market_id "
                "WHERE i.basket_id = $1",
                basketId);
            if (itemRows.empty())
                throw web::ApiError(422, "EMPTY_BASKET",
                                    "The active index basket has no items");

            std::vector<BasketItem> basketItems;
            std::map<std::string, int> marketWeights;
            for (const auto& row : itemRows)
            {
                BasketItem item;
                item.marketId = row["market_id"].as<std::string>();
                item.marketTitle = row["market_title"].as<std::string>();
                item.category = row["category"].as<std::string>();
                item.weightBps = row["weight_bps"].as<int>();
                item.referenceUsdCents =
                    row["reference_usd_cents"].as<std::int64_t>();
                if (item.referenceUsdCents <= 0)
                    throw web::ApiError(
                        422,
                        "BASKET_WITHOUT_REFERENCE",
                        "An active basket market has no positive USD reference "
                        "value; create a corrected basket before computing the "
                        "index");
                basketItems.push_back(item);
                marketWeights[item.marketId] = item.weightBps;
            }

            auto nowRows = transaction.execSqlSync(
                "SELECT extract(epoch FROM now())::double precision AS epoch");
            const double nowEpoch =
                nowRows[0]["epoch"].as<double>();

            auto tradeRows = transaction.execSqlSync(
                "SELECT t.id::text AS trade_id, t.market_id::text AS market_id, "
                "       t.buyer_id::text AS buyer_id, "
                "       t.seller_id::text AS seller_id, t.price, t.quantity, "
                "       i.reference_usd_cents, i.weight_bps, "
                "       m.title AS market_title, m.category, "
                "       extract(epoch FROM t.created_at)::double precision "
                "         AS traded_epoch "
                "FROM trades t "
                "JOIN index_basket_items i ON i.basket_id = $2 "
                "AND i.market_id = t.market_id "
                "JOIN markets m ON m.id = t.market_id "
                "WHERE t.organization_id = $1 AND t.price > 0 "
                "AND t.quantity > 0 "
                "AND t.created_at >= now() - make_interval(days => $3::int) "
                "ORDER BY t.created_at ASC",
                organizationId,
                basketId,
                windowDays);

            std::vector<CandidateObservation> observations;
            observations.reserve(tradeRows.size());
            for (const auto& row : tradeRows)
            {
                CandidateObservation observation;
                observation.tradeId = row["trade_id"].as<std::string>();
                observation.marketId = row["market_id"].as<std::string>();
                observation.buyerId = row["buyer_id"].as<std::string>();
                observation.sellerId = row["seller_id"].as<std::string>();
                observation.category = row["category"].as<std::string>();
                observation.priceMinor = row["price"].as<std::int64_t>();
                observation.quantity = row["quantity"].as<std::int64_t>();
                observation.usdValueCents =
                    row["reference_usd_cents"].as<std::int64_t>();
                observation.weightBps = row["weight_bps"].as<int>();
                observation.epoch = row["traded_epoch"].as<double>();
                observation.ratio = roundTo(
                    static_cast<double>(observation.usdValueCents) /
                        static_cast<double>(observation.priceMinor),
                    8);
                observations.push_back(observation);
            }

            // A dominance filter (>60% of trades by one member) is not applied
            // in the pilot; only MAD outliers are excluded.
            markMadOutliers(observations);

            int includedCount = 0;
            bool usdEvidencePresent = false;
            std::set<std::string> categories;
            std::set<std::string> members;
            std::map<std::string, int> excludedByReason;
            std::vector<const CandidateObservation*> includedObservations;

            for (auto& observation : observations)
            {
                transaction.execSqlSync(
                    "INSERT INTO index_observations "
                    "(organization_id, basket_id, trade_id, usd_value_cents, "
                    " dc_price_minor, ratio, weight_bps, included, "
                    " exclusion_reason, observed_at) "
                    "VALUES ($1, $2, $3, $4, $5, $6::numeric, $7, $8, $9, "
                    "        to_timestamp($10::double precision)) "
                    "ON CONFLICT (basket_id, trade_id) DO UPDATE SET "
                    "usd_value_cents = EXCLUDED.usd_value_cents, "
                    "dc_price_minor = EXCLUDED.dc_price_minor, "
                    "ratio = EXCLUDED.ratio, "
                    "weight_bps = EXCLUDED.weight_bps, "
                    "included = EXCLUDED.included, "
                    "exclusion_reason = EXCLUDED.exclusion_reason, "
                    "observed_at = EXCLUDED.observed_at",
                    organizationId,
                    basketId,
                    observation.tradeId,
                    observation.usdValueCents,
                    observation.priceMinor,
                    formatFixed(observation.ratio, 8),
                    observation.weightBps,
                    observation.included,
                    observation.exclusionReason,
                    observation.epoch);

                if (observation.included)
                {
                    ++includedCount;
                    categories.insert(observation.category);
                    members.insert(observation.buyerId);
                    members.insert(observation.sellerId);
                    if (observation.usdValueCents > 0)
                        usdEvidencePresent = true;
                    includedObservations.push_back(&observation);
                }
                else
                {
                    ++excludedByReason[observation.exclusionReason];
                }
            }

            const int categoryCount = static_cast<int>(categories.size());
            const int memberCount = static_cast<int>(members.size());

            Json::Value requirements;
            requirements["min_trades"] = minTrades;
            requirements["actual_trades"] = includedCount;
            requirements["min_categories"] = minCategories;
            requirements["actual_categories"] = categoryCount;
            requirements["min_members"] = minMembers;
            requirements["actual_members"] = memberCount;
            requirements["usd_evidence_present"] = usdEvidencePresent;

            const bool sufficient =
                includedCount >= minTrades &&
                categoryCount >= minCategories && memberCount >= minMembers &&
                usdEvidencePresent;

            auto previousVerified = transaction.execSqlSync(
                "SELECT id::text AS id, "
                "       dcpi_usd_cents_per_dc::text AS dcpi_usd_cents_per_dc, "
                "       fisher_index_bps, vwap_minor::text AS vwap_minor, "
                "       twap_minor::text AS twap_minor, details::text AS details "
                "FROM index_snapshots WHERE organization_id = $1 "
                "AND basket_id = $2 AND stale = false "
                "ORDER BY computed_at DESC LIMIT 1",
                organizationId,
                basketId);

            if (!sufficient)
            {
                Json::Value details;
                details["reason"] = "INSUFFICIENT_OBSERVATIONS";
                details["window_days"] = windowDays;
                details["requirements"] = requirements;
                Json::Value excludedReasons(Json::objectValue);
                for (const auto& entry : excludedByReason)
                    excludedReasons[entry.first] = entry.second;
                details["excluded_by_reason"] = excludedReasons;

                Json::Value dcpi = Json::Value::null;
                Json::Value fisher = Json::Value::null;
                Json::Value vwap = Json::Value::null;
                Json::Value twap = Json::Value::null;

                drogon::orm::Result inserted(nullptr);
                if (!previousVerified.empty())
                {
                    const auto& previous = previousVerified[0];
                    dcpi = optionalText(previous, "dcpi_usd_cents_per_dc");
                    fisher = optionalInt(previous, "fisher_index_bps");
                    vwap = optionalText(previous, "vwap_minor");
                    twap = optionalText(previous, "twap_minor");
                    const Json::Value previousDetails = parseJsonObject(
                        previous["details"].as<std::string>());
                    if (previousDetails.isMember("market_vwaps"))
                        details["market_vwaps"] =
                            previousDetails["market_vwaps"];
                    details["previous_snapshot_id"] =
                        previous["id"].as<std::string>();
                    details["previous_values_reused"] = true;
                }
                else
                {
                    details["previous_values_reused"] = false;
                }

                const std::string dcpiParam =
                    dcpi.isNull() ? std::string() : dcpi.asString();
                const int fisherValue =
                    fisher.isNull() ? 0 : static_cast<int>(fisher.asInt64());
                const std::string vwapParam =
                    vwap.isNull() ? std::string() : vwap.asString();
                const std::string twapParam =
                    twap.isNull() ? std::string() : twap.asString();

                inserted = transaction.execSqlSync(
                    "INSERT INTO index_snapshots "
                    "(organization_id, basket_id, observation_count, "
                    " category_count, member_count, stale, "
                    " dcpi_usd_cents_per_dc, fisher_index_bps, vwap_minor, "
                    " twap_minor, details) "
                    "VALUES ($1, $2, $3, $4, $5, true, "
                    "        NULLIF($6, '')::numeric, NULLIF($7, 0), "
                    "        NULLIF($8, '')::numeric, NULLIF($9, '')::numeric, "
                    "        $10::jsonb) "
                    "RETURNING id::text AS id, " +
                        web::sqlUtc("computed_at") + " AS computed_at",
                    organizationId,
                    basketId,
                    includedCount,
                    categoryCount,
                    memberCount,
                    dcpiParam,
                    fisherValue,
                    vwapParam,
                    twapParam,
                    canonicalJson(details));
                if (inserted.empty())
                    throw std::runtime_error("snapshot insert failed");

                Json::Value payload;
                payload["basket_id"] = basketId;
                payload["observation_count"] = includedCount;
                payload["category_count"] = categoryCount;
                payload["member_count"] = memberCount;
                payload["reason"] = "INSUFFICIENT_OBSERVATIONS";
                payload["previous_values_reused"] =
                    !previousVerified.empty();
                payload["requirements"] = requirements;
                infrastructure::appendAuditEvent(transaction,
                                                 organizationId,
                                                 actorMemberId,
                                                 "INDEX_SNAPSHOT_STALE",
                                                 "index_snapshot",
                                                 inserted[0]["id"].as<std::string>(),
                                                 payload);

                return makeSnapshotJson(
                    inserted[0]["id"].as<std::string>(),
                    inserted[0]["computed_at"].as<std::string>(),
                    includedCount,
                    categoryCount,
                    memberCount,
                    true,
                    dcpi,
                    fisher,
                    vwap,
                    twap,
                    details);
            }

            Json::Value categoryDetails(Json::arrayValue);
            const double categoryMedian = categoryIndexMedian(
                basketItems, includedObservations, categoryDetails);
            const double dcpiValue = roundTo(categoryMedian * 100.0, 8);
            const double vwapValue = vwapOf(includedObservations);
            const double twapValue = twapOf(includedObservations, nowEpoch);
            const std::map<std::string, double> marketPrices =
                marketVwapsOf(includedObservations);

            auto previousSnapshot = transaction.execSqlSync(
                "SELECT id::text AS id, details::text AS details "
                "FROM index_snapshots WHERE organization_id = $1 "
                "AND basket_id = $2 ORDER BY computed_at DESC LIMIT 1",
                organizationId,
                basketId);

            Json::Value fisher = Json::Value::null;
            if (!previousSnapshot.empty())
            {
                const Json::Value previousDetails = parseJsonObject(
                    previousSnapshot[0]["details"].as<std::string>());
                const Json::Value& basePrices =
                    previousDetails["market_vwaps"];
                if (basePrices.isObject() && !marketPrices.empty())
                {
                    domain::FisherIndexInput input;
                    bool complete = true;
                    for (const auto& entry : marketPrices)
                    {
                        if (!basePrices.isMember(entry.first) ||
                            !basePrices[entry.first].isNumeric())
                        {
                            complete = false;
                            break;
                        }
                        const double base =
                            basePrices[entry.first].asDouble();
                        const double current = entry.second;
                        const int weight = marketWeights[entry.first];
                        if (base <= 0.0 || current <= 0.0 || weight <= 0)
                        {
                            complete = false;
                            break;
                        }
                        input.basePrices.push_back(base);
                        input.currentPrices.push_back(current);
                        input.baseQuantities.push_back(weight);
                        input.currentQuantities.push_back(weight);
                    }
                    if (complete)
                    {
                        try
                        {
                            fisher = static_cast<Json::Int64>(std::llround(
                                domain::fisherIdealIndex(input) * 10000.0));
                        }
                        catch (const std::invalid_argument&)
                        {
                            fisher = Json::Value::null;
                        }
                    }
                }
            }

            Json::Value details;
            details["window_days"] = windowDays;
            details["outlier_rule"] = "MAD_3X_1.4826";
            details["category_ratio_basis"] = "quantity_weighted";
            details["requirements"] = requirements;
            details["category_observations"] = categoryDetails;
            Json::Value marketVwaps(Json::objectValue);
            for (const auto& entry : marketPrices)
                marketVwaps[entry.first] = entry.second;
            details["market_vwaps"] = marketVwaps;
            Json::Value excludedReasons(Json::objectValue);
            for (const auto& entry : excludedByReason)
                excludedReasons[entry.first] = entry.second;
            details["excluded_by_reason"] = excludedReasons;

            auto inserted = transaction.execSqlSync(
                "INSERT INTO index_snapshots "
                "(organization_id, basket_id, observation_count, "
                " category_count, member_count, stale, dcpi_usd_cents_per_dc, "
                " fisher_index_bps, vwap_minor, twap_minor, details) "
                "VALUES ($1, $2, $3, $4, $5, false, $6::numeric, $7, "
                "        $8::numeric, $9::numeric, $10::jsonb) "
                "RETURNING id::text AS id, " +
                    web::sqlUtc("computed_at") + " AS computed_at",
                organizationId,
                basketId,
                includedCount,
                categoryCount,
                memberCount,
                formatFixed(dcpiValue, 8),
                fisher.isNull() ? 0 : static_cast<int>(fisher.asInt64()),
                formatFixed(vwapValue, 4),
                formatFixed(twapValue, 4),
                canonicalJson(details));
            if (inserted.empty())
                throw std::runtime_error("snapshot insert failed");

            Json::Value payload;
            payload["basket_id"] = basketId;
            payload["observation_count"] = includedCount;
            payload["category_count"] = categoryCount;
            payload["member_count"] = memberCount;
            payload["dcpi_usd_cents_per_dc"] = formatFixed(dcpiValue, 8);
            payload["fisher_index_bps"] = fisher;
            payload["vwap_minor"] = formatFixed(vwapValue, 4);
            payload["twap_minor"] = formatFixed(twapValue, 4);
            payload["window_days"] = windowDays;
            infrastructure::appendAuditEvent(transaction,
                                             organizationId,
                                             actorMemberId,
                                             "INDEX_SNAPSHOT_CREATED",
                                             "index_snapshot",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);

            return makeSnapshotJson(
                inserted[0]["id"].as<std::string>(),
                inserted[0]["computed_at"].as<std::string>(),
                includedCount,
                categoryCount,
                memberCount,
                false,
                Json::Value(formatFixed(dcpiValue, 8)),
                fisher,
                Json::Value(formatFixed(vwapValue, 4)),
                Json::Value(formatFixed(twapValue, 4)),
                details);
        });
}

}  // namespace dcms::application
