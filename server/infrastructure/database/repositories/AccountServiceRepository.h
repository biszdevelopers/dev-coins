#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AccountServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectLedgerTransactions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT t.id::text AS id, e.amount AS amount, " "m.username AS username, " + infrastructure::sqlUtc("t.created_at") + " AS created_at " "FROM ledger_transactions t " "JOIN ledger_entries e ON e.transaction_id = t.id AND e.amount > 0 " "JOIN wallets w ON w.id = e.wallet_id " "JOIN members m ON m.id = w.owner_member_id " "WHERE t.id = $1 AND t.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text FROM members " "WHERE organization_id = $1 AND lower(username) = lower($2) " "LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, kind, balance, currency FROM wallets " "WHERE organization_id = $1 AND owner_member_id = $2 " " AND kind = 'MEMBER'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectWallets2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT owner_member_id::text AS owner_member_id FROM wallets " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query5(const Db& db, Args&&... args)
    {
        static const std::string sql =  transactionSelect() + "WHERE t.organization_id = $1 " "AND EXISTS (SELECT 1 FROM ledger_entries e " " WHERE e.transaction_id = t.id AND e.wallet_id = $2) " "ORDER BY t.created_at DESC, t.id DESC " "LIMIT $3::int OFFSET $4::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectLedgerEntries(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT e.transaction_id::text AS transaction_id, " " e.wallet_id::text AS wallet_id, e.amount " "FROM ledger_entries e " "WHERE e.transaction_id IN (" " SELECT t.id FROM ledger_transactions t " " WHERE t.organization_id = $1 " " AND EXISTS (SELECT 1 FROM ledger_entries x " " WHERE x.transaction_id = t.id AND x.wallet_id = $2) " " ORDER BY t.created_at DESC, t.id DESC LIMIT $3::int OFFSET $4::int) " "ORDER BY e.id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectLedgerTransactions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS total FROM ledger_transactions t " "WHERE t.organization_id = $1 " "AND EXISTS (SELECT 1 FROM ledger_entries e " " WHERE e.transaction_id = t.id AND e.wallet_id = $2)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, username, status, is_system " "FROM members " "WHERE organization_id = $1 AND lower(username) = lower($2) " "LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query9(const Db& db, Args&&... args)
    {
        static const std::string sql =  transactionSelect() + "WHERE t.id = $1 AND t.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectLedgerEntries2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT e.wallet_id::text AS wallet_id, e.amount, " " w.owner_member_id::text AS owner_member_id " "FROM ledger_entries e " "JOIN wallets w ON w.id = e.wallet_id " "WHERE e.transaction_id = $1 AND w.organization_id = $2 " "ORDER BY e.id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string transactionSelect()
    {
        return std::string(
                   "SELECT t.id::text AS id, t.kind, t.description, "
                   "       t.reference_type, t.reference_id::text AS reference_id, ") +
               infrastructure::sqlUtc("t.created_at") +
               " AS created_at, t.simulated "
               "FROM ledger_transactions t ";
    }

};

}  // namespace dcms::infrastructure::repositories
