#pragma once

#include <json/json.h>

#include <cstdint>
#include <string>
#include <vector>

namespace dcms::domain {

struct FunctionalCard
{
    std::string code;
    std::string name;
    int cost{1};
    std::string description;
};

const std::vector<FunctionalCard>& functionalCards();

const FunctionalCard* findFunctionalCard(const std::string& code);

// Builds a session state from a scenario definition and a validated deck.
Json::Value newSessionState(const Json::Value& scenario,
                            const std::vector<std::string>& deck,
                            const std::vector<std::string>& players,
                            std::int64_t seed);

// Removes hidden defect details and internal deck order before sending state
// to a browser. The authoritative state stays server-side.
Json::Value publicState(const Json::Value& state);

// Applies one card from the current hand. Returns false and fills error when
// the move is invalid; state is unchanged on failure.
bool applyCard(Json::Value& state,
               const std::string& cardCode,
               const std::string& targetId,
               std::string& error);

// Ends the current player's turn, draws, applies upkeep, and evaluates.
void endTurn(Json::Value& state);

// Recomputes objective completion, final status, and score.
void evaluate(Json::Value& state);

int gameScore(const Json::Value& state);

bool gameFinished(const Json::Value& state);

}  // namespace dcms::domain
