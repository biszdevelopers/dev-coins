-- DCMS initial schema.
-- Money is stored as integer DC minor units (1 DC = 100).
-- Every organisation-owned row carries organization_id.

CREATE TABLE organizations (
    id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    slug                text NOT NULL UNIQUE,
    name                text NOT NULL,
    deployment_profile  text NOT NULL DEFAULT 'LIVE'
                        CHECK (deployment_profile IN ('LIVE', 'GAME_SIMULATION')),
    created_at          timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE organization_settings (
    organization_id             uuid PRIMARY KEY REFERENCES organizations(id),
    procurement_budget_usd_cents bigint NOT NULL DEFAULT 50000 CHECK (procurement_budget_usd_cents >= 0),
    index_window_days           integer NOT NULL DEFAULT 30 CHECK (index_window_days BETWEEN 1 AND 365),
    index_min_trades            integer NOT NULL DEFAULT 5 CHECK (index_min_trades >= 1),
    index_min_categories        integer NOT NULL DEFAULT 3 CHECK (index_min_categories >= 1),
    index_min_members           integer NOT NULL DEFAULT 3 CHECK (index_min_members >= 1),
    quorum_bps                  integer NOT NULL DEFAULT 5001 CHECK (quorum_bps BETWEEN 1 AND 10000),
    issuance_threshold_bps      integer NOT NULL DEFAULT 5001 CHECK (issuance_threshold_bps BETWEEN 1 AND 10000),
    extraordinary_threshold_bps integer NOT NULL DEFAULT 6666 CHECK (extraordinary_threshold_bps BETWEEN 1 AND 10000),
    retirement_threshold_bps    integer NOT NULL DEFAULT 6666 CHECK (retirement_threshold_bps BETWEEN 1 AND 10000),
    updated_at                  timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE members (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    username        text NOT NULL,
    display_name    text NOT NULL,
    password_hash   text NOT NULL DEFAULT '',
    status          text NOT NULL DEFAULT 'ACTIVE'
                    CHECK (status IN ('ACTIVE', 'SUSPENDED', 'SYSTEM')),
    is_system       boolean NOT NULL DEFAULT false,
    mfa_enabled     boolean NOT NULL DEFAULT false,
    mfa_secret      text,
    created_at      timestamptz NOT NULL DEFAULT now(),
    UNIQUE (organization_id, username)
);
CREATE UNIQUE INDEX members_username_lower_idx
    ON members (organization_id, lower(username));

CREATE TABLE roles (
    code        text PRIMARY KEY,
    description text NOT NULL
);

CREATE TABLE member_roles (
    member_id  uuid NOT NULL REFERENCES members(id) ON DELETE CASCADE,
    role_code  text NOT NULL REFERENCES roles(code),
    granted_by uuid REFERENCES members(id),
    created_at timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (member_id, role_code)
);

CREATE TABLE sessions (
    id           uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    member_id    uuid NOT NULL REFERENCES members(id) ON DELETE CASCADE,
    token_hash   char(64) NOT NULL UNIQUE,
    csrf_token   char(64) NOT NULL,
    created_at   timestamptz NOT NULL DEFAULT now(),
    last_seen_at timestamptz NOT NULL DEFAULT now(),
    expires_at   timestamptz NOT NULL,
    ip_address   text NOT NULL DEFAULT '',
    user_agent   text NOT NULL DEFAULT ''
);
CREATE INDEX sessions_member_idx ON sessions (member_id);
CREATE INDEX sessions_expiry_idx ON sessions (expires_at);

CREATE TABLE wallets (
    id                uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id   uuid NOT NULL REFERENCES organizations(id),
    owner_member_id   uuid REFERENCES members(id),
    kind              text NOT NULL
                      CHECK (kind IN ('MEMBER', 'TREASURY', 'ESCROW', 'ISSUANCE_CONTROL', 'RETIREMENT_CONTROL')),
    currency          text NOT NULL DEFAULT 'DC' CHECK (currency = 'DC'),
    balance           bigint NOT NULL DEFAULT 0,
    created_at        timestamptz NOT NULL DEFAULT now(),
    CHECK ((kind = 'MEMBER') = (owner_member_id IS NOT NULL))
);
CREATE UNIQUE INDEX wallets_member_kind_idx
    ON wallets (organization_id, owner_member_id) WHERE owner_member_id IS NOT NULL;
CREATE UNIQUE INDEX wallets_system_kind_idx
    ON wallets (organization_id, kind) WHERE owner_member_id IS NULL;
CREATE INDEX wallets_balance_idx ON wallets (organization_id, kind, balance);

-- Wallet balances are a cache of the ledger and are maintained by trigger.
CREATE OR REPLACE FUNCTION check_wallet_balance() RETURNS trigger AS $$
BEGIN
    IF NEW.balance < 0 AND NEW.kind NOT IN ('ISSUANCE_CONTROL', 'RETIREMENT_CONTROL') THEN
        RAISE EXCEPTION 'wallet % may not have a negative balance', NEW.id
            USING ERRCODE = 'check_violation';
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;
CREATE TRIGGER wallets_non_negative
    BEFORE UPDATE OF balance ON wallets
    FOR EACH ROW EXECUTE FUNCTION check_wallet_balance();

CREATE TABLE ledger_transactions (
    id               uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id  uuid NOT NULL REFERENCES organizations(id),
    kind             text NOT NULL CHECK (kind IN (
                        'TRANSFER', 'ISSUANCE', 'RETIREMENT', 'REWARD',
                        'ASSET_ACQUISITION', 'TRADE', 'AUCTION_SETTLEMENT',
                        'AUCTION_REFUND', 'ESCROW_HOLD', 'ESCROW_RELEASE',
                        'REFUND', 'ADJUSTMENT')),
    description      text NOT NULL DEFAULT '',
    reference_type   text,
    reference_id     uuid,
    created_by       uuid REFERENCES members(id),
    simulated        boolean NOT NULL DEFAULT false,
    created_at       timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX ledger_transactions_org_time_idx
    ON ledger_transactions (organization_id, created_at DESC);
CREATE INDEX ledger_transactions_reference_idx
    ON ledger_transactions (reference_type, reference_id);

CREATE TABLE ledger_entries (
    id             bigserial PRIMARY KEY,
    transaction_id uuid NOT NULL REFERENCES ledger_transactions(id),
    wallet_id      uuid NOT NULL REFERENCES wallets(id),
    amount         bigint NOT NULL CHECK (amount <> 0),
    created_at     timestamptz NOT NULL DEFAULT now(),
    UNIQUE (transaction_id, wallet_id)
);
CREATE INDEX ledger_entries_wallet_idx ON ledger_entries (wallet_id, id);
CREATE INDEX ledger_entries_transaction_idx ON ledger_entries (transaction_id);

CREATE OR REPLACE FUNCTION apply_ledger_entry() RETURNS trigger AS $$
BEGIN
    UPDATE wallets SET balance = balance + NEW.amount WHERE id = NEW.wallet_id;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;
CREATE TRIGGER ledger_entries_apply
    AFTER INSERT ON ledger_entries
    FOR EACH ROW EXECUTE FUNCTION apply_ledger_entry();

CREATE OR REPLACE FUNCTION assert_transaction_balanced() RETURNS trigger AS $$
DECLARE
    total bigint;
    entry_count integer;
BEGIN
    SELECT COALESCE(SUM(amount), 0), COUNT(*)
      INTO total, entry_count
      FROM ledger_entries WHERE transaction_id = NEW.id;
    IF entry_count < 2 OR total <> 0 THEN
        RAISE EXCEPTION 'ledger transaction % is unbalanced or incomplete', NEW.transaction_id
            USING ERRCODE = 'check_violation';
    END IF;
    RETURN NULL;
END;
$$ LANGUAGE plpgsql;
CREATE CONSTRAINT TRIGGER ledger_transactions_balance
    AFTER INSERT OR UPDATE ON ledger_transactions
    DEFERRABLE INITIALLY DEFERRED
    FOR EACH ROW EXECUTE FUNCTION assert_transaction_balanced();

CREATE OR REPLACE FUNCTION forbid_mutation() RETURNS trigger AS $$
BEGIN
    RAISE EXCEPTION '% is append-only', TG_TABLE_NAME USING ERRCODE = 'check_violation';
END;
$$ LANGUAGE plpgsql;
CREATE TRIGGER ledger_entries_immutable
    BEFORE UPDATE OR DELETE ON ledger_entries
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();
CREATE TRIGGER ledger_transactions_immutable
    BEFORE DELETE ON ledger_transactions
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TABLE monetary_proposals (
    id                       uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id          uuid NOT NULL REFERENCES organizations(id),
    kind                     text NOT NULL
                             CHECK (kind IN ('ISSUANCE', 'ISSUANCE_ENVELOPE', 'RETIREMENT', 'ASSET_ACQUISITION')),
    category                 text NOT NULL CHECK (category IN (
                                 'GENESIS', 'EDUCATIONAL_REWARD', 'PROJECT_CONTRIBUTION',
                                 'ASSET_ACQUISITION', 'MONETARY_POLICY', 'RETIREMENT',
                                 'EXTRAORDINARY')),
    status                   text NOT NULL DEFAULT 'OPEN'
                             CHECK (status IN ('OPEN', 'APPROVED', 'REJECTED', 'EXECUTED', 'CANCELLED')),
    title                    text NOT NULL,
    rationale                text NOT NULL,
    financial_impact         text NOT NULL DEFAULT '',
    supply_change            text NOT NULL DEFAULT '',
    purchasing_power_impact  text NOT NULL DEFAULT '',
    amount                   bigint CHECK (amount IS NULL OR amount > 0),
    envelope_consumed        bigint NOT NULL DEFAULT 0 CHECK (envelope_consumed >= 0),
    recipient_wallet_id      uuid REFERENCES wallets(id),
    proposer_member_id       uuid NOT NULL REFERENCES members(id),
    effective_date           date,
    decided_at               timestamptz,
    executed_transaction_id  uuid REFERENCES ledger_transactions(id),
    created_at               timestamptz NOT NULL DEFAULT now(),
    CHECK (status <> 'EXECUTED' OR executed_transaction_id IS NOT NULL
           OR kind = 'ISSUANCE_ENVELOPE')
);
CREATE INDEX monetary_proposals_org_status_idx
    ON monetary_proposals (organization_id, status, created_at DESC);

CREATE TABLE governance_votes (
    organization_id   uuid NOT NULL REFERENCES organizations(id),
    proposal_id       uuid NOT NULL REFERENCES monetary_proposals(id),
    voter_id          uuid NOT NULL REFERENCES members(id),
    vote              text NOT NULL CHECK (vote IN ('APPROVE', 'REJECT', 'ABSTAIN', 'RECUSE')),
    reason            text NOT NULL DEFAULT '',
    conflict_disclosed boolean NOT NULL DEFAULT false,
    created_at        timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (proposal_id, voter_id)
);
CREATE INDEX governance_votes_org_idx ON governance_votes (organization_id, proposal_id);

CREATE TABLE bounties (
    id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id     uuid NOT NULL REFERENCES organizations(id),
    title               text NOT NULL,
    description         text NOT NULL,
    objective           text NOT NULL DEFAULT '',
    deliverables        text NOT NULL DEFAULT '',
    acceptance_criteria text NOT NULL DEFAULT '',
    category            text NOT NULL,
    difficulty          text NOT NULL DEFAULT 'STANDARD'
                        CHECK (difficulty IN ('INTRO', 'STANDARD', 'ADVANCED', 'EXPERT')),
    reward_min          bigint NOT NULL CHECK (reward_min > 0),
    reward_max          bigint NOT NULL CHECK (reward_max >= reward_min),
    deadline            timestamptz,
    reviewer_id         uuid REFERENCES members(id),
    envelope_id         uuid REFERENCES monetary_proposals(id),
    status              text NOT NULL DEFAULT 'DRAFT'
                        CHECK (status IN ('DRAFT', 'OPEN', 'CLAIMED', 'SUBMITTED', 'UNDER_REVIEW',
                                          'ACCEPTED', 'REVISION_REQUESTED', 'REJECTED', 'CANCELLED')),
    rubric              jsonb NOT NULL DEFAULT '{}'::jsonb,
    created_by          uuid NOT NULL REFERENCES members(id),
    created_at          timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX bounties_org_status_idx ON bounties (organization_id, status, created_at DESC);

CREATE TABLE submissions (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    bounty_id       uuid NOT NULL REFERENCES bounties(id),
    member_id       uuid NOT NULL REFERENCES members(id),
    content         text NOT NULL,
    status          text NOT NULL DEFAULT 'SUBMITTED'
                    CHECK (status IN ('SUBMITTED', 'UNDER_REVIEW', 'ACCEPTED',
                                      'REVISION_REQUESTED', 'REJECTED')),
    created_at      timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX submissions_bounty_idx ON submissions (bounty_id, created_at DESC);

CREATE TABLE reviews (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    submission_id   uuid NOT NULL REFERENCES submissions(id),
    reviewer_id     uuid NOT NULL REFERENCES members(id),
    scores          jsonb NOT NULL DEFAULT '{}'::jsonb,
    total_score     integer NOT NULL CHECK (total_score BETWEEN 0 AND 100),
    decision        text NOT NULL CHECK (decision IN ('ACCEPTED', 'REVISION_REQUESTED', 'REJECTED')),
    comments        text NOT NULL DEFAULT '',
    created_at      timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE reward_grants (
    id                    uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id       uuid NOT NULL REFERENCES organizations(id),
    bounty_id             uuid NOT NULL REFERENCES bounties(id),
    submission_id         uuid NOT NULL REFERENCES submissions(id),
    member_id             uuid NOT NULL REFERENCES members(id),
    amount                bigint NOT NULL CHECK (amount > 0),
    envelope_id           uuid NOT NULL REFERENCES monetary_proposals(id),
    ledger_transaction_id uuid NOT NULL REFERENCES ledger_transactions(id),
    approved_by           uuid NOT NULL REFERENCES members(id),
    created_at            timestamptz NOT NULL DEFAULT now()
);
CREATE UNIQUE INDEX reward_grants_submission_idx ON reward_grants (submission_id);

CREATE TABLE assets (
    id                          uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id             uuid NOT NULL REFERENCES organizations(id),
    name                        text NOT NULL,
    description                 text NOT NULL DEFAULT '',
    category                    text NOT NULL,
    owner_member_id             uuid REFERENCES members(id),
    ownership_status            text NOT NULL DEFAULT 'CLUB'
                                CHECK (ownership_status IN ('CLUB', 'MEMBER', 'PENDING_TRANSFER')),
    condition_grade             text NOT NULL DEFAULT 'USED_GOOD',
    quantity                    integer NOT NULL DEFAULT 1 CHECK (quantity > 0),
    custodian                   text NOT NULL DEFAULT '',
    location                    text NOT NULL DEFAULT '',
    acquisition_cost_usd_cents  bigint NOT NULL DEFAULT 0 CHECK (acquisition_cost_usd_cents >= 0),
    fair_market_value_usd_cents bigint NOT NULL DEFAULT 0 CHECK (fair_market_value_usd_cents >= 0),
    liquidation_value_usd_cents bigint NOT NULL DEFAULT 0 CHECK (liquidation_value_usd_cents >= 0),
    status                      text NOT NULL DEFAULT 'IN_INVENTORY'
                                CHECK (status IN ('IN_INVENTORY', 'AUCTIONED', 'PENDING_TRANSFER',
                                                  'DISPOSED', 'MEMBER_OWNED')),
    simulated                   boolean NOT NULL DEFAULT false,
    created_at                  timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX assets_org_status_idx ON assets (organization_id, status);

CREATE TABLE asset_valuations (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    asset_id        uuid NOT NULL REFERENCES assets(id),
    usd_value_cents bigint NOT NULL CHECK (usd_value_cents >= 0),
    method          text NOT NULL,
    condition_grade text NOT NULL DEFAULT '',
    evidence        text NOT NULL DEFAULT '',
    valued_by       uuid NOT NULL REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX asset_valuations_asset_idx ON asset_valuations (asset_id, created_at DESC);

CREATE TABLE asset_acquisitions (
    id                    uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id       uuid NOT NULL REFERENCES organizations(id),
    asset_id              uuid NOT NULL REFERENCES assets(id),
    seller_member_id      uuid NOT NULL REFERENCES members(id),
    usd_value_cents       bigint NOT NULL CHECK (usd_value_cents > 0),
    haircut_bps           integer NOT NULL DEFAULT 1000 CHECK (haircut_bps BETWEEN 0 AND 10000),
    reference_price_minor bigint NOT NULL CHECK (reference_price_minor > 0),
    dc_amount             bigint NOT NULL CHECK (dc_amount > 0),
    procurement           boolean NOT NULL DEFAULT false,
    ledger_transaction_id uuid NOT NULL REFERENCES ledger_transactions(id),
    approved_by           uuid NOT NULL REFERENCES members(id),
    created_at            timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX asset_acquisitions_org_idx ON asset_acquisitions (organization_id, created_at DESC);

CREATE TABLE inventory_movements (
    id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id     uuid NOT NULL REFERENCES organizations(id),
    asset_id            uuid NOT NULL REFERENCES assets(id),
    from_owner_member_id uuid REFERENCES members(id),
    to_owner_member_id   uuid REFERENCES members(id),
    movement_type       text NOT NULL CHECK (movement_type IN (
                            'ACQUISITION', 'ALLOCATION', 'AUCTION_SALE', 'DISPOSAL', 'RETURN')),
    notes               text NOT NULL DEFAULT '',
    created_at          timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE markets (
    id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id     uuid NOT NULL REFERENCES organizations(id),
    code                text NOT NULL,
    title               text NOT NULL,
    category            text NOT NULL,
    unit                text NOT NULL DEFAULT 'unit',
    reference_usd_cents bigint NOT NULL DEFAULT 0 CHECK (reference_usd_cents >= 0),
    active              boolean NOT NULL DEFAULT true,
    created_at          timestamptz NOT NULL DEFAULT now(),
    UNIQUE (organization_id, code)
);

CREATE TABLE market_holdings (
    organization_id uuid NOT NULL REFERENCES organizations(id),
    market_id       uuid NOT NULL REFERENCES markets(id),
    member_id       uuid NOT NULL REFERENCES members(id),
    quantity        bigint NOT NULL DEFAULT 0 CHECK (quantity >= 0),
    PRIMARY KEY (market_id, member_id)
);

CREATE TABLE orders (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    market_id       uuid NOT NULL REFERENCES markets(id),
    member_id       uuid NOT NULL REFERENCES members(id),
    wallet_id       uuid NOT NULL REFERENCES wallets(id),
    side            text NOT NULL CHECK (side IN ('BUY', 'SELL')),
    price           bigint NOT NULL CHECK (price > 0),
    quantity        bigint NOT NULL CHECK (quantity > 0),
    remaining       bigint NOT NULL CHECK (remaining >= 0),
    escrow_remaining bigint NOT NULL DEFAULT 0 CHECK (escrow_remaining >= 0),
    status          text NOT NULL DEFAULT 'OPEN'
                    CHECK (status IN ('OPEN', 'PARTIAL', 'FILLED', 'CANCELLED')),
    created_at      timestamptz NOT NULL DEFAULT now(),
    updated_at      timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX orders_book_idx
    ON orders (market_id, side, status, price, created_at)
    WHERE status IN ('OPEN', 'PARTIAL');
CREATE INDEX orders_member_idx ON orders (organization_id, member_id, created_at DESC);

CREATE TABLE trades (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    market_id       uuid NOT NULL REFERENCES markets(id),
    buy_order_id    uuid NOT NULL REFERENCES orders(id),
    sell_order_id   uuid NOT NULL REFERENCES orders(id),
    buyer_id        uuid NOT NULL REFERENCES members(id),
    seller_id       uuid NOT NULL REFERENCES members(id),
    price           bigint NOT NULL CHECK (price > 0),
    quantity        bigint NOT NULL CHECK (quantity > 0),
    created_at      timestamptz NOT NULL DEFAULT now(),
    CHECK (buyer_id <> seller_id)
);
CREATE INDEX trades_market_idx ON trades (market_id, created_at DESC);

CREATE TABLE escrows (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    kind            text NOT NULL CHECK (kind IN ('AUCTION', 'TRADE', 'DISPUTE')),
    buyer_id        uuid NOT NULL REFERENCES members(id),
    seller_id       uuid REFERENCES members(id),
    amount          bigint NOT NULL CHECK (amount > 0),
    status          text NOT NULL DEFAULT 'HELD'
                    CHECK (status IN ('HELD', 'RELEASED', 'REFUNDED')),
    reference_type  text NOT NULL,
    reference_id    uuid NOT NULL,
    created_at      timestamptz NOT NULL DEFAULT now(),
    settled_at      timestamptz
);
CREATE INDEX escrows_org_status_idx ON escrows (organization_id, status);

CREATE TABLE auctions (
    id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id     uuid NOT NULL REFERENCES organizations(id),
    asset_id            uuid NOT NULL REFERENCES assets(id),
    seller_member_id    uuid REFERENCES members(id),
    reserve_price       bigint NOT NULL CHECK (reserve_price > 0),
    min_increment       bigint NOT NULL DEFAULT 1 CHECK (min_increment > 0),
    starts_at           timestamptz NOT NULL DEFAULT now(),
    ends_at             timestamptz NOT NULL,
    status              text NOT NULL DEFAULT 'OPEN'
                        CHECK (status IN ('OPEN', 'CLOSED', 'PENDING_RECEIPT', 'COMPLETED',
                                          'FAILED', 'CANCELLED')),
    winner_member_id    uuid REFERENCES members(id),
    winning_bid         bigint,
    winning_escrow_id   uuid REFERENCES escrows(id),
    created_by          uuid NOT NULL REFERENCES members(id),
    created_at          timestamptz NOT NULL DEFAULT now(),
    CHECK (ends_at > starts_at)
);
CREATE INDEX auctions_org_status_idx ON auctions (organization_id, status, ends_at);

CREATE TABLE auction_bids (
    id          uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    auction_id  uuid NOT NULL REFERENCES auctions(id),
    bidder_id   uuid NOT NULL REFERENCES members(id),
    amount      bigint NOT NULL CHECK (amount > 0),
    status      text NOT NULL DEFAULT 'ACTIVE'
                CHECK (status IN ('ACTIVE', 'OUTBID', 'WINNING', 'REFUNDED')),
    escrow_id   uuid NOT NULL REFERENCES escrows(id),
    created_at  timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX auction_bids_auction_idx ON auction_bids (auction_id, amount DESC);
CREATE UNIQUE INDEX auction_bids_one_active_idx
    ON auction_bids (auction_id, status) WHERE status IN ('ACTIVE', 'WINNING');

CREATE TABLE index_baskets (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    version         integer NOT NULL,
    name            text NOT NULL,
    effective_from  timestamptz NOT NULL DEFAULT now(),
    active          boolean NOT NULL DEFAULT true,
    created_by      uuid NOT NULL REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now(),
    UNIQUE (organization_id, version)
);

CREATE TABLE index_basket_items (
    id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    basket_id           uuid NOT NULL REFERENCES index_baskets(id),
    market_id           uuid NOT NULL REFERENCES markets(id),
    weight_bps          integer NOT NULL CHECK (weight_bps > 0),
    reference_usd_cents bigint NOT NULL CHECK (reference_usd_cents >= 0),
    UNIQUE (basket_id, market_id)
);

CREATE TABLE index_observations (
    id               uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id  uuid NOT NULL REFERENCES organizations(id),
    basket_id        uuid NOT NULL REFERENCES index_baskets(id),
    trade_id         uuid NOT NULL REFERENCES trades(id),
    usd_value_cents  bigint NOT NULL CHECK (usd_value_cents > 0),
    dc_price_minor   bigint NOT NULL CHECK (dc_price_minor > 0),
    ratio            numeric(24, 8) NOT NULL CHECK (ratio > 0),
    weight_bps       integer NOT NULL CHECK (weight_bps > 0),
    included         boolean NOT NULL DEFAULT true,
    exclusion_reason text NOT NULL DEFAULT '',
    observed_at      timestamptz NOT NULL,
    created_at       timestamptz NOT NULL DEFAULT now(),
    UNIQUE (basket_id, trade_id)
);

CREATE TABLE index_snapshots (
    id                    uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id       uuid NOT NULL REFERENCES organizations(id),
    basket_id             uuid NOT NULL REFERENCES index_baskets(id),
    computed_at           timestamptz NOT NULL DEFAULT now(),
    observation_count     integer NOT NULL,
    category_count        integer NOT NULL,
    member_count          integer NOT NULL,
    stale                 boolean NOT NULL,
    dcpi_usd_cents_per_dc numeric(24, 8),
    fisher_index_bps      integer,
    vwap_minor            numeric(24, 4),
    twap_minor            numeric(24, 4),
    details               jsonb NOT NULL DEFAULT '{}'::jsonb
);
CREATE INDEX index_snapshots_org_idx ON index_snapshots (organization_id, computed_at DESC);

CREATE TABLE audit_events (
    id              bigserial PRIMARY KEY,
    organization_id uuid NOT NULL REFERENCES organizations(id),
    seq             bigint NOT NULL,
    actor_member_id uuid REFERENCES members(id),
    event_type      text NOT NULL,
    reference_type  text NOT NULL DEFAULT '',
    reference_id    uuid,
    payload         jsonb NOT NULL DEFAULT '{}'::jsonb,
    payload_text    text NOT NULL DEFAULT '{}',
    occurred_at_text text NOT NULL DEFAULT '',
    prev_hash       char(64) NOT NULL,
    hash            char(64) NOT NULL,
    created_at      timestamptz NOT NULL DEFAULT now(),
    UNIQUE (organization_id, seq)
);
CREATE INDEX audit_events_org_time_idx ON audit_events (organization_id, created_at DESC);
CREATE TRIGGER audit_events_immutable
    BEFORE UPDATE OR DELETE ON audit_events
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();

CREATE TABLE audit_heads (
    organization_id uuid PRIMARY KEY REFERENCES organizations(id),
    last_seq        bigint NOT NULL DEFAULT 0,
    last_hash       char(64) NOT NULL,
    updated_at      timestamptz NOT NULL DEFAULT now()
);

CREATE TABLE idempotency_keys (
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL REFERENCES members(id),
    scope           text NOT NULL,
    key             text NOT NULL,
    resource_id     uuid,
    created_at      timestamptz NOT NULL DEFAULT now(),
    PRIMARY KEY (organization_id, member_id, scope, key)
);

CREATE TABLE outbox_events (
    id              bigserial PRIMARY KEY,
    organization_id uuid NOT NULL REFERENCES organizations(id),
    topic           text NOT NULL,
    payload         jsonb NOT NULL DEFAULT '{}'::jsonb,
    created_at      timestamptz NOT NULL DEFAULT now(),
    processed_at    timestamptz
);

CREATE TABLE disclosures (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    version         integer NOT NULL,
    title           text NOT NULL,
    body            text NOT NULL,
    effective_at    timestamptz NOT NULL DEFAULT now(),
    created_by      uuid NOT NULL REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now(),
    UNIQUE (organization_id, version)
);

CREATE TABLE complaints (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL REFERENCES members(id),
    subject         text NOT NULL,
    body            text NOT NULL,
    status          text NOT NULL DEFAULT 'OPEN'
                    CHECK (status IN ('OPEN', 'RESOLVED')),
    resolution      text NOT NULL DEFAULT '',
    resolved_by     uuid REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now(),
    resolved_at     timestamptz
);

CREATE TABLE dispute_cases (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    escrow_id       uuid NOT NULL REFERENCES escrows(id),
    opened_by       uuid NOT NULL REFERENCES members(id),
    reason          text NOT NULL,
    status          text NOT NULL DEFAULT 'OPEN'
                    CHECK (status IN ('OPEN', 'RESOLVED_BUYER', 'RESOLVED_SELLER')),
    resolution      text NOT NULL DEFAULT '',
    resolved_by     uuid REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now(),
    resolved_at     timestamptz
);

CREATE TABLE IF NOT EXISTS schema_migrations (
    version    text PRIMARY KEY,
    applied_at timestamptz NOT NULL DEFAULT now()
);
