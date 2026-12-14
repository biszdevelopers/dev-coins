#include "application/treasury/AssetService.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>

#include <cctype>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "application/ledger/LedgerService.h"
#include "domain/asset/Valuation.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

constexpr std::int64_t kMaximumUsdCents = 100000000000LL;
constexpr std::int64_t kMaximumQuantity = 10000;
constexpr int kMaximumHaircutBps = 5000;

const std::set<std::string> kAssetStatuses = {
    "IN_INVENTORY", "AUCTIONED", "PENDING_TRANSFER", "DISPOSED",
    "MEMBER_OWNED"};

const std::set<std::string> kValuationMethods = {
    "COMPARABLE_SALES", "REPLACEMENT_COST", "WEIGHTED_MEDIAN", "DMC_OPENING"};

bool isPrivileged(const AuthContext& context)
{
    return context.member.hasRole("ADMIN") ||
           context.member.hasRole("DMC_MEMBER") ||
           context.member.hasRole("EVALUATOR") ||
           context.member.hasRole("AUDITOR") ||
           context.member.hasRole("MARKET_ADMIN");
}

bool isUuid(const std::string& value)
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
            continue;
        }
        const unsigned char character =
            static_cast<unsigned char>(value[index]);
        if (!std::isxdigit(character))
            return false;
    }
    return true;
}

bool isBlank(const std::string& value)
{
    for (const unsigned char character : value)
    {
        if (!std::isspace(character))
            return false;
    }
    return true;
}

Json::Value number(std::int64_t value)
{
    return Json::Value(static_cast<Json::Int64>(value));
}

void requireText(const std::string& value,
                 const std::string& field,
                 std::size_t maximumLength)
{
    if (isBlank(value))
        throw web::ApiError(400, "INVALID_FIELD", field + " may not be empty");
    if (value.size() > maximumLength)
        throw web::ApiError(400, "INVALID_FIELD", field + " is too long");
}

void validateUsd(std::int64_t value,
                 const std::string& field,
                 bool allowZero)
{
    if (value < 0 || (!allowZero && value == 0))
        throw web::ApiError(400, "INVALID_FIELD",
                            field + " must be positive");
    if (value > kMaximumUsdCents)
        throw web::ApiError(400, "INVALID_FIELD",
                            field + " is outside the supported range");
}

void validateQuantity(std::int64_t quantity)
{
    if (quantity < 1 || quantity > kMaximumQuantity)
        throw web::ApiError(400, "INVALID_FIELD",
                            "quantity must be between 1 and 10000");
}

void requireAssetId(const std::string& assetId)
{
    if (!isUuid(assetId))
        throw web::ApiError(404, "NOT_FOUND", "Asset not found");
}

std::string assetSelectSql()
{
    return "SELECT id::text, name, description, category, "
           "COALESCE(owner_member_id::text, '') AS owner_member_id, "
           "ownership_status, condition_grade, quantity, custodian, location, "
           "acquisition_cost_usd_cents, fair_market_value_usd_cents, "
           "liquidation_value_usd_cents, status, simulated, " +
           web::sqlUtc("created_at") +
           " AS created_at FROM assets WHERE id = $1 AND organization_id = $2";
}

Json::Value assetJson(const drogon::orm::Row& row, bool privileged)
{
    Json::Value asset;
    asset["id"] = row["id"].as<std::string>();
    asset["name"] = row["name"].as<std::string>();
    asset["description"] = row["description"].as<std::string>();
    asset["category"] = row["category"].as<std::string>();
    asset["ownership_status"] = row["ownership_status"].as<std::string>();
    asset["condition_grade"] = row["condition_grade"].as<std::string>();
    asset["quantity"] = number(row["quantity"].as<std::int64_t>());
    asset["fair_market_value_usd_cents"] =
        number(row["fair_market_value_usd_cents"].as<std::int64_t>());
    asset["liquidation_value_usd_cents"] =
        number(row["liquidation_value_usd_cents"].as<std::int64_t>());
    asset["status"] = row["status"].as<std::string>();
    asset["simulated"] = row["simulated"].as<bool>();
    asset["created_at"] = row["created_at"].as<std::string>();

    if (privileged)
    {
        asset["owner_member_id"] = row["owner_member_id"].as<std::string>();
        asset["custodian"] = row["custodian"].as<std::string>();
        asset["location"] = row["location"].as<std::string>();
        asset["acquisition_cost_usd_cents"] =
            number(row["acquisition_cost_usd_cents"].as<std::int64_t>());
    }
    return asset;
}

