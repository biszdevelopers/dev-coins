#include "application/game/BuildLabService.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "application/ledger/LedgerService.h"
#include "application/notification/NotificationService.h"
#include "application/xp/XpService.h"
#include "domain/game/BuildLab.h"
#include "infrastructure/audit/AuditLog.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"

namespace dcms::application {
namespace {

using drogon::orm::Row;
using drogon::orm::Transaction;
using infrastructure::Database;

constexpr int kWeeklyGameplayXpCap = 300;

bool looksLikeUuid(const std::string& value)
{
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

std::string jsonText(const Json::Value& value)
{
    Json::StreamWriterBuilder builder;
    builder["indentation"] = "";
    return Json::writeString(builder, value);
}

std::vector<std::string> parseDeck(const Json::Value& value)
{
    if (!value.isArray() || value.size() != 12)
        throw web::ApiError(400, "INVALID_DECK",
                            "A deck must contain exactly 12 cards");
    std::vector<std::string> cards;
    std::set<std::string> seen;
    for (const auto& item : value)
    {
        if (!item.isString())
            throw web::ApiError(400, "INVALID_DECK", "Deck cards must be names");
        const std::string code = item.asString();
        if (domain::findFunctionalCard(code) == nullptr)
            throw web::ApiError(400, "INVALID_DECK", "Unknown deck card: " + code);
        if (!seen.insert(code).second)
            throw web::ApiError(400, "INVALID_DECK", "A deck may not repeat a card");
        cards.push_back(code);
    }
    return cards;
}


Json::Value sessionJson(const Row& row)
{
    Json::Value item;
    item["id"] = row["id"].as<std::string>();
    item["scenario_id"] = row["scenario_id"].as<std::string>();
    item["scenario_code"] = row["code"].as<std::string>();
    item["title"] = row["title"].as<std::string>();
    item["mode"] = row["mode"].as<std::string>();
    item["status"] = row["status"].as<std::string>();
    item["max_players"] = number(row["max_players"].as<std::int64_t>());
    item["turn_number"] = number(row["turn_number"].as<std::int64_t>());
    item["score"] = number(row["score"].as<std::int64_t>());
    item["host_member_id"] = row["host_member_id"].as<std::string>();
    item["created_at"] = row["created_at"].as<std::string>();
    item["started_at"] = optionalText(row, "started_at");
    item["completed_at"] = optionalText(row, "completed_at");
    return item;
}

std::string sessionSelect()
{
    return "SELECT s.id::text AS id, s.scenario_id::text AS scenario_id, "
           "g.code, g.title, s.mode, s.status, s.max_players, s.turn_number, "
           "s.score, s.host_member_id::text AS host_member_id, " +
           web::sqlUtc("s.created_at") + " AS created_at, " +
           web::sqlUtc("s.started_at") + " AS started_at, " +
           web::sqlUtc("s.completed_at") + " AS completed_at "
           "FROM game_sessions s "
           "JOIN game_scenarios g ON g.id = s.scenario_id ";
}

Json::Value playersJson(Transaction& transaction,
                        const std::string& organizationId,
                        const std::string& sessionId)
{
    auto rows = transaction.execSqlSync(
        "SELECT p.member_id::text AS member_id, m.username AS username, "
        "p.seat, p.status, p.ready "
        "FROM game_session_players p "
        "JOIN members m ON m.id = p.member_id "
        "WHERE p.organization_id = $1 AND p.session_id = $2 "
        "ORDER BY p.seat",
        organizationId,
        sessionId);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["member_id"] = row["member_id"].as<std::string>();
        item["username"] = row["username"].as<std::string>();
        item["seat"] = number(row["seat"].as<std::int64_t>());
        item["status"] = row["status"].as<std::string>();
        item["ready"] = row["ready"].as<bool>();
        items.append(item);
    }
    return items;
}

Json::Value buildStateResponse(Transaction& transaction,
                               const std::string& organizationId,
                               const std::string& memberId,
                               const Row& session)
{
    auto stateRows = transaction.execSqlSync(
        "SELECT state::text AS state FROM game_sessions WHERE id = $1",
        session["id"].as<std::string>());
    if (stateRows.empty())
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    Json::CharReaderBuilder builder;
    Json::Value state;
    std::string errors;
    std::istringstream stream(stateRows[0]["state"].as<std::string>());
    if (!Json::parseFromStream(builder, stream, &state, &errors))
        throw std::runtime_error("stored game state is invalid");

    Json::Value result;
    result["session"] = sessionJson(session);
    result["state"] = domain::publicState(state);
    result["players"] = playersJson(transaction, organizationId, session["id"].as<std::string>());
    result["turn_member_id"] =
        state["players"].isArray() && state["players"].size() > 0
            ? state["players"][static_cast<Json::ArrayIndex>(
                  std::min<int>(state["turn_index"].asInt(),
                                state["players"].size() - 1))]
            : Json::Value::null;
    (void)memberId;
    return result;
}

Row loadSessionForMember(Transaction& transaction,
                         const std::string& organizationId,
                         const std::string& memberId,
                         const std::string& sessionId,
                         bool lock)
{
    std::string sql =
        sessionSelect() +
        "WHERE s.id = $1 AND s.organization_id = $2 "
        "AND EXISTS (SELECT 1 FROM game_session_players p "
        "            WHERE p.session_id = s.id AND p.member_id = $3 "
        "            AND p.status = 'JOINED')";
    if (lock)
        sql += " FOR UPDATE OF s";
    auto rows = transaction.execSqlSync(sql, sessionId, organizationId, memberId);
    if (rows.empty())
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return rows[0];
}

int nextActionSequence(Transaction& transaction, const std::string& sessionId)
{
    auto rows = transaction.execSqlSync(
        "SELECT COALESCE(MAX(sequence), 0) + 1 AS next "
        "FROM game_actions WHERE session_id = $1",
        sessionId);
    return rows.empty() ? 1 : static_cast<int>(rows[0]["next"].as<std::int64_t>());
}

std::string recordAction(Transaction& transaction,
                         const std::string& organizationId,
                         const std::string& sessionId,
                         const std::string& actor,
                         int turnNumber,
                         const std::string& action,
                         const std::string& cardCode,
                         const std::string& targetId,
                         const std::string& note)
{
    const int sequence = nextActionSequence(transaction, sessionId);
    auto inserted = transaction.execSqlSync(
        "INSERT INTO game_actions "
        "(organization_id, session_id, actor_member_id, sequence, turn_number, "
        " action, card_code, target_id, note) "
        "VALUES ($1, $2, $3, $4, $5, $6, NULLIF($7, ''), NULLIF($8, ''), $9) "
        "RETURNING public_id::text",
        organizationId,
        sessionId,
        actor,
        sequence,
        turnNumber,
        action,
        cardCode,
        targetId,
        note);
    return inserted[0]["public_id"].as<std::string>();
}

void awardCompletion(Transaction& transaction,
                     const std::string& organizationId,
                     const std::string& sessionId,
                     const std::string& sessionTitle,
                     const Json::Value& state)
{
    if (!state["completed"].asBool())
        return;
    auto scenario = transaction.execSqlSync(
        "SELECT g.id::text AS id, g.code, g.reward_xp "
        "FROM game_sessions s JOIN game_scenarios g ON g.id = s.scenario_id "
        "WHERE s.id = $1 AND s.organization_id = $2",
        sessionId,
        organizationId);
    if (scenario.empty())
        throw std::runtime_error("game scenario disappeared");
    const std::string scenarioId = scenario[0]["id"].as<std::string>();
    const std::string scenarioCode = scenario[0]["code"].as<std::string>();
    const int rewardXp = scenario[0]["reward_xp"].as<int>();
    const int score = state["score"].asInt();

    auto players = transaction.execSqlSync(
        "SELECT member_id::text AS member_id FROM game_session_players "
        "WHERE session_id = $1 AND organization_id = $2 AND status = 'JOINED'",
        sessionId,
        organizationId);
    for (const auto& player : players)
    {
        const std::string memberId = player["member_id"].as<std::string>();
        auto prior = transaction.execSqlSync(
            "SELECT 1 FROM game_rewards "
            "WHERE organization_id = $1 AND member_id = $2 "
            "AND scenario_id = $3",
            organizationId,
            memberId,
            scenarioId);
        int xp = 0;
        if (prior.empty() && rewardXp > 0)
        {
            auto used = transaction.execSqlSync(
                "SELECT COALESCE(SUM(earned_delta), 0) AS used FROM xp_events "
                "WHERE organization_id = $1 AND member_id = $2 "
                "AND kind = 'GAMEPLAY' "
                "AND created_at >= date_trunc('week', now())",
                organizationId,
                memberId);
            const int already =
                used.empty() ? 0 : static_cast<int>(used[0]["used"].as<std::int64_t>());
            xp = std::min(rewardXp, std::max(0, kWeeklyGameplayXpCap - already));
            if (xp > 0)
            {
                XpService::appendEvent(transaction,
                                       organizationId,
                                       memberId,
                                       xp,
                                       0,
                                       "GAMEPLAY",
                                       "Build Lab: " + scenarioCode,
                                       "GAME_SESSION",
                                       sessionId,
                                       memberId);
            }
        }
        transaction.execSqlSync(
            "INSERT INTO game_rewards "
            "(organization_id, member_id, session_id, scenario_id, xp_awarded, "
            " score) VALUES ($1, $2, $3, $4, $5, $6) "
            "ON CONFLICT (organization_id, member_id, session_id) DO NOTHING",
            organizationId,
            memberId,
            sessionId,
            scenarioId,
            xp,
            score);
        NotificationService::notify(
            transaction,
            organizationId,
            memberId,
            "GAME_RESULT",
            "Build Lab complete",
            sessionTitle + " finished with " + std::to_string(score) +
                " points and " + std::to_string(xp) + " earned XP.",
            "game_session",
            sessionId);
    }
}

void updateSession(Transaction& transaction,
                   const std::string& organizationId,
                   const std::string& sessionId,
                   const Json::Value& state,
                   const std::string& status,
                   const std::string& turnMemberId,
                   const Json::Value& result)
{
    transaction.execSqlSync(
        "UPDATE game_sessions SET state = $3::jsonb, status = $4, "
        "turn_number = $5, turn_member_id = $6, score = $7, "
        "result = $8::jsonb, "
        "completed_at = CASE WHEN $4 IN ('COMPLETED','FAILED') "
        "                    THEN COALESCE(completed_at, now()) ELSE NULL END "
        "WHERE id = $1 AND organization_id = $2",
        sessionId,
        organizationId,
        jsonText(state),
        status,
        state["turn"].asInt(),
        turnMemberId,
        state["score"].asInt(),
        jsonText(result));
}

}  // namespace

Json::Value BuildLabService::cards()
{
    Json::Value items(Json::arrayValue);
    for (const auto& card : domain::functionalCards())
    {
        Json::Value item;
        item["code"] = card.code;
        item["name"] = card.name;
        item["cost"] = card.cost;
        item["description"] = card.description;
        items.append(item);
    }
    Json::Value result;
    result["items"] = items;
    result["deck_size"] = 12;
    return result;
}

Json::Value BuildLabService::scenarios(const AuthContext& context)
{
    auto rows = Database::client()->execSqlSync(
        "SELECT code, title, mode, difficulty, description, content_version, "
        "reward_xp FROM game_scenarios WHERE published "
        "ORDER BY difficulty, title");
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["code"] = row["code"].as<std::string>();
        item["title"] = row["title"].as<std::string>();
        item["mode"] = row["mode"].as<std::string>();
        item["difficulty"] = row["difficulty"].as<std::string>();
        item["description"] = row["description"].as<std::string>();
        item["content_version"] =
            number(row["content_version"].as<std::int64_t>());
        item["reward_xp"] = number(row["reward_xp"].as<std::int64_t>());
        items.append(item);
    }
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value BuildLabService::scenario(const AuthContext& context,
                                      const std::string& code)
{
    auto rows = Database::client()->execSqlSync(
        "SELECT definition::text AS definition, title, mode, difficulty, "
        "description, content_version, reward_xp FROM game_scenarios "
        "WHERE code = $1 AND published",
        code);
    if (rows.empty())
        throw web::ApiError(404, "SCENARIO_NOT_FOUND", "Scenario not found");
    Json::CharReaderBuilder builder;
    Json::Value definition;
    std::string errors;
    std::istringstream stream(rows[0]["definition"].as<std::string>());
    if (!Json::parseFromStream(builder, stream, &definition, &errors))
        throw std::runtime_error("scenario definition is invalid");
    Json::Value result;
    result["code"] = code;
    result["title"] = rows[0]["title"].as<std::string>();
    result["mode"] = rows[0]["mode"].as<std::string>();
    result["difficulty"] = rows[0]["difficulty"].as<std::string>();
    result["description"] = rows[0]["description"].as<std::string>();
    result["content_version"] =
        number(rows[0]["content_version"].as<std::int64_t>());
    result["reward_xp"] = number(rows[0]["reward_xp"].as<std::int64_t>());
    result["rules"] = definition["rules"];
    result["initial"] = definition["initial"];
    result["components"] = definition["components"];
    result["objectives"] = definition["objectives"];
    result["defect_count"] = static_cast<Json::Int64>(definition["defects"].size());
    int critical = 0;
    for (const auto& defect : definition["defects"])
        if (defect["critical"].asBool())
            ++critical;
    result["critical_defect_count"] = critical;
    result["explanation"] = definition.get("explanation", "");
    (void)context;
    return result;
}

Json::Value BuildLabService::decks(const AuthContext& context)
{
    auto rows = Database::client()->execSqlSync(
        "SELECT id::text AS id, name, cards::text AS cards, valid, " +
            web::sqlUtc("created_at") +
            " AS created_at FROM game_decks "
            "WHERE organization_id = $1 AND member_id = $2 ORDER BY name",
        context.member.organizationId,
        context.member.id);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["name"] = row["name"].as<std::string>();
        item["cards"] = row["cards"].as<std::string>();
        item["valid"] = row["valid"].as<bool>();
        item["created_at"] = row["created_at"].as<std::string>();
        items.append(item);
    }
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value BuildLabService::createDeck(const AuthContext& context,
                                        const Json::Value& body)
{
    const std::string name = web::requireString(body, "name", 80);
    if (!body.isMember("cards"))
        throw web::ApiError(400, "MISSING_FIELD", "cards is required");
    const auto cards = parseDeck(body["cards"]);
    auto rows = Database::client()->execSqlSync(
        "INSERT INTO game_decks (organization_id, member_id, name, cards, valid) "
        "VALUES ($1, $2, $3, $4::jsonb, true) "
        "ON CONFLICT (organization_id, member_id, name) DO UPDATE "
        "SET cards = EXCLUDED.cards, valid = true RETURNING id::text",
        context.member.organizationId,
        context.member.id,
        name,
        jsonText(body["cards"]));
    Json::Value result;
    result["id"] = rows[0]["id"].as<std::string>();
    result["name"] = name;
    result["cards"] = body["cards"];
    result["valid"] = true;
    (void)cards;
    return result;
}

Json::Value BuildLabService::sessions(const AuthContext& context)
{
    auto rows = Database::client()->execSqlSync(
        sessionSelect() +
            "WHERE s.organization_id = $1 AND EXISTS ("
            " SELECT 1 FROM game_session_players p WHERE p.session_id = s.id "
            " AND p.member_id = $2) ORDER BY s.created_at DESC LIMIT 50",
        context.member.organizationId,
        context.member.id);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
        items.append(sessionJson(row));
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value BuildLabService::startSession(const AuthContext& context,
                                          const std::string& idempotencyKey,
                                          const Json::Value& body)
{
    const std::string scenarioCode =
        web::requireString(body, "scenario_code", 80);
    const std::string mode = web::requireString(body, "mode", 20);
    if (mode != "SOLO" && mode != "COOPERATIVE" && mode != "COMPETITIVE" &&
        mode != "SANDBOX")
        throw web::ApiError(400, "INVALID_FIELD",
                            "mode must be SOLO, COOPERATIVE, COMPETITIVE, or SANDBOX");

    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto existing = beginIdempotentOperation(
                transaction,
                context.member.organizationId,
                context.member.id,
                "build_lab_session",
                idempotencyKey);
            if (existing)
            {
                auto session = transaction.execSqlSync(
                    sessionSelect() + "WHERE s.id = $1 AND s.organization_id = $2",
                    *existing,
                    context.member.organizationId);
                if (session.empty())
                    throw web::ApiError(404, "SESSION_NOT_FOUND",
                                        "Session not found");
                return buildStateResponse(transaction,
                                          context.member.organizationId,
                                          context.member.id,
                                          session[0]);
            }

            auto scenario = transaction.execSqlSync(
                "SELECT id::text AS id, definition::text AS definition, "
                "content_version, reward_xp, mode FROM game_scenarios "
                "WHERE code = $1 AND published",
                scenarioCode);
            if (scenario.empty())
                throw web::ApiError(404, "SCENARIO_NOT_FOUND",
                                    "Scenario not found");
            Json::CharReaderBuilder builder;
            Json::Value definition;
            std::string errors;
            std::istringstream stream(scenario[0]["definition"].as<std::string>());
            if (!Json::parseFromStream(builder, stream, &definition, &errors))
                throw std::runtime_error("scenario definition is invalid");

            Json::Value deckJson;
            if (body.isMember("deck_id") && body["deck_id"].isString())
            {
                auto deck = transaction.execSqlSync(
                    "SELECT cards::text AS cards FROM game_decks "
                    "WHERE id = $1 AND organization_id = $2 AND member_id = $3",
                    body["deck_id"].asString(),
                    context.member.organizationId,
                    context.member.id);
                if (deck.empty())
                    throw web::ApiError(404, "DECK_NOT_FOUND", "Deck not found");
                Json::CharReaderBuilder deckBuilder;
                std::string deckErrors;
                std::istringstream deckStream(deck[0]["cards"].as<std::string>());
                if (!Json::parseFromStream(
                        deckBuilder, deckStream, &deckJson, &deckErrors))
                    throw std::runtime_error("stored deck is invalid");
            }
            else
            {
                deckJson = definition["deck"];
            }
            const auto deck = parseDeck(deckJson);
            const std::vector<std::string> players = {context.member.id};
            const std::int64_t seed =
                std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::system_clock::now().time_since_epoch())
                    .count();
            Json::Value state =
                domain::newSessionState(definition, deck, players, seed);

            const bool solo = mode == "SOLO" || mode == "SANDBOX";
            const int maxPlayers = mode == "COOPERATIVE" ? 4
                                   : mode == "COMPETITIVE" ? 2
                                                           : 1;
            const std::string status = solo ? "ACTIVE" : "LOBBY";
            auto inserted = transaction.execSqlSync(
                "INSERT INTO game_sessions "
                "(organization_id, scenario_id, scenario_version, "
                " scenario_snapshot, host_member_id, mode, status, max_players, "
                " state, turn_number, turn_member_id, score, started_at) "
                "VALUES ($1, $2, $3, $4::jsonb, $5, $6, $7, $8, $9::jsonb, 1, "
                "        $5, 0, CASE WHEN $7 = 'ACTIVE' THEN now() ELSE NULL END) "
                "RETURNING id::text",
                context.member.organizationId,
                scenario[0]["id"].as<std::string>(),
                scenario[0]["content_version"].as<int>(),
                scenario[0]["definition"].as<std::string>(),
                context.member.id,
                mode,
                status,
                maxPlayers,
                jsonText(state));
            const std::string sessionId = inserted[0]["id"].as<std::string>();
            transaction.execSqlSync(
                "INSERT INTO game_session_players "
                "(session_id, organization_id, member_id, seat, status, ready) "
                "VALUES ($1, $2, $3, 0, 'JOINED', $4)",
                sessionId,
                context.member.organizationId,
                context.member.id,
                solo);
            if (solo)
                recordAction(transaction,
                             context.member.organizationId,
                             sessionId,
                             context.member.id,
                             1,
                             "START",
                             "",
                             "",
                             "Solo session started");
            completeIdempotentOperation(transaction,
                                        context.member.organizationId,
                                        context.member.id,
                                        "build_lab_session",
                                        idempotencyKey,
                                        sessionId);
            Json::Value audit;
            audit["scenario_code"] = scenarioCode;
            audit["mode"] = mode;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "GAME_SESSION_STARTED",
                                             "game_session",
                                             sessionId,
                                             audit);
            auto session = transaction.execSqlSync(
                sessionSelect() + "WHERE s.id = $1", sessionId);
            return buildStateResponse(transaction,
                                      context.member.organizationId,
                                      context.member.id,
                                      session[0]);
        });
}

