-- Signed audit snapshots. The signature covers the organisation, sequence,
-- chain head, and timestamp with an Ed25519 key derived from DCMS_MFA_KEY.
CREATE TABLE audit_snapshots (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    through_seq     bigint NOT NULL CHECK (through_seq >= 0),
    head_hash       char(64) NOT NULL,
    message         text NOT NULL,
    signature       text NOT NULL,
    public_key      text NOT NULL,
    anchor          text NOT NULL DEFAULT '',
    created_by      uuid REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now(),
    UNIQUE (organization_id, through_seq)
);
CREATE INDEX audit_snapshots_org_idx
    ON audit_snapshots (organization_id, created_at DESC);
CREATE TRIGGER audit_snapshots_immutable
    BEFORE UPDATE OR DELETE ON audit_snapshots
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();
CREATE INDEX outbox_events_pending_idx
    ON outbox_events (id) WHERE processed_at IS NULL;
