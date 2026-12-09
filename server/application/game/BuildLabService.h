#pragma once

#include <json/json.h>

#include <string>

#include "application/auth/AuthContext.h"

namespace dcms::application {

class BuildLabService
{
  public:
    static Json::Value cards();

    static Json::Value scenarios(const AuthContext& context);

    static Json::Value scenario(const AuthContext& context,
                                const std::string& code);

    static Json::Value decks(const AuthContext& context);

    static Json::Value createDeck(const AuthContext& context,
                                  const Json::Value& body);

    static Json::Value sessions(const AuthContext& context);

    static Json::Value startSession(const AuthContext& context,
                                    const std::string& idempotencyKey,
                                    const Json::Value& body);

    static Json::Value sessionState(const AuthContext& context,
                                    const std::string& sessionId);

    static Json::Value joinSession(const AuthContext& context,
                                   const std::string& sessionId);

    static Json::Value startLobby(const AuthContext& context,
                                  const std::string& sessionId);

    static Json::Value playCard(const AuthContext& context,
                                const std::string& sessionId,
                                const std::string& idempotencyKey,
                                const std::string& cardCode,
                                const std::string& targetId);

    static Json::Value endTurn(const AuthContext& context,
                               const std::string& sessionId,
                               const std::string& idempotencyKey);

    static Json::Value abandon(const AuthContext& context,
                               const std::string& sessionId);

    static Json::Value replay(const AuthContext& context,
                              const std::string& sessionId);

    static Json::Value authoringScenarios(const AuthContext& context);

    static Json::Value saveScenario(const AuthContext& context,
                                    const Json::Value& body,
                                    const std::string& existingCode);

    static Json::Value publishScenario(const AuthContext& context,
                                       const std::string& code);

    static Json::Value checkpoints(const AuthContext& context,
                                   const std::string& sessionId);

    static int expireGameTurns();
};

}  // namespace dcms::application
