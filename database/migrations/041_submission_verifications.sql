-- Structured bounty software-verification records.

CREATE TABLE submission_verifications (
    id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id     uuid NOT NULL REFERENCES organizations(id),
    submission_id       uuid NOT NULL UNIQUE REFERENCES submissions(id),
    manual_test_record  text NOT NULL DEFAULT '',
    acceptance_checklist text NOT NULL DEFAULT '',
    report_evidence_id  uuid REFERENCES evidence_items(id),
    source_inspection   text NOT NULL DEFAULT '',
    benchmark_evidence  text NOT NULL DEFAULT '',
    reproducibility_record text NOT NULL DEFAULT '',
    isolated_execution  text NOT NULL DEFAULT '',
    recorded_by         uuid NOT NULL REFERENCES members(id),
    created_at          timestamptz NOT NULL DEFAULT now(),
    updated_at          timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX submission_verifications_org_idx
    ON submission_verifications (organization_id, updated_at DESC);
