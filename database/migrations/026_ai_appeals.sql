-- AI subsidy appeals and optional monetary corrections.

CREATE TABLE ai_claim_appeals (
    id                    uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id       uuid NOT NULL REFERENCES organizations(id),
    claim_id              uuid NOT NULL REFERENCES ai_claims(id),
    member_id             uuid NOT NULL,
    reason                text NOT NULL,
    evidence              text NOT NULL DEFAULT '',
    status                text NOT NULL DEFAULT 'OPEN' CHECK (status IN (
                              'OPEN','UPHELD','OVERTURNED','DISMISSED')),
    reviewer_member_id    uuid REFERENCES members(id),
    decision_note         text NOT NULL DEFAULT '',
    adjustment_minor      bigint NOT NULL DEFAULT 0,
    adjustment_transaction_id uuid REFERENCES ledger_transactions(id),
    created_at            timestamptz NOT NULL DEFAULT now(),
    decided_at            timestamptz,
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX ai_claim_appeals_claim_idx
    ON ai_claim_appeals (organization_id, claim_id, created_at DESC);
CREATE INDEX ai_claim_appeals_status_idx
    ON ai_claim_appeals (organization_id, status, created_at);
CREATE UNIQUE INDEX ai_claim_appeals_open_once_idx
    ON ai_claim_appeals (organization_id, claim_id, member_id)
    WHERE status = 'OPEN';
