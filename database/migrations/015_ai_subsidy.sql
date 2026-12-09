-- AI model pricing registry, usage claims, review, and subsidy settlement.

ALTER TABLE xp_events DROP CONSTRAINT IF EXISTS xp_events_kind_check;
ALTER TABLE xp_events ADD CONSTRAINT xp_events_kind_check CHECK (kind IN (
    'GENESIS', 'BOUNTY_REWARD', 'EDUCATIONAL', 'GAMEPLAY',
    'SCRATCH', 'CONVERSION', 'MARKET_SALE',
    'COLLECTION_REWARD', 'REFUND', 'CORRECTION',
    'EXPENDITURE', 'CRAFT', 'CUSTOMIZATION',
    'DIRECT_PURCHASE', 'PULL', 'AI_SUBSIDY'));
CREATE UNIQUE INDEX IF NOT EXISTS xp_events_ai_subsidy_once_idx
    ON xp_events (organization_id, reference_type, reference_id)
    WHERE kind = 'AI_SUBSIDY' AND reference_id IS NOT NULL;

CREATE TABLE ai_models (
    id                         uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    provider                   text NOT NULL,
    model_name                 text NOT NULL,
    model_version              text NOT NULL DEFAULT '',
    billing_period             text NOT NULL DEFAULT 'PAY_AS_YOU_GO',
    input_price_micro_per_mtok bigint NOT NULL DEFAULT 0
                               CHECK (input_price_micro_per_mtok >= 0),
    output_price_micro_per_mtok bigint NOT NULL DEFAULT 0
                               CHECK (output_price_micro_per_mtok >= 0),
    cached_input_price_micro_per_mtok bigint NOT NULL DEFAULT 0
                               CHECK (cached_input_price_micro_per_mtok >= 0),
    reasoning_price_micro_per_unit bigint NOT NULL DEFAULT 0
                               CHECK (reasoning_price_micro_per_unit >= 0),
    tool_price_micro_per_unit  bigint NOT NULL DEFAULT 0
                               CHECK (tool_price_micro_per_unit >= 0),
    discount_bps               integer NOT NULL DEFAULT 0
                               CHECK (discount_bps BETWEEN 0 AND 10000),
    credit_micro               bigint NOT NULL DEFAULT 0
                               CHECK (credit_micro >= 0),
    official_reference         text NOT NULL DEFAULT '',
    effective_from             timestamptz NOT NULL DEFAULT now(),
    effective_to               timestamptz,
    active                     boolean NOT NULL DEFAULT true,
    notes                      text NOT NULL DEFAULT '',
    created_by                 uuid REFERENCES members(id),
    created_at                 timestamptz NOT NULL DEFAULT now(),
    CHECK (effective_to IS NULL OR effective_to > effective_from)
);
CREATE UNIQUE INDEX ai_models_identity_idx
    ON ai_models (provider, model_name, model_version, effective_from);

CREATE TABLE ai_claims (
    id                        uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id           uuid NOT NULL REFERENCES organizations(id),
    member_id                 uuid NOT NULL,
    bounty_id                 uuid NOT NULL REFERENCES bounties(id),
    submission_id             uuid NOT NULL REFERENCES submissions(id),
    review_id                 uuid REFERENCES reviews(id),
    model_id                  uuid NOT NULL REFERENCES ai_models(id),
    comparator_model_id       uuid REFERENCES ai_models(id),
    period_start              date NOT NULL,
    period_end                date NOT NULL,
    input_tokens              bigint NOT NULL DEFAULT 0 CHECK (input_tokens >= 0),
    output_tokens             bigint NOT NULL DEFAULT 0 CHECK (output_tokens >= 0),
    cached_input_tokens       bigint NOT NULL DEFAULT 0 CHECK (cached_input_tokens >= 0),
    reasoning_units           bigint NOT NULL DEFAULT 0 CHECK (reasoning_units >= 0),
    tool_units                bigint NOT NULL DEFAULT 0 CHECK (tool_units >= 0),
    tool_cost_micro           bigint NOT NULL DEFAULT 0 CHECK (tool_cost_micro >= 0),
    discount_micro            bigint NOT NULL DEFAULT 0 CHECK (discount_micro >= 0),
    evidence                  text NOT NULL DEFAULT '',
    explanation               text NOT NULL DEFAULT '',
    functionality             integer NOT NULL DEFAULT 0 CHECK (functionality BETWEEN 0 AND 35),
    quality                   integer NOT NULL DEFAULT 0 CHECK (quality BETWEEN 0 AND 25),
    understanding             integer NOT NULL DEFAULT 0 CHECK (understanding BETWEEN 0 AND 25),
    quality_score             numeric(12, 8) NOT NULL DEFAULT 0,
    actual_cost_micro         bigint NOT NULL DEFAULT 0 CHECK (actual_cost_micro >= 0),
    comparator_cost_micro     bigint NOT NULL DEFAULT 0 CHECK (comparator_cost_micro >= 0),
    recognized_cost_micro     bigint NOT NULL DEFAULT 0 CHECK (recognized_cost_micro >= 0),
    reference_usd_micro_per_dc bigint NOT NULL CHECK (reference_usd_micro_per_dc > 0),
    base_reward_minor         bigint NOT NULL CHECK (base_reward_minor > 0),
    subsidy_ceiling_minor     bigint NOT NULL DEFAULT 0 CHECK (subsidy_ceiling_minor >= 0),
    subsidy_minor             bigint NOT NULL DEFAULT 0 CHECK (subsidy_minor >= 0),
    status                    text NOT NULL DEFAULT 'SUBMITTED'
                              CHECK (status IN ('SUBMITTED', 'UNDER_REVIEW',
                                                'APPROVED', 'SETTLED',
                                                'REJECTED', 'CANCELLED')),
    envelope_id               uuid REFERENCES monetary_proposals(id),
    reviewer_member_id        uuid REFERENCES members(id),
    decision_note             text NOT NULL DEFAULT '',
    ledger_transaction_id     uuid REFERENCES ledger_transactions(id),
    xp_event_id               bigint REFERENCES xp_events(id),
    created_at                timestamptz NOT NULL DEFAULT now(),
    decided_at                timestamptz,
    CHECK (period_end >= period_start),
    CHECK (member_id <> reviewer_member_id OR reviewer_member_id IS NULL),
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX ai_claims_member_idx
    ON ai_claims (organization_id, member_id, created_at DESC);
CREATE INDEX ai_claims_status_idx
    ON ai_claims (organization_id, status, created_at);
CREATE UNIQUE INDEX ai_claims_usage_once_idx
    ON ai_claims (organization_id, submission_id, model_id, period_start, period_end)
    WHERE status IN ('SUBMITTED', 'UNDER_REVIEW', 'APPROVED', 'SETTLED');
