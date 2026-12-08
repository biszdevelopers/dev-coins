#include "domain/game/BuildLab.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dcms::domain {
namespace {

const std::vector<FunctionalCard> kCards = {
    {"patch", "Patch", 1, "Fix a discovered defect."},
    {"debugger", "Debugger", 1, "Reveal a hidden defect in a component."},
    {"regression_test", "Regression Test", 1,
     "Verify a fixed defect and raise test coverage."},
    {"code_review", "Code Review", 1,
     "Reveal a weakness and raise test coverage."},
    {"refactor", "Refactor", 2, "Reduce technical debt and steady the system."},
    {"cache", "Cache", 2, "Trade memory for speed and stability."},
    {"rollback", "Rollback", 1,
     "Restore service without fixing the root cause."},
    {"load_balancer", "Load Balancer", 2,
     "Spread demand and recover stability."},
    {"profiler", "Profiler", 1, "Reveal a performance bottleneck."},
    {"documentation", "Documentation", 1,
     "Record what was learned and reduce future work."},
    {"backup", "Backup", 1, "Keep a recovery point for the next failure."},
    {"pair_programming", "Pair Programming", 2,
     "Combine two perspectives to make progress."},
    {"optimization", "Optimization", 2,
     "Fix a discovered performance defect or improve efficiency."},
    {"threat_model", "Threat Model", 1,
     "Reveal a security weakness."},
    {"integration_test", "Integration Test", 2,
     "Verify component interactions and fixed defects."}};

bool isKind(const Json::Value& defect, const std::string& kind)
{
    return defect["kind"].asString() == kind;
}

Json::Value* findDefect(Json::Value& state, const std::string& id)
{
    for (auto& defect : state["defects"])
    {
        if (defect["id"].asString() == id)
            return &defect;
    }
    return nullptr;
}

Json::Value* findComponent(Json::Value& state, const std::string& id)
{
    for (auto& component : state["components"])
    {
        if (component["id"].asString() == id)
            return &component;
    }
    return nullptr;
}

void clampResources(Json::Value& state)
{
    state["stability"] = std::max(0, std::min(100, state["stability"].asInt()));
    state["test_coverage"] =
        std::max(0, std::min(100, state["test_coverage"].asInt()));
    state["technical_debt"] = std::max(0, state["technical_debt"].asInt());
    state["compute"] = std::max(0, state["compute"].asInt());
    state["memory"] = std::max(0, state["memory"].asInt());
    state["insight"] = std::max(0, state["insight"].asInt());
    state["backups"] = std::max(0, state["backups"].asInt());
}

void logLine(Json::Value& state, const std::string& line)
{
    state["log"].append(line);
    if (state["log"].size() > 200)
    {
        Json::Value trimmed(Json::arrayValue);
        const auto start = state["log"].size() - 200;
        for (Json::ArrayIndex index = start; index < state["log"].size();
             ++index)
            trimmed.append(state["log"][index]);
        state["log"] = trimmed;
    }
}

void adjustComponent(Json::Value& state,
                     const std::string& componentId,
                     int delta)
{
    if (componentId.empty())
        return;
    Json::Value* component = findComponent(state, componentId);
    if (component == nullptr)
        return;
    (*component)["stability"] =
        std::max(0, std::min(100, (*component)["stability"].asInt() + delta));
}

bool revealDefect(Json::Value& state,
                  const std::string& kind,
                  const std::string& componentId,
                  std::string& error)
{
    for (auto& defect : state["defects"])
    {
        if (defect["discovered"].asBool())
            continue;
        if (!kind.empty() && !isKind(defect, kind))
            continue;
        if (!componentId.empty() &&
            defect["component"].asString() != componentId)
            continue;
        defect["discovered"] = true;
        state["insight"] = state["insight"].asInt() + 1;
        adjustComponent(state, defect["component"].asString(), 0);
        logLine(state,
                "Revealed: " + defect["name"].asString() + " (" +
                    defect["component"].asString() + ")");
        return true;
    }
    return false;
}

void drawCard(Json::Value& state)
{
    if (state["deck"].empty())
    {
        if (state["discard"].empty())
            return;
        state["deck"] = state["discard"];
        state["discard"] = Json::Value(Json::arrayValue);
    }
    if (!state["deck"].empty())
    {
        state["hand"].append(state["deck"][0]);
        Json::Value remaining(Json::arrayValue);
        for (Json::ArrayIndex index = 1; index < state["deck"].size(); ++index)
            remaining.append(state["deck"][index]);
        state["deck"] = remaining;
    }
}

bool verifyFirstFix(Json::Value& state)
{
    for (auto& defect : state["defects"])
    {
        if (defect["fixed"].asBool() && !defect["verified"].asBool())
        {
            defect["verified"] = true;
            logLine(state,
                    "Verified: " + defect["name"].asString());
            return true;
        }
    }
    return false;
}

}  // namespace

