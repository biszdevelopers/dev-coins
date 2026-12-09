-- Atlas authoring, publication control, and content version history.

ALTER TABLE atlas_regions
    ADD COLUMN IF NOT EXISTS created_by uuid REFERENCES members(id);
ALTER TABLE atlas_regions
    ADD COLUMN IF NOT EXISTS updated_at timestamptz NOT NULL DEFAULT now();
ALTER TABLE atlas_chapters
    ADD COLUMN IF NOT EXISTS created_by uuid REFERENCES members(id);
ALTER TABLE atlas_chapters
    ADD COLUMN IF NOT EXISTS updated_at timestamptz NOT NULL DEFAULT now();
ALTER TABLE atlas_challenges
    ADD COLUMN IF NOT EXISTS created_by uuid REFERENCES members(id);
ALTER TABLE atlas_challenges
    ADD COLUMN IF NOT EXISTS updated_at timestamptz NOT NULL DEFAULT now();

CREATE TABLE atlas_content_versions (
    id           uuid PRIMARY KEY DEFAULT gen_random_uuid(),
    content_type text NOT NULL CHECK (content_type IN (
                     'REGION','CHAPTER','CHALLENGE')),
    code         text NOT NULL,
    version      integer NOT NULL CHECK (version > 0),
    payload      jsonb NOT NULL,
    published    boolean NOT NULL DEFAULT false,
    created_by   uuid NOT NULL REFERENCES members(id),
    created_at   timestamptz NOT NULL DEFAULT now(),
    UNIQUE (content_type, code, version)
);
CREATE INDEX atlas_content_versions_idx
    ON atlas_content_versions (content_type, code, version DESC);
