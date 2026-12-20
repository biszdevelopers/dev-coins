#pragma once

#include <string>
#include <utility>

#include "infrastructure/database/Db.h"

namespace dcms::infrastructure::repositories {

class BuildLabServiceRepository
{
  public:
    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessionPlayers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT p.member_id::text AS member_id, m.username AS username, " "p.seat, p.status, p.ready, p.score, p.result::text AS result " "FROM game_session_players p " "JOIN members m ON m.id = p.member_id " "WHERE p.organization_id = $1 AND p.session_id = $2 " "ORDER BY p.seat";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT state::text AS state FROM game_sessions WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameActions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(MAX(sequence), 0) + 1 AS next " "FROM game_actions WHERE session_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGameActions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO game_actions " "(organization_id, session_id, actor_member_id, sequence, turn_number, " " action, card_code, target_id, note) " "VALUES ($1, $2, $3, $4, $5, $6, NULLIF($7, ''), NULLIF($8, ''), $9) " "RETURNING public_id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT g.id::text AS id, g.code, g.reward_xp, s.mode " "FROM game_sessions s JOIN game_scenarios g ON g.id = s.scenario_id " "WHERE s.id = $1 AND s.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameActions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT actor_member_id::text AS member_id, " " COALESCE(card_code, '') AS card_code, COUNT(*) AS uses " "FROM game_actions " "WHERE session_id = $1 AND organization_id = $2 " "AND action = 'PLAY_CARD' " "GROUP BY actor_member_id, card_code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateGameSessionPlayers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE game_session_players SET score = $3, result = $4::jsonb " "WHERE session_id = $1 AND organization_id = $2 " "AND member_id = $5";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessionPlayers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT member_id::text AS member_id FROM game_session_players " "WHERE session_id = $1 AND organization_id = $2 AND status = 'JOINED' " "ORDER BY member_id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberForUpdate(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM members WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameRewards(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM game_rewards " "WHERE organization_id = $1 AND member_id = $2 " "AND scenario_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectXpEvents(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COALESCE(SUM(earned_delta), 0) AS used FROM xp_events " "WHERE organization_id = $1 AND member_id = $2 " "AND kind = 'GAMEPLAY' " "AND created_at >= date_trunc('week', now())";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGameRewards(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO game_rewards " "(organization_id, member_id, session_id, scenario_id, xp_awarded, " " score) VALUES ($1, $2, $3, $4, $5, $6) " "ON CONFLICT DO NOTHING RETURNING session_id::text AS session_id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateGameSessions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE game_sessions SET state = $3::jsonb, status = $4, " "turn_number = $5, turn_member_id = $6, score = $7, " "result = $8::jsonb, " "turn_deadline_at = CASE WHEN $4 = 'ACTIVE' " " THEN now() + make_interval(secs => turn_timeout_seconds) ELSE NULL END, " "completed_at = CASE WHEN $4 IN ('COMPLETED','FAILED') " " THEN COALESCE(completed_at, now()) ELSE NULL END " "WHERE id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameActions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT COUNT(*) AS total FROM game_actions " "WHERE session_id = $1 AND organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGameCheckpoints(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO game_checkpoints (session_id, sequence, state) " "SELECT id, $2, state FROM game_sessions " "WHERE id = $1 AND organization_id = $3 " "ON CONFLICT DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameScenarios(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT code, title, mode, difficulty, description, content_version, " "reward_xp FROM game_scenarios WHERE published " "ORDER BY difficulty, title";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameScenarios2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT definition::text AS definition, title, mode, difficulty, " "description, content_version, reward_xp FROM game_scenarios " "WHERE code = $1 AND published";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameDecks(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, name, cards::text AS cards, valid, " + infrastructure::sqlUtc("created_at") + " AS created_at FROM game_decks " "WHERE organization_id = $1 AND member_id = $2 ORDER BY name";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGameDecks(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO game_decks (organization_id, member_id, name, cards, valid) " "VALUES ($1, $2, $3, $4::jsonb, true) " "ON CONFLICT (organization_id, member_id, name) DO UPDATE " "SET cards = EXCLUDED.cards, valid = true RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query19(const Db& db, Args&&... args)
    {
        static const std::string sql =  sessionSelect() + "WHERE s.organization_id = $1 AND EXISTS (" " SELECT 1 FROM game_session_players p WHERE p.session_id = s.id " " AND p.member_id = $2) ORDER BY s.created_at DESC LIMIT 50";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query20(const Db& db, Args&&... args)
    {
        static const std::string sql =  sessionSelect() + "WHERE s.id = $1 AND s.organization_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameScenarios3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, definition::text AS definition, " "content_version, reward_xp, mode, published FROM game_scenarios " "WHERE code = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameDecks2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT cards::text AS cards FROM game_decks " "WHERE id = $1 AND organization_id = $2 AND member_id = $3";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGameSessions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO game_sessions " "(organization_id, scenario_id, scenario_version, " " scenario_snapshot, host_member_id, mode, status, max_players, " " state, turn_number, turn_member_id, score, started_at, " " turn_timeout_seconds, turn_deadline_at) " "VALUES ($1, $2, $3, $4::jsonb, $5, $6, $7, $8, $9::jsonb, 1, " " $5, 0, CASE WHEN $7 = 'ACTIVE' THEN now() ELSE NULL END, " " $10::int, CASE WHEN $7 = 'ACTIVE' " " THEN now() + make_interval(secs => $10::int) ELSE NULL END) " "RETURNING id::text";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGameSessionPlayers(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO game_session_players " "(session_id, organization_id, member_id, seat, status, ready) " "VALUES ($1, $2, $3, 0, 'JOINED', $4)";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows query25(const Db& db, Args&&... args)
    {
        static const std::string sql =  sessionSelect() + "WHERE s.id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS id, s.organization_id::text, s.mode, " "s.status, s.max_players, s.state::text AS state " "FROM game_sessions s " "WHERE s.id = $1 AND s.organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessionPlayers3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT 1 FROM game_session_players " "WHERE session_id = $1 AND member_id = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessionPlayers4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT count(*) AS total, COALESCE(MAX(seat), -1) + 1 AS next " "FROM game_session_players WHERE session_id = $1 " "AND status = 'JOINED'";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGameSessionPlayers2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO game_session_players " "(session_id, organization_id, member_id, seat, status) " "VALUES ($1, $2, $3, $4, 'JOINED')";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateGameSessions2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE game_sessions SET state = $2::jsonb WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessions4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS id, s.host_member_id::text AS host, " "s.status, s.state::text AS state, s.turn_member_id::text " "AS turn_member FROM game_sessions s " "WHERE s.id = $1 AND s.organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessionPlayers5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT member_id::text AS member_id FROM game_session_players " "WHERE session_id = $1 AND status = 'JOINED' ORDER BY seat";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateGameSessions3(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE game_sessions SET status = 'ACTIVE', " "started_at = now(), turn_member_id = $2, turn_number = 1, " "turn_deadline_at = now() + make_interval(secs => turn_timeout_seconds) " "WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameActions4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT session_id::text AS session_id, action, card_code " "FROM game_actions WHERE public_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessions5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT state::text AS state, turn_member_id::text AS turn_member " "FROM game_sessions WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameActions5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT session_id::text AS session_id, action " "FROM game_actions WHERE public_id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessions6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT state::text AS state, turn_member_id::text AS turn_member " "FROM game_sessions WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessions7(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT s.id::text AS id, s.host_member_id::text AS host, " "s.status FROM game_sessions s WHERE s.id = $1 " "AND s.organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateGameSessions4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE game_sessions SET status = 'ABANDONED', " "completed_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameCheckpoints(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT sequence, state::text AS state, " + infrastructure::sqlUtc("created_at") + " AS created_at FROM game_checkpoints " "WHERE session_id = $1 " "ORDER BY sequence DESC LIMIT 1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameActions6(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT a.sequence, a.turn_number, a.action, a.card_code, " "a.target_id, a.note, m.username AS actor, " + infrastructure::sqlUtc("a.created_at") + " AS created_at FROM game_actions a " "JOIN members m ON m.id = a.actor_member_id " "WHERE a.session_id = $1 AND a.organization_id = $2 " "ORDER BY a.sequence";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameScenarioVersions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT g.id::text AS id, g.code, g.title, g.mode, g.difficulty, " " g.description, g.content_version, g.definition::text AS definition, " " g.reward_xp, g.published, g.created_at, g.updated_at, " " creator.username AS created_by, " " (SELECT COUNT(*) FROM game_scenario_versions v " " WHERE v.scenario_id = g.id) AS version_count " "FROM game_scenarios g " "LEFT JOIN members creator ON creator.id = g.created_by " "ORDER BY g.updated_at DESC, g.code";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameScenarios4(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, content_version, created_by::text AS created_by " "FROM game_scenarios WHERE code = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGameScenarios(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO game_scenarios " "(code, title, mode, difficulty, description, content_version, " " definition, reward_xp, published, published_at, created_by, updated_at) " "VALUES ($1, $2, $3, $4, $5, $6, $7::jsonb, $8, false, NULL, $9, now()) " "ON CONFLICT (code) DO UPDATE SET " "title = EXCLUDED.title, mode = EXCLUDED.mode, " "difficulty = EXCLUDED.difficulty, description = EXCLUDED.description, " "content_version = EXCLUDED.content_version, " "definition = EXCLUDED.definition, reward_xp = EXCLUDED.reward_xp, " "published = false, published_at = NULL, updated_at = now() " "RETURNING id::text AS id";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows insertGameScenarioVersions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "INSERT INTO game_scenario_versions " "(scenario_id, content_version, title, mode, difficulty, description, " " definition, reward_xp, published, created_by) " "VALUES ($1, $2, $3, $4, $5, $6, $7::jsonb, $8, false, $9) " "ON CONFLICT (scenario_id, content_version) DO NOTHING";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameScenarios5(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, code, title, content_version, published " "FROM game_scenarios WHERE code = $1 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateGameScenarios(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE game_scenarios SET published = true, published_at = now(), " "updated_at = now() WHERE id = $1";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows updateGameScenarioVersions(const Db& db, Args&&... args)
    {
        static const std::string sql =  "UPDATE game_scenario_versions SET published = true " "WHERE scenario_id = $1 AND content_version = $2";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameCheckpoints2(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT c.session_id::text AS session_id, c.sequence, c.state::text AS state, " " c.created_at " "FROM game_checkpoints c " "JOIN game_sessions s ON s.id = c.session_id " "WHERE c.session_id = $1 AND s.organization_id = $2 " "AND (s.host_member_id = $3 OR EXISTS (" " SELECT 1 FROM game_session_players p WHERE p.session_id = s.id " " AND p.member_id = $3 AND p.status = 'JOINED') OR $4::bool) " "ORDER BY c.sequence";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessions8(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT id::text AS id, organization_id::text AS organization_id " "FROM game_sessions WHERE status = 'ACTIVE' " "AND turn_deadline_at IS NOT NULL AND turn_deadline_at <= now() " "ORDER BY turn_deadline_at LIMIT 20";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectGameSessions9(const Db& db, Args&&... args)
    {
        static const std::string sql =  "SELECT state::text AS state, turn_member_id::text AS turn_member, " "status, (turn_deadline_at IS NOT NULL AND turn_deadline_at <= now()) AS due, " "turn_timeout_seconds FROM game_sessions " "WHERE id = $1 AND organization_id = $2 FOR UPDATE";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

    template <typename... Args>
    static dcms::infrastructure::Rows selectMemberSession(const Db& db,
                                                   bool lock,
                                                   Args&&... args)
    {
        std::string sql =
            sessionSelect() +
            "WHERE s.id = $1 AND s.organization_id = $2 "
            "AND EXISTS (SELECT 1 FROM game_session_players p "
            "            WHERE p.session_id = s.id AND p.member_id = $3 "
            "            AND p.status = 'JOINED')";
        if (lock)
            sql += " FOR UPDATE OF s";
        return db.execSqlSync(sql, std::forward<Args>(args)...);
    }

  private:
    static std::string sessionSelect()
    {
        return "SELECT s.id::text AS id, s.scenario_id::text AS scenario_id, "
               "g.code, g.title, s.mode, s.status, s.max_players, s.turn_number, "
               "s.score, s.host_member_id::text AS host_member_id, "
               "s.turn_timeout_seconds, " +
               infrastructure::sqlUtc("s.turn_deadline_at") + " AS turn_deadline_at, " +
               infrastructure::sqlUtc("s.created_at") + " AS created_at, " +
               infrastructure::sqlUtc("s.started_at") + " AS started_at, " +
               infrastructure::sqlUtc("s.completed_at") + " AS completed_at "
               "FROM game_sessions s "
               "JOIN game_scenarios g ON g.id = s.scenario_id ";
    }

};

}  // namespace dcms::infrastructure::repositories
