-- Bounty claim ownership and timestamps.
ALTER TABLE bounties
    ADD COLUMN IF NOT EXISTS claimed_by uuid REFERENCES members(id),
    ADD COLUMN IF NOT EXISTS claimed_at timestamptz;

CREATE INDEX IF NOT EXISTS bounties_claimed_by_idx
    ON bounties (claimed_by) WHERE claimed_by IS NOT NULL;
