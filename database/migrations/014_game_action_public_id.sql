-- Public action identifiers keep idempotency keys UUID-typed while the
-- internal sequence stays a compact bigint.

ALTER TABLE game_actions
    ADD COLUMN IF NOT EXISTS public_id uuid NOT NULL DEFAULT gen_random_uuid();

CREATE UNIQUE INDEX IF NOT EXISTS game_actions_public_id_idx
    ON game_actions (public_id);
