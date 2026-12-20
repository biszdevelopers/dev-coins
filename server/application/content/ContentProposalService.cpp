#include "application/content/ContentProposalService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <set>
#include <string>

#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/ContentProposalServiceRepository.h"

namespace dcms::application
{
namespace
{

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");
const std::regex kIsoTimestampPattern(
    R"(^\d{4}-(0[1-9]|1[0-2])-(0[1-9]|[12]\d|3[01])([T ]([01]\d|2[0-3]):[0-5]\d(:[0-5]\d(\.\d{1,9})?)?(Z|[+-]([01]\d|2[0-3]):?[0-5]\d)?)?$)");
const std::set<std::string> kKinds = {
    "CARD_ART", "ARTWORK", "EDUCATIONAL_ENTRY", "CAMPAIGN_CHAPTER",
    "GAME_SCENARIO", "MECHANIC", "COSMETIC", "CHALLENGE", "BALANCE_CHANGE"};
const std::set<std::string> kDifficulties = {
    "INTRO", "STANDARD", "ADVANCED", "EXPERT"};

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
}

bool reviewer(const AuthContext& context)
{
    return context.member.hasRole("ADMIN") ||
           context.member.hasRole("BOUNTY_REVIEWER");
}

Json::Value nullable(const dcms::infrastructure::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

Json::Value proposalJson(const dcms::infrastructure::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["kind"] = row["kind"].as<std::string>();
    item["title"] = row["title"].as<std::string>();
    item["description"] = row["description"].as<std::string>();
    item["license"] = row["license"].as<std::string>();
    item["attribution"] = row["attribution"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["author"] = row["author"].as<std::string>();
    item["author_id"] = row["author_id"].as<std::string>();
    item["reviewer"] = nullable(row, "reviewer");
    item["decision_note"] = row["decision_note"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["decided_at"] = nullable(row, "decided_at");
    item["bounty_id"] = nullable(row, "bounty_id");
    item["bounty_status"] = nullable(row, "bounty_status");
    return item;
}


}  // namespace

Json::Value ContentProposalService::list(const AuthContext& context)
{
    const bool canReview = reviewer(context);
    auto rows = infrastructure::repositories::ContentProposalServiceRepository::query1(infrastructure::Database::client(), context.member.organizationId, canReview, context.member.id);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(proposalJson(row));
    Json::Value result;
    result["items"] = items;
    result["can_review"] = canReview;
    return result;
}

Json::Value ContentProposalService::create(const AuthContext& context,
                                           const Json::Value& body)
{
    const std::string kind =
        upperCopy(web::requireString(body, "kind", 40));
    if (kKinds.count(kind) == 0)
        throw web::ApiError(400, "INVALID_FIELD", "invalid content kind");
    const std::string title = web::requireString(body, "title", 200);
    const std::string description =
        web::requireString(body, "description", 20000);
    const std::string license = web::optionalString(body, "license");
    const std::string attribution = web::optionalString(body, "attribution");
    if (license.size() > 200 || attribution.size() > 200)
        throw web::ApiError(400, "INVALID_FIELD",
                            "license and attribution are limited to 200 characters");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto inserted = infrastructure::repositories::ContentProposalServiceRepository::insertContentProposals(transaction, context.member.organizationId, context.member.id, kind, title, description, license, attribution);
            if (inserted.empty())
                throw web::ApiError(500, "PROPOSAL_FAILED",
                                    "Could not record the proposal");
            Json::Value payload;
            payload["proposal_id"] = inserted[0]["id"].as<std::string>();
            payload["kind"] = kind;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "CONTENT_PROPOSAL_CREATED",
                                             "content_proposal",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);
            auto rows = infrastructure::repositories::ContentProposalServiceRepository::query3(transaction, inserted[0]["id"].as<std::string>());
            return proposalJson(rows[0]);
        });
}