const std::vector<FunctionalCard>& functionalCards()
{
    return kCards;
}

const FunctionalCard* findFunctionalCard(const std::string& code)
{
    for (const auto& card : kCards)
    {
        if (card.code == code)
            return &card;
    }
    return nullptr;
}

Json::Value newSessionState(const Json::Value& scenario,
                            const std::vector<std::string>& deck,
                            const std::vector<std::string>& players,
                            std::int64_t seed)
{
    (void)seed;
    const Json::Value rules = scenario["rules"];
    Json::Value state;
    state["turn"] = 1;
    state["max_turns"] = rules.get("max_turns", 6).asInt();
    state["action_points"] = rules.get("action_points", 3).asInt();
    state["action_points_max"] = state["action_points"];
    state["hand_size"] = rules.get("hand_size", 4).asInt();

    const Json::Value initial = scenario["initial"];
    for (const char* key :
         {"stability", "technical_debt", "test_coverage", "compute", "memory",
          "insight"})
        state[key] = initial.get(key, 0).asInt();
    state["backups"] = 0;
    state["components"] = scenario["components"];
    state["defects"] = scenario["defects"];
    state["objectives"] = scenario["objectives"];
    for (auto& defect : state["defects"])
    {
        defect["discovered"] = false;
        defect["fixed"] = false;
        defect["verified"] = false;
    }
    state["log"] = Json::Value(Json::arrayValue);
    state["hand"] = Json::Value(Json::arrayValue);
    state["deck"] = Json::Value(Json::arrayValue);
    state["discard"] = Json::Value(Json::arrayValue);
    state["players"] = Json::Value(Json::arrayValue);
    for (const auto& player : players)
        state["players"].append(player);
    state["turn_index"] = 0;
    state["completed"] = false;
    state["failed"] = false;
    state["score"] = 0;

    for (const auto& code : deck)
    {
        if (findFunctionalCard(code) == nullptr)
            throw std::invalid_argument("unknown functional card: " + code);
        state["deck"].append(code);
    }
    const int handSize = state["hand_size"].asInt();
    for (int index = 0; index < handSize; ++index)
        drawCard(state);
    logLine(state, "The scenario begins.");
    evaluate(state);
    return state;
}

Json::Value publicState(const Json::Value& state)
{
    Json::Value visible = state;
    visible.removeMember("seed");
    visible["deck_count"] = state["deck"].size();
    visible["discard_count"] = state["discard"].size();
    visible.removeMember("deck");
    visible.removeMember("discard");

    Json::Value defects(Json::arrayValue);
    int hidden = 0;
    for (const auto& defect : state["defects"])
    {
        if (!defect["discovered"].asBool())
        {
            ++hidden;
            continue;
        }
        Json::Value item;
        item["id"] = defect["id"];
        item["component"] = defect["component"];
        item["kind"] = defect["kind"];
        item["name"] = defect["name"];
        item["critical"] = defect["critical"];
        item["fixed"] = defect["fixed"];
        item["verified"] = defect["verified"];
        defects.append(item);
    }
    visible["defects"] = defects;
    visible["hidden_defects"] = hidden;
    return visible;
}

