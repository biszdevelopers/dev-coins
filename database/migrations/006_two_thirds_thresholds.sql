-- Two-thirds thresholds are represented as 6666 basis points so that an exact
-- 2-of-3 vote is not rejected by rounding. 6667 bps would require more than two
-- thirds and contradicts the documented ordinary two-thirds rule.
ALTER TABLE organization_settings
    ALTER COLUMN extraordinary_threshold_bps SET DEFAULT 6666,
    ALTER COLUMN retirement_threshold_bps SET DEFAULT 6666;

UPDATE organization_settings
   SET extraordinary_threshold_bps = 6666
 WHERE extraordinary_threshold_bps = 6667;
UPDATE organization_settings
   SET retirement_threshold_bps = 6666
 WHERE retirement_threshold_bps = 6667;
