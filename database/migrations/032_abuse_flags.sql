-- Reviewable abuse signals. A flag initiates review; it does not establish guilt.

CREATE TABLE abuse_flags (
    id                 uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id    uuid NOT NULL REFERENCES organizations(id),
    kind               text NOT NULL CHECK (kind IN (
                           'DUPLICATE_EVIDENCE', 'CIRCULAR_TRANSFER',
                           'RAPID_CARD_RESALE')),
    severity           text NOT NULL DEFAULT 'MEDIUM' CHECK (severity IN (
                           'LOW', 'MEDIUM', 'HIGH')),
    subject_member_id  uuid,
    reference_type     text NOT NULL,
    reference_id       text NOT NULL,
    details            text NOT NULL,
    status             text NOT NULL DEFAULT 'OPEN' CHECK (status IN (
                           'OPEN', 'REVIEWED', 'DISMISSED')),
    reviewed_by        uuid REFERENCES members(id),
    review_note        text NOT NULL DEFAULT '',
    created_at         timestamptz NOT NULL DEFAULT now(),
    reviewed_at        timestamptz,
    UNIQUE (organization_id, kind, reference_type, reference_id),
    FOREIGN KEY (subject_member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE INDEX abuse_flags_open_idx
    ON abuse_flags (organization_id, status, severity, created_at);
CREATE INDEX abuse_flags_subject_idx
    ON abuse_flags (organization_id, subject_member_id, created_at DESC);
