#include "application/atlas/AtlasService.h"

#include <drogon/orm/DbClient.h>

#include <algorithm>
#include <cctype>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include "application/notification/NotificationService.h"
#include "application/xp/XpService.h"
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

std::string lowerCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return value;
}

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });
    return value;
}

Json::Value parseJsonObject(const std::string& text)
{
    if (text.empty())
        return Json::Value(Json::objectValue);
    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    Json::Value value;
    std::string errors;
    std::istringstream stream(text);
    if (!Json::parseFromStream(builder, stream, &value, &errors))
        return Json::Value(Json::objectValue);
    return value;
}

std::string jsonText(const Json::Value& value)
{
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    return Json::writeString(builder, value);
}

void requireAtlasAuthor(const AuthContext& context)
{
    if (!context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator may author Atlas content");
}

Json::Value versionSnapshot(infrastructure::Transaction& transaction,
                             const std::string& organizationId,
                             const std::string& contentType,
                             const std::string& code,
                             const Json::Value& payload,
                             bool published,
                             const AuthContext& context)
{
    (void)organizationId;
    auto version = transaction.execSqlSync(
        "SELECT COALESCE(MAX(version), 0) + 1 AS next FROM atlas_content_versions "
        "WHERE content_type = $1 AND code = $2",
        contentType,
        code);
    const int next = version.empty() ? 1 : version[0]["next"].as<int>();
    transaction.execSqlSync(
        "INSERT INTO atlas_content_versions "
        "(content_type, code, version, payload, published, created_by) "
        "VALUES ($1, $2, $3, $4::jsonb, $5, $6)",
        contentType,
        code,
        next,
        jsonText(payload),
        published,
        context.member.id);
    Json::Value result;
    result["version"] = next;
    result["published"] = published;
    return result;
}

bool reviewer(const AuthContext& context)
{
    return context.member.hasRole("ADMIN") ||
           context.member.hasRole("EVALUATOR") ||
           context.member.hasRole("BOUNTY_REVIEWER");
}

Json::Value submissionJson(const drogon::orm::Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["challenge_code"] = row["challenge_code"].as<std::string>();
    item["challenge_title"] = row["challenge_title"].as<std::string>();
    item["member_id"] = row["member_id"].as<std::string>();
    item["username"] = row["username"].as<std::string>();
    item["content"] = row["content"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["score"] = row["score"].isNull() ? Json::Value::null
                                           : Json::Value(row["score"].as<int>());
    item["feedback"] = row["feedback"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["decided_at"] = row["decided_at"].isNull()
                             ? Json::Value::null
                             : Json::Value(row["decided_at"].as<std::string>());
    return item;
}

std::string requirementText(const drogon::orm::Row& row)
{
    if (!row["scenario_code"].isNull())
        return "Complete the Build Lab scenario " +
               row["scenario_code"].as<std::string>() + " first.";
    if (!row["challenge_code"].isNull())
        return "Have the challenge " +
               row["challenge_code"].as<std::string>() +
               " accepted first.";
    return "";
}

}  // namespace

Json::Value AtlasService::overview(const AuthContext& context)
{
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT c.code, c.region_code, r.name AS region_name, "
                "       c.title, c.description, c.knowledge_entry, "
                "       c.sort_order, c.prerequisite_code, c.scenario_code, "
                "       c.challenge_code, c.xp_reward, r.sort_order AS region_order, "
                "       r.season_code, r.ends_at::text AS region_ends_at, "
                "       (r.ends_at IS NOT NULL AND r.ends_at <= now()) AS ended, "
                "       (p.completed_at IS NOT NULL) AS completed, "
                "       p.completed_at, p.xp_awarded, "
                "       (c.prerequisite_code IS NULL OR EXISTS ("
                "          SELECT 1 FROM atlas_progress pp "
                "          WHERE pp.organization_id = $1 AND pp.member_id = $2 "
                "          AND pp.chapter_code = c.prerequisite_code)) AS prerequisite_met, "
                "       (c.scenario_code IS NULL OR EXISTS ("
                "          SELECT 1 FROM game_sessions s "
                "          JOIN game_scenarios g ON g.id = s.scenario_id "
                "          WHERE s.organization_id = $1 AND g.code = c.scenario_code "
                "          AND s.status = 'COMPLETED' AND s.mode <> 'SANDBOX' "
                "          AND (s.host_member_id = $2 OR EXISTS ("
                "              SELECT 1 FROM game_session_players gp "
                "              WHERE gp.session_id = s.id AND gp.member_id = $2 "
                "              AND gp.status = 'JOINED')))) AS scenario_met, "
                "       (c.challenge_code IS NULL OR EXISTS ("
                "          SELECT 1 FROM atlas_challenge_submissions a "
                "          WHERE a.organization_id = $1 AND a.member_id = $2 "
                "          AND a.challenge_code = c.challenge_code "
                "          AND a.status = 'ACCEPTED')) AS challenge_met "
                "FROM atlas_chapters c "
                "JOIN atlas_regions r ON r.code = c.region_code "
                "LEFT JOIN atlas_progress p ON p.organization_id = $1 "
                "  AND p.member_id = $2 AND p.chapter_code = c.code "
                "WHERE c.published AND r.published "
                "AND (r.starts_at IS NULL OR r.starts_at <= now()) "
                "ORDER BY r.sort_order, c.sort_order",
                context.member.organizationId,
                context.member.id);

            Json::Value regions(Json::arrayValue);
            std::string currentRegion;
            Json::Value current(Json::objectValue);
            Json::Value chapters(Json::arrayValue);
            int completedCount = 0;
            int totalCount = 0;

            auto flush = [&]() {
                if (!currentRegion.empty())
                {
                    current["chapters"] = chapters;
                    regions.append(current);
                }
                current = Json::Value(Json::objectValue);
                chapters = Json::Value(Json::arrayValue);
            };

            for (const auto& row : rows)
            {
                const std::string region = row["region_code"].as<std::string>();
                if (region != currentRegion)
                {
                    flush();
                    currentRegion = region;
                    current["code"] = region;
                    current["name"] = row["region_name"].as<std::string>();
                    current["season_code"] = row["season_code"].as<std::string>();
                    current["ends_at"] = row["region_ends_at"].isNull()
                                             ? Json::Value::null
                                             : Json::Value(row["region_ends_at"].as<std::string>());
                    current["ended"] = row["ended"].as<bool>();
                }

                const bool completed = row["completed"].as<bool>();
                const bool ended = row["ended"].as<bool>();
                const bool prerequisiteMet =
                    row["prerequisite_met"].as<bool>();
                const bool scenarioMet = row["scenario_met"].as<bool>();
                const bool challengeMet = row["challenge_met"].as<bool>();
                const bool available = prerequisiteMet && !completed && !ended;

                Json::Value chapter;
                chapter["code"] = row["code"].as<std::string>();
                chapter["title"] = row["title"].as<std::string>();
                chapter["description"] = row["description"].as<std::string>();
                chapter["knowledge_entry"] =
                    row["knowledge_entry"].as<std::string>();
                chapter["sort_order"] = row["sort_order"].as<int>();
                chapter["prerequisite_code"] =
                    row["prerequisite_code"].isNull()
                        ? Json::Value::null
                        : Json::Value(row["prerequisite_code"].as<std::string>());
                chapter["scenario_code"] =
                    row["scenario_code"].isNull()
                        ? Json::Value::null
                        : Json::Value(row["scenario_code"].as<std::string>());
                chapter["challenge_code"] =
                    row["challenge_code"].isNull()
                        ? Json::Value::null
                        : Json::Value(row["challenge_code"].as<std::string>());
                chapter["xp_reward"] = row["xp_reward"].as<int>();
                chapter["status"] = completed ? "COMPLETED"
                                             : (ended ? "ARCHIVED"
                                                      : (available ? "AVAILABLE" : "LOCKED"));
                chapter["prerequisite_met"] = prerequisiteMet;
                chapter["scenario_met"] = scenarioMet;
                chapter["challenge_met"] = challengeMet;
                chapter["completed_at"] =
                    row["completed_at"].isNull()
                        ? Json::Value::null
                        : Json::Value(row["completed_at"].as<std::string>());
                chapter["xp_awarded"] = row["xp_awarded"].as<int>();
                chapter["requirement"] = requirementText(row);
                if (completed)
                    ++completedCount;
                ++totalCount;
                chapters.append(chapter);
            }
            flush();

            Json::Value result;
            result["regions"] = regions;
            result["completed_chapters"] = completedCount;
            result["total_chapters"] = totalCount;
            return result;
        });
}

