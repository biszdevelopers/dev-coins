#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class DefenceServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectDefenceQuestions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT q.id::text AS id, q.question, asker.username AS asked_by, " "q.created_at::text AS created_at, r.response, " "r.created_at::text AS answered_at " "FROM defence_questions q " "JOIN members asker ON asker.id = q.asked_by " "LEFT JOIN defence_responses r ON r.question_id = q.id " "WHERE q.defence_id = $1 ORDER BY q.created_at";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query2(const Db& db, Args&&... args)
    {
        static const std::string sql =  defenceSelect() + "WHERE d.id = $1 AND d.organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query3(const Db& db, Args&&... args)
    {
        static const std::string sql =  defenceSelect() + "WHERE d.organization_id = $1 AND " "(d.member_id = $2 OR b.reviewer_id = $2 OR $3::bool) " "ORDER BY (d.status = 'SCHEDULED') DESC, d.created_at DESC " "LIMIT 200";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectSubmissions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS id, s.bounty_id::text AS bounty_id, " "s.member_id::text AS member_id, s.status, " "b.reviewer_id::text AS reviewer_id, b.title " "FROM submissions s JOIN bounties b ON b.id = s.bounty_id " "WHERE s.id = $1 AND s.organization_id = $2 FOR UPDATE OF s";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectQuery5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT ($1::timestamptz > now()) AS future, " "($1::timestamptz <= now() + interval '5 days') AS within_five_days";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertBountyDefences(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO bounty_defences " "(organization_id, bounty_id, submission_id, member_id, requested_by, " " mode, scheduled_at, notes) " "VALUES ($1, $2, $3, $4, $5, $6, $7::timestamptz, $8) " "ON CONFLICT (submission_id) DO NOTHING RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query7(const Db& db, Args&&... args)
    {
        static const std::string sql =  defenceSelect() + "WHERE d.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertDefenceQuestions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO defence_questions " "(organization_id, defence_id, asked_by, question) " "VALUES ($1, $2, $3, $4) RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectDefenceQuestions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM defence_questions WHERE id = $1 AND defence_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertDefenceResponses(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO defence_responses " "(organization_id, question_id, member_id, response) " "VALUES ($1, $2, $3, $4) " "ON CONFLICT (question_id) DO UPDATE SET response = EXCLUDED.response";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyDefences(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_defences SET status = 'COMPLETED', " "understanding_score = $2::int, outcome_note = $3::text, " "completed_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query12(const Db& db, Args&&... args)
    {
        static const std::string sql =  defenceSelect() + "WHERE d.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateBountyDefences2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE bounty_defences SET status = 'DECLINED', " "understanding_score = 0, outcome_note = " "'Participant declined the required defence.', completed_at = now() " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query14(const Db& db, Args&&... args)
    {
        static const std::string sql =  defenceSelect() + "WHERE d.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string defenceSelect()
    {
        return "SELECT d.id::text AS id, d.bounty_id::text AS bounty_id, "
               "d.submission_id::text AS submission_id, d.member_id::text AS member_id, "
               "participant.username AS participant, b.title AS bounty_title, "
               "d.requested_by::text AS requested_by, requester.username AS requester, "
               "d.mode, d.scheduled_at::text AS scheduled_at, d.status, d.notes, "
               "d.understanding_score, d.outcome_note, "
               "d.created_at::text AS created_at, d.completed_at::text AS completed_at "
               "FROM bounty_defences d "
               "JOIN members participant ON participant.id = d.member_id "
               "JOIN members requester ON requester.id = d.requested_by "
               "JOIN bounties b ON b.id = d.bounty_id ";
    }

};

}  // namespace dcms::infrastructure::repositories
