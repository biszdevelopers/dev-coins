#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class LedgerServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text, kind, balance FROM wallets " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT deployment_profile FROM organizations WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertLedgerTransactions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO ledger_transactions " "(organization_id, kind, description, reference_type, reference_id, " " created_by, simulated) " "VALUES ($1, $2, $3, NULLIF($4, ''), NULLIF($5, ''), " " NULLIF($6, '')::uuid, $7) RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertLedgerEntries(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO ledger_entries (transaction_id, wallet_id, amount) " "VALUES ($1, $2, $3)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectLedgerEntries(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS entries, COALESCE(SUM(amount), 0) AS total " "FROM ledger_entries WHERE transaction_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM wallets " "WHERE organization_id = $1 AND owner_member_id = $2 AND kind = 'MEMBER'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM wallets " "WHERE organization_id = $1 AND kind = $2 AND owner_member_id IS NULL";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT balance FROM wallets WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertIdempotencyKeys(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO idempotency_keys " "(organization_id, member_id, scope, key) VALUES ($1, $2, $3, $4) " "ON CONFLICT (organization_id, member_id, scope, key) DO NOTHING " "RETURNING key";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectIdempotencyKeys(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT resource_id::text AS resource_id FROM idempotency_keys " "WHERE organization_id = $1 AND member_id = $2 AND scope = $3 " "AND key = $4";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateIdempotencyKeys(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE idempotency_keys SET resource_id = $5 " "WHERE organization_id = $1 AND member_id = $2 AND scope = $3 " "AND key = $4 RETURNING key";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