bool applyCard(Json::Value& state,
               const std::string& cardCode,
               const std::string& targetId,
               std::string& error)
{
    if (state["completed"].asBool() || state["failed"].asBool())
    {
        error = "The session is already finished";
        return false;
    }
    const FunctionalCard* card = findFunctionalCard(cardCode);
    if (card == nullptr)
    {
        error = "Unknown card";
        return false;
    }
    bool inHand = false;
    for (Json::ArrayIndex index = 0; index < state["hand"].size(); ++index)
    {
        if (state["hand"][index].asString() == cardCode)
        {
            inHand = true;
            Json::Value remaining(Json::arrayValue);
            for (Json::ArrayIndex cursor = 0; cursor < state["hand"].size();
                 ++cursor)
            {
                if (cursor != index)
                    remaining.append(state["hand"][cursor]);
            }
            state["hand"] = remaining;
            break;
        }
    }
    if (!inHand)
    {
        error = "That card is not in your hand";
        return false;
    }
    if (state["action_points"].asInt() < card->cost)
    {
        error = "Not enough action points";
        return false;
    }

    std::string target = targetId;
    if (cardCode == "patch")
    {
        Json::Value* defect = findDefect(state, target);
        if (defect == nullptr || !(*defect)["discovered"].asBool() ||
            (*defect)["fixed"].asBool())
        {
            error = "Choose a discovered, unfixed defect";
            return false;
        }
        (*defect)["fixed"] = true;
        state["stability"] = state["stability"].asInt() + 10;
        state["technical_debt"] = state["technical_debt"].asInt() + 1;
        adjustComponent(state, (*defect)["component"].asString(), 10);
        logLine(state, "Patched: " + (*defect)["name"].asString());
    }
    else if (cardCode == "debugger" || cardCode == "code_review")
    {
        if (!revealDefect(state, "", target, error))
        {
            state["test_coverage"] = state["test_coverage"].asInt() + 5;
            logLine(state, "No hidden defect found; coverage improved.");
        }
        if (cardCode == "code_review")
            state["test_coverage"] = state["test_coverage"].asInt() + 5;
    }
    else if (cardCode == "profiler")
    {
        if (!revealDefect(state, "PERFORMANCE", target, error))
            revealDefect(state, "", target, error);
    }
    else if (cardCode == "threat_model")
    {
        if (!revealDefect(state, "SECURITY", target, error))
            revealDefect(state, "", target, error);
    }
    else if (cardCode == "regression_test")
    {
        if (!verifyFirstFix(state) && target.empty())
        {
            error = "Choose a fixed defect to verify";
            return false;
        }
        state["test_coverage"] = state["test_coverage"].asInt() + 10;
        state["stability"] = state["stability"].asInt() + 3;
        logLine(state, "Regression tests passed.");
    }
    else if (cardCode == "integration_test")
    {
        if (verifyFirstFix(state))
            logLine(state, "Integration paths verified.");
        state["test_coverage"] = state["test_coverage"].asInt() + 12;
        state["stability"] = state["stability"].asInt() + 2;
    }
    else if (cardCode == "refactor")
    {
        state["technical_debt"] = state["technical_debt"].asInt() - 2;
        state["stability"] = state["stability"].asInt() + 3;
        logLine(state, "Refactored the weakest path.");
    }
    else if (cardCode == "cache")
    {
        state["compute"] = state["compute"].asInt() + 2;
        state["stability"] = state["stability"].asInt() + 2;
        state["technical_debt"] = state["technical_debt"].asInt() + 1;
        logLine(state, "Cached repeated work.");
    }
    else if (cardCode == "rollback")
    {
        state["stability"] = std::max(80, state["stability"].asInt());
        state["technical_debt"] = state["technical_debt"].asInt() + 2;
        logLine(state, "Rolled back. Service is stable; the root cause remains.");
    }
    else if (cardCode == "load_balancer")
    {
        state["stability"] = state["stability"].asInt() + 8;
        state["compute"] = state["compute"].asInt() + 1;
        logLine(state, "Demand was redistributed.");
    }
    else if (cardCode == "documentation")
    {
        state["insight"] = state["insight"].asInt() + 1;
        state["technical_debt"] = state["technical_debt"].asInt() - 1;
        logLine(state, "The next change will be easier to understand.");
    }
    else if (cardCode == "backup")
    {
        state["backups"] = state["backups"].asInt() + 1;
        logLine(state, "A recovery point was recorded.");
    }
    else if (cardCode == "pair_programming")
    {
        state["insight"] = state["insight"].asInt() + 1;
        state["stability"] = state["stability"].asInt() + 2;
        state["test_coverage"] = state["test_coverage"].asInt() + 5;
        logLine(state, "Two perspectives found a safer path.");
    }
    else if (cardCode == "optimization")
    {
        bool fixed = false;
        for (auto& defect : state["defects"])
        {
            if (defect["discovered"].asBool() && !defect["fixed"].asBool() &&
                isKind(defect, "PERFORMANCE") &&
                (target.empty() || defect["id"].asString() == target))
            {
                defect["fixed"] = true;
                fixed = true;
                logLine(state,
                        "Optimized: " + defect["name"].asString());
                break;
            }
        }
        state["compute"] = state["compute"].asInt() + 3;
        state["stability"] = state["stability"].asInt() + 5;
        if (!fixed)
            logLine(state, "Efficiency improved, but no bottleneck was fixed.");
    }
    else
    {
        error = "That card has no implemented effect";
        return false;
    }

    state["action_points"] = state["action_points"].asInt() - card->cost;
    state["discard"].append(cardCode);
    clampResources(state);
    evaluate(state);
    return true;
}

