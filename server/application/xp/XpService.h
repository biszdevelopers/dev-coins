#pragma once
#include "infrastructure/database/Db.h"

#include <json/json.h>

#include <cstdint>
#include <string>

#include "application/auth/AuthContext.h"

namespace drogon::orm
{
class Transaction;
}

namespace dcms::application
{

struct XpBalance
{
    std::int64_t earned{0};
    std::int64_t deterministic{0};
};

class XpService
{
  public:
    static void appendEvent(infrastructure::Transaction& transaction,
                            const std::string& organizationId, const std::string& memberId,
                            std::int64_t earnedDelta, std::int64_t deterministicDelta,
                            const std::string& kind, const std::string& description,
                            const std::string& referenceType, const std::string& referenceId,
                            const std::string& createdBy, std::int64_t* eventId = nullptr);

    static XpBalance lockedBalance(infrastructure::Transaction& transaction,
                                   const std::string& organizationId, const std::string& memberId);

    // Deterministic-use XP is spent first, then earned XP. Throws
    // INSUFFICIENT_XP when the combined balance cannot cover the price.
    static void spend(infrastructure::Transaction& transaction, const std::string& organizationId,
                      const std::string& memberId, std::int64_t priceXp, const std::string& kind,
                      const std::string& description, const std::string& referenceType,
                      const std::string& referenceId);

    // Randomized pulls require earned XP only.
    static void spendEarned(infrastructure::Transaction& transaction,
                            const std::string& organizationId, const std::string& memberId,
                            std::int64_t priceXp, const std::string& kind,
                            const std::string& description, const std::string& referenceType,
                            const std::string& referenceId);

    // Grants the 200 DC and 300 earned XP opening allocation exactly once.
    // Returns true when the allocation was created by this call.
    static bool grantGenesisIfNeeded(infrastructure::Transaction& transaction,
                                     const std::string& organizationId, const std::string& memberId,
                                     const std::string& actorMemberId);

    static Json::Value summary(const AuthContext& context, const std::string& memberUsername);

    static Json::Value history(const AuthContext& context, int limit, int offset);

    static Json::Value conversionQuote(const AuthContext& context, std::int64_t dcAmountMinor);

    static Json::Value convert(const AuthContext& context, const std::string& idempotencyKey,
                               std::int64_t dcAmountMinor, int expectedRateMilli);

    static Json::Value adjustRate(const AuthContext& context, const std::string& note);
};

} // namespace dcms::application
