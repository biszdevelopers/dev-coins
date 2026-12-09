-- Seasonal Atlas region windows.

ALTER TABLE atlas_regions
    ADD COLUMN IF NOT EXISTS season_code text NOT NULL DEFAULT '';
ALTER TABLE atlas_regions
    ADD COLUMN IF NOT EXISTS starts_at timestamptz;
ALTER TABLE atlas_regions
    ADD COLUMN IF NOT EXISTS ends_at timestamptz;
ALTER TABLE atlas_regions
    DROP CONSTRAINT IF EXISTS atlas_regions_season_window;
ALTER TABLE atlas_regions
    ADD CONSTRAINT atlas_regions_season_window
    CHECK (ends_at IS NULL OR starts_at IS NULL OR ends_at > starts_at);
