#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AuditSnapshotServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectAuditHeads(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT last_seq, last_hash FROM audit_heads " "WHERE organization_id = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAuditSnapshots(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO audit_snapshots " "(organization_id, through_seq, head_hash, message, signature, " " public_key, created_by, anchor, created_at) " "VALUES ($1, $2, $3, $4, $5, $6, NULLIF($7, '')::uuid, " " NULLIF($8, ''), $9::timestamptz) " "ON CONFLICT (organization_id, through_seq) DO NOTHING " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuditSnapshots(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, through_seq, head_hash, message, signature, " " public_key, anchor, " + infrastructure::sqlUtc("created_at") + " AS created_at FROM audit_snapshots " "WHERE organization_id = $1 ORDER BY through_seq DESC " "LIMIT $2::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuditSnapshots2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, organization_id::text AS organization_id, " " through_seq, head_hash, message, signature, " " public_key, anchor, " + infrastructure::sqlUtc("created_at") + " AS created_at FROM audit_snapshots " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuditSnapshots3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM audit_snapshots WHERE organization_id = $1 AND through_seq = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectOrganizations(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT o.id::text AS id FROM organizations o " "WHERE NOT EXISTS (" " SELECT 1 FROM audit_snapshots s " " WHERE s.organization_id = o.id " " AND s.created_at > now() - make_interval(hours => $1::int)" ") ORDER BY o.id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