Json::Value AtlasService::completeChapter(const AuthContext& context,
                                          const std::string& chapterCode)
{
    if (chapterCode.empty() || chapterCode.size() > 80)
        throw web::ApiError(400, "INVALID_FIELD", "invalid chapter code");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto chapters = transaction.execSqlSync(
                "SELECT c.code, c.title, c.prerequisite_code, c.scenario_code, "
                "       c.challenge_code, c.xp_reward, c.published, "
                "       r.published AS region_published, "
                "       (r.starts_at IS NOT NULL AND r.starts_at > now()) AS not_started, "
                "       (r.ends_at IS NOT NULL AND r.ends_at <= now()) AS ended "
                "FROM atlas_chapters c "
                "JOIN atlas_regions r ON r.code = c.region_code "
                "WHERE c.code = $1 FOR UPDATE",
                chapterCode);
            if (chapters.empty() || !chapters[0]["published"].as<bool>() ||
                !chapters[0]["region_published"].as<bool>())
                throw web::ApiError(404, "CHAPTER_NOT_FOUND",
                                    "Atlas chapter not found");
            if (chapters[0]["not_started"].as<bool>() ||
                chapters[0]["ended"].as<bool>())
                throw web::ApiError(409, "REGION_UNAVAILABLE",
                                    "The campaign region is outside its active window");
            const auto& chapter = chapters[0];

            auto existing = transaction.execSqlSync(
                "SELECT completed_at, xp_awarded FROM atlas_progress "
                "WHERE organization_id = $1 AND member_id = $2 "
                "AND chapter_code = $3",
                context.member.organizationId,
                context.member.id,
                chapterCode);
            if (!existing.empty())
            {
                Json::Value result;
                result["status"] = "COMPLETED";
                result["already_completed"] = true;
                result["xp_awarded"] = existing[0]["xp_awarded"].as<int>();
                return result;
            }

            if (!chapter["prerequisite_code"].isNull())
            {
                auto prerequisite = transaction.execSqlSync(
                    "SELECT 1 FROM atlas_progress "
                    "WHERE organization_id = $1 AND member_id = $2 "
                    "AND chapter_code = $3",
                    context.member.organizationId,
                    context.member.id,
                    chapter["prerequisite_code"].as<std::string>());
                if (prerequisite.empty())
                    throw web::ApiError(
                        409,
                        "CHAPTER_LOCKED",
                        "Complete the prerequisite chapter first");
            }

            if (!chapter["scenario_code"].isNull())
            {
                auto sessions = transaction.execSqlSync(
                    "SELECT 1 FROM game_sessions s "
                    "JOIN game_scenarios g ON g.id = s.scenario_id "
                    "WHERE s.organization_id = $1 AND g.code = $2 "
                    "AND s.status = 'COMPLETED' AND s.mode <> 'SANDBOX' "
                    "AND (s.host_member_id = $3 OR EXISTS ("
                    "    SELECT 1 FROM game_session_players gp "
                    "    WHERE gp.session_id = s.id AND gp.member_id = $3 "
                    "    AND gp.status = 'JOINED')) LIMIT 1",
                    context.member.organizationId,
                    chapter["scenario_code"].as<std::string>(),
                    context.member.id);
                if (sessions.empty())
                    throw web::ApiError(
                        409,
                        "CHAPTER_SCENARIO_REQUIRED",
                        "Complete the linked Build Lab scenario first");
            }

            if (!chapter["challenge_code"].isNull())
            {
                auto accepted = transaction.execSqlSync(
                    "SELECT 1 FROM atlas_challenge_submissions "
                    "WHERE organization_id = $1 AND member_id = $2 "
                    "AND challenge_code = $3 AND status = 'ACCEPTED' LIMIT 1",
                    context.member.organizationId,
                    context.member.id,
                    chapter["challenge_code"].as<std::string>());
                if (accepted.empty())
                    throw web::ApiError(
                        409,
                        "CHAPTER_CHALLENGE_REQUIRED",
                        "Have the linked challenge accepted first");
            }

            const int xp = chapter["xp_reward"].as<int>();
            transaction.execSqlSync(
                "INSERT INTO atlas_progress "
                "(organization_id, member_id, chapter_code, reward_claimed_at, xp_awarded) "
                "VALUES ($1, $2, $3, now(), $4)",
                context.member.organizationId,
                context.member.id,
                chapterCode,
                xp);
            if (xp > 0)
            {
                XpService::appendEvent(transaction,
                                       context.member.organizationId,
                                       context.member.id,
                                       xp,
                                       0,
                                       "EDUCATIONAL",
                                       "Atlas chapter: " +
                                           chapter["title"].as<std::string>(),
                                       "ATLAS_CHAPTER",
                                       context.member.id,
                                       context.member.id);
            }

            Json::Value payload;
            payload["chapter_code"] = chapterCode;
            payload["xp_awarded"] = xp;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "ATLAS_CHAPTER_COMPLETED",
                                             "member",
                                             context.member.id,
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                context.member.id,
                "ATLAS",
                "Atlas chapter completed",
                chapter["title"].as<std::string>() + " awarded " +
                    std::to_string(xp) + " earned XP.",
                "atlas_chapter",
                context.member.id);

            Json::Value result;
            result["status"] = "COMPLETED";
            result["already_completed"] = false;
            result["xp_awarded"] = xp;
            return result;
        });
}

