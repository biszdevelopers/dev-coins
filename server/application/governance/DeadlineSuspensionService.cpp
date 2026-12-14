#include "application/governance/DeadlineSuspensionService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <set>
#include <string>

#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application
{
namespace
{

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");
const std::regex kIsoTimestampPattern(
    R"(^\d{4}-(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01])([T ]([01]\d|2[0-3]):[0-5]\d(:[0-5]\d(\.\d{1,9})?)?(Z|[+-]([01]\d|2[0-3]):?[0-5]\d)?)?$)");
const std::set<std::string> kScopes = {
    "ORGANIZATION", "BOUNTY", "MILESTONE", "INDIVIDUAL"};

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

Json::Value nullable(const drogon::orm::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

Json::Value suspensionJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["scope"] = row["scope"].as<std::string>();
    item["member_id"] = nullable(row, "member_id");
    item["member"] = nullable(row, "member");
    item["reference_type"] = row["reference_type"].as<std::string>();
    item["reference_id"] = nullable(row, "reference_id");
    item["original_deadline"] = row["original_deadline"].as<std::string>();
    item["revised_deadline"] = row["revised_deadline"].as<std::string>();
    item["reason"] = row["reason"].as<std::string>();
    item["authorized_by"] = row["authorized_by"].as<std::string>();
    item["announced_at"] = row["announced_at"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    return item;
}

std::string suspensionSelect()
{
    return "SELECT s.id::text AS id, s.scope, s.member_id::text AS member_id, "
           "m.username AS member, s.reference_type, s.reference_id::text AS reference_id, "
           "s.original_deadline::text AS original_deadline, "
           "s.revised_deadline::text AS revised_deadline, s.reason, "
           "authorizer.username AS authorized_by, "
           "s.announced_at::text AS announced_at, s.created_at::text AS created_at "
           "FROM deadline_suspensions s "
           "JOIN members authorizer ON authorizer.id = s.authorized_by "
           "LEFT JOIN members m ON m.id = s.member_id ";
}

}  // namespace

Json::Value DeadlineSuspensionService::list(const AuthContext& context)
{
    auto rows = infrastructure::Database::client().execSqlSync(
        suspensionSelect() +
            "WHERE s.organization_id = $1 ORDER BY s.created_at DESC LIMIT 200",
        context.member.organizationId);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(suspensionJson(row));
    Json::Value result;
    result["items"] = items;
    result["can_manage"] = context.member.hasRole("ADMIN");
    return result;
}

Json::Value DeadlineSuspensionService::create(const AuthContext& context,
                                              const Json::Value& body)
{
    if (!context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator may record a deadline suspension");
    web::requireVerifiedMfa(context);
    const std::string scope = upperCopy(web::requireString(body, "scope", 30));
    if (kScopes.count(scope) == 0)
        throw web::ApiError(400, "INVALID_FIELD", "invalid suspension scope");
    std::string memberId;
    if (scope == "INDIVIDUAL")
    {
        memberId = web::requireString(body, "member_id", 36);
        if (!std::regex_match(memberId, kIdPattern))
            throw web::ApiError(400, "INVALID_FIELD", "invalid member id");
    }
    std::string referenceType;
    std::string referenceId;
    if (scope == "BOUNTY" || scope == "MILESTONE")
    {
        referenceType = scope;
        referenceId = web::requireString(body, "reference_id", 36);
        if (!std::regex_match(referenceId, kIdPattern))
            throw web::ApiError(400, "INVALID_FIELD",
                                "invalid obligation reference");
    }
    const std::string original =
        web::requireString(body, "original_deadline", 40);
    const std::string revised =
        web::requireString(body, "revised_deadline", 40);
    for (const auto* value : {&original, &revised})
        if (!std::regex_match(*value, kIsoTimestampPattern))
            throw web::ApiError(400, "INVALID_FIELD",
                                "deadlines must use ISO 8601");
    const std::string reason = web::requireString(body, "reason", 5000);
    if (reason.size() < 20)
        throw web::ApiError(422, "INVALID_FIELD",
                            "The reason must be at least 20 characters");

    auto check = infrastructure::Database::client().execSqlSync(
        "SELECT ($2::timestamptz > $1::timestamptz) AS ordered, "
        "($2::timestamptz > now()) AS future",
        original,
        revised);
    if (check.empty() || !check[0]["ordered"].as<bool>() ||
        !check[0]["future"].as<bool>())
        throw web::ApiError(422, "INVALID_FIELD",
                            "revised_deadline must be after the original and in the future");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            if (!memberId.empty())
            {
                auto member = transaction.execSqlSync(
                    "SELECT 1 FROM members WHERE id = $1 AND organization_id = $2 "
                    "AND status = 'ACTIVE'",
                    memberId,
                    context.member.organizationId);
                if (member.empty())
                    throw web::ApiError(404, "MEMBER_NOT_FOUND",
                                        "Active member not found");
            }
            auto inserted = transaction.execSqlSync(
                "INSERT INTO deadline_suspensions "
                "(organization_id, scope, member_id, reference_type, reference_id, "
                " original_deadline, revised_deadline, reason, authorized_by) "
                "VALUES ($1, $2, NULLIF($3, '')::uuid, $4, "
                "        NULLIF($5, '')::uuid, $6::timestamptz, "
                "        $7::timestamptz, $8, $9) "
                "RETURNING id::text AS id",
                context.member.organizationId,
                scope,
                memberId,
                referenceType,
                referenceId,
                original,
                revised,
                reason,
                context.member.id);
            if (inserted.empty())
                throw web::ApiError(500, "SUSPENSION_FAILED",
                                    "Could not record the suspension");
            Json::Value payload;
            payload["suspension_id"] = inserted[0]["id"].as<std::string>();
            payload["scope"] = scope;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "DEADLINE_SUSPENSION_RECORDED",
                                             "deadline_suspension",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);
            auto rows = transaction.execSqlSync(
                suspensionSelect() + "WHERE s.id = $1",
                inserted[0]["id"].as<std::string>());
            return suspensionJson(rows[0]);
        });
}

}  // namespace dcms::application
