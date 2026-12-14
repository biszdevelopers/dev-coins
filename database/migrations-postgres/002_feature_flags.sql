CREATE TABLE IF NOT EXISTS feature_flags (
    code        text PRIMARY KEY,
    enabled     boolean NOT NULL DEFAULT true,
    updated_by  bigint REFERENCES members(id),
    updated_at  timestamptz NOT NULL DEFAULT now(),
    reason      text NOT NULL DEFAULT ''
);
