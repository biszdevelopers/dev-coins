-- Member-initiated content proposals that can become bounty listings.

CREATE TABLE content_proposals (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    kind            text NOT NULL CHECK (kind IN (
                        'CARD_ART','ARTWORK','EDUCATIONAL_ENTRY','CAMPAIGN_CHAPTER',
                        'GAME_SCENARIO','MECHANIC','COSMETIC','CHALLENGE',
                        'BALANCE_CHANGE')),
    title           text NOT NULL,
    description     text NOT NULL,
    license         text NOT NULL DEFAULT '',
    attribution     text NOT NULL DEFAULT '',
    status          text NOT NULL DEFAULT 'PROPOSED' CHECK (status IN (
                        'PROPOSED','ACCEPTED','REJECTED')),
    reviewer_id     uuid REFERENCES members(id),
    decision_note   text NOT NULL DEFAULT '',
    created_at      timestamptz NOT NULL DEFAULT now(),
    decided_at      timestamptz,
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX content_proposals_member_idx
    ON content_proposals (organization_id, member_id, created_at DESC);
CREATE INDEX content_proposals_queue_idx
    ON content_proposals (organization_id, status, created_at)
    WHERE status = 'PROPOSED';

ALTER TABLE bounties
    ADD COLUMN IF NOT EXISTS source_proposal_id uuid
    REFERENCES content_proposals(id);
CREATE UNIQUE INDEX bounties_source_proposal_once_idx
    ON bounties (source_proposal_id) WHERE source_proposal_id IS NOT NULL;
