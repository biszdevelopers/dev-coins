-- External production and carrier references for print fulfillment.

ALTER TABLE print_orders
    ADD COLUMN IF NOT EXISTS carrier text NOT NULL DEFAULT '';
ALTER TABLE print_orders
    ADD COLUMN IF NOT EXISTS tracking_number text NOT NULL DEFAULT '';
ALTER TABLE print_orders
    ADD COLUMN IF NOT EXISTS external_order_reference text NOT NULL DEFAULT '';
ALTER TABLE print_orders
    ADD COLUMN IF NOT EXISTS shipped_at timestamptz;
CREATE INDEX print_orders_batch_export_idx
    ON print_orders (organization_id, batch_code, status)
    WHERE batch_code <> '';
