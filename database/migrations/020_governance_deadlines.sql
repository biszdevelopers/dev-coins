-- Proposal voting windows, notice periods, and future effective dates.

ALTER TABLE monetary_proposals
    ADD COLUMN IF NOT EXISTS voting_starts_at timestamptz NOT NULL DEFAULT now();
ALTER TABLE monetary_proposals
    ADD COLUMN IF NOT EXISTS voting_ends_at timestamptz NOT NULL DEFAULT now() + interval '7 days';
ALTER TABLE monetary_proposals
    ADD COLUMN IF NOT EXISTS effective_at timestamptz NOT NULL DEFAULT now();
ALTER TABLE monetary_proposals
    ADD COLUMN IF NOT EXISTS decision_note text NOT NULL DEFAULT '';
ALTER TABLE monetary_proposals
    ADD COLUMN IF NOT EXISTS last_execution_attempt_at timestamptz;

ALTER TABLE monetary_proposals
    DROP CONSTRAINT IF EXISTS monetary_proposals_status_check;
ALTER TABLE monetary_proposals
    ADD CONSTRAINT monetary_proposals_status_check
    CHECK (status IN ('OPEN', 'SCHEDULED', 'APPROVED', 'REJECTED',
                      'EXECUTED', 'CANCELLED'));

ALTER TABLE monetary_proposals
    DROP CONSTRAINT IF EXISTS monetary_proposals_voting_window;
ALTER TABLE monetary_proposals
    ADD CONSTRAINT monetary_proposals_voting_window
    CHECK (voting_starts_at <= voting_ends_at);
ALTER TABLE monetary_proposals
    DROP CONSTRAINT IF EXISTS monetary_proposals_effective_window;
ALTER TABLE monetary_proposals
    ADD CONSTRAINT monetary_proposals_effective_window
    CHECK (effective_at >= voting_starts_at);

CREATE INDEX IF NOT EXISTS monetary_proposals_due_idx
    ON monetary_proposals (voting_ends_at)
    WHERE status = 'OPEN';
CREATE INDEX IF NOT EXISTS monetary_proposals_scheduled_idx
    ON monetary_proposals (effective_at)
    WHERE status = 'SCHEDULED';
