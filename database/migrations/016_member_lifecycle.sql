-- Single-use membership invitations and account recovery codes.
-- Tokens are stored as SHA-256 hashes; the plaintext is returned once.

CREATE TABLE member_invitations (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    token_hash      text NOT NULL UNIQUE,
    roles           jsonb NOT NULL DEFAULT '["MEMBER"]'::jsonb,
    expires_at      timestamptz NOT NULL,
    created_by      uuid NOT NULL REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now(),
    used_at         timestamptz,
    used_member_id  uuid REFERENCES members(id),
    revoked_at      timestamptz,
    CHECK (expires_at > created_at)
);

CREATE INDEX member_invitations_organization_idx
    ON member_invitations (organization_id, created_at DESC);

CREATE TABLE account_recovery_tokens (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL REFERENCES members(id),
    token_hash      text NOT NULL UNIQUE,
    reset_mfa       boolean NOT NULL DEFAULT true,
    expires_at      timestamptz NOT NULL,
    created_by      uuid NOT NULL REFERENCES members(id),
    created_at      timestamptz NOT NULL DEFAULT now(),
    used_at         timestamptz,
    CHECK (expires_at > created_at)
);

CREATE INDEX account_recovery_tokens_member_idx
    ON account_recovery_tokens (organization_id, member_id, created_at DESC);
