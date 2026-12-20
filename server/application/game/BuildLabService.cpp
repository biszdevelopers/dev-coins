#include "application/game/BuildLabService.h"

#include <drogon/orm/DbClient.h>
#include <drogon/orm/Row.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <map>
#include <regex>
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
#include "infrastructure/content/GameContent.h"
#include "infrastructure/database/Database.h"
#include "web/HttpSupport.h"
#include "infrastructure/database/repositories/BuildLabServiceRepository.h"

namespace dcms::application {
namespace {

using dcms::infrastructure::Row;
using infrastructure::Transaction;
using infrastructure::Database;

constexpr int kWeeklyGameplayXpCap = 300;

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

std::string upperCopy(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return value;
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

Json::Value parseObjectText(const std::string& text)
{
    Json::CharReaderBuilder builder;
    builder["collectComments"] = false;
    Json::Value value;
    std::string errors;
    std::istringstream stream(text);
    if (!Json::parseFromStream(builder, stream, &value, &errors))
        throw std::runtime_error("stored JSON is invalid");
    return value;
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
    item["turn_timeout_seconds"] =
        row["turn_timeout_seconds"].as<int>();
    item["turn_deadline_at"] = optionalText(row, "turn_deadline_at");
    item["created_at"] = row["created_at"].as<std::string>();
    item["started_at"] = optionalText(row, "started_at");
    item["completed_at"] = optionalText(row, "completed_at");
    return item;
}

Json::Value playersJson(Transaction& transaction,
                        const std::string& organizationId,
                        const std::string& sessionId)
{
    auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameSessionPlayers(transaction, organizationId, sessionId);
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["member_id"] = row["member_id"].as<std::string>();
        item["username"] = row["username"].as<std::string>();
        item["seat"] = number(row["seat"].as<std::int64_t>());
        item["status"] = row["status"].as<std::string>();
        item["ready"] = row["ready"].as<bool>();
        item["score"] = row["score"].as<int>();
        item["result"] = parseObjectText(row["result"].as<std::string>());
        items.append(item);
    }
    return items;
}

Json::Value buildStateResponse(Transaction& transaction,
                               const std::string& organizationId,
                               const std::string& memberId,
                               const Row& session)
{
    auto stateRows = infrastructure::repositories::BuildLabServiceRepository::selectGameSessions(transaction, session["id"].as<std::string>());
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
    auto rows =
        infrastructure::repositories::BuildLabServiceRepository::selectMemberSession(
            transaction, lock, sessionId, organizationId, memberId);
    if (rows.empty())
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return rows[0];
}

int nextActionSequence(Transaction& transaction, const std::string& sessionId)
{
    auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameActions(transaction, sessionId);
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
    auto inserted = infrastructure::repositories::BuildLabServiceRepository::insertGameActions(transaction, organizationId, sessionId, actor, sequence, turnNumber, action, cardCode, targetId, note);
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
    auto scenario = infrastructure::repositories::BuildLabServiceRepository::selectGameSessions2(transaction, sessionId, organizationId);
    if (scenario.empty())
        throw std::runtime_error("game scenario disappeared");
    if (scenario[0]["mode"].as<std::string>() == "SANDBOX")
        return;
    const std::string mode = scenario[0]["mode"].as<std::string>();
    const std::string scenarioId = scenario[0]["id"].as<std::string>();
    const std::string scenarioCode = scenario[0]["code"].as<std::string>();
    const int rewardXp = scenario[0]["reward_xp"].as<int>();
    const int score = state["score"].asInt();

    if (mode == "COMPETITIVE")
    {
        auto contributions = infrastructure::repositories::BuildLabServiceRepository::selectGameActions2(transaction, sessionId, organizationId);
        std::map<std::string, int> points;
        for (const auto& row : contributions)
        {
            const std::string card = row["card_code"].as<std::string>();
            const int uses = row["uses"].as<int>();
            int perUse = 4;
            if (card == "debugger")
                perUse = 10;
            else if (card == "patch")
                perUse = 15;
            else if (card == "regression_test")
                perUse = 10;
            else if (card == "profiler")
                perUse = 8;
            else if (card == "optimization")
                perUse = 12;
            else if (card == "refactor")
                perUse = 8;
            else if (card == "rollback")
                perUse = 5;
            points[row["member_id"].as<std::string>()] += perUse * uses;
        }
        for (const auto& entry : points)
        {
            Json::Value result;
            result["points"] = entry.second;
            result["session_score"] = score;
            infrastructure::repositories::BuildLabServiceRepository::updateGameSessionPlayers(transaction, sessionId, organizationId, entry.second, jsonText(result), entry.first);
        }
    }

    auto players = infrastructure::repositories::BuildLabServiceRepository::selectGameSessionPlayers2(transaction, sessionId, organizationId);
    for (const auto& player : players)
    {
        const std::string memberId = player["member_id"].as<std::string>();
        infrastructure::repositories::BuildLabServiceRepository::selectMemberForUpdate(transaction, memberId, organizationId);
        auto prior = infrastructure::repositories::BuildLabServiceRepository::selectGameRewards(transaction, organizationId, memberId, scenarioId);
        int xp = 0;
        if (prior.empty() && rewardXp > 0)
        {
            auto used = infrastructure::repositories::BuildLabServiceRepository::selectXpEvents(transaction, organizationId, memberId);
            const int already =
                used.empty() ? 0 : static_cast<int>(used[0]["used"].as<std::int64_t>());
            xp = std::min(rewardXp, std::max(0, kWeeklyGameplayXpCap - already));
        }
        auto inserted = infrastructure::repositories::BuildLabServiceRepository::insertGameRewards(transaction, organizationId, memberId, sessionId, scenarioId, xp, score);
        if (inserted.empty())
            continue;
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
    infrastructure::repositories::BuildLabServiceRepository::updateGameSessions(transaction, sessionId, organizationId, jsonText(state), status, state["turn"].asInt(), turnMemberId, state["score"].asInt(), jsonText(result));
}

void maybeSaveCheckpoint(Transaction& transaction,
                         const std::string& organizationId,
                         const std::string& sessionId)
{
    auto counts = infrastructure::repositories::BuildLabServiceRepository::selectGameActions3(transaction, sessionId, organizationId);
    if (counts.empty())
        return;
    const int sequence = counts[0]["total"].as<int>();
    if (sequence == 0 || sequence % 25 != 0)
        return;
    infrastructure::repositories::BuildLabServiceRepository::insertGameCheckpoints(transaction, sessionId, sequence, organizationId);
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
    auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameScenarios(Database::client());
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
    auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameScenarios2(Database::client(), code);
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
    auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameDecks(Database::client(), context.member.organizationId, context.member.id);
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
    auto rows = infrastructure::repositories::BuildLabServiceRepository::insertGameDecks(Database::client(), context.member.organizationId, context.member.id, name, jsonText(body["cards"]));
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
    auto rows = infrastructure::repositories::BuildLabServiceRepository::query19(Database::client(), context.member.organizationId, context.member.id);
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
    const bool preview = body.get("preview", false).asBool();
    if (preview && !context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "Only an administrator may preview drafts");
    if (preview && mode != "SANDBOX")
        throw web::ApiError(422, "INVALID_FIELD",
                            "A draft preview must use sandbox mode");
    std::int64_t turnTimeout =
        web::optionalInt64(body, "turn_timeout_seconds", 604800);
    turnTimeout = std::max<std::int64_t>(
        5, std::min<std::int64_t>(turnTimeout, 2592000));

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
                auto session = infrastructure::repositories::BuildLabServiceRepository::query20(transaction, *existing, context.member.organizationId);
                if (session.empty())
                    throw web::ApiError(404, "SESSION_NOT_FOUND",
                                        "Session not found");
                return buildStateResponse(transaction,
                                          context.member.organizationId,
                                          context.member.id,
                                          session[0]);
            }

            auto scenario = infrastructure::repositories::BuildLabServiceRepository::selectGameScenarios3(transaction, scenarioCode);
            if (scenario.empty())
                throw web::ApiError(404, "SCENARIO_NOT_FOUND",
                                    "Scenario not found");
            if (!scenario[0]["published"].as<bool>() && !preview)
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
                auto deck = infrastructure::repositories::BuildLabServiceRepository::selectGameDecks2(transaction, body["deck_id"].asString(), context.member.organizationId, context.member.id);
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
            auto inserted = infrastructure::repositories::BuildLabServiceRepository::insertGameSessions(transaction, context.member.organizationId, scenario[0]["id"].as<std::string>(), scenario[0]["content_version"].as<int>(), scenario[0]["definition"].as<std::string>(), context.member.id, mode, status, maxPlayers, jsonText(state), static_cast<int>(turnTimeout));
            const std::string sessionId = inserted[0]["id"].as<std::string>();
            infrastructure::repositories::BuildLabServiceRepository::insertGameSessionPlayers(transaction, sessionId, context.member.organizationId, context.member.id, solo);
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
            auto session = infrastructure::repositories::BuildLabServiceRepository::query25(transaction, sessionId);
            return buildStateResponse(transaction,
                                      context.member.organizationId,
                                      context.member.id,
                                      session[0]);
        });
}

