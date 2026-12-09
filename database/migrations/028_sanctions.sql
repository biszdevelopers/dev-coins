-- Member sanctions with independent approval and appeals.

CREATE TABLE member_sanctions (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    kind            text NOT NULL CHECK (kind IN (
                        'WARNING','RESTRICTION','SUSPENSION')),
    reason          text NOT NULL,
    evidence        text NOT NULL DEFAULT '',
    status          text NOT NULL DEFAULT 'PROPOSED' CHECK (status IN (
                        'PROPOSED','ACTIVE','EXPIRED','APPEALED','OVERTURNED',
                        'WITHDRAWN','REJECTED')),
    proposed_by     uuid NOT NULL REFERENCES members(id),
    approved_by     uuid REFERENCES members(id),
    decision_note   text NOT NULL DEFAULT '',
    proposed_minutes integer NOT NULL DEFAULT 10080 CHECK (proposed_minutes BETWEEN 1 AND 525600),
    appeal_reason   text NOT NULL DEFAULT '',
    appeal_evidence text NOT NULL DEFAULT '',
    starts_at       timestamptz,
    ends_at         timestamptz,
    appeal_deadline timestamptz,
    created_at      timestamptz NOT NULL DEFAULT now(),
    decided_at      timestamptz,
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX member_sanctions_member_idx
    ON member_sanctions (organization_id, member_id, created_at DESC);
CREATE INDEX member_sanctions_status_idx
    ON member_sanctions (organization_id, status, ends_at);
CREATE UNIQUE INDEX member_sanctions_active_once_idx
    ON member_sanctions (organization_id, member_id, kind)
    WHERE status IN ('PROPOSED','ACTIVE','APPEALED');
