#include "application/archive/ArchiveService.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>
#include <openssl/rand.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "application/ledger/LedgerService.h"
#include "application/notification/NotificationService.h"
#include "application/xp/XpService.h"
#include "domain/archive/ArchiveEconomy.h"
#include "domain/archive/PullEngine.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/ArchiveServiceRepository.h"

namespace dcms::application
{
namespace
{

using drogon::orm::Row;
using infrastructure::Transaction;
using infrastructure::Database;

constexpr std::int64_t kPullCostPerCard = 100;

bool looksLikeId(const std::string& value)
{
    bool numeric = !value.empty() && value.size() <= 18;
    for (const char character : value)
        numeric = numeric &&
                  std::isdigit(static_cast<unsigned char>(character)) != 0;
    if (numeric)
        return true;
    if (value.size() != 36)
        return false;
    for (std::size_t index = 0; index < value.size(); ++index)
    {
        if (index == 8 || index == 13 || index == 18 || index == 23)
        {
            if (value[index] != '-')
                return false;
        }
        else if (!std::isxdigit(static_cast<unsigned char>(value[index])))
        {
            return false;
        }
    }
    return true;
}

Json::Value number(std::int64_t value)
{
    return Json::Value(static_cast<Json::Int64>(value));
}

Json::Value optionalText(const Row& row, const std::string& column)
{
    if (row[column].isNull())
        return Json::Value::null;
    return Json::Value(row[column].as<std::string>());
}

std::uint64_t secureRandom()
{
    std::uint64_t value = 0;
    if (RAND_bytes(reinterpret_cast<unsigned char*>(&value), sizeof(value)) != 1)
        throw std::runtime_error("secure random generation failed");
    return value;
}

std::uint64_t randomBelow(std::uint64_t bound)
{
    if (bound == 0)
        throw std::invalid_argument("bound must be positive");
    const std::uint64_t limit = std::numeric_limits<std::uint64_t>::max() -
                                (std::numeric_limits<std::uint64_t>::max() % bound);
    for (int attempt = 0; attempt < 64; ++attempt)
    {
        const std::uint64_t value = secureRandom();
        if (value < limit)
            return value % bound;
    }
    throw std::runtime_error("secure random generation failed");
}

std::string cardColumns()
{
    return "d.id::text AS id, d.code, d.name, d.rarity, d.series, "
           "d.category, d.flavor_text, d.knowledge_entry, d.illustrator, "
           "d.edition, d.art_style, d.accent_color, d.featured, "
           "d.pool_eligible, d.tradable, d.purchasable, d.achievement_only, "
           "d.creator_edition, d.print_eligible, d.physical_enabled, "
           "d.direct_price_xp, d.fragment_yield, d.craft_fragments, d.craft_xp, "
           "d.content_version, " +
           web::sqlUtc("d.published_at") +
           " AS published_at, c.id::text AS collection_id, "
           "c.code AS collection_code, c.name AS collection_name";
}

std::string cardFrom()
{
    return " FROM card_definitions d "
           "JOIN archive_collections c ON c.id = d.collection_id ";
}

Json::Value cardJson(const Row& row)
{
    Json::Value card;
    card["id"] = row["id"].as<std::string>();
    card["code"] = row["code"].as<std::string>();
    card["name"] = row["name"].as<std::string>();
    card["rarity"] = row["rarity"].as<std::string>();
    card["series"] = row["series"].as<std::string>();
    card["category"] = row["category"].as<std::string>();
    card["flavor_text"] = row["flavor_text"].as<std::string>();
    card["knowledge_entry"] = row["knowledge_entry"].as<std::string>();
    card["illustrator"] = row["illustrator"].as<std::string>();
    card["edition"] = row["edition"].as<std::string>();
    card["art_style"] = row["art_style"].as<std::string>();
    card["accent_color"] = row["accent_color"].as<std::string>();
    card["featured"] = row["featured"].as<bool>();
    card["pool_eligible"] = row["pool_eligible"].as<bool>();
    card["tradable"] = row["tradable"].as<bool>();
    card["purchasable"] = row["purchasable"].as<bool>();
    card["achievement_only"] = row["achievement_only"].as<bool>();
    card["creator_edition"] = row["creator_edition"].as<bool>();
    card["print_eligible"] = row["print_eligible"].as<bool>();
    card["physical_enabled"] = row["physical_enabled"].as<bool>();
    card["direct_price_xp"] = number(row["direct_price_xp"].as<std::int64_t>());
    card["fragment_yield"] = number(row["fragment_yield"].as<std::int64_t>());
    card["craft_fragments"] = number(row["craft_fragments"].as<std::int64_t>());
    card["craft_xp"] = number(row["craft_xp"].as<std::int64_t>());
    card["content_version"] = number(row["content_version"].as<std::int64_t>());
    card["published_at"] = optionalText(row, "published_at");
    card["collection_id"] = row["collection_id"].as<std::string>();
    card["collection_code"] = row["collection_code"].as<std::string>();
    card["collection_name"] = row["collection_name"].as<std::string>();
    return card;
}

Json::Value instanceJson(const Row& row)
{
    Json::Value instance = cardJson(row);
    instance["instance_id"] = row["instance_id"].as<std::string>();
    instance["treatment"] = row["treatment"].as<std::string>();
    instance["inscription"] = row["inscription"].as<std::string>();
    instance["acquired_via"] = row["acquired_via"].as<std::string>();
    instance["locked"] = row["locked"].as<bool>();
    instance["destroyed"] = !row["destroyed_at"].isNull();
    instance["acquired_at"] = optionalText(row, "acquired_at");
    return instance;
}


Json::Value instanceById(Transaction& transaction, const std::string& organizationId,
                         const std::string& instanceId)
{
    auto rows =
        infrastructure::repositories::ArchiveServiceRepository::query1(transaction, instanceId, organizationId);
    if (rows.empty())
        throw web::ApiError(404, "CARD_NOT_FOUND", "Card instance not found");
    return instanceJson(rows[0]);
}

Json::Value xpSnapshot(Transaction& transaction, const std::string& organizationId,
                       const std::string& memberId)
{
    auto rows =
        infrastructure::repositories::ArchiveServiceRepository::selectXpBalances(transaction, organizationId, memberId);
    Json::Value xp;
    xp["earned"] = number(rows.empty() ? 0 : rows[0]["earned"].as<std::int64_t>());
    xp["deterministic"] = number(rows.empty() ? 0 : rows[0]["deterministic"].as<std::int64_t>());
    xp["spendable"] =
        number(xp["earned"].as<std::int64_t>() + xp["deterministic"].as<std::int64_t>());
    return xp;
}

struct CounterState
{
    int rareMisses{0};
    int epicMisses{0};
    int legendaryMisses{0};
    int ordinaryPulls{0};
    std::array<bool, domain::kRarityCount> featuredPending{{false, false, false, false, false}};
};

CounterState lockCounters(Transaction& transaction, const std::string& organizationId,
                          const std::string& memberId)
{
    infrastructure::repositories::ArchiveServiceRepository::insertPullCounters(transaction, organizationId, memberId);
    auto rows =
        infrastructure::repositories::ArchiveServiceRepository::selectPullCounters(transaction, organizationId, memberId);
    CounterState state;
    if (rows.empty())
        return state;
    state.rareMisses = static_cast<int>(rows[0]["rare_misses"].as<int64_t>());
    state.epicMisses = static_cast<int>(rows[0]["epic_misses"].as<int64_t>());
    state.legendaryMisses = static_cast<int>(rows[0]["legendary_misses"].as<int64_t>());
    state.ordinaryPulls = static_cast<int>(rows[0]["ordinary_pulls"].as<int64_t>());
    state.featuredPending[0] = rows[0]["pending_featured_common"].as<bool>();
    state.featuredPending[1] = rows[0]["pending_featured_uncommon"].as<bool>();
    state.featuredPending[2] = rows[0]["pending_featured_rare"].as<bool>();
    state.featuredPending[3] = rows[0]["pending_featured_epic"].as<bool>();
    state.featuredPending[4] = rows[0]["pending_featured_legendary"].as<bool>();
    return state;
}

void saveCounters(Transaction& transaction, const std::string& organizationId,
                  const std::string& memberId, const CounterState& state)
{
    infrastructure::repositories::ArchiveServiceRepository::updatePullCounters(transaction, organizationId, memberId, state.rareMisses, state.epicMisses, state.legendaryMisses, state.featuredPending[0], state.featuredPending[1], state.featuredPending[2], state.featuredPending[3], state.featuredPending[4], state.ordinaryPulls);
}

domain::CardPool loadPool(Transaction& transaction)
{
    auto rows =
        infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions(transaction);
    domain::CardPool pool;
    for (const auto& row : rows)
    {
        domain::PoolCard card;
        card.id = row["id"].as<std::string>();
        card.rarity = domain::parseRarity(row["rarity"].as<std::string>());
        card.featured = row["featured"].as<bool>();
        pool.cards.push_back(card);
    }
    try
    {
        domain::PullEngine::validatePool(pool);
    }
    catch (const std::invalid_argument& error)
    {
        throw web::ApiError(409, "CARD_POOL_INVALID", error.what());
    }
    return pool;
}

std::string insertInstance(Transaction& transaction, const std::string& organizationId,
                           const std::string& memberId, const std::string& definitionId,
                           const std::string& edition, const std::string& treatment,
                           const std::string& acquiredVia, const std::string& referenceId,
                           const std::string& inscription = "")
{
    auto inserted = infrastructure::repositories::ArchiveServiceRepository::insertCardInstances(transaction, organizationId, definitionId, memberId, edition, treatment, inscription, acquiredVia, referenceId);
    if (inserted.empty())
        throw std::runtime_error("card instance insert failed");
    const std::string instanceId = inserted[0]["id"].as<std::string>();
    infrastructure::repositories::ArchiveServiceRepository::insertCardInstanceEvents(transaction, organizationId, instanceId, memberId, acquiredVia);
    return instanceId;
}

bool tryGrantAchievement(Transaction& transaction, const std::string& organizationId,
                         const std::string& memberId, const std::string& code,
                         const std::string& evidence)
{
    auto inserted =
        infrastructure::repositories::ArchiveServiceRepository::insertMemberAchievements(transaction, organizationId, memberId, code, evidence);
    if (inserted.empty())
        return false;
    auto cards = infrastructure::repositories::ArchiveServiceRepository::selectAchievements(transaction, code);
    if (!cards.empty())
    {
        const std::string instanceId =
            insertInstance(transaction, organizationId, memberId, cards[0]["id"].as<std::string>(),
                           cards[0]["edition"].as<std::string>(), "STANDARD", "REWARD", "");
        (void) instanceId;
        NotificationService::notify(
            transaction, organizationId, memberId, "ACHIEVEMENT", "Achievement unlocked",
            cards[0]["name"].as<std::string>() + " was added to your Archive.", "achievement", "");
    }
    return true;
}

void processMilestones(Transaction& transaction, const std::string& organizationId,
                       const std::string& memberId, const std::string& definitionId)
{
    auto definition =
        infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions2(transaction, definitionId);
    if (definition.empty())
        return;
    const std::string collectionId = definition[0]["collection_id"].as<std::string>();
    const std::string collectionCode = definition[0]["code"].as<std::string>();
    const std::string collectionName = definition[0]["name"].as<std::string>();

    auto totals =
        infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions3(transaction, collectionId, organizationId, memberId);
    const auto total = totals.empty() ? 0 : totals[0]["total"].as<std::int64_t>();
    const auto owned = totals.empty() ? 0 : totals[0]["owned"].as<std::int64_t>();
    if (total <= 0)
        return;
    const int percent = static_cast<int>(owned * 100 / total);

    for (const int threshold : {25, 50, 75, 100})
    {
        if (threshold > percent)
            break;
        const auto milestone = domain::collectionMilestone(threshold);
        auto inserted = infrastructure::repositories::ArchiveServiceRepository::insertCollectionMilestones(transaction, organizationId, memberId, collectionId, threshold, milestone.xp);
        if (inserted.empty())
            continue;
        if (milestone.xp > 0)
        {
            XpService::appendEvent(
                transaction, organizationId, memberId, 0, milestone.xp, "COLLECTION_REWARD",
                collectionName + " collection reached " + std::to_string(threshold) + "%",
                "COLLECTION_MILESTONE", "", memberId);
        }
        if (milestone.decoration)
        {
            infrastructure::repositories::ArchiveServiceRepository::insertMemberDecorations(transaction, organizationId, memberId, "COLLECTION_DECORATION_" + collectionCode, collectionName + " decoration");
        }
        if (milestone.commemorativeEdition)
        {
            auto commemorative =
                infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions4(transaction, "comm-" + collectionCode);
            if (!commemorative.empty())
            {
                const std::string instanceId = insertInstance(
                    transaction, organizationId, memberId, commemorative[0]["id"].as<std::string>(),
                    commemorative[0]["edition"].as<std::string>(), "STANDARD", "COMMEMORATIVE", "");
                infrastructure::repositories::ArchiveServiceRepository::updateCollectionMilestones(transaction, organizationId, memberId, collectionId, instanceId, threshold);
            }
        }
        if (threshold == 25)
            tryGrantAchievement(transaction, organizationId, memberId, "COLLECTION_25",
                                collectionName);
        if (threshold == 100)
            tryGrantAchievement(transaction, organizationId, memberId, "COLLECTION_100",
                                collectionName);
        NotificationService::notify(transaction, organizationId, memberId, "COLLECTION_MILESTONE",
                                    "Collection progress",
                                    collectionName + " reached " + std::to_string(threshold) + "%.",
                                    "collection", collectionId);
    }
}

Json::Value buildPullResponse(Transaction& transaction, const std::string& organizationId,
                              const std::string& memberId, const std::string& pullId)
{
    auto pulls = infrastructure::repositories::ArchiveServiceRepository::selectArchivePulls(transaction, pullId, organizationId, memberId);
    if (pulls.empty())
        throw web::ApiError(404, "PULL_NOT_FOUND", "Pull not found");

    auto outcomes = infrastructure::repositories::ArchiveServiceRepository::selectArchivePullOutcomes(transaction, pullId);

    Json::Value items(Json::arrayValue);
    for (const auto& row : outcomes)
    {
        Json::Value item = cardJson(row);
        item["definition_featured"] = item["featured"];
        item["featured"] = row["featured"].as<bool>();
        item["ordinal"] = number(row["ordinal"].as<std::int64_t>());
        item["guarantee"] = row["guarantee"].as<std::string>();
        item["instance_id"] = row["instance_id"].as<std::string>();
        items.append(item);
    }

    auto counters = infrastructure::repositories::ArchiveServiceRepository::selectPullCounters2(transaction, organizationId, memberId);

    Json::Value result;
    result["pull_id"] = pulls[0]["id"].as<std::string>();
    result["batch_size"] = number(pulls[0]["batch_size"].as<std::int64_t>());
    result["xp_cost"] = number(pulls[0]["xp_cost"].as<std::int64_t>());
    result["outcomes"] = items;
    result["created_at"] = pulls[0]["created_at"].as<std::string>();
    if (!counters.empty())
    {
        Json::Value value;
        value["rare_misses"] = number(counters[0]["rare_misses"].as<std::int64_t>());
        value["epic_misses"] = number(counters[0]["epic_misses"].as<std::int64_t>());
        value["legendary_misses"] = number(counters[0]["legendary_misses"].as<std::int64_t>());
        value["ordinary_pulls"] = number(counters[0]["ordinary_pulls"].as<std::int64_t>());
        value["pending_featured_common"] = counters[0]["pending_featured_common"].as<bool>();
        value["pending_featured_uncommon"] = counters[0]["pending_featured_uncommon"].as<bool>();
        value["pending_featured_rare"] = counters[0]["pending_featured_rare"].as<bool>();
        value["pending_featured_epic"] = counters[0]["pending_featured_epic"].as<bool>();
        value["pending_featured_legendary"] = counters[0]["pending_featured_legendary"].as<bool>();
        result["counters"] = value;
    }
    result["xp"] = xpSnapshot(transaction, organizationId, memberId);
    auto vouchers = infrastructure::repositories::ArchiveServiceRepository::selectSelectionVouchers(transaction, organizationId, memberId);
    result["vouchers_available"] =
        number(vouchers.empty() ? 0 : vouchers[0]["available"].as<std::int64_t>());
    return result;
}

} // namespace

void ArchiveService::grantWeeklyEntitlement(Transaction& transaction,
                                            const std::string& organizationId,
                                            const std::string& memberId)
{
    infrastructure::repositories::ArchiveServiceRepository::insertScratchEntitlements(transaction, organizationId, memberId);
}

bool ArchiveService::grantAutomaticAchievement(Transaction& transaction,
                                               const std::string& organizationId,
                                               const std::string& memberId, const std::string& code,
                                               const std::string& evidence)
{
    return tryGrantAchievement(transaction, organizationId, memberId, code, evidence);
}

Json::Value ArchiveService::overview(const AuthContext& context)
{
    const std::string& organizationId = context.member.organizationId;
    Json::Value result;
    result["xp"] = XpService::summary(context, "");

    auto& client = Database::client();
    auto collections =
        infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions5(client, organizationId, context.member.id);
    Json::Value collectionItems(Json::arrayValue);
    for (const auto& row : collections)
    {
        Json::Value item;
        item["code"] = row["code"].as<std::string>();
        item["name"] = row["name"].as<std::string>();
        item["description"] = row["description"].as<std::string>();
        item["binder_theme"] = row["binder_theme"].as<std::string>();
        const auto total = row["total"].as<std::int64_t>();
        const auto owned = row["owned"].as<std::int64_t>();
        item["total"] = number(total);
        item["owned"] = number(owned);
        item["percent"] = total > 0 ? static_cast<int>(owned * 100 / total) : 0;
        collectionItems.append(item);
    }
    result["collections"] = collectionItems;

    auto counters =
        infrastructure::repositories::ArchiveServiceRepository::selectPullCounters3(client, organizationId, context.member.id);
    Json::Value counterJson;
    if (counters.empty())
    {
        counterJson["rare_misses"] = 0;
        counterJson["epic_misses"] = 0;
        counterJson["legendary_misses"] = 0;
        counterJson["ordinary_pulls"] = 0;
    }
    else
    {
        counterJson["rare_misses"] = number(counters[0]["rare_misses"].as<std::int64_t>());
        counterJson["epic_misses"] = number(counters[0]["epic_misses"].as<std::int64_t>());
        counterJson["legendary_misses"] =
            number(counters[0]["legendary_misses"].as<std::int64_t>());
        counterJson["ordinary_pulls"] = number(counters[0]["ordinary_pulls"].as<std::int64_t>());
        counterJson["pending_featured_common"] = counters[0]["pending_featured_common"].as<bool>();
        counterJson["pending_featured_uncommon"] =
            counters[0]["pending_featured_uncommon"].as<bool>();
        counterJson["pending_featured_rare"] = counters[0]["pending_featured_rare"].as<bool>();
        counterJson["pending_featured_epic"] = counters[0]["pending_featured_epic"].as<bool>();
        counterJson["pending_featured_legendary"] =
            counters[0]["pending_featured_legendary"].as<bool>();
    }
    result["counters"] = counterJson;

    auto recent = infrastructure::repositories::ArchiveServiceRepository::query24(client, organizationId, context.member.id);
    Json::Value recentItems(Json::arrayValue);
    for (const auto& row : recent)
        recentItems.append(instanceJson(row));
    result["recent"] = recentItems;

    auto achievementsCount = infrastructure::repositories::ArchiveServiceRepository::selectMemberAchievements(client, organizationId, context.member.id);
    result["achievements"] =
        number(achievementsCount.empty() ? 0 : achievementsCount[0]["total"].as<std::int64_t>());
    auto scratchAvailable =
        infrastructure::repositories::ArchiveServiceRepository::selectScratchEntitlements(client, organizationId, context.member.id);
    result["scratch_available"] =
        number(scratchAvailable.empty() ? 0 : scratchAvailable[0]["total"].as<std::int64_t>());
    return result;
}

Json::Value ArchiveService::collections(const AuthContext& context)
{
    auto rows = infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions6(Database::client(), context.member.organizationId, context.member.id);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["code"] = row["code"].as<std::string>();
        item["name"] = row["name"].as<std::string>();
        item["description"] = row["description"].as<std::string>();
        item["subject"] = row["subject"].as<std::string>();
        item["binder_theme"] = row["binder_theme"].as<std::string>();
        item["total"] = number(row["total"].as<std::int64_t>());
        item["definitions"] = number(row["definitions"].as<std::int64_t>());
        const auto owned = row["owned"].as<std::int64_t>();
        const auto total = row["total"].as<std::int64_t>();
        item["owned"] = number(owned);
        item["percent"] = total > 0 ? static_cast<int>(owned * 100 / total) : 0;
        items.append(item);
    }
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value ArchiveService::catalog(const AuthContext& context, const std::string& collectionCode,
                                    const std::string& rarity, const std::string& search,
                                    const std::string& ownership, const std::string& scope,
                                    int limit, int offset)
{
    if (!rarity.empty())
    {
        try
        {
            domain::parseRarity(rarity);
        }
        catch (...)
        {
            throw web::ApiError(400, "INVALID_FIELD", "rarity is not a valid rarity");
        }
    }
    if (ownership != "all" && ownership != "owned" && ownership != "missing")
        throw web::ApiError(400, "INVALID_FIELD", "ownership is not valid");
    if (scope != "all" && scope != "ordinary" && scope != "achievement" && scope != "commemorative")
        throw web::ApiError(400, "INVALID_FIELD", "scope is not valid");
    if (search.size() > 100)
        throw web::ApiError(400, "INVALID_FIELD", "search is too long");

    auto rows =
        infrastructure::repositories::ArchiveServiceRepository::browseCards(
            Database::client(),
            collectionCode,
            rarity,
            search,
            ownership,
            scope,
            context.member.organizationId,
            context.member.id,
            limit,
            offset);

    auto totals =
        infrastructure::repositories::ArchiveServiceRepository::countCards(
            Database::client(),
            collectionCode,
            rarity,
            search,
            ownership,
            scope,
            context.member.organizationId,
            context.member.id);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value card = cardJson(row);
        card["owned_count"] = number(row["owned_count"].as<std::int64_t>());
        card["wishlisted"] = row["wishlisted"].as<bool>();
        items.append(card);
    }
    Json::Value result;
    result["items"] = items;
    result["total"] = number(totals.empty() ? 0 : totals[0]["total"].as<std::int64_t>());
    result["limit"] = limit;
    result["offset"] = offset;
    return result;
}

