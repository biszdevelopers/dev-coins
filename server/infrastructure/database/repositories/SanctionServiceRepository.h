#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class SanctionServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberSanctions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM member_sanctions WHERE organization_id = $1 " "AND member_id = $2 AND kind = 'SUSPENSION' " "AND status IN ('ACTIVE','APPEALED') LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET status = 'ACTIVE' WHERE id = $1 " "AND organization_id = $2 AND status = 'SUSPENDED'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query3(const Db& db, Args&&... args)
    {
        static const std::string sql =  sanctionSelect() + "WHERE s.organization_id = $1 AND (NOT $2::bool OR " "s.member_id = $3) ORDER BY s.created_at DESC LIMIT 100";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMembers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, is_system FROM members " "WHERE id = $1 AND organization_id = $2 AND status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberSanctions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM member_sanctions WHERE organization_id = $1 " "AND member_id = $2 AND kind = $3 " "AND status IN ('PROPOSED','ACTIVE','APPEALED')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertMemberSanctions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO member_sanctions " "(organization_id, member_id, kind, reason, evidence, proposed_by, " " proposed_minutes) " "VALUES ($1, $2, $3, $4, $5, $6, $7) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query7(const Db& db, Args&&... args)
    {
        static const std::string sql =  sanctionSelect() + "WHERE s.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberSanctions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, member_id::text AS member_id, kind, " "status, proposed_by::text AS proposed_by, proposed_minutes " "FROM member_sanctions WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberSanctions4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT count(*) AS total FROM member_sanctions " "WHERE organization_id = $1 AND member_id = $2 AND id <> $3 " "AND status IN ('ACTIVE','EXPIRED','APPEALED') " "AND decided_at IS NOT NULL";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMemberSanctions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE member_sanctions SET status = 'ACTIVE', approved_by = $2, " "decision_note = $3, decided_at = now(), starts_at = now(), " "ends_at = now() + make_interval(mins => $4), " "appeal_deadline = CASE WHEN $5 = 'SUSPENSION' " " THEN now() + make_interval(mins => $4 + 10080) " " ELSE now() + interval '7 days' END WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMemberSanctions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE member_sanctions SET penalty_minor = $2, " "penalty_ledger_transaction_id = $3 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMembers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE members SET status = 'SUSPENDED' WHERE id = $1 " "AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows deleteSessions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "DELETE FROM sessions WHERE member_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query14(const Db& db, Args&&... args)
    {
        static const std::string sql =  sanctionSelect() + "WHERE s.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMemberSanctions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE member_sanctions SET status = 'REJECTED', " "decision_note = $2, decided_at = now() WHERE id = $1 " "AND organization_id = $3 AND status = 'PROPOSED' RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query16(const Db& db, Args&&... args)
    {
        static const std::string sql =  sanctionSelect() + "WHERE s.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMemberSanctions4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE member_sanctions SET status = 'APPEALED', " "appeal_reason = $2, appeal_evidence = $3 WHERE id = $1 " "AND organization_id = $4 AND member_id = $5 " "AND status IN ('ACTIVE','EXPIRED') " "AND (appeal_deadline IS NULL OR appeal_deadline >= now()) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query18(const Db& db, Args&&... args)
    {
        static const std::string sql =  sanctionSelect() + "WHERE s.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberSanctions5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, member_id::text AS member_id, kind, " "status, proposed_by::text AS proposed_by, penalty_minor, " "penalty_refund_transaction_id::text AS penalty_refund " "FROM member_sanctions WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMemberSanctions5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE member_sanctions SET status = $2, decision_note = $3, " "decided_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMemberSanctions6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE member_sanctions SET " "penalty_refund_transaction_id = $2 WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query22(const Db& db, Args&&... args)
    {
        static const std::string sql =  sanctionSelect() + "WHERE s.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberSanctions6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, organization_id::text AS organization_id, " "member_id::text AS member_id, kind FROM member_sanctions " "WHERE status = 'ACTIVE' AND ends_at IS NOT NULL AND ends_at <= now() " "LIMIT 50";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateMemberSanctions7(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE member_sanctions SET status = 'EXPIRED' " "WHERE id = $1 AND status = 'ACTIVE'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string sanctionSelect()
    {
        return "SELECT s.id::text AS id, s.member_id::text AS member_id, "
               "m.username, s.kind, s.reason, s.evidence, s.status, "
               "proposer.username AS proposed_by_username, "
               "approver.username AS approved_by_username, s.decision_note, "
               "s.penalty_minor, "
               "s.penalty_ledger_transaction_id::text AS penalty_ledger_transaction_id, "
               "s.penalty_refund_transaction_id::text AS penalty_refund_transaction_id, "
               "s.appeal_reason, s.appeal_evidence, "
               "s.starts_at::text AS starts_at, s.ends_at::text AS ends_at, "
               "s.appeal_deadline::text AS appeal_deadline, "
               "s.created_at::text AS created_at, s.decided_at::text AS decided_at "
               "FROM member_sanctions s "
               "JOIN members m ON m.id = s.member_id "
               "JOIN members proposer ON proposer.id = s.proposed_by "
               "LEFT JOIN members approver ON approver.id = s.approved_by ";
    }

};

}  // namespace dcms::infrastructure::repositories