std::string treasuryMemberId(infrastructure::Transaction& transaction,
                             const std::string& organizationId)
{
    auto rows = transaction.execSqlSync(
        "SELECT id::text FROM members "
        "WHERE organization_id = $1 AND username = '__treasury__' "
        "AND is_system = true",
        organizationId);
    if (rows.empty())
        throw std::runtime_error("treasury system member not found");
    return rows[0]["id"].as<std::string>();
}

std::string requireMemberWallet(infrastructure::Transaction& transaction,
                                const std::string& organizationId,
                                const std::string& memberId)
{
    auto rows = transaction.execSqlSync(
        "SELECT id::text FROM wallets "
        "WHERE organization_id = $1 AND owner_member_id = $2 AND kind = 'MEMBER'",
        organizationId,
        memberId);
    if (rows.empty())
        throw web::ApiError(422,
                            "SELLER_WALLET_REQUIRED",
                            "The seller does not have a member wallet");
    return rows[0]["id"].as<std::string>();
}

struct ReferencePrice
{
    std::int64_t value{0};
    std::string source;
};

ReferencePrice resolveReferencePrice(infrastructure::Transaction& transaction,
                                     const std::string& organizationId,
                                     std::int64_t explicitReference,
                                     std::int64_t openingReference)
{
    if (explicitReference > 0)
        return {explicitReference, "EXPLICIT_DMC_REFERENCE"};

    auto snapshots = transaction.execSqlSync(
        "SELECT round(dcpi_usd_cents_per_dc)::bigint AS reference "
        "FROM index_snapshots "
        "WHERE organization_id = $1 AND stale = false "
        "AND dcpi_usd_cents_per_dc IS NOT NULL "
        "ORDER BY computed_at DESC LIMIT 1",
        organizationId);
    if (!snapshots.empty())
    {
        const auto reference = snapshots[0]["reference"].as<std::int64_t>();
        if (reference > 0)
            return {reference, "INDEX_SNAPSHOT"};
    }

    if (openingReference > 0)
        return {openingReference, "OPENING_REFERENCE"};

    throw web::ApiError(
        422,
        "REFERENCE_PRICE_UNAVAILABLE",
        "No verified index snapshot or DMC opening reference is available");
}

}  // namespace

Json::Value listAssets(const AuthContext& context,
                       const std::string& status,
                       const std::string& category,
                       int limit,
                       int offset)
{
    if (!status.empty() && kAssetStatuses.count(status) == 0)
        throw web::ApiError(400, "INVALID_FIELD",
                            "status is not a recognised asset status");
    if (category.size() > 100)
        throw web::ApiError(400, "INVALID_FIELD", "category is too long");

    const std::string organizationId = context.member.organizationId;
    auto& client = infrastructure::Database::client();

    auto totals = client.execSqlSync(
        "SELECT count(*)::bigint AS total FROM assets "
        "WHERE organization_id = $1 "
        "AND ($2 = '' OR status = $2) AND ($3 = '' OR category = $3)",
        organizationId,
        status,
        category);

    auto rows = client.execSqlSync(
        "SELECT id::text, name, description, category, "
        "COALESCE(owner_member_id::text, '') AS owner_member_id, "
        "ownership_status, condition_grade, quantity, custodian, location, "
        "acquisition_cost_usd_cents, fair_market_value_usd_cents, "
        "liquidation_value_usd_cents, status, simulated, " +
            web::sqlUtc("created_at") +
            " AS created_at FROM assets WHERE organization_id = $1 "
            "AND ($2 = '' OR status = $2) AND ($3 = '' OR category = $3) "
            "ORDER BY created_at DESC, id DESC LIMIT $4::int OFFSET $5::int",
        organizationId,
        status,
        category,
        limit,
        offset);

    const bool privileged = isPrivileged(context);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(assetJson(row, privileged));

    Json::Value response;
    response["items"] = items;
    response["total"] = number(totals[0]["total"].as<std::int64_t>());
    response["limit"] = limit;
    response["offset"] = offset;
    return response;
}

