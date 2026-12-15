#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class ContentProposalServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows query1(const Db& db, Args&&... args)
    {
        static const std::string sql =  proposalSelect() + "WHERE p.organization_id = $1 AND ($2::bool OR p.member_id = $3) " "ORDER BY (p.status = 'PROPOSED') DESC, p.created_at DESC LIMIT 200";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertContentProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO content_proposals " "(organization_id, member_id, kind, title, description, license, " " attribution) VALUES ($1, $2, $3, $4, $5, $6, $7) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query3(const Db& db, Args&&... args)
    {
        static const std::string sql =  proposalSelect() + "WHERE p.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectQuery4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT (NULLIF($1, '')::timestamptz > now()) AS is_future";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectContentProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, kind, title, description, status, " "member_id::text AS member_id " "FROM content_proposals WHERE id = $1 AND organization_id = $2 " "FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateContentProposals(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE content_proposals SET status = $2, reviewer_id = $3, " "decision_note = $4, decided_at = now() " "WHERE id = $1 AND status = 'PROPOSED'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertBounties(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO bounties " "(organization_id, title, description, objective, deliverables, " " acceptance_criteria, category, difficulty, reward_min, " " reward_max, deadline, reviewer_id, envelope_id, status, rubric, " " created_by, source_proposal_id) " "VALUES ($1, $2, $3, $4, $5, $6, 'MEMBER_CONTENT', $7, " " $8::bigint, $9::bigint, NULLIF($10, '')::timestamptz, " " $11, NULL, 'OPEN', '{}'::jsonb, $12, $13) " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query8(const Db& db, Args&&... args)
    {
        static const std::string sql =  proposalSelect() + "WHERE p.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string proposalSelect()
    {
        return "SELECT p.id::text AS id, p.kind, p.title, p.description, p.license, "
               "p.attribution, p.status, p.decision_note, p.created_at::text AS created_at, "
               "p.decided_at::text AS decided_at, p.member_id::text AS author_id, "
               "author.username AS author, reviewer.username AS reviewer, "
               "b.id::text AS bounty_id, b.status AS bounty_status "
               "FROM content_proposals p "
               "JOIN members author ON author.id = p.member_id "
               "LEFT JOIN members reviewer ON reviewer.id = p.reviewer_id "
               "LEFT JOIN bounties b ON b.source_proposal_id = p.id ";
    }

};

}  // namespace dcms::infrastructure::repositories