Json::Value ContentProposalService::review(const AuthContext& context,
                                           const std::string& id,
                                           const Json::Value& body)
{
    if (!reviewer(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "A bounty reviewer or administrator may review proposals");
    if (!std::regex_match(id, kIdPattern))
        throw web::ApiError(404, "PROPOSAL_NOT_FOUND", "Proposal not found");
    const std::string decision =
        upperCopy(web::requireString(body, "decision", 20));
    if (decision != "ACCEPTED" && decision != "REJECTED")
        throw web::ApiError(400, "INVALID_FIELD",
                            "decision must be ACCEPTED or REJECTED");
    const std::string note = web::optionalString(body, "note");
    if (decision == "REJECTED" && note.size() < 10)
        throw web::ApiError(422, "INVALID_FIELD",
                            "A rejection note must be at least 10 characters");

    std::int64_t rewardMin = 0;
    std::int64_t rewardMax = 0;
    std::string difficulty;
    std::string deadline;
    if (decision == "ACCEPTED")
    {
        rewardMin = web::requireInt64(body, "reward_min", 1);
        rewardMax = web::optionalInt64(body, "reward_max", rewardMin);
        if (rewardMax < rewardMin)
            throw web::ApiError(400, "INVALID_FIELD",
                                "reward_max must be at least reward_min");
        if (rewardMax > 1000000000000000LL)
            throw web::ApiError(400, "INVALID_FIELD",
                                "reward_max exceeds the maximum supported value");
        difficulty = upperCopy(web::optionalString(body, "difficulty"));
        if (difficulty.empty())
            difficulty = "STANDARD";
        if (kDifficulties.count(difficulty) == 0)
            throw web::ApiError(400, "INVALID_FIELD", "invalid difficulty");
        deadline = web::optionalString(body, "deadline");
        if (!deadline.empty())
        {
            if (!std::regex_match(deadline, kIsoTimestampPattern))
                throw web::ApiError(400, "INVALID_FIELD",
                                    "deadline must be an ISO-8601 timestamp");
            auto check = infrastructure::repositories::ContentProposalServiceRepository::selectQuery4(infrastructure::Database::client(), deadline);
            if (check.empty() || !check[0]["is_future"].as<bool>())
                throw web::ApiError(400, "INVALID_FIELD",
                                    "deadline must be in the future");
        }
    }

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto existing = infrastructure::repositories::ContentProposalServiceRepository::selectContentProposals(transaction, id, context.member.organizationId);
            if (existing.empty())
                throw web::ApiError(404, "PROPOSAL_NOT_FOUND", "Proposal not found");
            if (existing[0]["status"].as<std::string>() != "PROPOSED")
                throw web::ApiError(409, "PROPOSAL_ALREADY_REVIEWED",
                                    "The proposal has already been reviewed");
            if (existing[0]["member_id"].as<std::string>() == context.member.id)
                throw web::ApiError(403, "SELF_REVIEW_FORBIDDEN",
                                    "A member may not review their own proposal");

            infrastructure::repositories::ContentProposalServiceRepository::updateContentProposals(transaction, id, decision, context.member.id, note);

            std::string bountyId;
            if (decision == "ACCEPTED")
            {
                auto bounty = infrastructure::repositories::ContentProposalServiceRepository::insertBounties(transaction, context.member.organizationId, existing[0]["title"].as<std::string>(), existing[0]["description"].as<std::string>(), "Bring the accepted " + existing[0]["kind"].as<std::string>() +
                        " proposal to a reviewed deliverable.", existing[0]["description"].as<std::string>(), "Accepted by the bounty reviewer against the proposal and its stated license.", difficulty, std::to_string(rewardMin), std::to_string(rewardMax), deadline, context.member.id, context.member.id, id);
                if (bounty.empty())
                    throw std::runtime_error("bounty insert failed");
                bountyId = bounty[0]["id"].as<std::string>();
                Json::Value bountyPayload;
                bountyPayload["bounty_id"] = bountyId;
                bountyPayload["source_proposal_id"] = id;
                bountyPayload["reward_min"] = static_cast<Json::Int64>(rewardMin);
                bountyPayload["reward_max"] = static_cast<Json::Int64>(rewardMax);
                bountyPayload["category"] = "MEMBER_CONTENT";
                infrastructure::appendAuditEvent(transaction,
                                                 context.member.organizationId,
                                                 context.member.id,
                                                 "BOUNTY_CREATED",
                                                 "bounty",
                                                 bountyId,
                                                 bountyPayload);
            }

            Json::Value payload;
            payload["proposal_id"] = id;
            payload["decision"] = decision;
            if (!bountyId.empty())
                payload["bounty_id"] = bountyId;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "CONTENT_PROPOSAL_REVIEWED",
                                             "content_proposal",
                                             id,
                                             payload);
            auto rows = infrastructure::repositories::ContentProposalServiceRepository::query8(transaction, id);
            return proposalJson(rows[0]);
        });
}

}  // namespace dcms::application
