-- Educational and technical service listings with escrowed DC settlement.

ALTER TABLE escrows DROP CONSTRAINT IF EXISTS escrows_kind_check;
ALTER TABLE escrows ADD CONSTRAINT escrows_kind_check CHECK (kind IN (
    'AUCTION', 'TRADE', 'DISPUTE', 'SERVICE'));

CREATE TABLE service_listings (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    provider_member_id uuid NOT NULL,
    title           text NOT NULL,
    scope           text NOT NULL,
    deliverable     text NOT NULL,
    completion_conditions text NOT NULL,
    price_minor     bigint NOT NULL CHECK (price_minor > 0),
    policy_attested boolean NOT NULL DEFAULT false,
    status          text NOT NULL DEFAULT 'OPEN' CHECK (status IN (
                        'OPEN', 'ACCEPTED', 'COMPLETED', 'CANCELLED', 'DISPUTED')),
    created_at      timestamptz NOT NULL DEFAULT now(),
    FOREIGN KEY (provider_member_id, organization_id)
        REFERENCES members (id, organization_id)
);
CREATE INDEX service_listings_open_idx
    ON service_listings (organization_id, status, price_minor, created_at);
CREATE INDEX service_listings_provider_idx
    ON service_listings (organization_id, provider_member_id, created_at DESC);

CREATE TABLE service_orders (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    listing_id      uuid NOT NULL REFERENCES service_listings(id),
    buyer_member_id uuid NOT NULL,
    provider_member_id uuid NOT NULL,
    amount_minor    bigint NOT NULL CHECK (amount_minor > 0),
    status          text NOT NULL DEFAULT 'HELD' CHECK (status IN (
                        'HELD', 'DELIVERED', 'COMPLETED', 'REFUNDED', 'DISPUTED')),
    escrow_id       uuid REFERENCES escrows(id),
    ledger_transaction_id uuid REFERENCES ledger_transactions(id),
    completion_note text NOT NULL DEFAULT '',
    dispute_reason  text NOT NULL DEFAULT '',
    resolution_note text NOT NULL DEFAULT '',
    created_at      timestamptz NOT NULL DEFAULT now(),
    delivered_at    timestamptz,
    completed_at    timestamptz,
    resolved_at     timestamptz,
    FOREIGN KEY (buyer_member_id, organization_id) REFERENCES members (id, organization_id),
    FOREIGN KEY (provider_member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX service_orders_buyer_idx
    ON service_orders (organization_id, buyer_member_id, created_at DESC);
CREATE INDEX service_orders_provider_idx
    ON service_orders (organization_id, provider_member_id, created_at DESC);
CREATE UNIQUE INDEX service_orders_active_listing_idx
    ON service_orders (listing_id)
    WHERE status IN ('HELD', 'DELIVERED', 'DISPUTED');