Json::Value BuildLabService::sessionState(const AuthContext& context,
                                          const std::string& sessionId)
{
    if (!looksLikeUuid(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            const Row session = loadSessionForMember(transaction,
                                                     context.member.organizationId,
                                                     context.member.id,
                                                     sessionId,
                                                     false);
            return buildStateResponse(transaction,
                                      context.member.organizationId,
                                      context.member.id,
                                      session);
        });
}

Json::Value BuildLabService::joinSession(const AuthContext& context,
                                         const std::string& sessionId)
{
    if (!looksLikeUuid(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT s.id::text AS id, s.organization_id::text, s.mode, "
                "s.status, s.max_players, s.state::text AS state "
                "FROM game_sessions s "
                "WHERE s.id = $1 AND s.organization_id = $2 FOR UPDATE",
                sessionId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
            if (rows[0]["status"].as<std::string>() != "LOBBY")
                throw web::ApiError(409, "SESSION_NOT_JOINABLE",
                                    "This session is not accepting players");
            auto existing = transaction.execSqlSync(
                "SELECT 1 FROM game_session_players "
                "WHERE session_id = $1 AND member_id = $2",
                sessionId,
                context.member.id);
            if (!existing.empty())
                return buildStateResponse(transaction,
                                          context.member.organizationId,
                                          context.member.id,
                                          loadSessionForMember(transaction,
                                                               context.member.organizationId,
                                                               context.member.id,
                                                               sessionId,
                                                               false));
            auto count = transaction.execSqlSync(
                "SELECT count(*) AS total, COALESCE(MAX(seat), -1) + 1 AS next "
                "FROM game_session_players WHERE session_id = $1 "
                "AND status = 'JOINED'",
                sessionId);
            const int total = count[0]["total"].as<int>();
            if (total >= rows[0]["max_players"].as<int>())
                throw web::ApiError(409, "SESSION_FULL", "This session is full");
            const int seat = count[0]["next"].as<int>();
            transaction.execSqlSync(
                "INSERT INTO game_session_players "
                "(session_id, organization_id, member_id, seat, status) "
                "VALUES ($1, $2, $3, $4, 'JOINED')",
                sessionId,
                context.member.organizationId,
                context.member.id,
                seat);

            Json::CharReaderBuilder builder;
            Json::Value state;
            std::string errors;
            std::istringstream stream(rows[0]["state"].as<std::string>());
            if (!Json::parseFromStream(builder, stream, &state, &errors))
                throw std::runtime_error("stored game state is invalid");
            state["players"].append(context.member.id);
            transaction.execSqlSync(
                "UPDATE game_sessions SET state = $2::jsonb WHERE id = $1",
                sessionId,
                jsonText(state));
            recordAction(transaction,
                         context.member.organizationId,
                         sessionId,
                         context.member.id,
                         state["turn"].asInt(),
                         "JOIN",
                         "",
                         "",
                         "Player joined");
            return buildStateResponse(transaction,
                                      context.member.organizationId,
                                      context.member.id,
                                      loadSessionForMember(transaction,
                                                           context.member.organizationId,
                                                           context.member.id,
                                                           sessionId,
                                                           false));
        });
}

