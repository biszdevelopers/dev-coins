-- Repair the SQLite evidence upload expiry default and add the missing
-- asset-owner update guard. Existing uploads with the broken numeric expiry are
-- recalculated from their creation time.

CREATE TABLE "evidence_uploads_new" (
    "id" INTEGER PRIMARY KEY,
    "organization_id" INTEGER NOT NULL,
    "member_id" INTEGER NOT NULL,
    "filename" TEXT NOT NULL,
    "content_type" TEXT NOT NULL,
    "category" TEXT NOT NULL,
    "visibility" TEXT NOT NULL DEFAULT ('PRIVATE'),
    "association_type" TEXT NOT NULL DEFAULT ('GENERAL'),
    "association_id" TEXT,
    "expected_size" INTEGER NOT NULL,
    "chunk_size" INTEGER NOT NULL,
    "total_chunks" INTEGER NOT NULL,
    "received_chunks" INTEGER NOT NULL DEFAULT (0),
    "status" TEXT NOT NULL DEFAULT ('UPLOADING'),
    "created_at" TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now')),
    "expires_at" TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ','now','+24 hours')),
    "completed_at" TEXT,
    CONSTRAINT "evidence_uploads_association_type_check" CHECK ((association_type IN ('GENERAL', 'SUBMISSION', 'AI_CLAIM', 'COMPLAINT', 'ASSET_VALUATION', 'ATLAS_SUBMISSION'))),
    CONSTRAINT "evidence_uploads_category_check" CHECK ((category IN ('SOURCE_CODE', 'REPOSITORY', 'EXECUTABLE', 'DOCUMENT', 'IMAGE', 'VIDEO', 'AUDIO', 'DATA', 'TESTING', 'AI_EVIDENCE', 'CREATIVE', 'EXTERNAL', 'OTHER'))),
    CONSTRAINT "evidence_uploads_check" CHECK (((association_type = 'GENERAL') = (association_id IS NULL))),
    CONSTRAINT "evidence_uploads_chunk_size_check" CHECK (((chunk_size >= 65536) AND (chunk_size <= 900000))),
    CONSTRAINT "evidence_uploads_expected_size_check" CHECK ((expected_size > 0)),
    CONSTRAINT "evidence_uploads_member_id_organization_id_fkey" FOREIGN KEY (member_id, organization_id) REFERENCES members(id, organization_id),
    CONSTRAINT "evidence_uploads_organization_id_fkey" FOREIGN KEY (organization_id) REFERENCES organizations(id),
    CONSTRAINT "evidence_uploads_received_chunks_check" CHECK ((received_chunks >= 0)),
    CONSTRAINT "evidence_uploads_status_check" CHECK ((status IN ('UPLOADING', 'COMPLETED', 'CANCELLED', 'EXPIRED'))),
    CONSTRAINT "evidence_uploads_total_chunks_check" CHECK ((total_chunks > 0)),
    CONSTRAINT "evidence_uploads_visibility_check" CHECK ((visibility IN ('PRIVATE', 'REVIEWERS', 'ORGANIZATION')))
);

INSERT INTO "evidence_uploads_new" (
    "id", "organization_id", "member_id", "filename", "content_type",
    "category", "visibility", "association_type", "association_id",
    "expected_size", "chunk_size", "total_chunks", "received_chunks",
    "status", "created_at", "expires_at", "completed_at"
)
SELECT
    "id", "organization_id", "member_id", "filename", "content_type",
    "category", "visibility", "association_type", "association_id",
    "expected_size", "chunk_size", "total_chunks", "received_chunks",
    "status", "created_at",
    COALESCE(
        CASE
            WHEN "expires_at" GLOB '[0-9][0-9][0-9][0-9]-[0-9][0-9]-[0-9][0-9]T[0-9][0-9]:[0-9][0-9]:[0-9][0-9]*'
                THEN strftime('%Y-%m-%dT%H:%M:%fZ', "expires_at")
        END,
        strftime('%Y-%m-%dT%H:%M:%fZ', "created_at", '+24 hours')
    ),
    "completed_at"
FROM "evidence_uploads";

DROP TABLE "evidence_uploads";
ALTER TABLE "evidence_uploads_new" RENAME TO "evidence_uploads";

CREATE INDEX evidence_uploads_expiry_idx ON evidence_uploads (expires_at) WHERE (status = 'UPLOADING');
CREATE INDEX evidence_uploads_member_idx ON evidence_uploads (organization_id, member_id, created_at DESC);

CREATE TRIGGER "assets_owner_organization_update" BEFORE UPDATE OF owner_member_id, organization_id ON "assets"
WHEN NEW.owner_member_id IS NOT NULL
  AND (SELECT organization_id FROM members WHERE id = NEW.owner_member_id) IS NOT NEW.organization_id
BEGIN
    SELECT RAISE(ABORT, 'asset owner must belong to the asset organisation');
END;
