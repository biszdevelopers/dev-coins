-- Collective goals derived from verified contribution records.

ALTER TABLE xp_events DROP CONSTRAINT IF EXISTS xp_events_kind_check;
ALTER TABLE xp_events ADD CONSTRAINT xp_events_kind_check CHECK (kind IN (
    'GENESIS', 'BOUNTY_REWARD', 'EDUCATIONAL', 'GAMEPLAY',
    'SCRATCH', 'CONVERSION', 'MARKET_SALE',
    'COLLECTION_REWARD', 'REFUND', 'CORRECTION',
    'EXPENDITURE', 'CRAFT', 'CUSTOMIZATION',
    'DIRECT_PURCHASE', 'PULL', 'AI_SUBSIDY', 'COMMUNITY_OBJECTIVE'));

CREATE TABLE community_objectives (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    code            text NOT NULL,
    title           text NOT NULL,
    description     text NOT NULL DEFAULT '',
    source_type     text NOT NULL CHECK (source_type IN (
                        'BOUNTY_ACCEPTED', 'ATLAS_CHALLENGE',
                        'BUILD_LAB_COMPLETED')),
    source_filter   text NOT NULL DEFAULT '',
    threshold       integer NOT NULL CHECK (threshold BETWEEN 1 AND 100000),
    reward_xp       integer NOT NULL CHECK (reward_xp BETWEEN 100 AND 400),
    starts_at       timestamptz NOT NULL DEFAULT now(),
    ends_at         timestamptz,
    status          text NOT NULL DEFAULT 'ACTIVE' CHECK (status IN (
                        'ACTIVE', 'COMPLETED', 'EXPIRED', 'CANCELLED')),
    completed_count integer NOT NULL DEFAULT 0,
    completed_at    timestamptz,
    created_by      uuid NOT NULL REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now(),
    UNIQUE (organization_id, code),
    CHECK (ends_at IS NULL OR ends_at > starts_at)
);
CREATE INDEX community_objectives_status_idx
    ON community_objectives (organization_id, status, starts_at, ends_at);

CREATE TABLE community_objective_rewards (
    organization_id uuid NOT NULL REFERENCES organizations(id),
    objective_id    uuid NOT NULL REFERENCES community_objectives(id),
    member_id       uuid NOT NULL,
    xp_event_id     bigint NOT NULL UNIQUE REFERENCES xp_events(id),
    awarded_at      timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (objective_id, member_id),
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);

CREATE UNIQUE INDEX xp_events_community_once_idx
    ON xp_events (organization_id, member_id, reference_type, reference_id)
    WHERE kind = 'COMMUNITY_OBJECTIVE' AND reference_id IS NOT NULL;