Json::Value ArchiveService::cardDetail(const AuthContext& context, const std::string& definitionId)
{
    if (!looksLikeId(definitionId))
        throw web::ApiError(404, "CARD_NOT_FOUND", "Card not found");
    auto rows = infrastructure::repositories::ArchiveServiceRepository::selectCardInstances(Database::client(), definitionId, context.member.organizationId, context.member.id);
    if (rows.empty())
        throw web::ApiError(404, "CARD_NOT_FOUND", "Card not found");
    Json::Value card = cardJson(rows[0]);
    card["owned_count"] = number(rows[0]["owned_count"].as<std::int64_t>());
    card["wishlisted"] = rows[0]["wishlisted"].as<bool>();

    auto instances = infrastructure::repositories::ArchiveServiceRepository::query29(Database::client(), context.member.organizationId, context.member.id, definitionId);
    Json::Value instanceItems(Json::arrayValue);
    for (const auto& row : instances)
        instanceItems.append(instanceJson(row));
    card["instances"] = instanceItems;

    auto listings = infrastructure::repositories::ArchiveServiceRepository::selectCardListings(Database::client(), context.member.organizationId, definitionId);
    Json::Value listingItems(Json::arrayValue);
    for (const auto& row : listings)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["price_xp"] = number(row["price_xp"].as<std::int64_t>());
        item["seller"] = row["seller"].as<std::string>();
        item["created_at"] = row["created_at"].as<std::string>();
        listingItems.append(item);
    }
    card["market_listings"] = listingItems;
    return card;
}