Json::Value AtlasService::listChallenges(const AuthContext& context)
{
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT c.code, c.title, c.prompt, c.kind, c.difficulty, c.xp_reward, "
        "       c.evidence_required, c.rubric::text AS rubric, "
        "       s.id::text AS submission_id, s.status, s.score, s.feedback, "
        "       s.created_at AS submitted_at "
        "FROM atlas_challenges c "
        "LEFT JOIN ("
        "  SELECT a.*, ROW_NUMBER() OVER (PARTITION BY a.challenge_code "
        "         ORDER BY a.created_at DESC) AS row_number "
        "  FROM atlas_challenge_submissions a "
        "  WHERE a.organization_id = $1 AND a.member_id = $2) s "
        "  ON s.challenge_code = c.code AND s.row_number = 1 "
        "WHERE c.published "
        "ORDER BY CASE c.difficulty WHEN 'INTRO' THEN 1 WHEN 'STANDARD' THEN 2 "
        "         WHEN 'ADVANCED' THEN 3 ELSE 4 END, c.title",
        context.member.organizationId,
        context.member.id);

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["code"] = row["code"].as<std::string>();
        item["title"] = row["title"].as<std::string>();
        item["prompt"] = row["prompt"].as<std::string>();
        item["kind"] = row["kind"].as<std::string>();
        item["difficulty"] = row["difficulty"].as<std::string>();
        item["xp_reward"] = row["xp_reward"].as<int>();
        item["evidence_required"] = row["evidence_required"].as<std::string>();
        item["rubric"] = parseJsonObject(row["rubric"].as<std::string>());
        item["submission_id"] =
            row["submission_id"].isNull()
                ? Json::Value::null
                : Json::Value(row["submission_id"].as<std::string>());
        item["status"] = row["status"].isNull()
                             ? Json::Value::null
                             : Json::Value(row["status"].as<std::string>());
        item["score"] = row["score"].isNull()
                            ? Json::Value::null
                            : Json::Value(row["score"].as<int>());
        item["feedback"] = row["feedback"].isNull()
                               ? Json::Value::null
                               : Json::Value(row["feedback"].as<std::string>());
        item["submitted_at"] =
            row["submitted_at"].isNull()
                ? Json::Value::null
                : Json::Value(row["submitted_at"].as<std::string>());
        items.append(item);
    }

    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value AtlasService::submitChallenge(const AuthContext& context,
                                          const std::string& challengeCode,
                                          const Json::Value& body)
{
    const std::string content = web::requireString(body, "content", 20000);
    if (content.size() < 20)
        throw web::ApiError(422, "EVIDENCE_TOO_SHORT",
                            "Submit at least 20 characters of evidence");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto challenge = transaction.execSqlSync(
                "SELECT code, title, xp_reward FROM atlas_challenges "
                "WHERE code = $1 AND published FOR UPDATE",
                challengeCode);
            if (challenge.empty())
                throw web::ApiError(404, "CHALLENGE_NOT_FOUND",
                                    "Atlas challenge not found");

            auto accepted = transaction.execSqlSync(
                "SELECT 1 FROM atlas_challenge_submissions "
                "WHERE organization_id = $1 AND member_id = $2 "
                "AND challenge_code = $3 AND status = 'ACCEPTED'",
                context.member.organizationId,
                context.member.id,
                challengeCode);
            if (!accepted.empty())
                throw web::ApiError(409, "CHALLENGE_ALREADY_ACCEPTED",
                                    "This challenge has already been accepted");

            auto inserted = transaction.execSqlSync(
                "INSERT INTO atlas_challenge_submissions "
                "(organization_id, member_id, challenge_code, content) "
                "VALUES ($1, $2, $3, $4) RETURNING id::text AS id, created_at",
                context.member.organizationId,
                context.member.id,
                challengeCode,
                content);
            if (inserted.empty())
                throw std::runtime_error("atlas submission insert failed");

            Json::Value payload;
            payload["submission_id"] = inserted[0]["id"].as<std::string>();
            payload["challenge_code"] = challengeCode;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "ATLAS_CHALLENGE_SUBMITTED",
                                             "atlas_submission",
                                             inserted[0]["id"].as<std::string>(),
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                context.member.id,
                "ATLAS",
                "Challenge submitted",
                "Your evidence for " + challenge[0]["title"].as<std::string>() +
                    " is waiting for review.",
                "atlas_submission",
                inserted[0]["id"].as<std::string>());

            Json::Value result;
            result["id"] = inserted[0]["id"].as<std::string>();
            result["challenge_code"] = challengeCode;
            result["status"] = "SUBMITTED";
            return result;
        });
}

