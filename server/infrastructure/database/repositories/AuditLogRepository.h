#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class AuditLogRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectAuditHeads(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT last_seq, last_hash FROM audit_heads " "WHERE organization_id = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAuditHeads(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO audit_heads (organization_id, last_seq, last_hash) " "VALUES ($1, 0, $2) ON CONFLICT (organization_id) DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuditHeads2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT last_seq, last_hash FROM audit_heads " "WHERE organization_id = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertAuditEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO audit_events " "(organization_id, seq, actor_member_id, event_type, reference_type, " " reference_id, payload, payload_text, occurred_at_text, prev_hash, " " hash, created_at) " "VALUES ($1, $2, NULLIF($3, '')::uuid, $4, $5, " " NULLIF($6, ''), $7::jsonb, $8, $9, $10, $11, $12)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateAuditHeads(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE audit_heads SET last_seq = $2, last_hash = $3, " "updated_at = now() WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertOutboxEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO outbox_events (organization_id, topic, payload) " "VALUES ($1, $2, $3::jsonb)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuditHeads3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT last_seq, last_hash FROM audit_heads WHERE organization_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectAuditEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT seq, actor_member_id::text AS actor_id, event_type, " "reference_type, reference_id::text AS reference_id, payload_text, " "occurred_at_text, prev_hash, hash " "FROM audit_events WHERE organization_id = $1 AND seq >= $2::bigint " "ORDER BY seq ASC LIMIT $3::int";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

};

}  // namespace dcms::infrastructure::repositories