Json::Value ArchiveService::binder(const AuthContext& context, int limit, int offset)
{
    auto rows = infrastructure::repositories::ArchiveServiceRepository::query31(Database::client(), context.member.organizationId, context.member.id, limit, offset);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(instanceJson(row));
    auto totals =
        infrastructure::repositories::ArchiveServiceRepository::selectCardInstances2(Database::client(), context.member.organizationId, context.member.id);
    Json::Value result;
    result["items"] = items;
    result["total"] = number(totals.empty() ? 0 : totals[0]["total"].as<std::int64_t>());
    result["limit"] = limit;
    result["offset"] = offset;
    return result;
}

Json::Value ArchiveService::pull(const AuthContext& context, const std::string& idempotencyKey,
                                 int batchSize)
{
    if (batchSize != 1 && batchSize != 5 && batchSize != 10)
        throw web::ApiError(400, "INVALID_FIELD", "batch_size must be 1, 5, or 10");
    const std::int64_t cost = kPullCostPerCard * batchSize;

    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "archive_pull", idempotencyKey);
            if (existing)
            {
                auto stored = infrastructure::repositories::ArchiveServiceRepository::selectArchivePulls2(transaction, *existing);
                if (stored.empty() || stored[0]["batch_size"].as<int64_t>() != batchSize)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was already used "
                                        "for a different pull");
                return buildPullResponse(transaction, context.member.organizationId,
                                         context.member.id, *existing);
            }

            CounterState counters =
                lockCounters(transaction, context.member.organizationId, context.member.id);
            const domain::CardPool pool = loadPool(transaction);
            const std::int64_t previousPulls = counters.ordinaryPulls;

            auto inserted = infrastructure::repositories::ArchiveServiceRepository::insertArchivePulls(transaction, context.member.organizationId, context.member.id, batchSize, cost);
            if (inserted.empty())
                throw std::runtime_error("pull insert failed");
            const std::string pullId = inserted[0]["id"].as<std::string>();

            XpService::spendEarned(transaction, context.member.organizationId, context.member.id,
                                   cost, "PULL", "Archive pull of " + std::to_string(batchSize),
                                   "ARCHIVE_PULL", pullId);

            domain::PullState state;
            state.rareMisses = counters.rareMisses;
            state.epicMisses = counters.epicMisses;
            state.legendaryMisses = counters.legendaryMisses;
            state.featuredPending = counters.featuredPending;

            std::set<std::string> acquiredDefinitions;
            for (int ordinal = 1; ordinal <= batchSize; ++ordinal)
            {
                const auto outcome =
                    domain::PullEngine::draw(pool, state, [] { return secureRandom(); });
                auto definition =
                    infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions7(transaction, outcome.cardId);
                if (definition.empty())
                    throw std::runtime_error("pool card disappeared");
                const std::string instanceId = insertInstance(
                    transaction, context.member.organizationId, context.member.id, outcome.cardId,
                    definition[0]["edition"].as<std::string>(), "STANDARD", "PULL", pullId);
                infrastructure::repositories::ArchiveServiceRepository::insertArchivePullOutcomes(transaction, context.member.organizationId, pullId, ordinal, outcome.cardId, instanceId, domain::rarityCode(outcome.rarity), outcome.featured, outcome.guarantee, state.rareMisses, state.epicMisses, state.legendaryMisses);
                acquiredDefinitions.insert(outcome.cardId);
            }

            counters.rareMisses = state.rareMisses;
            counters.epicMisses = state.epicMisses;
            counters.legendaryMisses = state.legendaryMisses;
            counters.featuredPending = state.featuredPending;
            counters.ordinaryPulls += batchSize;
            saveCounters(transaction, context.member.organizationId, context.member.id, counters);

            for (std::int64_t pullNumber = previousPulls + 1; pullNumber <= counters.ordinaryPulls;
                 ++pullNumber)
            {
                if (pullNumber % domain::kPullsPerVoucher != 0)
                    continue;
                infrastructure::repositories::ArchiveServiceRepository::insertSelectionVouchers(transaction, context.member.organizationId, context.member.id, pullNumber);
            }

            for (const auto& definitionId : acquiredDefinitions)
                processMilestones(transaction, context.member.organizationId, context.member.id,
                                  definitionId);

            if (previousPulls == 0)
                tryGrantAchievement(transaction, context.member.organizationId, context.member.id,
                                    "FIRST_PULL", pullId);
            if (counters.ordinaryPulls >= 100)
                tryGrantAchievement(transaction, context.member.organizationId, context.member.id,
                                    "PULLS_100", pullId);

            Json::Value payload;
            payload["batch_size"] = batchSize;
            payload["xp_cost"] = number(cost);
            infrastructure::appendAuditEvent(transaction, context.member.organizationId,
                                             context.member.id, "ARCHIVE_PULLED", "archive_pull",
                                             pullId, payload);
            NotificationService::notify(transaction, context.member.organizationId,
                                        context.member.id, "ARCHIVE_PULL", "Archive pull complete",
                                        std::to_string(batchSize) +
                                            (batchSize == 1
                                                 ? " card was added to your binder."
                                                 : " cards were added to your binder."),
                                        "archive_pull", pullId);
            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "archive_pull", idempotencyKey, pullId);
            return buildPullResponse(transaction, context.member.organizationId, context.member.id,
                                     pullId);
        });
}

