-- Normalize seeded reference timestamps to canonical UTC ISO-8601 text.
-- Existing rows carry +08:00 offsets, which break lexicographic comparisons
-- against strftime('%Y-%m-%dT%H:%M:%fZ','now') values. Fractional seconds are
-- truncated to milliseconds to match scripts/transfer-db.py.

UPDATE "archive_collections"
SET "created_at" = strftime('%Y-%m-%dT%H:%M:%S', "created_at") || '.' ||
    (CASE WHEN instr("created_at", '.') > 0
          THEN substr(substr("created_at", instr("created_at", '.') + 1) || '000', 1, 3)
          ELSE '000' END) || 'Z'
WHERE "created_at" IS NOT NULL
  AND strftime('%Y-%m-%dT%H:%M:%S', "created_at") IS NOT NULL
  AND "created_at" <> (strftime('%Y-%m-%dT%H:%M:%S', "created_at") || '.' ||
      (CASE WHEN instr("created_at", '.') > 0
            THEN substr(substr("created_at", instr("created_at", '.') + 1) || '000', 1, 3)
            ELSE '000' END) || 'Z');

UPDATE "card_definitions"
SET "published_at" = strftime('%Y-%m-%dT%H:%M:%S', "published_at") || '.' ||
    (CASE WHEN instr("published_at", '.') > 0
          THEN substr(substr("published_at", instr("published_at", '.') + 1) || '000', 1, 3)
          ELSE '000' END) || 'Z'
WHERE "published_at" IS NOT NULL
  AND strftime('%Y-%m-%dT%H:%M:%S', "published_at") IS NOT NULL
  AND "published_at" <> (strftime('%Y-%m-%dT%H:%M:%S', "published_at") || '.' ||
      (CASE WHEN instr("published_at", '.') > 0
            THEN substr(substr("published_at", instr("published_at", '.') + 1) || '000', 1, 3)
            ELSE '000' END) || 'Z');

UPDATE "card_definitions"
SET "created_at" = strftime('%Y-%m-%dT%H:%M:%S', "created_at") || '.' ||
    (CASE WHEN instr("created_at", '.') > 0
          THEN substr(substr("created_at", instr("created_at", '.') + 1) || '000', 1, 3)
          ELSE '000' END) || 'Z'
WHERE "created_at" IS NOT NULL
  AND strftime('%Y-%m-%dT%H:%M:%S', "created_at") IS NOT NULL
  AND "created_at" <> (strftime('%Y-%m-%dT%H:%M:%S', "created_at") || '.' ||
      (CASE WHEN instr("created_at", '.') > 0
            THEN substr(substr("created_at", instr("created_at", '.') + 1) || '000', 1, 3)
            ELSE '000' END) || 'Z');

UPDATE "atlas_regions"
SET "updated_at" = strftime('%Y-%m-%dT%H:%M:%S', "updated_at") || '.' ||
    (CASE WHEN instr("updated_at", '.') > 0
          THEN substr(substr("updated_at", instr("updated_at", '.') + 1) || '000', 1, 3)
          ELSE '000' END) || 'Z'
WHERE "updated_at" IS NOT NULL
  AND strftime('%Y-%m-%dT%H:%M:%S', "updated_at") IS NOT NULL
  AND "updated_at" <> (strftime('%Y-%m-%dT%H:%M:%S', "updated_at") || '.' ||
      (CASE WHEN instr("updated_at", '.') > 0
            THEN substr(substr("updated_at", instr("updated_at", '.') + 1) || '000', 1, 3)
            ELSE '000' END) || 'Z');

UPDATE "atlas_regions"
SET "starts_at" = strftime('%Y-%m-%dT%H:%M:%S', "starts_at") || '.' ||
    (CASE WHEN instr("starts_at", '.') > 0
          THEN substr(substr("starts_at", instr("starts_at", '.') + 1) || '000', 1, 3)
          ELSE '000' END) || 'Z'
WHERE "starts_at" IS NOT NULL
  AND strftime('%Y-%m-%dT%H:%M:%S', "starts_at") IS NOT NULL
  AND "starts_at" <> (strftime('%Y-%m-%dT%H:%M:%S', "starts_at") || '.' ||
      (CASE WHEN instr("starts_at", '.') > 0
            THEN substr(substr("starts_at", instr("starts_at", '.') + 1) || '000', 1, 3)
            ELSE '000' END) || 'Z');

UPDATE "atlas_regions"
SET "ends_at" = strftime('%Y-%m-%dT%H:%M:%S', "ends_at") || '.' ||
    (CASE WHEN instr("ends_at", '.') > 0
          THEN substr(substr("ends_at", instr("ends_at", '.') + 1) || '000', 1, 3)
          ELSE '000' END) || 'Z'
WHERE "ends_at" IS NOT NULL
  AND strftime('%Y-%m-%dT%H:%M:%S', "ends_at") IS NOT NULL
  AND "ends_at" <> (strftime('%Y-%m-%dT%H:%M:%S', "ends_at") || '.' ||
      (CASE WHEN instr("ends_at", '.') > 0
            THEN substr(substr("ends_at", instr("ends_at", '.') + 1) || '000', 1, 3)
            ELSE '000' END) || 'Z');

UPDATE "atlas_challenges"
SET "updated_at" = strftime('%Y-%m-%dT%H:%M:%S', "updated_at") || '.' ||
    (CASE WHEN instr("updated_at", '.') > 0
          THEN substr(substr("updated_at", instr("updated_at", '.') + 1) || '000', 1, 3)
          ELSE '000' END) || 'Z'
WHERE "updated_at" IS NOT NULL
  AND strftime('%Y-%m-%dT%H:%M:%S', "updated_at") IS NOT NULL
  AND "updated_at" <> (strftime('%Y-%m-%dT%H:%M:%S', "updated_at") || '.' ||
      (CASE WHEN instr("updated_at", '.') > 0
            THEN substr(substr("updated_at", instr("updated_at", '.') + 1) || '000', 1, 3)
            ELSE '000' END) || 'Z');

UPDATE "atlas_chapters"
SET "updated_at" = strftime('%Y-%m-%dT%H:%M:%S', "updated_at") || '.' ||
    (CASE WHEN instr("updated_at", '.') > 0
          THEN substr(substr("updated_at", instr("updated_at", '.') + 1) || '000', 1, 3)
          ELSE '000' END) || 'Z'
WHERE "updated_at" IS NOT NULL
  AND strftime('%Y-%m-%dT%H:%M:%S', "updated_at") IS NOT NULL
  AND "updated_at" <> (strftime('%Y-%m-%dT%H:%M:%S', "updated_at") || '.' ||
      (CASE WHEN instr("updated_at", '.') > 0
            THEN substr(substr("updated_at", instr("updated_at", '.') + 1) || '000', 1, 3)
            ELSE '000' END) || 'Z');
