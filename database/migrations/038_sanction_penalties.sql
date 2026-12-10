-- Ordinary sanction penalties and appeal refunds.

ALTER TABLE member_sanctions
    ADD COLUMN IF NOT EXISTS penalty_minor bigint NOT NULL DEFAULT 0
        CHECK (penalty_minor >= 0);
ALTER TABLE member_sanctions
    ADD COLUMN IF NOT EXISTS penalty_ledger_transaction_id uuid
        REFERENCES ledger_transactions(id);
ALTER TABLE member_sanctions
    ADD COLUMN IF NOT EXISTS penalty_refund_transaction_id uuid
        REFERENCES ledger_transactions(id);