Json::Value ArchiveService::purchase(const AuthContext& context, const std::string& idempotencyKey,
                                     const std::string& definitionId)
{
    if (!looksLikeId(definitionId))
        throw web::ApiError(404, "CARD_NOT_FOUND", "Card not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "archive_purchase", idempotencyKey);
            if (existing)
            {
                auto stored = infrastructure::repositories::ArchiveServiceRepository::selectCardInstances3(transaction, *existing);
                if (stored.empty() || stored[0]["definition_id"].as<std::string>() != definitionId)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was already used "
                                        "for a different card");
                Json::Value result;
                result["instance"] =
                    instanceById(transaction, context.member.organizationId, *existing);
                result["xp"] =
                    xpSnapshot(transaction, context.member.organizationId, context.member.id);
                return result;
            }
            auto definitions =
                infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions8(transaction, definitionId);
            if (definitions.empty())
                throw web::ApiError(404, "CARD_NOT_FOUND", "Card not found");
            if (!definitions[0]["purchasable"].as<bool>() ||
                definitions[0]["achievement_only"].as<bool>())
                throw web::ApiError(422, "CARD_NOT_PURCHASABLE",
                                    "This card cannot be purchased directly");
            const auto price = definitions[0]["direct_price_xp"].as<std::int64_t>();
            XpService::spend(transaction, context.member.organizationId, context.member.id, price,
                             "DIRECT_PURCHASE",
                             "Direct purchase: " + definitions[0]["name"].as<std::string>(),
                             "CARD_DEFINITION", definitionId);
            const std::string instanceId = insertInstance(
                transaction, context.member.organizationId, context.member.id, definitionId,
                definitions[0]["edition"].as<std::string>(), "STANDARD", "PURCHASE", "");
            processMilestones(transaction, context.member.organizationId, context.member.id,
                              definitionId);
            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "archive_purchase", idempotencyKey,
                                        instanceId);
            Json::Value payload;
            payload["definition_id"] = definitionId;
            payload["price_xp"] = number(price);
            infrastructure::appendAuditEvent(transaction, context.member.organizationId,
                                             context.member.id, "CARD_PURCHASED", "card_instance",
                                             instanceId, payload);
            Json::Value result;
            result["instance"] =
                instanceById(transaction, context.member.organizationId, instanceId);
            result["xp"] =
                xpSnapshot(transaction, context.member.organizationId, context.member.id);
            result["price_xp"] = number(price);
            return result;
        });
}

