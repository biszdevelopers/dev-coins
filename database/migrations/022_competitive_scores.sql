-- Independent per-player scoring for competitive sessions.

ALTER TABLE game_session_players
    ADD COLUMN IF NOT EXISTS score integer NOT NULL DEFAULT 0;
ALTER TABLE game_session_players
    ADD COLUMN IF NOT EXISTS result jsonb NOT NULL DEFAULT '{}'::jsonb;
