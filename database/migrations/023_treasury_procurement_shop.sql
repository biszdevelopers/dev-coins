-- Treasury procurement, member demand, and the physical-goods shop.

CREATE TABLE procurement_categories (
    code             text PRIMARY KEY,
    name             text NOT NULL,
    budget_usd_cents bigint NOT NULL CHECK (budget_usd_cents >= 0)
);

INSERT INTO procurement_categories (code, name, budget_usd_cents) VALUES
    ('EQUIPMENT', 'Equipment and electronics', 15000),
    ('BOOKS', 'Books and learning materials', 7500),
    ('STATIONERY', 'Everyday stationery', 7500),
    ('REQUESTED', 'Member-requested goods', 7500),
    ('COLLECTIBLES', 'Future physical collectibles', 2500),
    ('CONTINGENCY', 'Contingencies and replenishment', 10000);

CREATE TABLE procurement_suppliers (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    name            text NOT NULL,
    contact         text NOT NULL DEFAULT '',
    notes           text NOT NULL DEFAULT '',
    active          boolean NOT NULL DEFAULT true,
    created_by      uuid NOT NULL REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now()
);
CREATE UNIQUE INDEX procurement_suppliers_name_idx
    ON procurement_suppliers (organization_id, lower(name));

CREATE TABLE procurement_proposals (
    id                        uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id           uuid NOT NULL REFERENCES organizations(id),
    category_code             text NOT NULL REFERENCES procurement_categories(code),
    supplier_id               uuid REFERENCES procurement_suppliers(id),
    title                     text NOT NULL,
    description               text NOT NULL DEFAULT '',
    quantity                  integer NOT NULL CHECK (quantity > 0),
    estimated_cost_usd_cents  bigint NOT NULL CHECK (estimated_cost_usd_cents > 0),
    actual_cost_usd_cents     bigint CHECK (actual_cost_usd_cents >= 0),
    status                    text NOT NULL DEFAULT 'SUBMITTED' CHECK (status IN (
                                  'SUBMITTED','APPROVED','ORDERED','RECEIVED',
                                  'CANCELLED')),
    requested_by              uuid NOT NULL REFERENCES members(id),
    approved_by               uuid REFERENCES members(id),
    receipt_reference         text NOT NULL DEFAULT '',
    cancel_reason             text NOT NULL DEFAULT '',
    created_at                timestamptz NOT NULL DEFAULT now(),
    decided_at                timestamptz,
    ordered_at                timestamptz,
    received_at               timestamptz,
    FOREIGN KEY (requested_by, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX procurement_proposals_org_idx
    ON procurement_proposals (organization_id, status, created_at DESC);

CREATE TABLE procurement_requests (
    id                        uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id           uuid NOT NULL REFERENCES organizations(id),
    member_id                 uuid NOT NULL,
    title                     text NOT NULL,
    description               text NOT NULL DEFAULT '',
    estimated_cost_usd_cents  bigint NOT NULL DEFAULT 0 CHECK (estimated_cost_usd_cents >= 0),
    status                    text NOT NULL DEFAULT 'OPEN' CHECK (status IN (
                                  'OPEN','ACCEPTED','DECLINED','PURCHASED')),
    decision_note             text NOT NULL DEFAULT '',
    decided_by                uuid REFERENCES members(id),
    created_at                timestamptz NOT NULL DEFAULT now(),
    decided_at                timestamptz,
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX procurement_requests_org_idx
    ON procurement_requests (organization_id, status, created_at DESC);

CREATE TABLE treasury_shop_items (
    id                uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id   uuid NOT NULL REFERENCES organizations(id),
    asset_id          uuid NOT NULL REFERENCES assets(id),
    title             text NOT NULL,
    description       text NOT NULL DEFAULT '',
    condition         text NOT NULL DEFAULT '',
    image_reference   text NOT NULL DEFAULT '',
    price_minor       bigint NOT NULL CHECK (price_minor > 0),
    quantity_available integer NOT NULL CHECK (quantity_available > 0),
    quantity_reserved integer NOT NULL DEFAULT 0 CHECK (quantity_reserved >= 0),
    status            text NOT NULL DEFAULT 'ACTIVE' CHECK (status IN (
                          'ACTIVE','WITHDRAWN')),
    created_by        uuid NOT NULL REFERENCES members(id),
    created_at        timestamptz NOT NULL DEFAULT now(),
    CHECK (quantity_reserved <= quantity_available)
);
CREATE INDEX treasury_shop_items_org_idx
    ON treasury_shop_items (organization_id, status, created_at DESC);
CREATE UNIQUE INDEX treasury_shop_items_asset_active_idx
    ON treasury_shop_items (asset_id) WHERE status = 'ACTIVE';

CREATE TABLE treasury_shop_orders (
    id                    uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id       uuid NOT NULL REFERENCES organizations(id),
    item_id               uuid NOT NULL REFERENCES treasury_shop_items(id),
    buyer_member_id       uuid NOT NULL,
    quantity              integer NOT NULL CHECK (quantity > 0),
    unit_price_minor      bigint NOT NULL CHECK (unit_price_minor > 0),
    total_minor           bigint NOT NULL CHECK (total_minor > 0),
    status                text NOT NULL DEFAULT 'RESERVED' CHECK (status IN (
                              'RESERVED','DELIVERED','CANCELLED','DISPUTED')),
    delivery_note         text NOT NULL DEFAULT '',
    dispute_reason        text NOT NULL DEFAULT '',
    resolution_note       text NOT NULL DEFAULT '',
    ledger_transaction_id uuid REFERENCES ledger_transactions(id),
    refund_transaction_id uuid REFERENCES ledger_transactions(id),
    created_at            timestamptz NOT NULL DEFAULT now(),
    delivered_at          timestamptz,
    resolved_at           timestamptz,
    FOREIGN KEY (buyer_member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX treasury_shop_orders_buyer_idx
    ON treasury_shop_orders (organization_id, buyer_member_id, created_at DESC);
CREATE INDEX treasury_shop_orders_status_idx
    ON treasury_shop_orders (organization_id, status, created_at);