Json::Value ArchiveService::dismantle(const AuthContext& context, const std::string& idempotencyKey,
                                      const std::string& instanceId)
{
    if (!looksLikeId(instanceId))
        throw web::ApiError(404, "CARD_NOT_FOUND", "Card instance not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "archive_dismantle", idempotencyKey);
            const std::string target = existing ? *existing : instanceId;
            if (existing && *existing != instanceId)
                throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                    "The idempotency key was already used for a "
                                    "different card");
            auto rows =
                infrastructure::repositories::ArchiveServiceRepository::selectCardInstances4(transaction, target, context.member.organizationId, context.member.id);
            if (rows.empty())
                throw web::ApiError(404, "CARD_NOT_FOUND", "Card instance not found");
            const auto fragments = rows[0]["fragment_yield"].as<std::int64_t>();
            if (!existing)
            {
                if (!rows[0]["destroyed_at"].isNull())
                    throw web::ApiError(409, "CARD_DISMANTLED", "This card was already dismantled");
                if (rows[0]["locked"].as<bool>())
                    throw web::ApiError(409, "CARD_LOCKED",
                                        "A listed or reserved card cannot be "
                                        "dismantled");
                if (!rows[0]["tradable"].as<bool>() || rows[0]["achievement_only"].as<bool>())
                    throw web::ApiError(422, "CARD_NOT_DISMANTLEABLE",
                                        "This card cannot be dismantled");
                infrastructure::repositories::ArchiveServiceRepository::insertFragmentEvents(transaction, context.member.organizationId, context.member.id, static_cast<int>(fragments), target);
                infrastructure::repositories::ArchiveServiceRepository::updateCardInstances(transaction, target);
                infrastructure::repositories::ArchiveServiceRepository::insertCardInstanceEvents2(transaction, context.member.organizationId, target, context.member.id, "Dismantled for fragments");
                completeIdempotentOperation(transaction, context.member.organizationId,
                                            context.member.id, "archive_dismantle", idempotencyKey,
                                            target);
            }
            auto balance =
                infrastructure::repositories::ArchiveServiceRepository::selectFragmentBalances(transaction, context.member.organizationId, context.member.id);
            Json::Value result;
            result["instance_id"] = target;
            result["fragments_gained"] = number(fragments);
            result["fragments_balance"] =
                number(balance.empty() ? 0 : balance[0]["fragments"].as<std::int64_t>());
            return result;
        });
}

