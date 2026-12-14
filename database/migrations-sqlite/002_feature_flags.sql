CREATE TABLE IF NOT EXISTS feature_flags (
    code        TEXT PRIMARY KEY,
    enabled     INTEGER NOT NULL DEFAULT 1,
    updated_by  INTEGER REFERENCES members(id),
    updated_at  TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')),
    reason      TEXT NOT NULL DEFAULT ''
);
