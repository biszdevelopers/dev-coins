#include "application/treasury/AssetLifecycleService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <set>
#include <string>

#include "application/notification/NotificationService.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application
{
namespace
{

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");
const std::set<std::string> kKinds = {
    "INSPECTION", "CUSTODY_TRANSFER", "CONDITION_CHANGE", "DAMAGE",
    "LOSS", "RECONCILIATION", "DEPRECIATION"};

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

bool treasuryAdmin(const AuthContext& context)
{
    return context.member.hasRole("ADMIN") ||
           context.member.hasRole("MARKET_ADMIN");
}

void requireTreasuryAdmin(const AuthContext& context)
{
    if (!treasuryAdmin(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "A treasury administrator role is required");
}

Json::Value nullable(const drogon::orm::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

Json::Value eventJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["kind"] = row["kind"].as<std::string>();
    item["note"] = row["note"].as<std::string>();
    item["evidence"] = row["evidence"].as<std::string>();
    item["from_condition"] = row["from_condition"].as<std::string>();
    item["to_condition"] = row["to_condition"].as<std::string>();
    item["from_custodian"] = row["from_custodian"].as<std::string>();
    item["to_custodian"] = row["to_custodian"].as<std::string>();
    item["from_location"] = row["from_location"].as<std::string>();
    item["to_location"] = row["to_location"].as<std::string>();
    item["quantity_delta"] = row["quantity_delta"].as<int>();
    item["value_delta_usd_cents"] =
        static_cast<Json::Int64>(row["value_delta_usd_cents"].as<std::int64_t>());
    item["actor"] = row["actor"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    return item;
}

std::string eventSelect()
{
    return "SELECT e.id::text AS id, e.kind, e.note, e.evidence, "
           "e.from_condition, e.to_condition, e.from_custodian, e.to_custodian, "
           "e.from_location, e.to_location, e.quantity_delta, "
           "e.value_delta_usd_cents, m.username AS actor, "
           "e.created_at::text AS created_at "
           "FROM asset_events e JOIN members m ON m.id = e.actor_member_id ";
}

Json::Value disposalJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["asset_id"] = row["asset_id"].as<std::string>();
    item["asset_name"] = row["asset_name"].as<std::string>();
    item["proposed_by"] = row["proposed_by"].as<std::string>();
    item["reason"] = row["reason"].as<std::string>();
    item["expected_proceeds_usd_cents"] = static_cast<Json::Int64>(
        row["expected_proceeds_usd_cents"].as<std::int64_t>());
    item["status"] = row["status"].as<std::string>();
    item["approved_by"] = nullable(row, "approved_by");
    item["decision_note"] = row["decision_note"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["decided_at"] = nullable(row, "decided_at");
    return item;
}

std::string disposalSelect()
{
    return "SELECT d.id::text AS id, d.asset_id::text AS asset_id, a.name AS asset_name, "
           "proposer.username AS proposed_by, d.reason, "
           "d.expected_proceeds_usd_cents, d.status, "
           "approver.username AS approved_by, d.decision_note, "
           "d.created_at::text AS created_at, d.decided_at::text AS decided_at "
           "FROM asset_disposals d "
           "JOIN assets a ON a.id = d.asset_id "
           "JOIN members proposer ON proposer.id = d.proposed_by "
           "LEFT JOIN members approver ON approver.id = d.approved_by ";
}

}  // namespace

Json::Value AssetLifecycleService::events(const AuthContext& context,
                                          const std::string& assetId)
{
    if (!std::regex_match(assetId, kIdPattern))
        throw web::ApiError(404, "ASSET_NOT_FOUND", "Asset not found");
    auto rows = infrastructure::Database::client().execSqlSync(
        eventSelect() +
            "WHERE e.organization_id = $1 AND e.asset_id = $2 "
            "ORDER BY e.created_at DESC LIMIT 200",
        context.member.organizationId,
        assetId);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(eventJson(row));
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value AssetLifecycleService::recordEvent(
    const AuthContext& context,
    const std::string& assetId,
    const Json::Value& body)
{
    requireTreasuryAdmin(context);
    if (!std::regex_match(assetId, kIdPattern))
        throw web::ApiError(404, "ASSET_NOT_FOUND", "Asset not found");
    const std::string kind = upperCopy(web::requireString(body, "kind", 40));
    if (kKinds.count(kind) == 0)
        throw web::ApiError(400, "INVALID_FIELD",
                            "invalid asset event kind");
    const std::string note = web::optionalString(body, "note");
    const std::string evidence = web::optionalString(body, "evidence");
    if ((kind == "INSPECTION" || kind == "DAMAGE" || kind == "LOSS") &&
        note.size() < 10)
        throw web::ApiError(422, "INVALID_FIELD",
                            "The note must be at least 10 characters");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT id::text AS id, condition_grade, custodian, location, "
                "quantity, fair_market_value_usd_cents, status, ownership_status "
                "FROM assets WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                assetId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "ASSET_NOT_FOUND", "Asset not found");
            const auto& asset = rows[0];
            const std::string fromCondition =
                asset["condition_grade"].as<std::string>();
            const std::string fromCustodian = asset["custodian"].as<std::string>();
            const std::string fromLocation = asset["location"].as<std::string>();
            const int fromQuantity = asset["quantity"].as<int>();
            const long long fromValue =
                asset["fair_market_value_usd_cents"].as<long long>();
            const std::string fromStatus = asset["status"].as<std::string>();

            std::string toCondition = fromCondition;
            std::string toCustodian = fromCustodian;
            std::string toLocation = fromLocation;
            int toQuantity = fromQuantity;
            long long toValue = fromValue;
            std::string toStatus = fromStatus;

            if (kind == "CUSTODY_TRANSFER")
            {
                toCustodian = web::requireString(body, "to_custodian", 200);
                toLocation = web::optionalString(body, "to_location", toLocation);
            }
            else if (kind == "CONDITION_CHANGE" || kind == "DAMAGE")
            {
                toCondition = web::requireString(body, "to_condition", 80);
            }
            else if (kind == "LOSS")
            {
                const std::int64_t lost = web::requireInt64(body, "quantity", 1);
                if (lost > fromQuantity)
                    throw web::ApiError(422, "INVALID_FIELD",
                                        "The lost quantity exceeds the recorded quantity");
                toQuantity = fromQuantity - static_cast<int>(lost);
                if (toQuantity == 0)
                    toStatus = "LOST";
            }
            else if (kind == "RECONCILIATION")
            {
                const std::int64_t counted =
                    web::requireInt64(body, "counted_quantity", 0);
                if (counted > 1000000)
                    throw web::ApiError(422, "INVALID_FIELD",
                                        "counted quantity is too large");
                toQuantity = static_cast<int>(counted);
                if (toQuantity == 0)
                    toStatus = "LOST";
            }
            else if (kind == "DEPRECIATION")
            {
                if (!body["value_delta_usd_cents"].isInt64() &&
                    !body["value_delta_usd_cents"].isInt())
                    throw web::ApiError(400, "INVALID_FIELD",
                                        "value_delta_usd_cents must be an integer");
                const std::int64_t delta =
                    body["value_delta_usd_cents"].asInt64();
                toValue = std::max<long long>(0, fromValue + delta);
            }

            transaction.execSqlSync(
                "UPDATE assets SET condition_grade = $2, custodian = $3, "
                "location = $4, quantity = $5, fair_market_value_usd_cents = $6, "
                "status = $7 WHERE id = $1",
                assetId,
                toCondition,
                toCustodian,
                toLocation,
                toQuantity,
                toValue,
                toStatus);
            auto inserted = transaction.execSqlSync(
                "INSERT INTO asset_events "
                "(organization_id, asset_id, kind, note, evidence, "
                " from_condition, to_condition, from_custodian, to_custodian, "
                " from_location, to_location, quantity_delta, "
                " value_delta_usd_cents, actor_member_id) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7, $8, $9, $10, $11, $12, $13, $14) "
                "RETURNING id::text AS id",
                context.member.organizationId,
                assetId,
                kind,
                note,
                evidence,
                fromCondition,
                toCondition,
                fromCustodian,
                toCustodian,
                fromLocation,
                toLocation,
                toQuantity - fromQuantity,
                toValue - fromValue,
                context.member.id);
            Json::Value payload;
            payload["asset_id"] = assetId;
            payload["event_id"] = inserted[0]["id"].as<std::string>();
            payload["kind"] = kind;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "ASSET_EVENT_RECORDED",
                                             "asset",
                                             assetId,
                                             payload);
            auto result = transaction.execSqlSync(
                eventSelect() + "WHERE e.id = $1",
                inserted[0]["id"].as<std::string>());
            return eventJson(result[0]);
        });
}

Json::Value AssetLifecycleService::disposals(const AuthContext& context)
{
    requireTreasuryAdmin(context);
    auto rows = infrastructure::Database::client().execSqlSync(
        disposalSelect() +
            "WHERE d.organization_id = $1 "
            "ORDER BY (d.status = 'PROPOSED') DESC, d.created_at DESC LIMIT 200",
        context.member.organizationId);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(disposalJson(row));
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value AssetLifecycleService::proposeDisposal(
    const AuthContext& context,
    const std::string& assetId,
    const Json::Value& body)
{
    requireTreasuryAdmin(context);
    if (!std::regex_match(assetId, kIdPattern))
        throw web::ApiError(404, "ASSET_NOT_FOUND", "Asset not found");
    const std::string reason = web::requireString(body, "reason", 5000);
    if (reason.size() < 20)
        throw web::ApiError(422, "INVALID_FIELD",
                            "The disposal reason must be at least 20 characters");
    const std::int64_t proceeds =
        web::optionalInt64(body, "expected_proceeds_usd_cents", 0);
    if (proceeds < 0)
        throw web::ApiError(422, "INVALID_FIELD",
                            "expected proceeds cannot be negative");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto asset = transaction.execSqlSync(
                "SELECT id::text AS id, ownership_status, status "
                "FROM assets WHERE id = $1 AND organization_id = $2 FOR UPDATE",
                assetId,
                context.member.organizationId);
            if (asset.empty())
                throw web::ApiError(404, "ASSET_NOT_FOUND", "Asset not found");
            if (asset[0]["ownership_status"].as<std::string>() != "CLUB")
                throw web::ApiError(422, "ASSET_NOT_CLUB_OWNED",
                                    "Only Club-owned assets can be disposed");
            if (asset[0]["status"].as<std::string>() == "DISPOSED" ||
                asset[0]["status"].as<std::string>() == "LOST")
                throw web::ApiError(409, "ASSET_NOT_DISPOSABLE",
                                    "The asset is already disposed or lost");
            auto inserted = transaction.execSqlSync(
                "INSERT INTO asset_disposals "
                "(organization_id, asset_id, proposed_by, reason, "
                " expected_proceeds_usd_cents) "
                "VALUES ($1, $2, $3, $4, $5) RETURNING id::text AS id",
                context.member.organizationId,
                assetId,
                context.member.id,
                reason,
                proceeds);
            if (inserted.empty())
                throw web::ApiError(500, "DISPOSAL_FAILED",
                                    "Could not record the disposal proposal");
            Json::Value payload;
            payload["disposal_id"] = inserted[0]["id"].as<std::string>();
            payload["asset_id"] = assetId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "ASSET_DISPOSAL_PROPOSED",
                                             "asset_disposal",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);
            auto rows = transaction.execSqlSync(
                disposalSelect() + "WHERE d.id = $1",
                inserted[0]["id"].as<std::string>());
            return disposalJson(rows[0]);
        });
}