Json::Value getAsset(const AuthContext& context, const std::string& assetId)
{
    requireAssetId(assetId);
    const std::string organizationId = context.member.organizationId;
    const bool privileged = isPrivileged(context);
    auto& client = infrastructure::Database::client();

    auto rows = client.execSqlSync(assetSelectSql(), assetId, organizationId);
    if (rows.empty())
        throw web::ApiError(404, "NOT_FOUND", "Asset not found");

    Json::Value response;
    response["asset"] = assetJson(rows[0], privileged);
    if (!privileged)
        return response;

    auto valuations = client.execSqlSync(
        "SELECT v.id::text, v.usd_value_cents, v.method, v.condition_grade, "
        "v.evidence, v.valued_by::text AS valued_by, "
        "COALESCE(m.username, '') AS valued_by_username, " +
            web::sqlUtc("v.created_at") +
            " AS created_at FROM asset_valuations v "
            "LEFT JOIN members m ON m.id = v.valued_by "
            "WHERE v.asset_id = $1 AND v.organization_id = $2 "
            "ORDER BY v.created_at DESC LIMIT 100",
        assetId,
        organizationId);

    Json::Value valuationList(Json::arrayValue);
    for (const auto& row : valuations)
    {
        Json::Value valuation;
        valuation["id"] = row["id"].as<std::string>();
        valuation["usd_value_cents"] =
            number(row["usd_value_cents"].as<std::int64_t>());
        valuation["method"] = row["method"].as<std::string>();
        valuation["condition_grade"] = row["condition_grade"].as<std::string>();
        valuation["evidence"] = row["evidence"].as<std::string>();
        valuation["valued_by"] = row["valued_by"].as<std::string>();
        valuation["valued_by_username"] =
            row["valued_by_username"].as<std::string>();
        valuation["created_at"] = row["created_at"].as<std::string>();
        valuationList.append(valuation);
    }
    response["valuations"] = valuationList;

    auto acquisitions = client.execSqlSync(
        "SELECT a.id::text, a.seller_member_id::text AS seller_member_id, "
        "COALESCE(m.username, '') AS seller_username, a.usd_value_cents, "
        "a.haircut_bps, a.reference_price_minor, a.dc_amount, a.procurement, "
        "a.ledger_transaction_id::text AS ledger_transaction_id, " +
            web::sqlUtc("a.created_at") +
            " AS created_at FROM asset_acquisitions a "
            "LEFT JOIN members m ON m.id = a.seller_member_id "
            "WHERE a.asset_id = $1 AND a.organization_id = $2 "
            "ORDER BY a.created_at DESC LIMIT 20",
        assetId,
        organizationId);

    Json::Value acquisitionList(Json::arrayValue);
    for (const auto& row : acquisitions)
    {
        Json::Value acquisition;
        acquisition["id"] = row["id"].as<std::string>();
        acquisition["seller_member_id"] =
            row["seller_member_id"].as<std::string>();
        acquisition["seller_username"] =
            row["seller_username"].as<std::string>();
        acquisition["usd_value_cents"] =
            number(row["usd_value_cents"].as<std::int64_t>());
        acquisition["haircut_bps"] =
            number(row["haircut_bps"].as<std::int64_t>());
        acquisition["reference_price_minor"] =
            number(row["reference_price_minor"].as<std::int64_t>());
        acquisition["dc_amount"] =
            number(row["dc_amount"].as<std::int64_t>());
        acquisition["procurement"] = row["procurement"].as<bool>();
        acquisition["ledger_transaction_id"] =
            row["ledger_transaction_id"].as<std::string>();
        acquisition["created_at"] = row["created_at"].as<std::string>();
        acquisitionList.append(acquisition);
    }
    response["acquisitions"] = acquisitionList;
    if (acquisitionList.size() > 0)
        response["acquisition_summary"] = acquisitionList[0];
    return response;
}

