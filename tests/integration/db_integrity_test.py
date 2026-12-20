#!/usr/bin/env python3
"""Database-level integrity tests for constraints and trigger behavior.

These tests exercise PostgreSQL directly instead of the HTTP API. They need
`psql` and the same database URL as the server.

    python tests/integration/db_integrity_test.py
"""
from __future__ import annotations

import importlib.util
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
_SPEC = importlib.util.spec_from_file_location(
    "dcms_extended_test",
    ROOT / "scripts" / "extended-test.py",
)
_EXTENDED = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(_EXTENDED)

CheckFailure = _EXTENDED.CheckFailure
psql = _EXTENDED.psql
SQLITE = bool(_EXTENDED.read_database_path())


def expect_failure(sql, label):
    try:
        psql(sql)
    except CheckFailure:
        return
    raise CheckFailure(f"{label} was accepted by PostgreSQL")


def run():
    passes = 0
    failures = 0
    skips = 0

    def skip(name, reason):
        nonlocal skips
        skips += 1
        print(f"SKIP  {name}: {reason}")

    def check(name, function):
        nonlocal passes, failures
        try:
            function()
            passes += 1
            print(f"PASS  {name}")
        except CheckFailure as error:
            failures += 1
            print(f"FAIL  {name}: {error}")

    fixture = psql(
        "SELECT w.organization_id::text || ' ' || w.id::text "
        "FROM wallets w WHERE w.kind = 'MEMBER' LIMIT 1"
    ).split()
    if len(fixture) != 2:
        print("FAIL  setup: no member wallet is available")
        return 1
    organization_id, wallet_id = fixture

    def balanced_ledger():
        mismatch = psql(
            "SELECT count(*) FROM ("
            "  SELECT transaction_id FROM ledger_entries "
            "  GROUP BY transaction_id HAVING sum(amount) <> 0"
            ") unbalanced"
        )
        if mismatch != "0":
            raise CheckFailure("the ledger contains unbalanced transactions")

    check("every committed ledger transaction is balanced", balanced_ledger)

    def unbalanced_rejected():
        expect_failure(
            "BEGIN; "
            "INSERT INTO ledger_transactions "
            "(organization_id, kind, description) VALUES "
            f"('{organization_id}', 'ADJUSTMENT', 'db-integrity-unbalanced'); "
            f"INSERT INTO ledger_entries (transaction_id, wallet_id, amount) "
            "SELECT id, " + f"'{wallet_id}'" + ", 1 FROM ledger_transactions "
            "WHERE description = 'db-integrity-unbalanced'; "
            "COMMIT;",
            "an unbalanced transaction",
        )

    if SQLITE:
        skip("an unbalanced transaction is rejected",
             "SQLite cannot defer a constraint; the ledger service asserts "
             "the balance inside the transaction")
    else:
        check("an unbalanced transaction is rejected", unbalanced_rejected)

    def negative_wallet_rejected():
        expect_failure(
            f"BEGIN; UPDATE wallets SET balance = -1 WHERE id = '{wallet_id}'; COMMIT;",
            "a negative wallet balance",
        )

    check("a negative wallet balance is rejected", negative_wallet_rejected)

    def direct_wallet_balance_update_rejected():
        expect_failure(
            f"BEGIN; UPDATE wallets SET balance = balance + 1 "
            f"WHERE id = '{wallet_id}'; COMMIT;",
            "a direct wallet balance update",
        )

    if SQLITE and psql(
        "SELECT count(*) FROM sqlite_master WHERE type = 'trigger' "
        "AND name = 'wallets_balance_ledger_only'"
    ) == "0":
        skip("direct wallet balance updates are rejected",
             "database lacks migration 005_wallet_balance_ledger_guard.sql")
    else:
        check("direct wallet balance updates are rejected",
              direct_wallet_balance_update_rejected)

    def xp_events_immutable():
        expect_failure(
            "UPDATE xp_events SET description = 'tampered' "
            "WHERE id = (SELECT id FROM xp_events LIMIT 1);",
            "an XP event update",
        )

    check("XP events are append-only", xp_events_immutable)

    def evidence_hash_immutable():
        existing = psql("SELECT count(*) FROM evidence_items")
        inserted = False
        if existing == "0":
            member_id = psql(
                "SELECT id::text FROM members WHERE username = 'admin' LIMIT 1"
            )
            psql(
                "INSERT INTO evidence_items "
                "(organization_id, uploader_member_id, filename, content_type, "
                " category, visibility, size_bytes, sha256, storage_key, "
                " association_type) "
                f"VALUES ('{organization_id}', '{member_id}', 'integrity.txt', "
                "'text/plain', 'DOCUMENT', 'PRIVATE', 1, "
                + ("lower(hex(randomblob(32)))" if SQLITE
                   else "repeat('a', 64)") +
                ", 'integrity-test', 'GENERAL')"
            )
            inserted = True
        try:
            expect_failure(
                "UPDATE evidence_items SET sha256 = repeat('0', 64) "
                "WHERE id = (SELECT id FROM evidence_items LIMIT 1);",
                "an evidence hash update",
            )
        finally:
            if inserted:
                psql("DELETE FROM evidence_items WHERE storage_key = 'integrity-test'")

    check("stored evidence hashes are immutable", evidence_hash_immutable)

    def duplicate_username_rejected():
        expect_failure(
            "INSERT INTO members (organization_id, username, display_name) "
            f"VALUES ('{organization_id}', 'ALICE', 'Duplicate Alice');",
            "a case-insensitive duplicate username",
        )

    check("usernames are unique without regard to case", duplicate_username_rejected)

    def wallet_cache_matches_ledger():
        mismatch = psql(
            "SELECT count(*) FROM wallets w "
            "LEFT JOIN (SELECT wallet_id, sum(amount) AS total "
            "           FROM ledger_entries GROUP BY wallet_id) e "
            "  ON e.wallet_id = w.id "
            "WHERE w.kind = 'MEMBER' AND w.balance <> COALESCE(e.total, 0)"
        )
        if mismatch != "0":
            raise CheckFailure("wallet cache and ledger entries disagree")

    check("wallet caches match the ledger", wallet_cache_matches_ledger)

    print()
    print(f"{passes} passed, {failures} failed, {skips} skipped")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(run())