Json::Value AtlasService::listSubmissions(const AuthContext& context,
                                          bool mineOnly,
                                          int limit)
{
    const bool canReview = reviewer(context);
    const bool ownOnly = mineOnly || !canReview;
    auto rows = infrastructure::Database::client().execSqlSync(
        "SELECT a.id::text AS id, a.challenge_code, c.title AS challenge_title, "
        "       a.member_id::text AS member_id, m.username, a.content, a.status, "
        "       a.score, a.feedback, a.created_at, a.decided_at "
        "FROM atlas_challenge_submissions a "
        "JOIN atlas_challenges c ON c.code = a.challenge_code "
        "JOIN members m ON m.id = a.member_id "
        "WHERE a.organization_id = $1 AND (NOT $2 OR a.member_id = $3) "
        "ORDER BY a.created_at DESC LIMIT $4::int",
        context.member.organizationId,
        ownOnly,
        context.member.id,
        std::max(1, std::min(limit, 200)));

    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(submissionJson(row));

    Json::Value result;
    result["items"] = items;
    result["can_review"] = canReview;
    return result;
}

Json::Value AtlasService::reviewSubmission(const AuthContext& context,
                                           const std::string& submissionId,
                                           const Json::Value& body)
{
    if (!reviewer(context))
        throw web::ApiError(403, "FORBIDDEN",
                            "A reviewer role is required");
    if (!std::regex_match(submissionId, kIdPattern))
        throw web::ApiError(400, "INVALID_FIELD", "invalid submission id");

    const std::string decision =
        web::requireString(body, "decision", 40);
    if (decision != "ACCEPTED" && decision != "REVISION_REQUESTED" &&
        decision != "REJECTED")
        throw web::ApiError(400, "INVALID_FIELD", "invalid decision");
    const std::int64_t score = web::requireInt64(body, "score", 0);
    if (score > 100)
        throw web::ApiError(422, "INVALID_FIELD",
                            "score must be between 0 and 100");
    const std::string feedback = web::optionalString(body, "feedback");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT a.id::text AS id, a.organization_id::text AS organization_id, "
                "       a.member_id::text AS member_id, a.challenge_code, "
                "       a.status, a.content, a.created_at, a.decided_at, "
                "       a.score, a.feedback, "
                "       c.title AS challenge_title, c.xp_reward, "
                "       m.username "
                "FROM atlas_challenge_submissions a "
                "JOIN atlas_challenges c ON c.code = a.challenge_code "
                "JOIN members m ON m.id = a.member_id "
                "WHERE a.id = $1 AND a.organization_id = $2 FOR UPDATE OF a",
                submissionId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "SUBMISSION_NOT_FOUND",
                                    "Challenge submission not found");
            const auto& row = rows[0];
            if (row["member_id"].as<std::string>() == context.member.id)
                throw web::ApiError(403, "SELF_REVIEW_FORBIDDEN",
                                    "A member may not review their own work");
            if (row["status"].as<std::string>() != "SUBMITTED")
                throw web::ApiError(409, "SUBMISSION_NOT_PENDING",
                                    "This submission is not awaiting review");

            transaction.execSqlSync(
                "UPDATE atlas_challenge_submissions SET status = $2, score = $3, "
                "feedback = $4, reviewer_id = $5, decided_at = now() WHERE id = $1",
                submissionId,
                decision,
                static_cast<int>(score),
                feedback,
                context.member.id);

            Json::Value result;
            result["id"] = submissionId;
            result["status"] = decision;
            result["score"] = static_cast<Json::Int64>(score);

            if (decision == "ACCEPTED")
            {
                const int challengeXp = row["xp_reward"].as<int>();
                if (challengeXp > 0)
                {
                    XpService::appendEvent(
                        transaction,
                        context.member.organizationId,
                        row["member_id"].as<std::string>(),
                        challengeXp,
                        0,
                        "EDUCATIONAL",
                        "Atlas challenge: " +
                            row["challenge_title"].as<std::string>(),
                        "ATLAS_CHALLENGE",
                        submissionId,
                        context.member.id);
                }
                result["xp_awarded"] = challengeXp;

                auto chapters = transaction.execSqlSync(
                    "SELECT c.code, c.title, c.xp_reward, c.prerequisite_code "
                    "FROM atlas_chapters c "
                    "WHERE c.challenge_code = $1 AND c.published "
                    "AND NOT EXISTS (SELECT 1 FROM atlas_progress p "
                    "  WHERE p.organization_id = $2 AND p.member_id = $3 "
                    "  AND p.chapter_code = c.code)",
                    row["challenge_code"].as<std::string>(),
                    context.member.organizationId,
                    row["member_id"].as<std::string>());
                for (const auto& chapter : chapters)
                {
                    bool prerequisiteMet = true;
                    if (!chapter["prerequisite_code"].isNull())
                    {
                        auto met = transaction.execSqlSync(
                            "SELECT 1 FROM atlas_progress "
                            "WHERE organization_id = $1 AND member_id = $2 "
                            "AND chapter_code = $3",
                            context.member.organizationId,
                            row["member_id"].as<std::string>(),
                            chapter["prerequisite_code"].as<std::string>());
                        prerequisiteMet = !met.empty();
                    }
                    if (!prerequisiteMet)
                        continue;

                    const int chapterXp = chapter["xp_reward"].as<int>();
                    transaction.execSqlSync(
                        "INSERT INTO atlas_progress "
                        "(organization_id, member_id, chapter_code, reward_claimed_at, "
                        " xp_awarded) VALUES ($1, $2, $3, now(), $4) "
                        "ON CONFLICT DO NOTHING",
                        context.member.organizationId,
                        row["member_id"].as<std::string>(),
                        chapter["code"].as<std::string>(),
                        chapterXp);
                    if (chapterXp > 0)
                    {
                        XpService::appendEvent(
                            transaction,
                            context.member.organizationId,
                            row["member_id"].as<std::string>(),
                            chapterXp,
                            0,
                            "EDUCATIONAL",
                            "Atlas chapter: " +
                                chapter["title"].as<std::string>(),
                            "ATLAS_CHAPTER",
                            row["member_id"].as<std::string>(),
                            context.member.id);
                    }
                }
            }

            Json::Value payload;
            payload["submission_id"] = submissionId;
            payload["decision"] = decision;
            payload["score"] = static_cast<Json::Int64>(score);
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "ATLAS_SUBMISSION_REVIEWED",
                                             "atlas_submission",
                                             submissionId,
                                             payload);
            NotificationService::notify(
                transaction,
                context.member.organizationId,
                row["member_id"].as<std::string>(),
                "ATLAS",
                "Challenge review complete",
                row["challenge_title"].as<std::string>() + " was " +
                    lowerCopy(decision) + ".",
                "atlas_submission",
                submissionId);
            return result;
        });
}

