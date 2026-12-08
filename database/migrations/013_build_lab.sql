-- Build Lab: scenario content, decks, sessions, ordered actions, and rewards.

CREATE TABLE game_scenarios (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    code            text NOT NULL UNIQUE,
    title           text NOT NULL,
    mode            text NOT NULL CHECK (mode IN (
                        'INCIDENT','ARCHITECTURE','ALGORITHM','RESEARCH',
                        'SYSTEMS','RELEASE','COOPERATIVE','COMPETITIVE',
                        'SANDBOX','TUTORIAL')),
    difficulty      text NOT NULL CHECK (difficulty IN (
                        'INTRO','STANDARD','ADVANCED','EXPERT')),
    description     text NOT NULL DEFAULT '',
    content_version integer NOT NULL DEFAULT 1,
    definition      jsonb NOT NULL,
    reward_xp       integer NOT NULL DEFAULT 30 CHECK (reward_xp >= 0),
    published       boolean NOT NULL DEFAULT true,
    created_at      timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX game_scenarios_published_idx
    ON game_scenarios (mode, difficulty, title) WHERE published;

CREATE TABLE game_decks (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    name            text NOT NULL,
    cards           jsonb NOT NULL,
    valid           boolean NOT NULL DEFAULT false,
    created_at      timestamptz NOT NULL DEFAULT now(),
    UNIQUE (organization_id, member_id, name),
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);

CREATE TABLE game_sessions (
    id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id     uuid NOT NULL REFERENCES organizations(id),
    scenario_id         uuid NOT NULL REFERENCES game_scenarios(id),
    scenario_version    integer NOT NULL,
    scenario_snapshot   jsonb NOT NULL,
    host_member_id      uuid NOT NULL,
    mode                text NOT NULL CHECK (mode IN (
                            'SOLO','COOPERATIVE','COMPETITIVE','SANDBOX')),
    status              text NOT NULL DEFAULT 'LOBBY' CHECK (status IN (
                            'LOBBY','ACTIVE','COMPLETED','FAILED','ABANDONED')),
    max_players         integer NOT NULL DEFAULT 1 CHECK (max_players BETWEEN 1 AND 8),
    state               jsonb NOT NULL,
    turn_number         integer NOT NULL DEFAULT 1,
    turn_member_id      uuid NOT NULL,
    score               integer NOT NULL DEFAULT 0,
    result              jsonb NOT NULL DEFAULT '{}'::jsonb,
    created_at          timestamptz NOT NULL DEFAULT now(),
    started_at          timestamptz,
    completed_at        timestamptz,
    FOREIGN KEY (host_member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX game_sessions_org_status_idx
    ON game_sessions (organization_id, status, created_at DESC);
CREATE INDEX game_sessions_host_idx
    ON game_sessions (organization_id, host_member_id, created_at DESC);

CREATE TABLE game_session_players (
    session_id      uuid NOT NULL REFERENCES game_sessions(id),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    seat            integer NOT NULL CHECK (seat BETWEEN 0 AND 7),
    status          text NOT NULL DEFAULT 'JOINED' CHECK (status IN (
                        'JOINED','INVITED','LEFT')),
    ready           boolean NOT NULL DEFAULT false,
    joined_at       timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (session_id, member_id),
    UNIQUE (session_id, seat),
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX game_session_players_member_idx
    ON game_session_players (organization_id, member_id, joined_at DESC);

CREATE TABLE game_actions (
    id              bigserial PRIMARY KEY,
    organization_id uuid NOT NULL REFERENCES organizations(id),
    session_id      uuid NOT NULL REFERENCES game_sessions(id),
    actor_member_id uuid NOT NULL,
    sequence        integer NOT NULL CHECK (sequence > 0),
    turn_number     integer NOT NULL,
    action          text NOT NULL CHECK (action IN (
                        'PLAY_CARD','END_TURN','JOIN','READY','START','ABANDON')),
    card_code       text,
    target_id       text,
    note            text NOT NULL DEFAULT '',
    created_at      timestamptz NOT NULL DEFAULT now(),
    UNIQUE (session_id, sequence),
    FOREIGN KEY (actor_member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX game_actions_session_idx ON game_actions (session_id, sequence);
CREATE TRIGGER game_actions_immutable
    BEFORE UPDATE OR DELETE ON game_actions
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TABLE game_rewards (
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    session_id      uuid NOT NULL REFERENCES game_sessions(id),
    scenario_id     uuid NOT NULL REFERENCES game_scenarios(id),
    xp_awarded      integer NOT NULL CHECK (xp_awarded >= 0),
    score           integer NOT NULL DEFAULT 0,
    created_at      timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id, session_id),
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE UNIQUE INDEX game_rewards_first_completion_idx
    ON game_rewards (organization_id, member_id, scenario_id)
    WHERE xp_awarded > 0;
