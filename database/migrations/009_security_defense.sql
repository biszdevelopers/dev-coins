-- Defense in depth for attackers who reach the database directly (leaked
-- credentials, SQL access, or a future endpoint bug). Every control here also
-- holds when the runtime role owns the tables.

-- A wallet balance may only move through the ledger trigger. This blocks a
-- silent balance rewrite that leaves no ledger entry behind.
CREATE OR REPLACE FUNCTION apply_ledger_entry() RETURNS trigger AS $$
BEGIN
    PERFORM set_config('dcms.ledger_write', 'on', true);
    UPDATE wallets SET balance = balance + NEW.amount WHERE id = NEW.wallet_id;
    PERFORM set_config('dcms.ledger_write', 'off', true);
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

CREATE OR REPLACE FUNCTION check_wallet_balance() RETURNS trigger AS $$
BEGIN
    IF NEW.balance < 0 AND NEW.kind NOT IN ('ISSUANCE_CONTROL', 'RETIREMENT_CONTROL') THEN
        RAISE EXCEPTION 'wallet % may not have a negative balance', NEW.id
            USING ERRCODE = 'check_violation';
    END IF;
    IF NEW.balance IS DISTINCT FROM OLD.balance
       AND current_setting('dcms.ledger_write', true) IS DISTINCT FROM 'on' THEN
        RAISE EXCEPTION 'wallet % balance may only change through the ledger', NEW.id
            USING ERRCODE = 'check_violation';
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

ALTER TABLE wallets DROP CONSTRAINT IF EXISTS wallets_balance_non_negative;
ALTER TABLE wallets ADD CONSTRAINT wallets_balance_non_negative
    CHECK (balance >= 0 OR kind IN ('ISSUANCE_CONTROL', 'RETIREMENT_CONTROL'));

-- The ledger transaction check only fires on ledger_transactions writes. Guard
-- the entries as well so a settled transaction cannot receive a third entry.
CREATE OR REPLACE FUNCTION assert_ledger_entries_balanced() RETURNS trigger AS $$
DECLARE
    target uuid := COALESCE(NEW.transaction_id, OLD.transaction_id);
    total bigint;
    entry_count integer;
BEGIN
    SELECT COALESCE(SUM(amount), 0), COUNT(*)
      INTO total, entry_count
      FROM ledger_entries WHERE transaction_id = target;
    IF entry_count < 2 OR total <> 0 THEN
        RAISE EXCEPTION 'ledger transaction % is unbalanced or incomplete', target
            USING ERRCODE = 'check_violation';
    END IF;
    RETURN NULL;
END;
$$ LANGUAGE plpgsql;

DROP TRIGGER IF EXISTS ledger_entries_balance ON ledger_entries;
CREATE CONSTRAINT TRIGGER ledger_entries_balance
    AFTER INSERT OR UPDATE OR DELETE ON ledger_entries
    DEFERRABLE INITIALLY DEFERRED
    FOR EACH ROW EXECUTE FUNCTION assert_ledger_entries_balanced();

-- Escrow settlement state can no longer diverge from its timestamp.
ALTER TABLE escrows DROP CONSTRAINT IF EXISTS escrows_settled_state;
ALTER TABLE escrows ADD CONSTRAINT escrows_settled_state
    CHECK ((status = 'HELD' AND settled_at IS NULL)
           OR (status <> 'HELD' AND settled_at IS NOT NULL));

-- Monetary values stay inside a range that cannot overflow later arithmetic.
ALTER TABLE monetary_proposals
    DROP CONSTRAINT IF EXISTS monetary_proposals_amount_range;
ALTER TABLE monetary_proposals ADD CONSTRAINT monetary_proposals_amount_range
    CHECK (amount IS NULL OR amount <= 1000000000000000);
ALTER TABLE monetary_proposals
    DROP CONSTRAINT IF EXISTS monetary_proposals_envelope_consumed_range;
ALTER TABLE monetary_proposals ADD CONSTRAINT monetary_proposals_envelope_consumed_range
    CHECK (envelope_consumed <= COALESCE(amount, envelope_consumed));

ALTER TABLE bounties
    DROP CONSTRAINT IF EXISTS bounties_reward_range;
ALTER TABLE bounties ADD CONSTRAINT bounties_reward_range
    CHECK (reward_max <= 1000000000000000);

-- The treasury account is the only system member.
ALTER TABLE members DROP CONSTRAINT IF EXISTS members_system_identity;
ALTER TABLE members ADD CONSTRAINT members_system_identity
    CHECK ((is_system = false AND status <> 'SYSTEM')
           OR (is_system = true AND status = 'SYSTEM'
               AND username = '__treasury__'));

-- TRUNCATE must not bypass the row-level append-only triggers.
CREATE TRIGGER audit_snapshots_truncate_guard
    BEFORE TRUNCATE ON audit_snapshots
    FOR EACH STATEMENT EXECUTE FUNCTION forbid_mutation();
CREATE TRIGGER reward_grants_truncate_guard
    BEFORE TRUNCATE ON reward_grants
    FOR EACH STATEMENT EXECUTE FUNCTION forbid_mutation();
CREATE TRIGGER governance_votes_truncate_guard
    BEFORE TRUNCATE ON governance_votes
    FOR EACH STATEMENT EXECUTE FUNCTION forbid_mutation();
CREATE TRIGGER asset_valuations_truncate_guard
    BEFORE TRUNCATE ON asset_valuations
    FOR EACH STATEMENT EXECUTE FUNCTION forbid_mutation();
CREATE TRIGGER index_snapshots_truncate_guard
    BEFORE TRUNCATE ON index_snapshots
    FOR EACH STATEMENT EXECUTE FUNCTION forbid_mutation();
CREATE TRIGGER disclosures_truncate_guard
    BEFORE TRUNCATE ON disclosures
    FOR EACH STATEMENT EXECUTE FUNCTION forbid_mutation();
