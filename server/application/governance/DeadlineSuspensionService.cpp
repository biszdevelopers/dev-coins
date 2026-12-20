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
#include "infrastructure/database/repositories/DeadlineSuspensionServiceRepository.h"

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

Json::Value nullable(const dcms::infrastructure::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

Json::Value suspensionJson(const dcms::infrastructure::Row& row)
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


}  // namespace

Json::Value DeadlineSuspensionService::list(const AuthContext& context)
{
    auto rows = infrastructure::repositories::DeadlineSuspensionServiceRepository::query1(infrastructure::Database::client(), context.member.organizationId);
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

    auto check = infrastructure::repositories::DeadlineSuspensionServiceRepository::selectQuery2(infrastructure::Database::client(), original, revised);
    if (check.empty() || !check[0]["ordered"].as<bool>() ||
        !check[0]["future"].as<bool>())
        throw web::ApiError(422, "INVALID_FIELD",
                            "revised_deadline must be after the original and in the future");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            if (!memberId.empty())
            {
                auto member = infrastructure::repositories::DeadlineSuspensionServiceRepository::selectMembers(transaction, memberId, context.member.organizationId);
                if (member.empty())
                    throw web::ApiError(404, "MEMBER_NOT_FOUND",
                                        "Active member not found");
            }
            if (scope == "BOUNTY")
            {
                auto bounty = infrastructure::repositories::DeadlineSuspensionServiceRepository::selectReferences(transaction, referenceId, context.member.organizationId);
                if (bounty.empty())
                    throw web::ApiError(404, "BOUNTY_NOT_FOUND",
                                        "Bounty not found");
            }
            else if (scope == "MILESTONE")
            {
                auto milestone = infrastructure::repositories::DeadlineSuspensionServiceRepository::selectMilestones(transaction, referenceId, context.member.organizationId);
                if (milestone.empty())
                    throw web::ApiError(404, "MILESTONE_NOT_FOUND",
                                        "Milestone not found");
            }
            auto inserted = infrastructure::repositories::DeadlineSuspensionServiceRepository::insertDeadlineSuspensions(transaction, context.member.organizationId, scope, memberId, referenceType, referenceId, original, revised, reason, context.member.id);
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
            auto rows = infrastructure::repositories::DeadlineSuspensionServiceRepository::query5(transaction, inserted[0]["id"].as<std::string>());
            return suspensionJson(rows[0]);
        });
}

}  // namespace dcms::application
