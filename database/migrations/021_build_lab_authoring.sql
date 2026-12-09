-- Build Lab authoring versions, draft publication, and session checkpoints.

ALTER TABLE game_scenarios
    ADD COLUMN IF NOT EXISTS created_by uuid REFERENCES members(id);
ALTER TABLE game_scenarios
    ADD COLUMN IF NOT EXISTS updated_at timestamptz NOT NULL DEFAULT now();
ALTER TABLE game_scenarios
    ADD COLUMN IF NOT EXISTS published_at timestamptz;

CREATE TABLE game_scenario_versions (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    scenario_id     uuid NOT NULL REFERENCES game_scenarios(id),
    content_version integer NOT NULL CHECK (content_version > 0),
    title           text NOT NULL,
    mode            text NOT NULL,
    difficulty      text NOT NULL,
    description     text NOT NULL DEFAULT '',
    definition      jsonb NOT NULL,
    reward_xp       integer NOT NULL DEFAULT 0 CHECK (reward_xp >= 0),
    published       boolean NOT NULL DEFAULT false,
    created_by      uuid REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now(),
    UNIQUE (scenario_id, content_version)
);
CREATE INDEX game_scenario_versions_scenario_idx
    ON game_scenario_versions (scenario_id, content_version DESC);

CREATE TABLE game_checkpoints (
    session_id      uuid NOT NULL REFERENCES game_sessions(id),
    sequence        integer NOT NULL CHECK (sequence >= 0),
    state           jsonb NOT NULL,
    created_at      timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (session_id, sequence)
);
