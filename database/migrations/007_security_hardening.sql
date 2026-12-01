-- Security hardening for MFA session binding, TOTP replay prevention,
-- proposal-backed asset acquisition, and stronger append-only controls.

ALTER TABLE sessions
    ADD COLUMN IF NOT EXISTS mfa_verified boolean NOT NULL DEFAULT false,
    ADD COLUMN IF NOT EXISTS mfa_verified_at timestamptz;

ALTER TABLE members
    ADD COLUMN IF NOT EXISTS last_totp_step bigint NOT NULL DEFAULT 0;

ALTER TABLE asset_acquisitions
    ADD COLUMN IF NOT EXISTS proposal_id uuid REFERENCES monetary_proposals(id);

CREATE UNIQUE INDEX IF NOT EXISTS asset_acquisitions_proposal_unique
    ON asset_acquisitions (proposal_id) WHERE proposal_id IS NOT NULL;

-- A runtime role must not be able to disable integrity triggers, and TRUNCATE
-- must not bypass row-level append-only protections.
ALTER TABLE ledger_entries ENABLE ALWAYS TRIGGER ledger_entries_immutable;
ALTER TABLE ledger_transactions ENABLE ALWAYS TRIGGER ledger_transactions_immutable;
ALTER TABLE ledger_transactions ENABLE ALWAYS TRIGGER ledger_transactions_no_update;
ALTER TABLE trades ENABLE ALWAYS TRIGGER trades_immutable;
ALTER TABLE asset_valuations ENABLE ALWAYS TRIGGER asset_valuations_immutable;
ALTER TABLE governance_votes ENABLE ALWAYS TRIGGER governance_votes_immutable;
ALTER TABLE reward_grants ENABLE ALWAYS TRIGGER reward_grants_immutable;
ALTER TABLE index_snapshots ENABLE ALWAYS TRIGGER index_snapshots_immutable;
ALTER TABLE disclosures ENABLE ALWAYS TRIGGER disclosures_immutable;
ALTER TABLE audit_events ENABLE ALWAYS TRIGGER audit_events_immutable;

CREATE TRIGGER ledger_entries_truncate_guard
    BEFORE TRUNCATE ON ledger_entries
    FOR EACH STATEMENT EXECUTE FUNCTION forbid_mutation();
CREATE TRIGGER ledger_transactions_truncate_guard
    BEFORE TRUNCATE ON ledger_transactions
    FOR EACH STATEMENT EXECUTE FUNCTION forbid_mutation();
CREATE TRIGGER trades_truncate_guard
    BEFORE TRUNCATE ON trades
    FOR EACH STATEMENT EXECUTE FUNCTION forbid_mutation();
CREATE TRIGGER audit_events_truncate_guard
    BEFORE TRUNCATE ON audit_events
    FOR EACH STATEMENT EXECUTE FUNCTION forbid_mutation();
