-- Bounty teams, allocation agreements, and milestone settlement.
--
-- Team shares are basis points (10000 = 100%). The claimant becomes the
-- leader row when a bounty is claimed. Bounties created before this migration
-- have no team rows and fall back to the claimant receiving 10000 bps.

ALTER TABLE bounties
    ADD COLUMN IF NOT EXISTS max_team_size integer NOT NULL DEFAULT 1
        CHECK (max_team_size BETWEEN 1 AND 8),
    ADD COLUMN IF NOT EXISTS registration_deadline timestamptz;

CREATE TABLE bounty_team_members (
    id                      uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id         uuid NOT NULL REFERENCES organizations(id),
    bounty_id               uuid NOT NULL REFERENCES bounties(id),
    member_id               uuid NOT NULL,
    is_leader               boolean NOT NULL DEFAULT false,
    share_bps               integer NOT NULL DEFAULT 0
                            CHECK (share_bps BETWEEN 0 AND 10000),
    status                  text NOT NULL DEFAULT 'PENDING'
                            CHECK (status IN ('PENDING', 'ACTIVE', 'LEFT')),
    allocation_accepted_at  timestamptz,
    requested_at            timestamptz NOT NULL DEFAULT now(),
    joined_at               timestamptz,
    left_at                 timestamptz,
    UNIQUE (bounty_id, member_id),
    FOREIGN KEY (member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE INDEX bounty_team_members_bounty_idx
    ON bounty_team_members (bounty_id, status, requested_at);
CREATE UNIQUE INDEX bounty_team_members_one_leader_idx
    ON bounty_team_members (bounty_id)
    WHERE is_leader AND status <> 'LEFT';

-- Individually assessable milestones. A milestone pays once when its
-- submission is accepted; the final acceptance pays the remaining reward.
CREATE TABLE bounty_milestones (
    id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id     uuid NOT NULL REFERENCES organizations(id),
    bounty_id           uuid NOT NULL REFERENCES bounties(id),
    ordinal             integer NOT NULL CHECK (ordinal BETWEEN 1 AND 20),
    title               text NOT NULL,
    deliverables        text NOT NULL DEFAULT '',
    acceptance_criteria text NOT NULL DEFAULT '',
    deadline            timestamptz,
    amount_minor        bigint NOT NULL CHECK (amount_minor > 0),
    status              text NOT NULL DEFAULT 'PENDING'
                        CHECK (status IN ('PENDING', 'SUBMITTED', 'ACCEPTED',
                                          'CANCELLED')),
    submission_id       uuid REFERENCES submissions(id),
    settled_at          timestamptz,
    created_at          timestamptz NOT NULL DEFAULT now(),
    UNIQUE (bounty_id, ordinal)
);
CREATE INDEX bounty_milestones_bounty_idx
    ON bounty_milestones (bounty_id, ordinal);

ALTER TABLE submissions
    ADD COLUMN IF NOT EXISTS milestone_id uuid REFERENCES bounty_milestones(id);
CREATE INDEX IF NOT EXISTS submissions_milestone_idx
    ON submissions (milestone_id) WHERE milestone_id IS NOT NULL;

-- A team can receive one grant per member for the same submission.
DROP INDEX IF EXISTS reward_grants_submission_idx;
CREATE UNIQUE INDEX reward_grants_submission_member_idx
    ON reward_grants (submission_id, member_id);