Json::Value AtlasService::authoring(const AuthContext& context)
{
    requireAtlasAuthor(context);
    auto regions = infrastructure::Database::client().execSqlSync(
        "SELECT r.code, r.name, r.description, r.sort_order, r.published, "
        "r.season_code, r.starts_at::text AS starts_at, "
        "r.ends_at::text AS ends_at, "
        "r.updated_at::text AS updated_at, "
        "(SELECT COUNT(*) FROM atlas_chapters c WHERE c.region_code = r.code) "
        "AS chapter_count, "
        "(SELECT COUNT(*) FROM atlas_content_versions v "
        " WHERE v.content_type = 'REGION' AND v.code = r.code) AS version_count "
        "FROM atlas_regions r ORDER BY r.sort_order, r.code");
    auto chapters = infrastructure::Database::client().execSqlSync(
        "SELECT c.code, c.region_code, c.title, c.description, c.knowledge_entry, "
        "c.sort_order, c.prerequisite_code, c.scenario_code, c.challenge_code, "
        "c.xp_reward, c.published, c.updated_at::text AS updated_at, "
        "(SELECT COUNT(*) FROM atlas_content_versions v "
        " WHERE v.content_type = 'CHAPTER' AND v.code = c.code) AS version_count "
        "FROM atlas_chapters c ORDER BY c.region_code, c.sort_order, c.code");
    auto challenges = infrastructure::Database::client().execSqlSync(
        "SELECT c.code, c.title, c.prompt, c.kind, c.difficulty, c.xp_reward, "
        "c.evidence_required, c.rubric::text AS rubric, c.published, "
        "c.updated_at::text AS updated_at, "
        "(SELECT COUNT(*) FROM atlas_content_versions v "
        " WHERE v.content_type = 'CHALLENGE' AND v.code = c.code) AS version_count "
        "FROM atlas_challenges c ORDER BY c.difficulty, c.code");

    Json::Value regionItems(Json::arrayValue);
    for (const auto& row : regions)
    {
        Json::Value item;
        item["code"] = row["code"].as<std::string>();
        item["name"] = row["name"].as<std::string>();
        item["description"] = row["description"].as<std::string>();
        item["sort_order"] = row["sort_order"].as<int>();
        item["published"] = row["published"].as<bool>();
        item["season_code"] = row["season_code"].as<std::string>();
        item["starts_at"] = row["starts_at"].isNull()
                                ? Json::Value::null
                                : Json::Value(row["starts_at"].as<std::string>());
        item["ends_at"] = row["ends_at"].isNull()
                              ? Json::Value::null
                              : Json::Value(row["ends_at"].as<std::string>());
        item["updated_at"] = row["updated_at"].as<std::string>();
        item["chapter_count"] = row["chapter_count"].as<int>();
        item["version_count"] = row["version_count"].as<int>();
        regionItems.append(item);
    }
    Json::Value chapterItems(Json::arrayValue);
    for (const auto& row : chapters)
    {
        Json::Value item;
        item["code"] = row["code"].as<std::string>();
        item["region_code"] = row["region_code"].as<std::string>();
        item["title"] = row["title"].as<std::string>();
        item["description"] = row["description"].as<std::string>();
        item["knowledge_entry"] = row["knowledge_entry"].as<std::string>();
        item["sort_order"] = row["sort_order"].as<int>();
        item["prerequisite_code"] = row["prerequisite_code"].isNull()
                                        ? Json::Value::null
                                        : Json::Value(row["prerequisite_code"].as<std::string>());
        item["scenario_code"] = row["scenario_code"].isNull()
                                    ? Json::Value::null
                                    : Json::Value(row["scenario_code"].as<std::string>());
        item["challenge_code"] = row["challenge_code"].isNull()
                                     ? Json::Value::null
                                     : Json::Value(row["challenge_code"].as<std::string>());
        item["xp_reward"] = row["xp_reward"].as<int>();
        item["published"] = row["published"].as<bool>();
        item["updated_at"] = row["updated_at"].as<std::string>();
        item["version_count"] = row["version_count"].as<int>();
        chapterItems.append(item);
    }
    Json::Value challengeItems(Json::arrayValue);
    for (const auto& row : challenges)
    {
        Json::Value item;
        item["code"] = row["code"].as<std::string>();
        item["title"] = row["title"].as<std::string>();
        item["prompt"] = row["prompt"].as<std::string>();
        item["kind"] = row["kind"].as<std::string>();
        item["difficulty"] = row["difficulty"].as<std::string>();
        item["xp_reward"] = row["xp_reward"].as<int>();
        item["evidence_required"] = row["evidence_required"].as<std::string>();
        item["rubric"] = parseJsonObject(row["rubric"].as<std::string>());
        item["published"] = row["published"].as<bool>();
        item["updated_at"] = row["updated_at"].as<std::string>();
        item["version_count"] = row["version_count"].as<int>();
        challengeItems.append(item);
    }
    Json::Value result;
    result["regions"] = regionItems;
    result["chapters"] = chapterItems;
    result["challenges"] = challengeItems;
    return result;
}