Json::Value ArchiveService::craft(const AuthContext& context, const std::string& idempotencyKey,
                                  const std::string& definitionId)
{
    if (!looksLikeId(definitionId))
        throw web::ApiError(404, "CARD_NOT_FOUND", "Card not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "archive_craft", idempotencyKey);
            if (existing)
            {
                auto stored = infrastructure::repositories::ArchiveServiceRepository::selectCardInstances5(transaction, *existing);
                if (stored.empty() || stored[0]["definition_id"].as<std::string>() != definitionId)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was already used "
                                        "for a different card");
                Json::Value result;
                result["instance"] =
                    instanceById(transaction, context.member.organizationId, *existing);
                result["xp"] =
                    xpSnapshot(transaction, context.member.organizationId, context.member.id);
                return result;
            }
            auto definitions =
                infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions9(transaction, definitionId);
            if (definitions.empty())
                throw web::ApiError(404, "CARD_NOT_FOUND", "Card not found");
            if (definitions[0]["achievement_only"].as<bool>())
                throw web::ApiError(422, "CARD_NOT_CRAFTABLE",
                                    "Achievement cards cannot be crafted");
            const auto fragments = definitions[0]["craft_fragments"].as<std::int64_t>();
            const auto xp = definitions[0]["craft_xp"].as<std::int64_t>();

            auto balance =
                infrastructure::repositories::ArchiveServiceRepository::selectFragmentBalances2(transaction, context.member.organizationId, context.member.id);
            const auto available = balance.empty() ? 0 : balance[0]["fragments"].as<std::int64_t>();
            if (available < fragments)
                throw web::ApiError(422, "INSUFFICIENT_FRAGMENTS",
                                    "Insufficient Archive Fragments");
            infrastructure::repositories::ArchiveServiceRepository::insertFragmentEvents2(transaction, context.member.organizationId, context.member.id, static_cast<int>(-fragments), definitionId);
            XpService::spend(transaction, context.member.organizationId, context.member.id, xp,
                             "CRAFT", "Crafted " + definitions[0]["name"].as<std::string>(),
                             "CARD_DEFINITION", definitionId);
            const std::string instanceId = insertInstance(
                transaction, context.member.organizationId, context.member.id, definitionId,
                definitions[0]["edition"].as<std::string>(), "STANDARD", "CRAFT", "");
            processMilestones(transaction, context.member.organizationId, context.member.id,
                              definitionId);
            tryGrantAchievement(transaction, context.member.organizationId, context.member.id,
                                "FIRST_CRAFT", instanceId);
            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "archive_craft", idempotencyKey,
                                        instanceId);
            Json::Value result;
            result["instance"] =
                instanceById(transaction, context.member.organizationId, instanceId);
            result["xp"] =
                xpSnapshot(transaction, context.member.organizationId, context.member.id);
            result["fragments_spent"] = number(fragments);
            result["xp_spent"] = number(xp);
            return result;
        });
}

Json::Value ArchiveService::vouchers(const AuthContext& context)
{
    auto rows = infrastructure::repositories::ArchiveServiceRepository::selectSelectionVouchers2(Database::client(), context.member.organizationId, context.member.id);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["milestone_pull_count"] = number(row["milestone_pull_count"].as<std::int64_t>());
        item["issued_at"] = row["issued_at"].as<std::string>();
        item["redeemed_at"] = optionalText(row, "redeemed_at");
        items.append(item);
    }
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value ArchiveService::redeemVoucher(const AuthContext& context,
                                          const std::string& idempotencyKey,
                                          const std::string& voucherId,
                                          const std::string& definitionId)
{
    if (!looksLikeId(voucherId) || !looksLikeId(definitionId))
        throw web::ApiError(404, "VOUCHER_NOT_FOUND", "Voucher not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "voucher_redeem", idempotencyKey);
            if (existing)
            {
                auto stored =
                    infrastructure::repositories::ArchiveServiceRepository::selectCardInstances6(transaction, *existing);
                if (stored.empty() ||
                    stored[0]["definition_id"].as<std::string>() != definitionId ||
                    stored[0]["voucher_id"].isNull() ||
                    stored[0]["voucher_id"].as<std::string>() != voucherId)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was already used "
                                        "for a different voucher redemption");
                Json::Value result;
                result["instance"] =
                    instanceById(transaction, context.member.organizationId, *existing);
                result["xp"] =
                    xpSnapshot(transaction, context.member.organizationId, context.member.id);
                return result;
            }
            auto vouchers = infrastructure::repositories::ArchiveServiceRepository::selectSelectionVouchers3(transaction, voucherId, context.member.organizationId, context.member.id);
            if (vouchers.empty())
                throw web::ApiError(404, "VOUCHER_NOT_FOUND", "Voucher not found");
            if (!vouchers[0]["redeemed_at"].isNull())
                throw web::ApiError(409, "VOUCHER_REDEEMED", "This voucher was already redeemed");
            auto definitions = infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions10(transaction, definitionId);
            if (definitions.empty())
                throw web::ApiError(422, "CARD_NOT_ELIGIBLE",
                                    "The voucher cannot select this card");
            const std::string instanceId = insertInstance(
                transaction, context.member.organizationId, context.member.id, definitionId,
                definitions[0]["edition"].as<std::string>(), "STANDARD", "VOUCHER", voucherId);
            infrastructure::repositories::ArchiveServiceRepository::updateSelectionVouchers(transaction, voucherId, instanceId);
            processMilestones(transaction, context.member.organizationId, context.member.id,
                              definitionId);
            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "voucher_redeem", idempotencyKey,
                                        instanceId);
            Json::Value result;
            result["instance"] =
                instanceById(transaction, context.member.organizationId, instanceId);
            result["xp"] =
                xpSnapshot(transaction, context.member.organizationId, context.member.id);
            return result;
        });
}