Json::Value BuildLabService::startLobby(const AuthContext& context,
                                        const std::string& sessionId)
{
    if (!looksLikeUuid(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT s.id::text AS id, s.host_member_id::text AS host, "
                "s.status, s.state::text AS state, s.turn_member_id::text "
                "AS turn_member FROM game_sessions s "
                "WHERE s.id = $1 AND s.organization_id = $2 FOR UPDATE",
                sessionId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
            if (rows[0]["host"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the host may start this session");
            if (rows[0]["status"].as<std::string>() != "LOBBY")
                throw web::ApiError(409, "SESSION_NOT_LOBBY",
                                    "The session is not in the lobby");
            auto players = transaction.execSqlSync(
                "SELECT member_id::text AS member_id FROM game_session_players "
                "WHERE session_id = $1 AND status = 'JOINED' ORDER BY seat",
                sessionId);
            if (players.empty())
                throw web::ApiError(409, "NO_PLAYERS",
                                    "The session has no joined players");
            const std::string first = players[0]["member_id"].as<std::string>();
            transaction.execSqlSync(
                "UPDATE game_sessions SET status = 'ACTIVE', "
                "started_at = now(), turn_member_id = $2, turn_number = 1 "
                "WHERE id = $1",
                sessionId,
                first);
            recordAction(transaction,
                         context.member.organizationId,
                         sessionId,
                         context.member.id,
                         1,
                         "START",
                         "",
                         "",
                         "Lobby started");
            return buildStateResponse(transaction,
                                      context.member.organizationId,
                                      context.member.id,
                                      loadSessionForMember(transaction,
                                                           context.member.organizationId,
                                                           context.member.id,
                                                           sessionId,
                                                           false));
        });
}

Json::Value BuildLabService::playCard(const AuthContext& context,
                                      const std::string& sessionId,
                                      const std::string& idempotencyKey,
                                      const std::string& cardCode,
                                      const std::string& targetId)
{
    if (!looksLikeUuid(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto existing = beginIdempotentOperation(
                transaction,
                context.member.organizationId,
                context.member.id,
                "game_action",
                idempotencyKey);
            if (existing)
            {
                auto action = transaction.execSqlSync(
                    "SELECT session_id::text AS session_id, action, card_code "
                    "FROM game_actions WHERE public_id = $1",
                    *existing);
                if (action.empty() ||
                    action[0]["session_id"].as<std::string>() != sessionId ||
                    action[0]["action"].as<std::string>() != "PLAY_CARD" ||
                    action[0]["card_code"].as<std::string>() != cardCode)
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was used for another action");
                return buildStateResponse(transaction,
                                          context.member.organizationId,
                                          context.member.id,
                                          loadSessionForMember(transaction,
                                                               context.member.organizationId,
                                                               context.member.id,
                                                               sessionId,
                                                               false));
            }
            Row session = loadSessionForMember(transaction,
                                               context.member.organizationId,
                                               context.member.id,
                                               sessionId,
                                               true);
            if (session["status"].as<std::string>() != "ACTIVE")
                throw web::ApiError(409, "SESSION_NOT_ACTIVE",
                                    "The session is not active");
            auto rows = transaction.execSqlSync(
                "SELECT state::text AS state, turn_member_id::text AS turn_member "
                "FROM game_sessions WHERE id = $1",
                sessionId);
            Json::CharReaderBuilder builder;
            Json::Value state;
            std::string errors;
            std::istringstream stream(rows[0]["state"].as<std::string>());
            if (!Json::parseFromStream(builder, stream, &state, &errors))
                throw std::runtime_error("stored game state is invalid");
            if (rows[0]["turn_member"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "NOT_YOUR_TURN", "It is another player's turn");
            std::string error;
            if (!domain::applyCard(state, cardCode, targetId, error))
                throw web::ApiError(422, "INVALID_GAME_ACTION", error);
            const auto actionId = recordAction(transaction,
                                               context.member.organizationId,
                                               sessionId,
                                               context.member.id,
                                               state["turn"].asInt(),
                                               "PLAY_CARD",
                                               cardCode,
                                               targetId,
                                               "");            const std::string status = state["completed"].asBool()
                                           ? "COMPLETED"
                                           : state["failed"].asBool() ? "FAILED"
                                                                       : "ACTIVE";
            Json::Value result;
            result["score"] = state["score"];
            result["completed"] = state["completed"];
            result["failed"] = state["failed"];
            updateSession(transaction,
                          context.member.organizationId,
                          sessionId,
                          state,
                          status,
                          rows[0]["turn_member"].as<std::string>(),
                          result);
            if (status == "COMPLETED")
                awardCompletion(transaction,
                                context.member.organizationId,
                                sessionId,
                                session["title"].as<std::string>(),
                                state);
            completeIdempotentOperation(transaction,
                                        context.member.organizationId,
                                        context.member.id,
                                        "game_action",
                                        idempotencyKey,
                                        actionId);
            return buildStateResponse(transaction,
                                      context.member.organizationId,
                                      context.member.id,
                                      loadSessionForMember(transaction,
                                                           context.member.organizationId,
                                                           context.member.id,
                                                           sessionId,
                                                           false));
        });
}

Json::Value BuildLabService::endTurn(const AuthContext& context,
                                     const std::string& sessionId,
                                     const std::string& idempotencyKey)
{
    if (!looksLikeUuid(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto existing = beginIdempotentOperation(
                transaction,
                context.member.organizationId,
                context.member.id,
                "game_action",
                idempotencyKey);
            if (existing)
            {
                auto action = transaction.execSqlSync(
                    "SELECT session_id::text AS session_id, action "
                    "FROM game_actions WHERE public_id = $1",
                    *existing);
                if (action.empty() ||
                    action[0]["session_id"].as<std::string>() != sessionId ||
                    action[0]["action"].as<std::string>() != "END_TURN")
                    throw web::ApiError(409, "IDEMPOTENCY_CONFLICT",
                                        "The idempotency key was used for another action");
                return buildStateResponse(transaction,
                                          context.member.organizationId,
                                          context.member.id,
                                          loadSessionForMember(transaction,
                                                               context.member.organizationId,
                                                               context.member.id,
                                                               sessionId,
                                                               false));
            }
            Row session = loadSessionForMember(transaction,
                                               context.member.organizationId,
                                               context.member.id,
                                               sessionId,
                                               true);
            if (session["status"].as<std::string>() != "ACTIVE")
                throw web::ApiError(409, "SESSION_NOT_ACTIVE",
                                    "The session is not active");
            auto rows = transaction.execSqlSync(
                "SELECT state::text AS state, turn_member_id::text AS turn_member "
                "FROM game_sessions WHERE id = $1",
                sessionId);
            Json::CharReaderBuilder builder;
            Json::Value state;
            std::string errors;
            std::istringstream stream(rows[0]["state"].as<std::string>());
            if (!Json::parseFromStream(builder, stream, &state, &errors))
                throw std::runtime_error("stored game state is invalid");
            if (rows[0]["turn_member"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "NOT_YOUR_TURN", "It is another player's turn");
            domain::endTurn(state);
            const auto actionId = recordAction(transaction,
                                               context.member.organizationId,
                                               sessionId,
                                               context.member.id,
                                               state["turn"].asInt(),
                                               "END_TURN",
                                               "",
                                               "",
                                               "");
            const std::string status = state["completed"].asBool()
                                           ? "COMPLETED"
                                           : state["failed"].asBool() ? "FAILED"
                                                                       : "ACTIVE";
            std::string nextMember = context.member.id;
            if (state["players"].isArray() && state["players"].size() > 0)
                nextMember = state["players"][static_cast<Json::ArrayIndex>(
                    std::min<int>(state["turn_index"].asInt(),
                                  state["players"].size() - 1))]
                                  .asString();
            Json::Value result;
            result["score"] = state["score"];
            result["completed"] = state["completed"];
            result["failed"] = state["failed"];
            updateSession(transaction,
                          context.member.organizationId,
                          sessionId,
                          state,
                          status,
                          nextMember,
                          result);
            if (status == "COMPLETED")
                awardCompletion(transaction,
                                context.member.organizationId,
                                sessionId,
                                session["title"].as<std::string>(),
                                state);
            completeIdempotentOperation(transaction,
                                        context.member.organizationId,
                                        context.member.id,
                                        "game_action",
                                        idempotencyKey,
                                        actionId);
            return buildStateResponse(transaction,
                                      context.member.organizationId,
                                      context.member.id,
                                      loadSessionForMember(transaction,
                                                           context.member.organizationId,
                                                           context.member.id,
                                                           sessionId,
                                                           false));
        });
}

Json::Value BuildLabService::abandon(const AuthContext& context,
                                     const std::string& sessionId)
{
    if (!looksLikeUuid(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto rows = transaction.execSqlSync(
                "SELECT s.id::text AS id, s.host_member_id::text AS host, "
                "s.status FROM game_sessions s WHERE s.id = $1 "
                "AND s.organization_id = $2 FOR UPDATE",
                sessionId,
                context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
            if (rows[0]["host"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the host may abandon this session");
            transaction.execSqlSync(
                "UPDATE game_sessions SET status = 'ABANDONED', "
                "completed_at = now() WHERE id = $1",
                sessionId);
            recordAction(transaction,
                         context.member.organizationId,
                         sessionId,
                         context.member.id,
                         0,
                         "ABANDON",
                         "",
                         "",
                         "Session abandoned");
            Json::Value result;
            result["session_id"] = sessionId;
            result["status"] = "ABANDONED";
            return result;
        });
}

Json::Value BuildLabService::replay(const AuthContext& context,
                                    const std::string& sessionId)
{
    if (!looksLikeUuid(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            const Row session = loadSessionForMember(transaction,
                                                     context.member.organizationId,
                                                     context.member.id,
                                                     sessionId,
                                                     false);
            auto actions = transaction.execSqlSync(
                "SELECT a.sequence, a.turn_number, a.action, a.card_code, "
                "a.target_id, a.note, m.username AS actor, " +
                    web::sqlUtc("a.created_at") +
                    " AS created_at FROM game_actions a "
                    "JOIN members m ON m.id = a.actor_member_id "
                    "WHERE a.session_id = $1 AND a.organization_id = $2 "
                    "ORDER BY a.sequence",
                sessionId,
                context.member.organizationId);
            Json::Value items(Json::arrayValue);
            for (const auto& row : actions)
            {
                Json::Value item;
                item["sequence"] = number(row["sequence"].as<std::int64_t>());
                item["turn"] = number(row["turn_number"].as<std::int64_t>());
                item["action"] = row["action"].as<std::string>();
                item["card_code"] = optionalText(row, "card_code");
                item["target_id"] = optionalText(row, "target_id");
                item["note"] = row["note"].as<std::string>();
                item["actor"] = row["actor"].as<std::string>();
                item["created_at"] = row["created_at"].as<std::string>();
                items.append(item);
            }
            Json::Value result;
            result["session"] = sessionJson(session);
            result["actions"] = items;
            return result;
        });
}

}  // namespace dcms::application