Json::Value AtlasService::saveRegion(const AuthContext& context,
                                     const Json::Value& body)
{
    requireAtlasAuthor(context);
    const std::string code = web::requireString(body, "code", 80);
    if (!std::regex_match(code, std::regex("^[a-z0-9][a-z0-9-]{2,79}$")))
        throw web::ApiError(422, "INVALID_FIELD",
                            "code must be a lowercase slug");
    const std::string name = web::requireString(body, "name", 200);
    const std::string description = web::optionalString(body, "description");
    const std::int64_t sortOrder = web::optionalInt64(body, "sort_order", 0);
    const std::string season = web::optionalString(body, "season_code", "");
    const std::string startsAt = web::optionalString(body, "starts_at");
    const std::string endsAt = web::optionalString(body, "ends_at");
    for (const auto* value : {&startsAt, &endsAt})
    {
        if (!value->empty() &&
            !std::regex_match(*value, kIsoTimestampPattern))
            throw web::ApiError(422, "INVALID_FIELD",
                                "season dates must use ISO 8601");
    }
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto existing = transaction.execSqlSync(
                "SELECT 1 FROM atlas_regions WHERE code = $1 FOR UPDATE",
                code);
            if (existing.empty())
            {
                transaction.execSqlSync(
                    "INSERT INTO atlas_regions "
                    "(code, name, description, sort_order, published, created_by, "
                    " season_code, starts_at, ends_at) "
                    "VALUES ($1, $2, $3, $4, false, $5, $6, "
                    "        NULLIF($7, '')::timestamptz, "
                    "        NULLIF($8, '')::timestamptz)",
                    code,
                    name,
                    description,
                    static_cast<int>(sortOrder),
                    context.member.id,
                    season,
                    startsAt,
                    endsAt);
            }
            else
            {
                transaction.execSqlSync(
                    "UPDATE atlas_regions SET name = $2, description = $3, "
                    "sort_order = $4, published = false, season_code = $5, "
                    "starts_at = NULLIF($6, '')::timestamptz, "
                    "ends_at = NULLIF($7, '')::timestamptz, updated_at = now() "
                    "WHERE code = $1",
                    code,
                    name,
                    description,
                    static_cast<int>(sortOrder),
                    season,
                    startsAt,
                    endsAt);
            }
            Json::Value payload;
            payload["code"] = code;
            payload["name"] = name;
            payload["description"] = description;
            payload["sort_order"] = static_cast<Json::Int64>(sortOrder);
            payload["season_code"] = season;
            payload["starts_at"] = startsAt.empty() ? Json::Value::null
                                                    : Json::Value(startsAt);
            payload["ends_at"] = endsAt.empty() ? Json::Value::null
                                                : Json::Value(endsAt);
            versionSnapshot(transaction,
                            context.member.organizationId,
                            "REGION",
                            code,
                            payload,
                            false,
                            context);
            Json::Value result = payload;
            result["published"] = false;
            return result;
        });
}

Json::Value AtlasService::saveChallenge(const AuthContext& context,
                                        const Json::Value& body)
{
    requireAtlasAuthor(context);
    const std::string code = web::requireString(body, "code", 80);
    if (!std::regex_match(code, std::regex("^[a-z0-9][a-z0-9-]{2,79}$")))
        throw web::ApiError(422, "INVALID_FIELD",
                            "code must be a lowercase slug");
    const std::string title = web::requireString(body, "title", 200);
    const std::string prompt = web::requireString(body, "prompt", 20000);
    const std::string kind = upperCopy(web::requireString(body, "kind", 20));
    const std::string difficulty =
        upperCopy(web::requireString(body, "difficulty", 20));
    const std::set<std::string> kinds = {
        "CODING", "WRITING", "RESEARCH", "DESIGN", "OTHER"};
    const std::set<std::string> difficulties = {
        "INTRO", "STANDARD", "ADVANCED", "EXPERT"};
    if (kinds.count(kind) == 0 || difficulties.count(difficulty) == 0)
        throw web::ApiError(422, "INVALID_FIELD", "kind or difficulty is invalid");
    const std::int64_t xp = web::optionalInt64(body, "xp_reward", 0);
    if (xp < 0 || xp > 1000)
        throw web::ApiError(422, "INVALID_FIELD",
                            "xp_reward must be between 0 and 1000");
    const std::string evidence =
        web::optionalString(body, "evidence_required");
    Json::Value rubric = body.isMember("rubric") && body["rubric"].isObject()
                             ? body["rubric"]
                             : Json::Value(Json::objectValue);
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            transaction.execSqlSync(
                "INSERT INTO atlas_challenges "
                "(code, title, prompt, kind, difficulty, xp_reward, "
                " evidence_required, rubric, published, created_by) "
                "VALUES ($1, $2, $3, $4, $5, $6, $7, $8::jsonb, false, $9) "
                "ON CONFLICT (code) DO UPDATE SET title = EXCLUDED.title, "
                "prompt = EXCLUDED.prompt, kind = EXCLUDED.kind, "
                "difficulty = EXCLUDED.difficulty, xp_reward = EXCLUDED.xp_reward, "
                "evidence_required = EXCLUDED.evidence_required, "
                "rubric = EXCLUDED.rubric, published = false, updated_at = now()",
                code,
                title,
                prompt,
                kind,
                difficulty,
                static_cast<int>(xp),
                evidence,
                jsonText(rubric),
                context.member.id);
            Json::Value payload;
            payload["code"] = code;
            payload["title"] = title;
            payload["prompt"] = prompt;
            payload["kind"] = kind;
            payload["difficulty"] = difficulty;
            payload["xp_reward"] = static_cast<Json::Int64>(xp);
            payload["evidence_required"] = evidence;
            payload["rubric"] = rubric;
            versionSnapshot(transaction,
                            context.member.organizationId,
                            "CHALLENGE",
                            code,
                            payload,
                            false,
                            context);
            Json::Value result = payload;
            result["published"] = false;
            return result;
        });
}

