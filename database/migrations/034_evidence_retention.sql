-- Evidence retention holds and garbage-collection timestamps.

ALTER TABLE evidence_items
    ADD COLUMN IF NOT EXISTS retention_until timestamptz NOT NULL
        DEFAULT now() + interval '365 days';
ALTER TABLE evidence_items
    ADD COLUMN IF NOT EXISTS retention_hold boolean NOT NULL DEFAULT false;
ALTER TABLE evidence_items
    ADD COLUMN IF NOT EXISTS deleted_at timestamptz;

CREATE INDEX evidence_items_retention_idx
    ON evidence_items (organization_id, retention_until)
    WHERE status <> 'DELETED' AND NOT retention_hold;
CREATE INDEX evidence_items_deleted_idx
    ON evidence_items (organization_id, deleted_at)
    WHERE status = 'DELETED';