Json::Value ArchiveService::customize(const AuthContext& context, const std::string& idempotencyKey,
                                      const std::string& instanceId, const std::string& treatment,
                                      const std::string& inscription)
{
    if (!domain::isCustomizationTreatment(treatment))
        throw web::ApiError(400, "INVALID_FIELD", "treatment is not a customization");
    if (inscription.size() > 120)
        throw web::ApiError(400, "INVALID_FIELD", "inscription must be 120 characters or fewer");
    const auto cost = domain::customizationCostXp(treatment);
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto existing =
                beginIdempotentOperation(transaction, context.member.organizationId,
                                         context.member.id, "card_customize", idempotencyKey);
            if (existing)
            {
                if (*existing != instanceId)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was already used "
                                        "for a different card");
                Json::Value result;
                result["instance"] =
                    instanceById(transaction, context.member.organizationId, *existing);
                result["xp"] =
                    xpSnapshot(transaction, context.member.organizationId, context.member.id);
                return result;
            }
            auto rows = infrastructure::repositories::ArchiveServiceRepository::selectCardInstances7(transaction, instanceId, context.member.organizationId, context.member.id);
            if (rows.empty())
                throw web::ApiError(404, "CARD_NOT_FOUND", "Card instance not found");
            if (!rows[0]["destroyed_at"].isNull())
                throw web::ApiError(409, "CARD_DISMANTLED", "This card was dismantled");
            if (rows[0]["locked"].as<bool>())
                throw web::ApiError(409, "CARD_LOCKED", "A listed card cannot be customized");
            if (rows[0]["treatment"].as<std::string>() != "STANDARD")
                throw web::ApiError(409, "CARD_ALREADY_CUSTOMIZED",
                                    "A card can be customized once");
            XpService::spend(transaction, context.member.organizationId, context.member.id, cost,
                             "CUSTOMIZATION", "Customized to " + treatment, "CARD_INSTANCE",
                             instanceId);
            const std::string storedInscription =
                treatment == "INSCRIPTION" ? inscription : std::string();
            infrastructure::repositories::ArchiveServiceRepository::updateCardInstances2(transaction, instanceId, treatment, storedInscription);
            infrastructure::repositories::ArchiveServiceRepository::insertCardInstanceEvents3(transaction, context.member.organizationId, instanceId, context.member.id, treatment);
            completeIdempotentOperation(transaction, context.member.organizationId,
                                        context.member.id, "card_customize", idempotencyKey,
                                        instanceId);
            Json::Value result;
            result["instance"] =
                instanceById(transaction, context.member.organizationId, instanceId);
            result["xp"] =
                xpSnapshot(transaction, context.member.organizationId, context.member.id);
            result["xp_spent"] = number(cost);
            return result;
        });
}

Json::Value ArchiveService::wishlist(const AuthContext& context, const std::string& definitionId,
                                     bool wanted)
{
    if (!looksLikeId(definitionId))
        throw web::ApiError(404, "CARD_NOT_FOUND", "Card not found");
    if (wanted)
    {
        auto definitions = infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions11(Database::client(), definitionId);
        if (definitions.empty())
            throw web::ApiError(404, "CARD_NOT_FOUND", "Card not found");
        infrastructure::repositories::ArchiveServiceRepository::insertWishlists(Database::client(), context.member.organizationId, context.member.id, definitionId);
    }
    else
    {
        infrastructure::repositories::ArchiveServiceRepository::deleteWishlists(Database::client(), context.member.organizationId, context.member.id, definitionId);
    }
    Json::Value result;
    result["card_definition_id"] = definitionId;
    result["wishlisted"] = wanted;
    return result;
}

