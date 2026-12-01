-- Integrity hardening: immutable financial records, organisation consistency
-- checks and supporting indexes.

CREATE TRIGGER ledger_transactions_no_update
    BEFORE UPDATE ON ledger_transactions
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TRIGGER trades_immutable
    BEFORE UPDATE OR DELETE ON trades
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TRIGGER asset_valuations_immutable
    BEFORE UPDATE OR DELETE ON asset_valuations
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TRIGGER governance_votes_immutable
    BEFORE UPDATE OR DELETE ON governance_votes
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TRIGGER reward_grants_immutable
    BEFORE UPDATE OR DELETE ON reward_grants
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TRIGGER index_snapshots_immutable
    BEFORE UPDATE OR DELETE ON index_snapshots
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TRIGGER disclosures_immutable
    BEFORE UPDATE OR DELETE ON disclosures
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE OR REPLACE FUNCTION check_wallet_owner_organization() RETURNS trigger AS $$
DECLARE
    owner_organization uuid;
BEGIN
    IF NEW.owner_member_id IS NOT NULL THEN
        SELECT organization_id INTO owner_organization FROM members
         WHERE id = NEW.owner_member_id;
        IF owner_organization IS NULL OR owner_organization <> NEW.organization_id THEN
            RAISE EXCEPTION 'wallet owner must belong to the wallet organisation'
                USING ERRCODE = 'check_violation';
        END IF;
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;
CREATE TRIGGER wallets_owner_organization
    BEFORE INSERT OR UPDATE OF owner_member_id, organization_id ON wallets
    FOR EACH ROW EXECUTE FUNCTION check_wallet_owner_organization();

CREATE OR REPLACE FUNCTION check_ledger_entry_organization() RETURNS trigger AS $$
DECLARE
    transaction_organization uuid;
    wallet_organization uuid;
BEGIN
    SELECT organization_id INTO transaction_organization
      FROM ledger_transactions WHERE id = NEW.transaction_id;
    SELECT organization_id INTO wallet_organization
      FROM wallets WHERE id = NEW.wallet_id;
    IF transaction_organization IS NULL OR wallet_organization IS NULL OR
       transaction_organization <> wallet_organization THEN
        RAISE EXCEPTION 'ledger entry crosses organisation boundaries'
            USING ERRCODE = 'check_violation';
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;
CREATE TRIGGER ledger_entries_organization
    BEFORE INSERT ON ledger_entries
    FOR EACH ROW EXECUTE FUNCTION check_ledger_entry_organization();

CREATE OR REPLACE FUNCTION check_asset_owner_organization() RETURNS trigger AS $$
DECLARE
    owner_organization uuid;
BEGIN
    IF NEW.owner_member_id IS NOT NULL THEN
        SELECT organization_id INTO owner_organization FROM members
         WHERE id = NEW.owner_member_id;
        IF owner_organization IS NULL OR owner_organization <> NEW.organization_id THEN
            RAISE EXCEPTION 'asset owner must belong to the asset organisation'
                USING ERRCODE = 'check_violation';
        END IF;
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;
CREATE TRIGGER assets_owner_organization
    BEFORE INSERT OR UPDATE OF owner_member_id, organization_id ON assets
    FOR EACH ROW EXECUTE FUNCTION check_asset_owner_organization();

ALTER TABLE orders
    ADD CONSTRAINT orders_remaining_within_quantity CHECK (remaining <= quantity);
ALTER TABLE auction_bids
    ADD CONSTRAINT auction_bids_amount_positive CHECK (amount > 0);

CREATE UNIQUE INDEX markets_org_id_idx ON markets (id, organization_id);
ALTER TABLE market_holdings
    ADD CONSTRAINT market_holdings_market_org_fk
    FOREIGN KEY (market_id, organization_id) REFERENCES markets(id, organization_id);
ALTER TABLE orders
    ADD CONSTRAINT orders_market_org_fk
    FOREIGN KEY (market_id, organization_id) REFERENCES markets(id, organization_id);
ALTER TABLE trades
    ADD CONSTRAINT trades_market_org_fk
    FOREIGN KEY (market_id, organization_id) REFERENCES markets(id, organization_id);

CREATE INDEX trades_buyer_idx ON trades (buyer_id, created_at DESC);
CREATE INDEX trades_seller_idx ON trades (seller_id, created_at DESC);
CREATE INDEX ledger_entries_created_idx ON ledger_entries (created_at);
CREATE INDEX assets_category_idx ON assets (organization_id, category);
CREATE INDEX monetary_proposals_created_idx
    ON monetary_proposals (organization_id, created_at DESC);
CREATE INDEX sessions_expiry_cleanup_idx ON sessions (expires_at);
