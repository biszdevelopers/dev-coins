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

class ArchiveService
{
  public:
    static Json::Value overview(const AuthContext& context);

    static Json::Value collections(const AuthContext& context);

    static Json::Value catalog(const AuthContext& context, const std::string& collectionCode,
                               const std::string& rarity, const std::string& search,
                               const std::string& ownership, const std::string& scope, int limit,
                               int offset);

    static Json::Value cardDetail(const AuthContext& context, const std::string& definitionId);

    static Json::Value binder(const AuthContext& context, int limit, int offset);

    static Json::Value pull(const AuthContext& context, const std::string& idempotencyKey,
                            int batchSize);

    static Json::Value purchase(const AuthContext& context, const std::string& idempotencyKey,
                                const std::string& definitionId);

    static Json::Value dismantle(const AuthContext& context, const std::string& idempotencyKey,
                                 const std::string& instanceId);

    static Json::Value craft(const AuthContext& context, const std::string& idempotencyKey,
                             const std::string& definitionId);

    static Json::Value vouchers(const AuthContext& context);

    static Json::Value redeemVoucher(const AuthContext& context, const std::string& idempotencyKey,
                                     const std::string& voucherId, const std::string& definitionId);

    static Json::Value customize(const AuthContext& context, const std::string& idempotencyKey,
                                 const std::string& instanceId, const std::string& treatment,
                                 const std::string& inscription);

    static Json::Value wishlist(const AuthContext& context, const std::string& definitionId,
                                bool wanted);

    static Json::Value scratch(const AuthContext& context);

    static Json::Value revealScratch(const AuthContext& context, const std::string& entitlementId);

    static Json::Value achievements(const AuthContext& context);

    static Json::Value grantAchievement(const AuthContext& context, const std::string& username,
                                        const std::string& code, const std::string& evidence);

    // Called inside an accepted-contribution transaction.
    static void grantWeeklyEntitlement(infrastructure::Transaction& transaction,
                                       const std::string& organizationId,
                                       const std::string& memberId);

    // Used by neighbouring domains (market, gameplay) to unlock a card-bearing
    // achievement inside their transaction.
    static bool grantAutomaticAchievement(infrastructure::Transaction& transaction,
                                          const std::string& organizationId,
                                          const std::string& memberId, const std::string& code,
                                          const std::string& evidence);
};

} // namespace dcms::application