Json::Value registerAsset(const AuthContext& context,
                          const AssetRegistrationInput& input)
{
    requireText(input.name, "name", 200);
    requireText(input.category, "category", 100);
    requireText(input.conditionGrade, "condition_grade", 50);
    if (input.custodian.size() > 200 || input.location.size() > 200)
        throw web::ApiError(400, "INVALID_FIELD",
                            "custodian or location is too long");
    if (input.description.size() > 4000)
        throw web::ApiError(400, "INVALID_FIELD", "description is too long");
    validateQuantity(input.quantity);
    validateUsd(input.acquisitionCostUsdCents,
                "acquisition_cost_usd_cents",
                true);
    validateUsd(input.fairMarketValueUsdCents,
                "fair_market_value_usd_cents",
                true);

    std::int64_t liquidation = input.liquidationValueUsdCents;
    if (liquidation < 0)
        liquidation = input.fairMarketValueUsdCents * 70 / 100;
    validateUsd(liquidation, "liquidation_value_usd_cents", true);

    const std::string organizationId = context.member.organizationId;
    const bool simulated =
        context.member.deploymentProfile == "GAME_SIMULATION";

    return infrastructure::inTransaction([&](infrastructure::Transaction& tx) {
        auto inserted = tx.execSqlSync(
            "INSERT INTO assets "
            "(organization_id, name, description, category, owner_member_id, "
            " ownership_status, condition_grade, quantity, custodian, location, "
            " acquisition_cost_usd_cents, fair_market_value_usd_cents, "
            " liquidation_value_usd_cents, status, simulated) "
            "VALUES ($1, $2, $3, $4, NULL, 'CLUB', $5, $6, $7, $8, $9, $10, "
            "        $11, 'IN_INVENTORY', $12) RETURNING id::text",
            organizationId,
            input.name,
            input.description,
            input.category,
            input.conditionGrade,
            static_cast<int>(input.quantity),
            input.custodian,
            input.location,
            input.acquisitionCostUsdCents,
            input.fairMarketValueUsdCents,
            liquidation,
            simulated);
        const std::string assetId = inserted[0]["id"].as<std::string>();

        tx.execSqlSync(
            "INSERT INTO inventory_movements "
            "(organization_id, asset_id, from_owner_member_id, "
            " to_owner_member_id, movement_type, notes) "
            "VALUES ($1, $2, NULL, $3, 'ACQUISITION', $4)",
            organizationId,
            assetId,
            treasuryMemberId(tx, organizationId),
            "Manual registration of a club-owned asset");

        Json::Value payload;
        payload["asset_id"] = assetId;
        payload["name"] = input.name;
        payload["category"] = input.category;
        payload["quantity"] = number(input.quantity);
        payload["acquisition_cost_usd_cents"] =
            number(input.acquisitionCostUsdCents);
        payload["fair_market_value_usd_cents"] =
            number(input.fairMarketValueUsdCents);
        payload["liquidation_value_usd_cents"] = number(liquidation);
        payload["status"] = "IN_INVENTORY";
        payload["ownership_status"] = "CLUB";
        payload["simulated"] = simulated;
        infrastructure::appendAuditEvent(tx,
                                         organizationId,
                                         context.member.id,
                                         "ASSET_REGISTERED",
                                         "asset",
                                         assetId,
                                         payload);

        auto rows =
            tx.execSqlSync(assetSelectSql(), assetId, organizationId);
        Json::Value response;
        response["asset"] = assetJson(rows[0], true);
        return response;
    });
}

Json::Value recordValuation(const AuthContext& context,
                            const std::string& assetId,
                            const AssetValuationInput& input)
{
    requireAssetId(assetId);
    if (kValuationMethods.count(input.method) == 0)
        throw web::ApiError(400, "INVALID_FIELD",
                            "method is not an allowed valuation method");
    validateUsd(input.usdValueCents, "usd_value_cents", false);
    requireText(input.evidence, "evidence", 8000);
    if (input.conditionGrade.size() > 50)
        throw web::ApiError(400, "INVALID_FIELD", "condition_grade is too long");

    const std::string organizationId = context.member.organizationId;

    return infrastructure::inTransaction([&](infrastructure::Transaction& tx) {
        auto assets = tx.execSqlSync(
            "SELECT fair_market_value_usd_cents FROM assets "
            "WHERE id = $1 AND organization_id = $2 FOR UPDATE",
            assetId,
            organizationId);
        if (assets.empty())
            throw web::ApiError(404, "NOT_FOUND", "Asset not found");
        const std::int64_t previousValue =
            assets[0]["fair_market_value_usd_cents"].as<std::int64_t>();

        auto inserted = tx.execSqlSync(
            "INSERT INTO asset_valuations "
            "(organization_id, asset_id, usd_value_cents, method, "
            " condition_grade, evidence, valued_by) "
            "VALUES ($1, $2, $3, $4, $5, $6, $7) RETURNING id::text",
            organizationId,
            assetId,
            input.usdValueCents,
            input.method,
            input.conditionGrade,
            input.evidence,
            context.member.id);
        const std::string valuationId = inserted[0]["id"].as<std::string>();

        tx.execSqlSync(
            "UPDATE assets SET fair_market_value_usd_cents = $1 "
            "WHERE id = $2 AND organization_id = $3",
            input.usdValueCents,
            assetId,
            organizationId);

        Json::Value payload;
        payload["asset_id"] = assetId;
        payload["valuation_id"] = valuationId;
        payload["usd_value_cents"] = number(input.usdValueCents);
        payload["previous_fair_market_value_usd_cents"] =
            number(previousValue);
        payload["method"] = input.method;
        infrastructure::appendAuditEvent(tx,
                                         organizationId,
                                         context.member.id,
                                         "ASSET_VALUED",
                                         "asset",
                                         assetId,
                                         payload);

        auto rows =
            tx.execSqlSync(assetSelectSql(), assetId, organizationId);
        Json::Value response;
        response["asset"] = assetJson(rows[0], true);
        response["valuation_id"] = valuationId;
        return response;
    });
}

