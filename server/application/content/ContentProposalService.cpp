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

namespace dcms::application
{
namespace
{

const std::regex kIdPattern(
    R"(^([0-9]+|[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12})$)");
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

Json::Value nullable(const drogon::orm::Row& row, const std::string& column)
{
    return row[column].isNull() ? Json::Value::null
                                : Json::Value(row[column].as<std::string>());
}

Json::Value proposalJson(const drogon::orm::Row& row)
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

std::string proposalSelect()
{
    return "SELECT p.id::text AS id, p.kind, p.title, p.description, p.license, "
           "p.attribution, p.status, p.decision_note, p.created_at::text AS created_at, "
           "p.decided_at::text AS decided_at, p.member_id::text AS author_id, "
           "author.username AS author, reviewer.username AS reviewer, "
           "b.id::text AS bounty_id, b.status AS bounty_status "
           "FROM content_proposals p "
           "JOIN members author ON author.id = p.member_id "
           "LEFT JOIN members reviewer ON reviewer.id = p.reviewer_id "
           "LEFT JOIN bounties b ON b.source_proposal_id = p.id ";
}

}  // namespace

Json::Value ContentProposalService::list(const AuthContext& context)
{
    const bool canReview = reviewer(context);
    auto rows = infrastructure::Database::client().execSqlSync(
        proposalSelect() +
            "WHERE p.organization_id = $1 AND ($2::bool OR p.member_id = $3) "
            "ORDER BY (p.status = 'PROPOSED') DESC, p.created_at DESC LIMIT 200",
        context.member.organizationId,
        canReview,
        context.member.id);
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
            auto inserted = transaction.execSqlSync(
                "INSERT INTO content_proposals "
                "(organization_id, member_id, kind, title, description, license, "
                " attribution) VALUES ($1, $2, $3, $4, $5, $6, $7) "
                "RETURNING id::text AS id",
                context.member.organizationId,
                context.member.id,
                kind,
                title,
                description,
                license,
                attribution);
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
            auto rows = transaction.execSqlSync(
                proposalSelect() + "WHERE p.id = $1",
                inserted[0]["id"].as<std::string>());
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
        difficulty = upperCopy(web::optionalString(body, "difficulty"));
        if (difficulty.empty())
            difficulty = "STANDARD";
        if (kDifficulties.count(difficulty) == 0)
            throw web::ApiError(400, "INVALID_FIELD", "invalid difficulty");
        deadline = web::optionalString(body, "deadline");
        if (!deadline.empty())
        {
            auto check = infrastructure::Database::client().execSqlSync(
                "SELECT (NULLIF($1, '')::timestamptz > now()) AS is_future",
                deadline);
            if (check.empty() || !check[0]["is_future"].as<bool>())
                throw web::ApiError(400, "INVALID_FIELD",
                                    "deadline must be in the future");
        }
    }

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto existing = transaction.execSqlSync(
                "SELECT id::text AS id, kind, title, description, status, "
                "member_id::text AS member_id "
                "FROM content_proposals WHERE id = $1 AND organization_id = $2 "
                "FOR UPDATE",
                id,
                context.member.organizationId);
            if (existing.empty())
                throw web::ApiError(404, "PROPOSAL_NOT_FOUND", "Proposal not found");
            if (existing[0]["status"].as<std::string>() != "PROPOSED")
                throw web::ApiError(409, "PROPOSAL_ALREADY_REVIEWED",
                                    "The proposal has already been reviewed");
            if (existing[0]["member_id"].as<std::string>() == context.member.id)
                throw web::ApiError(403, "SELF_REVIEW_FORBIDDEN",
                                    "A member may not review their own proposal");

            transaction.execSqlSync(
                "UPDATE content_proposals SET status = $2, reviewer_id = $3, "
                "decision_note = $4, decided_at = now() "
                "WHERE id = $1 AND status = 'PROPOSED'",
                id,
                decision,
                context.member.id,
                note);

            std::string bountyId;
            if (decision == "ACCEPTED")
            {
                auto bounty = transaction.execSqlSync(
                    "INSERT INTO bounties "
                    "(organization_id, title, description, objective, deliverables, "
                    " acceptance_criteria, category, difficulty, reward_min, "
                    " reward_max, deadline, reviewer_id, envelope_id, status, rubric, "
                    " created_by, source_proposal_id) "
                    "VALUES ($1, $2, $3, $4, $5, $6, 'MEMBER_CONTENT', $7, "
                    "        $8::bigint, $9::bigint, NULLIF($10, '')::timestamptz, "
                    "        $11, NULL, 'OPEN', '{}'::jsonb, $12, $13) "
                    "RETURNING id::text AS id",
                    context.member.organizationId,
                    existing[0]["title"].as<std::string>(),
                    existing[0]["description"].as<std::string>(),
                    "Bring the accepted " + existing[0]["kind"].as<std::string>() +
                        " proposal to a reviewed deliverable.",
                    existing[0]["description"].as<std::string>(),
                    "Accepted by the bounty reviewer against the proposal and its stated license.",
                    difficulty,
                    std::to_string(rewardMin),
                    std::to_string(rewardMax),
                    deadline,
                    context.member.id,
                    context.member.id,
                    id);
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
            auto rows = transaction.execSqlSync(
                proposalSelect() + "WHERE p.id = $1", id);
            return proposalJson(rows[0]);
        });
}

}  // namespace dcms::application