Json::Value AtlasService::saveChapter(const AuthContext& context,
                                      const Json::Value& body)
{
    requireAtlasAuthor(context);
    const std::string code = web::requireString(body, "code", 80);
    if (!std::regex_match(code, std::regex("^[a-z0-9][a-z0-9-]{2,79}$")))
        throw web::ApiError(422, "INVALID_FIELD",
                            "code must be a lowercase slug");
    const std::string region = web::requireString(body, "region_code", 80);
    const std::string title = web::requireString(body, "title", 200);
    const std::string description = web::optionalString(body, "description");
    const std::string knowledge =
        web::optionalString(body, "knowledge_entry", "");
    const std::int64_t sortOrder = web::optionalInt64(body, "sort_order", 0);
    const std::string prerequisite =
        web::optionalString(body, "prerequisite_code");
    const std::string scenario = web::optionalString(body, "scenario_code");
    const std::string challenge = web::optionalString(body, "challenge_code");
    const std::int64_t xp = web::optionalInt64(body, "xp_reward", 0);
    if (xp < 0 || xp > 1000)
        throw web::ApiError(422, "INVALID_FIELD",
                            "xp_reward must be between 0 and 1000");
    if (!prerequisite.empty() && prerequisite == code)
        throw web::ApiError(422, "INVALID_FIELD",
                            "a chapter cannot require itself");

    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            auto regionRow = transaction.execSqlSync(
                "SELECT 1 FROM atlas_regions WHERE code = $1", region);
            if (regionRow.empty())
                throw web::ApiError(404, "REGION_NOT_FOUND", "Atlas region not found");
            if (!prerequisite.empty())
            {
                auto prerequisiteRow = transaction.execSqlSync(
                    "SELECT 1 FROM atlas_chapters WHERE code = $1", prerequisite);
                if (prerequisiteRow.empty())
                    throw web::ApiError(404, "CHAPTER_NOT_FOUND",
                                        "Prerequisite chapter not found");
                std::string cursor = prerequisite;
                int guard = 0;
                while (!cursor.empty() && guard < 100)
                {
                    auto parent = transaction.execSqlSync(
                        "SELECT prerequisite_code FROM atlas_chapters WHERE code = $1",
                        cursor);
                    if (parent.empty() || parent[0]["prerequisite_code"].isNull())
                        break;
                    cursor = parent[0]["prerequisite_code"].as<std::string>();
                    if (cursor == code)
                        throw web::ApiError(422, "INVALID_FIELD",
                                            "the prerequisite chain would form a cycle");
                    ++guard;
                }
            }
            if (!challenge.empty())
            {
                auto challengeRow = transaction.execSqlSync(
                    "SELECT 1 FROM atlas_challenges WHERE code = $1", challenge);
                if (challengeRow.empty())
                    throw web::ApiError(404, "CHALLENGE_NOT_FOUND",
                                        "Atlas challenge not found");
            }
            if (!scenario.empty())
            {
                auto scenarioRow = transaction.execSqlSync(
                    "SELECT 1 FROM game_scenarios WHERE code = $1", scenario);
                if (scenarioRow.empty())
                    throw web::ApiError(404, "SCENARIO_NOT_FOUND",
                                        "Build Lab scenario not found");
            }
            transaction.execSqlSync(
                "INSERT INTO atlas_chapters "
                "(code, region_code, title, description, knowledge_entry, sort_order, "
                " prerequisite_code, scenario_code, challenge_code, xp_reward, "
                " published, created_by) "
                "VALUES ($1, $2, $3, $4, $5, $6, NULLIF($7, ''), NULLIF($8, ''), "
                "        NULLIF($9, ''), $10, false, $11) "
                "ON CONFLICT (code) DO UPDATE SET region_code = EXCLUDED.region_code, "
                "title = EXCLUDED.title, description = EXCLUDED.description, "
                "knowledge_entry = EXCLUDED.knowledge_entry, "
                "sort_order = EXCLUDED.sort_order, "
                "prerequisite_code = EXCLUDED.prerequisite_code, "
                "scenario_code = EXCLUDED.scenario_code, "
                "challenge_code = EXCLUDED.challenge_code, "
                "xp_reward = EXCLUDED.xp_reward, published = false, updated_at = now()",
                code,
                region,
                title,
                description,
                knowledge,
                static_cast<int>(sortOrder),
                prerequisite,
                scenario,
                challenge,
                static_cast<int>(xp),
                context.member.id);
            Json::Value payload;
            payload["code"] = code;
            payload["region_code"] = region;
            payload["title"] = title;
            payload["description"] = description;
            payload["knowledge_entry"] = knowledge;
            payload["sort_order"] = static_cast<Json::Int64>(sortOrder);
            payload["prerequisite_code"] =
                prerequisite.empty() ? Json::Value::null
                                     : Json::Value(prerequisite);
            payload["scenario_code"] =
                scenario.empty() ? Json::Value::null : Json::Value(scenario);
            payload["challenge_code"] =
                challenge.empty() ? Json::Value::null : Json::Value(challenge);
            payload["xp_reward"] = static_cast<Json::Int64>(xp);
            versionSnapshot(transaction,
                            context.member.organizationId,
                            "CHAPTER",
                            code,
                            payload,
                            false,
                            context);
            Json::Value result = payload;
            result["published"] = false;
            return result;
        });
}

