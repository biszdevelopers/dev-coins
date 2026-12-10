-- Asset inspections, custody, condition, loss, depreciation, and disposal.

ALTER TABLE assets DROP CONSTRAINT IF EXISTS assets_status_check;
ALTER TABLE assets ADD CONSTRAINT assets_status_check CHECK (status IN (
    'IN_INVENTORY', 'AUCTIONED', 'PENDING_TRANSFER', 'DISPOSED',
    'MEMBER_OWNED', 'LOST'));
ALTER TABLE assets DROP CONSTRAINT IF EXISTS assets_quantity_check;
ALTER TABLE assets ADD CONSTRAINT assets_quantity_check CHECK (quantity >= 0);

CREATE TABLE asset_events (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    asset_id        uuid NOT NULL REFERENCES assets(id),
    kind            text NOT NULL CHECK (kind IN (
                        'INSPECTION','CUSTODY_TRANSFER','CONDITION_CHANGE',
                        'DAMAGE','LOSS','RECONCILIATION','DEPRECIATION')),
    note            text NOT NULL DEFAULT '',
    evidence        text NOT NULL DEFAULT '',
    from_condition  text NOT NULL DEFAULT '',
    to_condition    text NOT NULL DEFAULT '',
    from_custodian  text NOT NULL DEFAULT '',
    to_custodian    text NOT NULL DEFAULT '',
    from_location   text NOT NULL DEFAULT '',
    to_location     text NOT NULL DEFAULT '',
    quantity_delta  integer NOT NULL DEFAULT 0,
    value_delta_usd_cents bigint NOT NULL DEFAULT 0,
    actor_member_id uuid NOT NULL REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX asset_events_asset_idx
    ON asset_events (organization_id, asset_id, created_at DESC);

CREATE TABLE asset_disposals (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    asset_id        uuid NOT NULL REFERENCES assets(id),
    proposed_by     uuid NOT NULL REFERENCES members(id),
    reason          text NOT NULL,
    expected_proceeds_usd_cents bigint NOT NULL DEFAULT 0
        CHECK (expected_proceeds_usd_cents >= 0),
    status          text NOT NULL DEFAULT 'PROPOSED' CHECK (status IN (
                        'PROPOSED','APPROVED','REJECTED')),
    approved_by     uuid REFERENCES members(id),
    decision_note   text NOT NULL DEFAULT '',
    created_at      timestamptz NOT NULL DEFAULT now(),
    decided_at      timestamptz
);
CREATE UNIQUE INDEX asset_disposals_active_idx
    ON asset_disposals (asset_id) WHERE status = 'PROPOSED';
CREATE INDEX asset_disposals_queue_idx
    ON asset_disposals (organization_id, status, created_at);