void endTurn(Json::Value& state)
{
    if (state["completed"].asBool() || state["failed"].asBool())
        return;
    const int debt = state["technical_debt"].asInt();
    if (debt > 0)
    {
        const int wear = debt / 2;
        if (wear > 0)
        {
            state["stability"] = state["stability"].asInt() - wear;
            logLine(state,
                    "Maintenance load reduced stability by " +
                        std::to_string(wear) + ".");
        }
    }
    if (state["stability"].asInt() < 0 && state["backups"].asInt() > 0)
    {
        state["backups"] = state["backups"].asInt() - 1;
        state["stability"] = 50;
        logLine(state, "A backup restored the system to 50 stability.");
    }
    clampResources(state);

    const int playerCount = static_cast<int>(state["players"].size());
    if (playerCount <= 0)
        return;
    int nextIndex = state["turn_index"].asInt() + 1;
    if (nextIndex >= playerCount)
    {
        nextIndex = 0;
        state["turn"] = state["turn"].asInt() + 1;
    }
    state["turn_index"] = nextIndex;
    state["action_points"] = state["action_points_max"].asInt();
    drawCard(state);
    logLine(state, "Turn " + std::to_string(state["turn"].asInt()) +
                       " begins.");
    evaluate(state);

    if (!state["completed"].asBool() &&
        state["turn"].asInt() > state["max_turns"].asInt())
    {
        state["failed"] = true;
        logLine(state, "The turn limit was exhausted.");
    }
    if (state["stability"].asInt() <= 0)
    {
        state["failed"] = true;
        logLine(state, "The system failed.");
    }
}

void evaluate(Json::Value& state)
{
    bool allRequired = true;
    int score = 0;
    for (auto& objective : state["objectives"])
    {
        const std::string type = objective["type"].asString();
        bool met = false;
        if (type == "STABILITY_AT_LEAST")
            met = state["stability"].asInt() >= objective["value"].asInt();
        else if (type == "COVERAGE_AT_LEAST")
            met = state["test_coverage"].asInt() >= objective["value"].asInt();
        else if (type == "DEBT_AT_MOST")
            met = state["technical_debt"].asInt() <= objective["value"].asInt();
        else if (type == "TURN_LIMIT")
            met = !state["failed"].asBool() &&
                  state["turn"].asInt() <= state["max_turns"].asInt();
        else if (type == "DISCOVER_CRITICAL" ||
                 type == "DISCOVER_ALL_CRITICAL")
        {
            met = true;
            for (const auto& defect : state["defects"])
            {
                if (defect["critical"].asBool() &&
                    !defect["discovered"].asBool())
                    met = false;
            }
        }
        else if (type == "VERIFY_FIX" || type == "VERIFY_ALL_CRITICAL")
        {
            met = true;
            for (const auto& defect : state["defects"])
            {
                if (defect["critical"].asBool() &&
                    !defect["verified"].asBool())
                    met = false;
            }
        }
        else if (type == "COMPONENTS_STABLE")
        {
            met = true;
            for (const auto& component : state["components"])
            {
                if (component["stability"].asInt() <
                    objective["value"].asInt())
                    met = false;
            }
        }
        objective["met"] = met;
        if (met)
            score += objective.get("points", 0).asInt();
        if (objective.get("required", false).asBool() && !met)
            allRequired = false;
    }
    state["score"] = score;
    if (allRequired && !state["failed"].asBool())
    {
        state["completed"] = true;
        state["failed"] = false;
    }
    if (state["completed"].asBool())
        state["failed"] = false;
}

int gameScore(const Json::Value& state)
{
    return state.get("score", 0).asInt();
}

bool gameFinished(const Json::Value& state)
{
    return state.get("completed", false).asBool() ||
           state.get("failed", false).asBool();
}

}  // namespace dcms::domain
