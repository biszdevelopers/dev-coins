-- Organization, project, and individual deadline suspensions and extensions.

CREATE TABLE deadline_suspensions (
    id                 uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id    uuid NOT NULL REFERENCES organizations(id),
    scope              text NOT NULL CHECK (scope IN (
                           'ORGANIZATION','BOUNTY','MILESTONE','INDIVIDUAL')),
    member_id          uuid,
    reference_type     text NOT NULL DEFAULT '',
    reference_id       uuid,
    original_deadline  timestamptz NOT NULL,
    revised_deadline   timestamptz NOT NULL,
    reason             text NOT NULL,
    authorized_by      uuid NOT NULL REFERENCES members(id),
    announced_at       timestamptz NOT NULL DEFAULT now(),
    created_at         timestamptz NOT NULL DEFAULT now(),
    CHECK (revised_deadline > original_deadline),
    CHECK ((scope = 'INDIVIDUAL') = (member_id IS NOT NULL)),
    CHECK ((scope IN ('BOUNTY','MILESTONE')) = (reference_id IS NOT NULL)),
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id)
);
CREATE INDEX deadline_suspensions_org_idx
    ON deadline_suspensions (organization_id, created_at DESC);
CREATE INDEX deadline_suspensions_reference_idx
    ON deadline_suspensions (reference_type, reference_id);
