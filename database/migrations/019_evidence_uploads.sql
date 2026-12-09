-- Chunked evidence uploads, content-addressed metadata, and review states.

CREATE TABLE evidence_uploads (
    id              uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id uuid NOT NULL REFERENCES organizations(id),
    member_id       uuid NOT NULL,
    filename        text NOT NULL,
    content_type    text NOT NULL,
    category        text NOT NULL CHECK (category IN (
                        'SOURCE_CODE','REPOSITORY','EXECUTABLE','DOCUMENT',
                        'IMAGE','VIDEO','AUDIO','DATA','TESTING','AI_EVIDENCE',
                        'CREATIVE','EXTERNAL','OTHER')),
    visibility      text NOT NULL DEFAULT 'PRIVATE' CHECK (visibility IN (
                        'PRIVATE','REVIEWERS','ORGANIZATION')),
    association_type text NOT NULL DEFAULT 'GENERAL' CHECK (association_type IN (
                        'GENERAL','SUBMISSION','AI_CLAIM','COMPLAINT',
                        'ASSET_VALUATION','ATLAS_SUBMISSION')),
    association_id  uuid,
    expected_size   bigint NOT NULL CHECK (expected_size > 0),
    chunk_size      integer NOT NULL CHECK (chunk_size BETWEEN 65536 AND 900000),
    total_chunks    integer NOT NULL CHECK (total_chunks > 0),
    received_chunks integer NOT NULL DEFAULT 0 CHECK (received_chunks >= 0),
    status          text NOT NULL DEFAULT 'UPLOADING' CHECK (status IN (
                        'UPLOADING','COMPLETED','CANCELLED','EXPIRED')),
    created_at      timestamptz NOT NULL DEFAULT now(),
    expires_at      timestamptz NOT NULL DEFAULT now() + interval '24 hours',
    completed_at    timestamptz,
    FOREIGN KEY (member_id, organization_id) REFERENCES members (id, organization_id),
    CHECK ((association_type = 'GENERAL') = (association_id IS NULL))
);
CREATE INDEX evidence_uploads_member_idx
    ON evidence_uploads (organization_id, member_id, created_at DESC);
CREATE INDEX evidence_uploads_expiry_idx
    ON evidence_uploads (expires_at) WHERE status = 'UPLOADING';

CREATE TABLE evidence_items (
    id                  uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    organization_id     uuid NOT NULL REFERENCES organizations(id),
    uploader_member_id  uuid NOT NULL,
    filename            text NOT NULL,
    content_type        text NOT NULL,
    category            text NOT NULL CHECK (category IN (
                            'SOURCE_CODE','REPOSITORY','EXECUTABLE','DOCUMENT',
                            'IMAGE','VIDEO','AUDIO','DATA','TESTING','AI_EVIDENCE',
                            'CREATIVE','EXTERNAL','OTHER')),
    visibility          text NOT NULL CHECK (visibility IN (
                            'PRIVATE','REVIEWERS','ORGANIZATION')),
    size_bytes          bigint NOT NULL CHECK (size_bytes > 0),
    sha256              char(64) NOT NULL,
    storage_key         text NOT NULL,
    association_type    text NOT NULL CHECK (association_type IN (
                            'GENERAL','SUBMISSION','AI_CLAIM','COMPLAINT',
                            'ASSET_VALUATION','ATLAS_SUBMISSION')),
    association_id      uuid,
    status              text NOT NULL DEFAULT 'QUARANTINED' CHECK (status IN (
                            'QUARANTINED','VERIFIED','INSUFFICIENT','IRRELEVANT',
                            'DISPUTED','REJECTED','CLARIFICATION_REQUIRED',
                            'DELETED')),
    scan_status         text NOT NULL DEFAULT 'NOT_SCANNED' CHECK (scan_status IN (
                            'NOT_SCANNED','PENDING','PASSED','FAILED')),
    rejection_reason    text NOT NULL DEFAULT '',
    reviewer_id         uuid REFERENCES members(id),
    reviewed_at         timestamptz,
    created_at          timestamptz NOT NULL DEFAULT now(),
    FOREIGN KEY (uploader_member_id, organization_id)
        REFERENCES members (id, organization_id),
    CHECK ((association_type = 'GENERAL') = (association_id IS NULL)),
    CHECK (status <> 'REJECTED' OR length(rejection_reason) > 0)
);
CREATE INDEX evidence_items_organization_idx
    ON evidence_items (organization_id, created_at DESC);
CREATE INDEX evidence_items_association_idx
    ON evidence_items (organization_id, association_type, association_id);
CREATE INDEX evidence_items_uploader_idx
    ON evidence_items (organization_id, uploader_member_id, created_at DESC);
CREATE INDEX evidence_items_review_idx
    ON evidence_items (organization_id, status, created_at)
    WHERE status = 'QUARANTINED';
CREATE INDEX evidence_items_hash_idx ON evidence_items (sha256);

CREATE TRIGGER evidence_items_immutable_file
    BEFORE UPDATE OF sha256, storage_key, size_bytes ON evidence_items
    FOR EACH ROW EXECUTE FUNCTION forbid_mutation();