Json::Value AtlasService::publish(const AuthContext& context,
                                  const std::string& contentType,
                                  const std::string& code)
{
    requireAtlasAuthor(context);
    const std::string type = upperCopy(contentType);
    if (type != "REGION" && type != "CHAPTER" && type != "CHALLENGE")
        throw web::ApiError(400, "INVALID_FIELD", "unknown Atlas content type");
    return infrastructure::inTransaction(
        [&](infrastructure::Transaction& transaction) -> Json::Value {
            if (type == "REGION")
            {
                auto updated = transaction.execSqlSync(
                    "UPDATE atlas_regions SET published = true, updated_at = now() "
                    "WHERE code = $1 RETURNING code, name, description, sort_order",
                    code);
                if (updated.empty())
                    throw web::ApiError(404, "REGION_NOT_FOUND",
                                        "Atlas region not found");
                Json::Value payload;
                payload["code"] = updated[0]["code"].as<std::string>();
                payload["name"] = updated[0]["name"].as<std::string>();
                payload["description"] = updated[0]["description"].as<std::string>();
                payload["sort_order"] = updated[0]["sort_order"].as<int>();
                versionSnapshot(transaction, context.member.organizationId,
                                "REGION", code, payload, true, context);
            }
            else if (type == "CHALLENGE")
            {
                auto updated = transaction.execSqlSync(
                    "UPDATE atlas_challenges SET published = true, updated_at = now() "
                    "WHERE code = $1 RETURNING code, title, prompt, kind, difficulty, "
                    "xp_reward, evidence_required, rubric::text AS rubric",
                    code);
                if (updated.empty())
                    throw web::ApiError(404, "CHALLENGE_NOT_FOUND",
                                        "Atlas challenge not found");
                Json::Value payload;
                payload["code"] = updated[0]["code"].as<std::string>();
                payload["title"] = updated[0]["title"].as<std::string>();
                payload["prompt"] = updated[0]["prompt"].as<std::string>();
                payload["kind"] = updated[0]["kind"].as<std::string>();
                payload["difficulty"] = updated[0]["difficulty"].as<std::string>();
                payload["xp_reward"] = updated[0]["xp_reward"].as<int>();
                payload["evidence_required"] =
                    updated[0]["evidence_required"].as<std::string>();
                payload["rubric"] =
                    parseJsonObject(updated[0]["rubric"].as<std::string>());
                versionSnapshot(transaction, context.member.organizationId,
                                "CHALLENGE", code, payload, true, context);
            }
            else
            {
                auto chapter = transaction.execSqlSync(
                    "SELECT c.code, c.region_code, r.published AS region_published "
                    "FROM atlas_chapters c JOIN atlas_regions r ON r.code = c.region_code "
                    "WHERE c.code = $1 FOR UPDATE",
                    code);
                if (chapter.empty())
                    throw web::ApiError(404, "CHAPTER_NOT_FOUND",
                                        "Atlas chapter not found");
                if (!chapter[0]["region_published"].as<bool>())
                    throw web::ApiError(409, "REGION_NOT_PUBLISHED",
                                        "Publish the region before its chapters");
                auto updated = transaction.execSqlSync(
                    "UPDATE atlas_chapters SET published = true, updated_at = now() "
                    "WHERE code = $1 RETURNING code, region_code, title, description, "
                    "knowledge_entry, sort_order, prerequisite_code, scenario_code, "
                    "challenge_code, xp_reward",
                    code);
                Json::Value payload;
                payload["code"] = updated[0]["code"].as<std::string>();
                payload["region_code"] = updated[0]["region_code"].as<std::string>();
                payload["title"] = updated[0]["title"].as<std::string>();
                payload["description"] = updated[0]["description"].as<std::string>();
                payload["knowledge_entry"] =
                    updated[0]["knowledge_entry"].as<std::string>();
                payload["sort_order"] = updated[0]["sort_order"].as<int>();
                payload["prerequisite_code"] = updated[0]["prerequisite_code"].isNull()
                                                   ? Json::Value::null
                                                   : Json::Value(updated[0]["prerequisite_code"].as<std::string>());
                payload["scenario_code"] = updated[0]["scenario_code"].isNull()
                                               ? Json::Value::null
                                               : Json::Value(updated[0]["scenario_code"].as<std::string>());
                payload["challenge_code"] = updated[0]["challenge_code"].isNull()
                                                ? Json::Value::null
                                                : Json::Value(updated[0]["challenge_code"].as<std::string>());
                payload["xp_reward"] = updated[0]["xp_reward"].as<int>();
                versionSnapshot(transaction, context.member.organizationId,
                                "CHAPTER", code, payload, true, context);
            }
            Json::Value payload;
            payload["content_type"] = type;
            payload["code"] = code;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "ATLAS_CONTENT_PUBLISHED",
                                             "atlas_content",
                                             context.member.id,
                                             payload);
            Json::Value result;
            result["content_type"] = type;
            result["code"] = code;
            result["published"] = true;
            return result;
        });
}

}  // namespace dcms::application
