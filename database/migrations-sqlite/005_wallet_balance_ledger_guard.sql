-- Restrict direct wallets.balance updates to the ledger trigger, matching the
-- PostgreSQL dcms.ledger_write guard.

CREATE TABLE IF NOT EXISTS "wallet_write_guard" (
    "id" INTEGER PRIMARY KEY CHECK ("id" = 1),
    "allowed" INTEGER NOT NULL DEFAULT 0
);
INSERT OR IGNORE INTO "wallet_write_guard" ("id", "allowed") VALUES (1, 0);

DROP TRIGGER IF EXISTS "ledger_entries_apply";
CREATE TRIGGER "ledger_entries_apply" AFTER INSERT ON "ledger_entries"
BEGIN
    UPDATE "wallet_write_guard" SET "allowed" = 1 WHERE "id" = 1;
    UPDATE "wallets" SET "balance" = "balance" + NEW."amount"
      WHERE "id" = NEW."wallet_id";
    UPDATE "wallet_write_guard" SET "allowed" = 0 WHERE "id" = 1;
END;

DROP TRIGGER IF EXISTS "wallets_balance_ledger_only";
CREATE TRIGGER "wallets_balance_ledger_only" BEFORE UPDATE OF "balance" ON "wallets"
WHEN NEW."balance" IS NOT OLD."balance"
  AND NOT EXISTS (
      SELECT 1 FROM "wallet_write_guard"
      WHERE "id" = 1 AND "allowed" = 1)
BEGIN
    SELECT RAISE(ABORT, 'wallet balance may only change through the ledger');
END;
