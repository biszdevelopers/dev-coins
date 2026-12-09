-- Physical print editions, production batches, delivery, reprints, and refunds.

CREATE TABLE print_editions (
    id                     uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id        uuid NOT NULL REFERENCES organizations(id),
    card_definition_id     uuid NOT NULL REFERENCES card_definitions(id),
    code                   text NOT NULL,
    name                   text NOT NULL,
    status                 text NOT NULL DEFAULT 'DRAFT' CHECK (status IN (
                               'DRAFT','ACTIVE','PAUSED','RETIRED')),
    price_minor            bigint NOT NULL CHECK (price_minor > 0),
    quantity_limit         integer NOT NULL DEFAULT 20 CHECK (quantity_limit > 0),
    design                 jsonb NOT NULL DEFAULT '{}'::jsonb,
    authorization_reference text NOT NULL DEFAULT '',
    created_by             uuid NOT NULL REFERENCES members(id),
    created_at             timestamptz NOT NULL DEFAULT now(),
    UNIQUE (organization_id, code)
);
CREATE INDEX print_editions_org_idx
    ON print_editions (organization_id, status, created_at DESC);

CREATE TABLE print_orders (
    id                    uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id       uuid NOT NULL REFERENCES organizations(id),
    edition_id            uuid NOT NULL REFERENCES print_editions(id),
    member_id             uuid NOT NULL,
    quantity              integer NOT NULL CHECK (quantity > 0),
    unit_price_minor      bigint NOT NULL CHECK (unit_price_minor > 0),
    total_minor           bigint NOT NULL CHECK (total_minor > 0),
    status                text NOT NULL DEFAULT 'SUBMITTED' CHECK (status IN (
                              'SUBMITTED','APPROVED','IN_PRODUCTION','READY',
                              'DELIVERED','REPRINT_REQUESTED','REFUNDED','CANCELLED')),
    delivery_address      text NOT NULL DEFAULT '',
    batch_code            text NOT NULL DEFAULT '',
    defect_note           text NOT NULL DEFAULT '',
    resolution_note       text NOT NULL DEFAULT '',
    approved_by           uuid REFERENCES members(id),
    ledger_transaction_id uuid REFERENCES ledger_transactions(id),
    refund_transaction_id uuid REFERENCES ledger_transactions(id),
    created_at            timestamptz NOT NULL DEFAULT now(),
    approved_at           timestamptz,
    produced_at           timestamptz,
    ready_at              timestamptz,
    delivered_at          timestamptz,
    resolved_at           timestamptz,
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX print_orders_member_idx
    ON print_orders (organization_id, member_id, created_at DESC);
CREATE INDEX print_orders_status_idx
    ON print_orders (organization_id, status, created_at);
