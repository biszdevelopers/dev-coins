-- Bounty demonstration and defence records, questions, responses, and scores.

CREATE TABLE bounty_defences (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    bounty_id       uuid NOT NULL REFERENCES bounties(id),
    submission_id   uuid NOT NULL REFERENCES submissions(id),
    member_id       uuid NOT NULL,
    requested_by    uuid NOT NULL REFERENCES members(id),
    mode            text NOT NULL DEFAULT 'IN_PERSON' CHECK (mode IN (
                        'IN_PERSON','REMOTE','ASYNCHRONOUS')),
    scheduled_at    timestamptz,
    status          text NOT NULL DEFAULT 'SCHEDULED' CHECK (status IN (
                        'SCHEDULED','COMPLETED','DECLINED','CANCELLED')),
    notes           text NOT NULL DEFAULT '',
    understanding_score integer CHECK (understanding_score BETWEEN 0 AND 100),
    outcome_note    text NOT NULL DEFAULT '',
    created_at      timestamptz NOT NULL DEFAULT now(),
    completed_at    timestamptz,
    UNIQUE (submission_id),
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX bounty_defences_member_idx
    ON bounty_defences (organization_id, member_id, created_at DESC);
CREATE INDEX bounty_defences_status_idx
    ON bounty_defences (organization_id, status, scheduled_at);

CREATE TABLE defence_questions (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    defence_id      uuid NOT NULL REFERENCES bounty_defences(id),
    asked_by        uuid NOT NULL REFERENCES members(id),
    question        text NOT NULL,
    created_at      timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX defence_questions_defence_idx
    ON defence_questions (defence_id, created_at);

CREATE TABLE defence_responses (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    question_id     uuid NOT NULL REFERENCES defence_questions(id),
    member_id       uuid NOT NULL,
    response        text NOT NULL,
    created_at      timestamptz NOT NULL DEFAULT now(),
    UNIQUE (question_id),
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
