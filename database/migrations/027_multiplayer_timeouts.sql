-- Asynchronous multiplayer turn deadlines.

ALTER TABLE game_sessions
    ADD COLUMN IF NOT EXISTS turn_timeout_seconds integer NOT NULL DEFAULT 604800
        CHECK (turn_timeout_seconds BETWEEN 5 AND 2592000);
ALTER TABLE game_sessions
    ADD COLUMN IF NOT EXISTS turn_deadline_at timestamptz;
CREATE INDEX game_sessions_turn_deadline_idx
    ON game_sessions (turn_deadline_at)
    WHERE status = 'ACTIVE';
