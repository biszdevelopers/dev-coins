-- DMC-approved opening purchasing-power reference, used only until the first
-- verified index snapshot exists. Expressed in USD cents per 1 DC.
ALTER TABLE organization_settings
    ADD COLUMN IF NOT EXISTS opening_reference_usd_cents_per_dc bigint
    NOT NULL DEFAULT 0 CHECK (opening_reference_usd_cents_per_dc >= 0),
    ADD COLUMN IF NOT EXISTS opening_reference_evidence text NOT NULL DEFAULT '';