Json::Value BuildLabService::sessionState(const AuthContext& context,
                                          const std::string& sessionId)
{
    if (!looksLikeId(sessionId))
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
    if (!looksLikeId(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameSessions3(transaction, sessionId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
            if (rows[0]["status"].as<std::string>() != "LOBBY")
                throw web::ApiError(409, "SESSION_NOT_JOINABLE",
                                    "This session is not accepting players");
            auto existing = infrastructure::repositories::BuildLabServiceRepository::selectGameSessionPlayers3(transaction, sessionId, context.member.id);
            if (!existing.empty())
                return buildStateResponse(transaction,
                                          context.member.organizationId,
                                          context.member.id,
                                          loadSessionForMember(transaction,
                                                               context.member.organizationId,
                                                               context.member.id,
                                                               sessionId,
                                                               false));
            auto count = infrastructure::repositories::BuildLabServiceRepository::selectGameSessionPlayers4(transaction, sessionId);
            const int total = count[0]["total"].as<int>();
            if (total >= rows[0]["max_players"].as<int>())
                throw web::ApiError(409, "SESSION_FULL", "This session is full");
            const int seat = count[0]["next"].as<int>();
            infrastructure::repositories::BuildLabServiceRepository::insertGameSessionPlayers2(transaction, sessionId, context.member.organizationId, context.member.id, seat);

            Json::CharReaderBuilder builder;
            Json::Value state;
            std::string errors;
            std::istringstream stream(rows[0]["state"].as<std::string>());
            if (!Json::parseFromStream(builder, stream, &state, &errors))
                throw std::runtime_error("stored game state is invalid");
            state["players"].append(context.member.id);
            infrastructure::repositories::BuildLabServiceRepository::updateGameSessions2(transaction, sessionId, jsonText(state));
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
    if (!looksLikeId(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameSessions4(transaction, sessionId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
            if (rows[0]["host"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the host may start this session");
            if (rows[0]["status"].as<std::string>() != "LOBBY")
                throw web::ApiError(409, "SESSION_NOT_LOBBY",
                                    "The session is not in the lobby");
            auto players = infrastructure::repositories::BuildLabServiceRepository::selectGameSessionPlayers5(transaction, sessionId);
            if (players.empty())
                throw web::ApiError(409, "NO_PLAYERS",
                                    "The session has no joined players");
            const std::string first = players[0]["member_id"].as<std::string>();
            infrastructure::repositories::BuildLabServiceRepository::updateGameSessions3(transaction, sessionId, first);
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
    if (!looksLikeId(sessionId))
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
                auto action = infrastructure::repositories::BuildLabServiceRepository::selectGameActions4(transaction, *existing);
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
            auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameSessions5(transaction, sessionId);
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
            maybeSaveCheckpoint(transaction,
                                context.member.organizationId,
                                sessionId);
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
    if (!looksLikeId(sessionId))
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
                auto action = infrastructure::repositories::BuildLabServiceRepository::selectGameActions5(transaction, *existing);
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
            auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameSessions6(transaction, sessionId);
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
            maybeSaveCheckpoint(transaction,
                                context.member.organizationId,
                                sessionId);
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
    if (!looksLikeId(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameSessions7(transaction, sessionId, context.member.organizationId);
            if (rows.empty())
                throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
            if (rows[0]["host"].as<std::string>() != context.member.id)
                throw web::ApiError(403, "FORBIDDEN",
                                    "Only the host may abandon this session");
            infrastructure::repositories::BuildLabServiceRepository::updateGameSessions4(transaction, sessionId);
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
    if (!looksLikeId(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            const Row session = loadSessionForMember(transaction,
                                                     context.member.organizationId,
                                                     context.member.id,
                                                     sessionId,
                                                     false);
            auto checkpointRows = infrastructure::repositories::BuildLabServiceRepository::selectGameCheckpoints(transaction, sessionId);
            Json::Value checkpoint = Json::Value::null;
            int checkpointSequence = 0;
            if (!checkpointRows.empty())
            {
                checkpointSequence = checkpointRows[0]["sequence"].as<int>();
                checkpoint["sequence"] = checkpointSequence;
                checkpoint["state"] = parseObjectText(
                    checkpointRows[0]["state"].as<std::string>());
                checkpoint["created_at"] =
                    checkpointRows[0]["created_at"].as<std::string>();
            }
            auto actions = infrastructure::repositories::BuildLabServiceRepository::selectGameActions6(transaction, sessionId, context.member.organizationId);
            Json::Value items(Json::arrayValue);
            Json::Value afterCheckpoint(Json::arrayValue);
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
                if (row["sequence"].as<int>() > checkpointSequence)
                    afterCheckpoint.append(item);
            }
            Json::Value result;
            result["session"] = sessionJson(session);
            result["actions"] = items;
            result["checkpoint"] = checkpoint;
            result["actions_after_checkpoint"] = afterCheckpoint;
            return result;
        });
}

Json::Value BuildLabService::authoringScenarios(const AuthContext& context)
{
    if (!context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator may author scenarios");
    auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameScenarioVersions(infrastructure::Database::client());
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["id"] = row["id"].as<std::string>();
        item["code"] = row["code"].as<std::string>();
        item["title"] = row["title"].as<std::string>();
        item["mode"] = row["mode"].as<std::string>();
        item["difficulty"] = row["difficulty"].as<std::string>();
        item["description"] = row["description"].as<std::string>();
        item["content_version"] = row["content_version"].as<int>();
        item["definition"] =
            parseObjectText(row["definition"].as<std::string>());
        item["reward_xp"] = row["reward_xp"].as<int>();
        item["published"] = row["published"].as<bool>();
        item["created_by"] =
            row["created_by"].isNull()
                ? Json::Value::null
                : Json::Value(row["created_by"].as<std::string>());
        item["created_at"] = row["created_at"].as<std::string>();
        item["updated_at"] = row["updated_at"].as<std::string>();
        item["version_count"] = row["version_count"].as<int>();
        items.append(item);
    }
    Json::Value result;
    result["items"] = items;
    return result;
}

Json::Value BuildLabService::saveScenario(const AuthContext& context,
                                          const Json::Value& body,
                                          const std::string& existingCode)
{
    if (!context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator may author scenarios");
    const std::string code =
        existingCode.empty()
            ? web::requireString(body, "code", 80)
            : existingCode;
    if (!std::regex_match(code, std::regex("^[a-z0-9][a-z0-9-]{2,79}$")))
        throw web::ApiError(422, "INVALID_FIELD",
                            "code must be a lowercase slug");
    const std::string title = web::requireString(body, "title", 200);
    const std::string mode = upperCopy(web::requireString(body, "mode", 20));
    const std::string difficulty =
        upperCopy(web::requireString(body, "difficulty", 20));
    const std::string description = web::optionalString(body, "description");
    const std::int64_t rewardXp = web::optionalInt64(body, "reward_xp", 0);
    if (rewardXp < 0 || rewardXp > 1000)
        throw web::ApiError(422, "INVALID_FIELD",
                            "reward_xp must be between 0 and 1000");
    if (!body.isMember("definition") || !body["definition"].isObject())
        throw web::ApiError(422, "INVALID_FIELD",
                            "definition must be a JSON object");
    Json::Value validation;
    validation["code"] = code;
    validation["title"] = title;
    validation["mode"] = mode;
    validation["difficulty"] = difficulty;
    validation["definition"] = body["definition"];
    try
    {
        infrastructure::validateGameScenario(validation);
    }
    catch (const std::exception& error)
    {
        throw web::ApiError(422, "INVALID_SCENARIO", error.what());
    }

    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto existing = infrastructure::repositories::BuildLabServiceRepository::selectGameScenarios4(transaction, code);
            const int version =
                existing.empty() ? 1 : existing[0]["content_version"].as<int>() + 1;
            auto upserted = infrastructure::repositories::BuildLabServiceRepository::insertGameScenarios(transaction, code, title, mode, difficulty, description, version, jsonText(body["definition"]), std::to_string(rewardXp), context.member.id);
            if (upserted.empty())
                throw std::runtime_error("scenario upsert failed");
            const std::string scenarioId = upserted[0]["id"].as<std::string>();

            infrastructure::repositories::BuildLabServiceRepository::insertGameScenarioVersions(transaction, scenarioId, version, title, mode, difficulty, description, jsonText(body["definition"]), std::to_string(rewardXp), context.member.id);

            Json::Value payload;
            payload["code"] = code;
            payload["content_version"] = version;
            payload["published"] = false;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "GAME_SCENARIO_SAVED",
                                             "game_scenario",
                                             scenarioId,
                                             payload);

            Json::Value result;
            result["id"] = scenarioId;
            result["code"] = code;
            result["title"] = title;
            result["mode"] = mode;
            result["difficulty"] = difficulty;
            result["content_version"] = version;
            result["published"] = false;
            result["definition"] = body["definition"];
            return result;
        });
}

Json::Value BuildLabService::publishScenario(const AuthContext& context,
                                             const std::string& code)
{
    if (!context.member.hasRole("ADMIN"))
        throw web::ApiError(403, "FORBIDDEN",
                            "An administrator may publish scenarios");
    return infrastructure::inTransaction(
        [&](Transaction& transaction) -> Json::Value {
            auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameScenarios5(transaction, code);
            if (rows.empty())
                throw web::ApiError(404, "SCENARIO_NOT_FOUND",
                                    "Scenario not found");
            const std::string scenarioId = rows[0]["id"].as<std::string>();
            const int version = rows[0]["content_version"].as<int>();
            infrastructure::repositories::BuildLabServiceRepository::updateGameScenarios(transaction, scenarioId);
            infrastructure::repositories::BuildLabServiceRepository::updateGameScenarioVersions(transaction, scenarioId, version);
            Json::Value payload;
            payload["code"] = code;
            payload["content_version"] = version;
            infrastructure::appendAuditEvent(transaction,
                                             context.member.organizationId,
                                             context.member.id,
                                             "GAME_SCENARIO_PUBLISHED",
                                             "game_scenario",
                                             scenarioId,
                                             payload);

            Json::Value result;
            result["id"] = scenarioId;
            result["code"] = code;
            result["content_version"] = version;
            result["published"] = true;
            return result;
        });
}

Json::Value BuildLabService::checkpoints(const AuthContext& context,
                                         const std::string& sessionId)
{
    if (!looksLikeId(sessionId))
        throw web::ApiError(404, "SESSION_NOT_FOUND", "Session not found");
    auto rows = infrastructure::repositories::BuildLabServiceRepository::selectGameCheckpoints2(infrastructure::Database::client(), sessionId, context.member.organizationId, context.member.id, context.member.hasRole("ADMIN") ||
            context.member.hasRole("AUDITOR"));
    Json::Value items(Json::arrayValue);
    for (const auto& row : rows)
    {
        Json::Value item;
        item["sequence"] = row["sequence"].as<int>();
        item["state"] = parseObjectText(row["state"].as<std::string>());
        item["created_at"] = row["created_at"].as<std::string>();
        items.append(item);
    }
    Json::Value result;
    result["session_id"] = sessionId;
    result["items"] = items;
    return result;
}

int BuildLabService::expireGameTurns()
{
    auto due = infrastructure::repositories::BuildLabServiceRepository::selectGameSessions8(infrastructure::Database::client());
    int processed = 0;
    for (const auto& row : due)
    {
        const std::string sessionId = row["id"].as<std::string>();
        const std::string organizationId =
            row["organization_id"].as<std::string>();
        try
        {
            infrastructure::inTransaction([&](Transaction& transaction) {
                auto sessions = infrastructure::repositories::BuildLabServiceRepository::selectGameSessions9(transaction, sessionId, organizationId);
                if (sessions.empty() ||
                    sessions[0]["status"].as<std::string>() != "ACTIVE" ||
                    !sessions[0]["due"].as<bool>())
                    return;
                Json::Value state =
                    parseObjectText(sessions[0]["state"].as<std::string>());
                const std::string turnMember =
                    sessions[0]["turn_member"].as<std::string>();
                const int timeout =
                    sessions[0]["turn_timeout_seconds"].as<int>();
                domain::endTurn(state);
                std::string nextMember = turnMember;
                if (state["players"].isArray() && state["players"].size() > 0)
                    nextMember = state["players"][static_cast<Json::ArrayIndex>(
                        std::min<int>(state["turn_index"].asInt(),
                                      state["players"].size() - 1))]
                                     .asString();
                const std::string status = state["completed"].asBool()
                                               ? "COMPLETED"
                                               : state["failed"].asBool() ? "FAILED"
                                                                           : "ACTIVE";
                recordAction(transaction,
                             organizationId,
                             sessionId,
                             turnMember,
                             state["turn"].asInt(),
                             "END_TURN",
                             "",
                             "",
                             "Turn timed out after " + std::to_string(timeout) +
                                 " seconds");
                Json::Value result;
                result["score"] = state["score"];
                result["completed"] = state["completed"];
                result["failed"] = state["failed"];
                updateSession(transaction,
                              organizationId,
                              sessionId,
                              state,
                              status,
                              nextMember,
                              result);
                maybeSaveCheckpoint(transaction, organizationId, sessionId);
                if (status == "COMPLETED")
                    awardCompletion(transaction,
                                    organizationId,
                                    sessionId,
                                    "",
                                    state);
            });
            ++processed;
        }
        catch (const std::exception&)
        {
            // The next scheduler tick retries.
        }
    }
    return processed;
}

}  // namespace dcms::application