Json::Value acquireAsset(const AuthContext& context,
                         const AssetAcquisitionInput& input,
                         const std::string& idempotencyKey)
{
    web::requireRole(context, "DMC_MEMBER");
    web::requireVerifiedMfa(context);
    if (!isUuid(input.proposalId))
        throw web::ApiError(400, "INVALID_FIELD",
                            "proposal_id must be a UUID");
    requireText(input.sellerUsername, "seller_username", 100);
    requireText(input.asset.name, "asset.name", 200);
    requireText(input.asset.category, "asset.category", 100);
    requireText(input.asset.conditionGrade, "asset.condition_grade", 50);
    if (input.asset.description.size() > 4000 ||
        input.asset.custodian.size() > 200 ||
        input.asset.location.size() > 200)
        throw web::ApiError(400, "INVALID_FIELD",
                            "asset text fields are too long");
    validateQuantity(input.asset.quantity);
    validateUsd(input.usdValueCents, "usd_value_cents", false);
    if (input.haircutBps < 0 || input.haircutBps > kMaximumHaircutBps)
        throw web::ApiError(400, "INVALID_FIELD",
                            "haircut_bps must be between 0 and 5000");
    requireText(input.evidence, "evidence", 8000);

    const std::string organizationId = context.member.organizationId;
    const bool simulated =
        context.member.deploymentProfile == "GAME_SIMULATION";

    return infrastructure::inTransaction([&](infrastructure::Transaction& tx) {
        const auto existing = beginIdempotentOperation(
            tx,
            organizationId,
            context.member.id,
            "asset.acquisition",
            idempotencyKey);
        if (existing)
        {
            auto replay = tx.execSqlSync(
                "SELECT aa.id::text AS acquisition_id, "
                "       aa.asset_id::text AS asset_id, "
                "       aa.ledger_transaction_id::text AS transaction_id, "
                "       a.name AS asset_name "
                "FROM asset_acquisitions aa "
                "JOIN assets a ON a.id = aa.asset_id "
                "WHERE aa.id = $1 AND aa.organization_id = $2",
                *existing,
                organizationId);
            if (replay.empty())
                throw web::ApiError(404, "ACQUISITION_NOT_FOUND",
                                    "Acquisition not found");
            Json::Value result;
            result["idempotent_replay"] = true;
            result["acquisition"]["id"] =
                replay[0]["acquisition_id"].as<std::string>();
            result["acquisition"]["asset_id"] =
                replay[0]["asset_id"].as<std::string>();
            result["acquisition"]["ledger_transaction_id"] =
                replay[0]["transaction_id"].as<std::string>();
            result["asset"]["id"] = replay[0]["asset_id"].as<std::string>();
            result["asset"]["name"] =
                replay[0]["asset_name"].as<std::string>();
            return result;
        }

        auto sellers = tx.execSqlSync(
            "SELECT id::text, username, is_system, status FROM members "
            "WHERE organization_id = $1 AND lower(username) = lower($2) "
            "FOR UPDATE",
            organizationId,
            input.sellerUsername);
        if (sellers.empty())
            throw web::ApiError(404, "SELLER_NOT_FOUND",
                                "Seller member was not found");
        const std::string sellerId = sellers[0]["id"].as<std::string>();
        const std::string sellerUsername =
            sellers[0]["username"].as<std::string>();
        const bool systemSeller = sellers[0]["is_system"].as<bool>() ||
                                  sellerUsername == "__treasury__";
        if (systemSeller)
            throw web::ApiError(422, "SYSTEM_SELLER_FORBIDDEN",
                                "System members cannot sell assets");
        if (sellers[0]["status"].as<std::string>() != "ACTIVE")
            throw web::ApiError(422, "SELLER_INACTIVE",
                                "The seller is not an active member");
        if (sellerId == context.member.id)
            throw web::ApiError(403, "SELF_ACQUISITION_FORBIDDEN",
                                "A DMC member may not acquire their own asset");

        auto proposals = tx.execSqlSync(
            "SELECT p.kind, p.category, p.status, p.amount, "
            "       p.recipient_wallet_id::text AS recipient_wallet_id, "
            "       w.owner_member_id::text AS recipient_member_id "
            "FROM monetary_proposals p "
            "LEFT JOIN wallets w ON w.id = p.recipient_wallet_id "
            "  AND w.organization_id = p.organization_id "
            "WHERE p.id = $1 AND p.organization_id = $2 "
            "FOR UPDATE OF p",
            input.proposalId,
            organizationId);
        if (proposals.empty())
            throw web::ApiError(404, "PROPOSAL_NOT_FOUND",
                                "Acquisition proposal not found");
        if (proposals[0]["kind"].as<std::string>() != "ASSET_ACQUISITION" ||
            proposals[0]["category"].as<std::string>() != "ASSET_ACQUISITION" ||
            proposals[0]["status"].as<std::string>() != "APPROVED")
            throw web::ApiError(
                409,
                "PROPOSAL_NOT_APPROVED",
                "The acquisition proposal is not approved for execution");
        if (proposals[0]["recipient_member_id"].isNull() ||
            proposals[0]["recipient_member_id"].as<std::string>() != sellerId)
            throw web::ApiError(
                409,
                "PROPOSAL_RECIPIENT_MISMATCH",
                "The approved proposal names a different seller");
        auto used = tx.execSqlSync(
            "SELECT 1 FROM asset_acquisitions WHERE proposal_id = $1",
            input.proposalId);
        if (!used.empty())
            throw web::ApiError(409, "PROPOSAL_ALREADY_EXECUTED",
                                "This acquisition proposal was already used");
        const std::int64_t approvedAmount =
            proposals[0]["amount"].isNull()
                ? 0
                : proposals[0]["amount"].as<std::int64_t>();

        auto settings = tx.execSqlSync(
            "SELECT procurement_budget_usd_cents, "
            "opening_reference_usd_cents_per_dc "
            "FROM organization_settings WHERE organization_id = $1 "
            "FOR UPDATE",
            organizationId);
        if (settings.empty())
            throw web::ApiError(422, "SETTINGS_UNAVAILABLE",
                                "Organization settings are not configured");
        const std::int64_t procurementBudget =
            settings[0]["procurement_budget_usd_cents"].as<std::int64_t>();
        const std::int64_t openingReference =
            settings[0]["opening_reference_usd_cents_per_dc"].as<std::int64_t>();

        const ReferencePrice reference = resolveReferencePrice(
            tx,
            organizationId,
            0,
            openingReference);
        const std::int64_t referencePrice = reference.value;

        if (input.procurement)
        {
            auto spentRows = tx.execSqlSync(
                "SELECT COALESCE(sum(usd_value_cents), 0)::bigint AS spent "
                "FROM asset_acquisitions "
                "WHERE organization_id = $1 AND procurement = true",
                organizationId);
            const std::int64_t spent =
                spentRows[0]["spent"].as<std::int64_t>();
            if (spent + input.usdValueCents > procurementBudget)
                throw web::ApiError(
                    422,
                    "PROCUREMENT_BUDGET_EXCEEDED",
                    "The acquisition would exceed the procurement budget");
        }

        MinorUnits offer = 0;
        try
        {
            offer = domain::calculateAcquisitionOffer(
                input.usdValueCents, input.haircutBps, referencePrice);
        }
        catch (const std::invalid_argument& error)
        {
            throw web::ApiError(422, "OFFER_CALCULATION_FAILED", error.what());
        }

        const std::int64_t liquidation =
            input.usdValueCents * 70 / 100;

        if (approvedAmount != offer)
            throw web::ApiError(
                409,
                "PROPOSAL_AMOUNT_MISMATCH",
                "The approved proposal amount does not match the calculated "
                "DC offer");

        auto asset = tx.execSqlSync(
            "INSERT INTO assets "
            "(organization_id, name, description, category, owner_member_id, "
            " ownership_status, condition_grade, quantity, custodian, location, "
            " acquisition_cost_usd_cents, fair_market_value_usd_cents, "
            " liquidation_value_usd_cents, status, simulated) "
            "VALUES ($1, $2, $3, $4, NULL, 'CLUB', $5, $6, $7, $8, $9, $9, "
            "        $10, 'IN_INVENTORY', $11) RETURNING id::text",
            organizationId,
            input.asset.name,
            input.asset.description,
            input.asset.category,
            input.asset.conditionGrade,
            static_cast<int>(input.asset.quantity),
            input.asset.custodian,
            input.asset.location,
            input.usdValueCents,
            liquidation,
            simulated);
        const std::string assetId = asset[0]["id"].as<std::string>();

        auto valuation = tx.execSqlSync(
            "INSERT INTO asset_valuations "
            "(organization_id, asset_id, usd_value_cents, method, "
            " condition_grade, evidence, valued_by) "
            "VALUES ($1, $2, $3, 'DMC_OPENING', $4, $5, $6) RETURNING id::text",
            organizationId,
            assetId,
            input.usdValueCents,
            input.asset.conditionGrade,
            input.evidence,
            context.member.id);
        const std::string valuationId =
            valuation[0]["id"].as<std::string>();

        const std::string issuanceWallet =
            systemWalletId(tx, organizationId, "ISSUANCE_CONTROL");
        const std::string sellerWallet =
            requireMemberWallet(tx, organizationId, sellerId);
        // The member already accepted the club offer off-system; this call
        // records the completed DMC-authorised acquisition and issuance.
        const std::string ledgerTransactionId = postLedgerTransaction(
            tx,
            {organizationId,
             "ISSUANCE",
             "Asset acquisition: " + input.asset.name,
             "asset",
             assetId,
             context.member.id,
             {{issuanceWallet, -offer}, {sellerWallet, offer}}});

        auto acquisition = tx.execSqlSync(
            "INSERT INTO asset_acquisitions "
            "(organization_id, asset_id, seller_member_id, usd_value_cents, "
            " haircut_bps, reference_price_minor, dc_amount, procurement, "
            " ledger_transaction_id, approved_by, proposal_id) "
            "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11) "
            "RETURNING id::text",
            organizationId,
            assetId,
            sellerId,
            input.usdValueCents,
            input.haircutBps,
            referencePrice,
            offer,
            input.procurement,
            ledgerTransactionId,
            context.member.id,
            input.proposalId);
        const std::string acquisitionId =
            acquisition[0]["id"].as<std::string>();

        auto executed = tx.execSqlSync(
            "UPDATE monetary_proposals SET status = 'EXECUTED', "
            "executed_transaction_id = $3, "
            "decided_at = COALESCE(decided_at, now()) "
            "WHERE id = $1 AND organization_id = $2 AND status = 'APPROVED' "
            "RETURNING id::text",
            input.proposalId,
            organizationId,
            ledgerTransactionId);
        if (executed.empty())
            throw std::runtime_error("acquisition proposal execution failed");
        completeIdempotentOperation(tx,
                                    organizationId,
                                    context.member.id,
                                    "asset.acquisition",
                                    idempotencyKey,
                                    acquisitionId);

        const std::string treasuryId =
            treasuryMemberId(tx, organizationId);
        tx.execSqlSync(
            "INSERT INTO inventory_movements "
            "(organization_id, asset_id, from_owner_member_id, "
            " to_owner_member_id, movement_type, notes) "
            "VALUES ($1, $2, $3, $4, 'ACQUISITION', $5)",
            organizationId,
            assetId,
            sellerId,
            treasuryId,
            "DMC-authorised acquisition from member offer");

        Json::Value payload;
        payload["asset_id"] = assetId;
        payload["asset_name"] = input.asset.name;
        payload["category"] = input.asset.category;
        payload["quantity"] = number(input.asset.quantity);
        payload["acquisition_id"] = acquisitionId;
        payload["valuation_id"] = valuationId;
        payload["seller_member_id"] = sellerId;
        payload["seller_username"] = sellerUsername;
        payload["usd_value_cents"] = number(input.usdValueCents);
        payload["fair_market_value_usd_cents"] =
            number(input.usdValueCents);
        payload["liquidation_value_usd_cents"] = number(liquidation);
        payload["haircut_bps"] = input.haircutBps;
        payload["reference_price_usd_cents_per_dc"] = number(referencePrice);
        payload["reference_price_source"] = reference.source;
        payload["dc_amount"] = number(offer);
        payload["procurement"] = input.procurement;
        payload["simulated"] = simulated;
        payload["ledger_transaction_id"] = ledgerTransactionId;
        payload["proposal_id"] = input.proposalId;
        infrastructure::appendAuditEvent(tx,
                                         organizationId,
                                         context.member.id,
                                         "ASSET_ACQUIRED",
                                         "asset",
                                         assetId,
                                         payload);

        auto rows =
            tx.execSqlSync(assetSelectSql(), assetId, organizationId);
        Json::Value response;
        response["asset"] = assetJson(rows[0], true);
        response["acquisition"]["id"] = acquisitionId;
        response["acquisition"]["proposal_id"] = input.proposalId;
        response["acquisition"]["seller_member_id"] = sellerId;
        response["acquisition"]["seller_username"] = sellerUsername;
        response["acquisition"]["usd_value_cents"] =
            number(input.usdValueCents);
        response["acquisition"]["haircut_bps"] = input.haircutBps;
        response["acquisition"]["reference_price_minor"] = number(referencePrice);
        response["acquisition"]["dc_amount"] = number(offer);
        response["acquisition"]["procurement"] = input.procurement;
        response["acquisition"]["ledger_transaction_id"] =
            ledgerTransactionId;
        response["dc_amount"] = number(offer);
        response["reference_price_usd_cents_per_dc"] = number(referencePrice);
        return response;
    });
}