Json::Value AssetLifecycleService::decideDisposal(
    const AuthContext& context,
    const std::string& disposalId,
    const Json::Value& body)
{
    if (!context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator may authorize disposal");
    web::requireVerifiedMfa(context);
    if (!std::regex_match(disposalId, kIdPattern))
        throw web::ApiError(404, "DISPOSAL_NOT_FOUND",
                            "Disposal proposal not found");
    const std::string decision =
        upperCopy(web::requireString(body, "decision", 20));
    if (decision != "APPROVED" && decision != "REJECTED")
        throw web::ApiError(400, "INVALID_FIELD",
                            "decision must be APPROVED or REJECTED");
    const std::string note = web::requireString(body, "note", 2000);
    if (note.size() < 10)
        throw web::ApiError(422, "INVALID_FIELD",
                            "The decision note must be at least 10 characters");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT id::text AS id, asset_id::text AS asset_id, "
                "proposed_by::text AS proposed_by, status "
                "FROM asset_disposals WHERE id = $1 AND organization_id = $2 "
                "FOR UPDATE",
                disposalId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "DISPOSAL_NOT_FOUND",
                                    "Disposal proposal not found");
            if (rows[0]["status"].as<std::string>() != "PROPOSED")
                throw web::ApiError(409, "DISPOSAL_ALREADY_DECIDED",
                                    "The disposal proposal has already been decided");
            if (rows[0]["proposed_by"].as<std::string>() == context.member.id)
                throw web::ApiError(403, "SELF_REVIEW_FORBIDDEN",
                                    "A member may not authorize their own disposal proposal");
            transaction.execSqlSync(
                "UPDATE asset_disposals SET status = $2, approved_by = $3, "
                "decision_note = $4, decided_at = now() WHERE id = $1",
                disposalId,
                decision,
                context.member.id,
                note);
            if (decision == "APPROVED")
            {
                transaction.execSqlSync(
                    "UPDATE assets SET status = 'DISPOSED' WHERE id = $1",
                    rows[0]["asset_id"].as<std::string>());
            }
            Json::Value payload;
            payload["disposal_id"] = disposalId;
            payload["decision"] = decision;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "ASSET_DISPOSAL_DECIDED",
                                             "asset_disposal",
                                             disposalId,
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                rows[0]["proposed_by"].as<std::string>(),
                "ASSET",
                "Disposal proposal decided",
                decision + ": " + note,
                "asset_disposal",
                disposalId);
            auto updated = transaction.execSqlSync(
                disposalSelect() + "WHERE d.id = $1", disposalId);
            return disposalJson(updated[0]);
        });
}

}  // namespace dcms::application