Json::Value ArchiveService::scratch(const AuthContext& context)
{
    auto rows = infrastructure::repositories::ArchiveServiceRepository::selectScratchEntitlements2(Database::client(), context.member.organizationId, context.member.id);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["week_start"] = row["week_start"].as<std::string>();
        item["status"] = row["status"].as<std::string>();
        item["outcome_type"] = optionalText(row, "outcome_type");
        item["outcome_xp"] = number(row["outcome_xp"].as<std::int64_t>());
        item["outcome_fragments"] = number(row["outcome_fragments"].as<std::int64_t>());
        item["outcome_treatment"] = row["outcome_treatment"].as<std::string>();
        item["revealed_at"] = optionalText(row, "revealed_at");
        item["created_at"] = row["created_at"].as<std::string>();
        if (!row["has_instance"].as<bool>())
            item["outcome_instance"] = Json::Value::null;
        items.append(item);
    }
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value ArchiveService::revealScratch(const AuthContext& context,
                                          const std::string& entitlementId)
{
    if (!looksLikeId(entitlementId))
        throw web::ApiError(404, "SCRATCH_NOT_FOUND", "Entitlement not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto rows = infrastructure::repositories::ArchiveServiceRepository::selectScratchEntitlements3(transaction, entitlementId, context.member.organizationId, context.member.id);
            if (rows.empty())
                throw web::ApiError(404, "SCRATCH_NOT_FOUND", "Entitlement not found");

            Json::Value result;
            result["id"] = entitlementId;
            result["week_start"] = rows[0]["week_start"].as<std::string>();
            if (rows[0]["status"].as<std::string>() == "REVEALED")
            {
                result["outcome_type"] = optionalText(rows[0], "outcome_type");
                result["outcome_xp"] = number(rows[0]["outcome_xp"].as<std::int64_t>());
                result["outcome_fragments"] =
                    number(rows[0]["outcome_fragments"].as<std::int64_t>());
                result["outcome_treatment"] = rows[0]["outcome_treatment"].as<std::string>();
                result["revealed_at"] = optionalText(rows[0], "revealed_at");
                result["xp"] =
                    xpSnapshot(transaction, context.member.organizationId, context.member.id);
                if (!rows[0]["outcome_instance_id"].isNull())
                    result["outcome_instance"] =
                        instanceById(transaction, context.member.organizationId,
                                     rows[0]["outcome_instance_id"].as<std::string>());
                return result;
            }

            const int roll = static_cast<int>(randomBelow(10000));
            const auto outcome = domain::scratchOutcome(roll);
            std::string instanceId;
            if (outcome.type == "XP" && outcome.xp > 0)
            {
                XpService::appendEvent(transaction, context.member.organizationId,
                                       context.member.id, outcome.xp, 0, "SCRATCH",
                                       "Scratch-card XP", "SCRATCH_ENTITLEMENT", entitlementId,
                                       context.member.id);
            }
            else if (outcome.type == "FRAGMENTS" && outcome.fragments > 0)
            {
                infrastructure::repositories::ArchiveServiceRepository::insertFragmentEvents3(transaction, context.member.organizationId, context.member.id, outcome.fragments, entitlementId);
            }
            else if (outcome.type == "TREATMENT")
            {
                auto common =
                    infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions12(transaction);
                const auto total = common.empty() ? 0 : common[0]["total"].as<std::int64_t>();
                if (total > 0)
                {
                    const auto offset = static_cast<std::int64_t>(randomBelow(total));
                    auto card = infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions13(transaction, offset);
                    if (!card.empty())
                    {
                        instanceId = insertInstance(
                            transaction, context.member.organizationId, context.member.id,
                            card[0]["id"].as<std::string>(), card[0]["edition"].as<std::string>(),
                            outcome.treatment, "SCRATCH", entitlementId);
                        processMilestones(transaction, context.member.organizationId,
                                          context.member.id, card[0]["id"].as<std::string>());
                    }
                }
            }
            else if (outcome.type == "DECORATION")
            {
                infrastructure::repositories::ArchiveServiceRepository::insertMemberDecorations2(transaction, context.member.organizationId, context.member.id);
            }
            else if (outcome.type == "COMMEMORATIVE")
            {
                auto commemorative =
                    infrastructure::repositories::ArchiveServiceRepository::selectCardDefinitions14(transaction);
                if (!commemorative.empty())
                {
                    instanceId =
                        insertInstance(transaction, context.member.organizationId,
                                       context.member.id, commemorative[0]["id"].as<std::string>(),
                                       commemorative[0]["edition"].as<std::string>(), "STANDARD",
                                       "COMMEMORATIVE", entitlementId);
                }
            }

            infrastructure::repositories::ArchiveServiceRepository::updateScratchEntitlements(transaction, entitlementId, outcome.type, outcome.xp, outcome.fragments, outcome.treatment, instanceId);
            tryGrantAchievement(transaction, context.member.organizationId, context.member.id,
                                "FIRST_SCRATCH", entitlementId);
            NotificationService::notify(
                transaction, context.member.organizationId, context.member.id, "SCRATCH_REVEALED",
                "Scratch card revealed",
                outcome.type == "XP" ? std::to_string(outcome.xp) + " earned XP"
                : outcome.type == "FRAGMENTS"
                    ? std::to_string(outcome.fragments) + " Archive Fragments"
                    : outcome.type,
                "scratch_entitlement", entitlementId);

            result["outcome_type"] = outcome.type;
            result["outcome_xp"] = number(outcome.xp);
            result["outcome_fragments"] = number(outcome.fragments);
            result["outcome_treatment"] = outcome.treatment;
            result["revealed_at"] = Json::Value::null;
            result["xp"] =
                xpSnapshot(transaction, context.member.organizationId, context.member.id);
            if (!instanceId.empty())
                result["outcome_instance"] =
                    instanceById(transaction, context.member.organizationId, instanceId);
            return result;
        });
}

Json::Value ArchiveService::achievements(const AuthContext& context)
{
    auto rows = infrastructure::repositories::ArchiveServiceRepository::selectAchievements2(Database::client(), context.member.organizationId, context.member.id);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["code"] = row["code"].as<std::string>();
        item["name"] = row["name"].as<std::string>();
        item["description"] = row["description"].as<std::string>();
        item["category"] = row["category"].as<std::string>();
        item["auto_type"] = optionalText(row, "auto_type");
        item["threshold"] = number(row["threshold"].as<std::int64_t>());
        item["card_code"] = optionalText(row, "card_code");
        item["card_name"] = optionalText(row, "card_name");
        item["card_rarity"] = optionalText(row, "card_rarity");
        item["awarded"] = row["awarded"].as<bool>();
        item["evidence"] = optionalText(row, "evidence");
        items.append(item);
    }
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value ArchiveService::grantAchievement(const AuthContext& context,
                                             const std::string& username, const std::string& code,
                                             const std::string& evidence)
{
    web::requireAnyRole(context, {"ARCHIVE_ADMIN", "ADMIN"});
    if (evidence.empty() || evidence.size() > 2000)
        throw web::ApiError(400, "INVALID_FIELD", "evidence is required for a manual achievement");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value
        {
            auto members = infrastructure::repositories::ArchiveServiceRepository::selectMembers(transaction, context.member.organizationId, username);
            if (members.empty())
                throw web::ApiError(404, "MEMBER_NOT_FOUND", "Member not found");
            auto achievements =
                infrastructure::repositories::ArchiveServiceRepository::selectAchievements3(transaction, code);
            if (achievements.empty())
                throw web::ApiError(404, "ACHIEVEMENT_NOT_FOUND", "Achievement not found");
            const bool granted =
                tryGrantAchievement(transaction, context.member.organizationId,
                                    members[0]["id"].as<std::string>(), code, evidence);
            if (!granted)
                throw web::ApiError(409, "ACHIEVEMENT_ALREADY_AWARDED",
                                    "The member already holds this achievement");
            Json::Value payload;
            payload["achievement"] = code;
            payload["evidence"] = evidence;
            infrastructure::appendAuditEvent(transaction, context.member.organizationId,
                                             context.member.id, "ACHIEVEMENT_GRANTED",
                                             "achievement", "", payload);
            Json::Value result;
            result["code"] = code;
            result["name"] = achievements[0]["name"].as<std::string>();
            result["granted"] = true;
            return result;
        });
}

} // namespace dcms::application