Json::Value inventorySummary(const AuthContext& context)
{
    const std::string organizationId = context.member.organizationId;
    const bool privileged = isPrivileged(context);
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT category, count(*)::bigint AS asset_count, "
        "COALESCE(sum(quantity), 0)::bigint AS total_quantity, "
        "COALESCE(sum(acquisition_cost_usd_cents), 0)::bigint "
        "  AS acquisition_cost_usd_cents, "
        "COALESCE(sum(fair_market_value_usd_cents), 0)::bigint "
        "  AS fair_market_value_usd_cents, "
        "COALESCE(sum(liquidation_value_usd_cents), 0)::bigint "
        "  AS liquidation_value_usd_cents "
        "FROM assets WHERE organization_id = $1 "
        "AND ownership_status = 'CLUB' AND status <> 'DISPOSED' "
        "GROUP BY category ORDER BY category",
        organizationId);

    Json::Value categories(Json::arrayValue);
    std::int64_t totalAssetCount = 0;
    std::int64_t totalQuantity = 0;
    std::int64_t totalCost = 0;
    std::int64_t totalFairValue = 0;
    std::int64_t totalLiquidation = 0;

    for (const auto& row : rows)
    {
        const std::int64_t assetCount =
            row["asset_count"].as<std::int64_t>();
        const std::int64_t quantity =
            row["total_quantity"].as<std::int64_t>();
        const std::int64_t cost =
            row["acquisition_cost_usd_cents"].as<std::int64_t>();
        const std::int64_t fairValue =
            row["fair_market_value_usd_cents"].as<std::int64_t>();
        const std::int64_t liquidation =
            row["liquidation_value_usd_cents"].as<std::int64_t>();
        totalAssetCount += assetCount;
        totalQuantity += quantity;
        totalCost += cost;
        totalFairValue += fairValue;
        totalLiquidation += liquidation;

        Json::Value category;
        category["category"] = row["category"].as<std::string>();
        category["asset_count"] = number(assetCount);
        category["total_quantity"] = number(quantity);
        category["fair_market_value_usd_cents"] = number(fairValue);
        category["liquidation_value_usd_cents"] = number(liquidation);
        if (privileged)
            category["acquisition_cost_usd_cents"] = number(cost);
        categories.append(category);
    }

    Json::Value totals;
    totals["asset_count"] = number(totalAssetCount);
    totals["total_quantity"] = number(totalQuantity);
    totals["fair_market_value_usd_cents"] = number(totalFairValue);
    totals["liquidation_value_usd_cents"] = number(totalLiquidation);
    if (privileged)
        totals["acquisition_cost_usd_cents"] = number(totalCost);

    Json::Value response;
    response["categories"] = categories;
    response["totals"] = totals;
    return response;
}

}  // namespace dcms::application
