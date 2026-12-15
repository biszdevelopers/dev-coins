#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class PrivacyServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT username, display_name, mfa_enabled, status, " + infrastructure::sqlUtc("created_at") + " AS created_at " "FROM members WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberRoles(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT role_code FROM member_roles WHERE member_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, kind, currency, balance " "FROM wallets WHERE organization_id = $1 AND owner_member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectLedgerEntries(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT t.id::text AS transaction_id, t.kind, t.description, " " t.reference_type, t.reference_id::text AS reference_id, " " t.simulated, " " to_char(t.created_at AT TIME ZONE 'UTC', " " 'YYYY-MM-DD\"T\"HH24:MI:SS.MS\"Z\"') AS created_at, " " e.wallet_id::text AS wallet_id, e.amount " "FROM ledger_entries e " "JOIN ledger_transactions t ON t.id = e.transaction_id " "JOIN wallets w ON w.id = e.wallet_id " "WHERE w.organization_id = $1 AND w.owner_member_id = $2 " "ORDER BY e.id DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrders(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, market_id::text AS market_id, side, " " price, quantity, remaining, status, " + infrastructure::sqlUtc("created_at") + " AS created_at FROM orders " "WHERE organization_id = $1 AND member_id = $2 " "ORDER BY created_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectSubmissions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, bounty_id::text AS bounty_id, content, status, " " to_char(created_at AT TIME ZONE 'UTC', " " 'YYYY-MM-DD\"T\"HH24:MI:SS.MS\"Z\"') AS created_at " "FROM submissions WHERE organization_id = $1 AND member_id = $2 " "ORDER BY created_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectRewardGrants(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, bounty_id::text AS bounty_id, " " submission_id::text AS submission_id, amount, " " to_char(created_at AT TIME ZONE 'UTC', " " 'YYYY-MM-DD\"T\"HH24:MI:SS.MS\"Z\"') AS created_at " "FROM reward_grants WHERE organization_id = $1 AND member_id = $2 " "ORDER BY created_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGovernanceVotes(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT proposal_id::text AS proposal_id, vote, reason, " " conflict_disclosed, " " to_char(created_at AT TIME ZONE 'UTC', " " 'YYYY-MM-DD\"T\"HH24:MI:SS.MS\"Z\"') AS created_at " "FROM governance_votes " "WHERE organization_id = $1 AND voter_id = $2 " "ORDER BY created_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectComplaints(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, subject, status, " " to_char(created_at AT TIME ZONE 'UTC', " " 'YYYY-MM-DD\"T\"HH24:MI:SS.MS\"Z\"') AS created_at " "FROM complaints WHERE organization_id = $1 AND member_id = $2 " "ORDER BY created_at DESC";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertComplaints(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO complaints (organization_id, member_id, subject, body) " "VALUES ($1, $2, $3, $4) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
