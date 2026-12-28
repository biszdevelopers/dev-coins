#!/usr/bin/env python3
"""Regression checks for SQLite migrations, the schema generator, and guards."""
from __future__ import annotations

import importlib.util
import pathlib
import re
import sqlite3

ROOT = pathlib.Path(__file__).resolve().parent.parent
MIGRATIONS = ROOT / "database" / "migrations-sqlite"

TIMESTAMP_COLUMNS = {
    "archive_collections": ["created_at"],
    "card_definitions": ["published_at", "created_at"],
    "atlas_regions": ["updated_at", "starts_at", "ends_at"],
    "atlas_challenges": ["updated_at"],
    "atlas_chapters": ["updated_at"],
}
CANONICAL = re.compile(r"^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{3}Z$")
OFFSET = re.compile(r"[+-]\d{2}:\d{2}$")


def apply_migrations(connection):
    for path in sorted(MIGRATIONS.glob("*.sql")):
        connection.executescript(path.read_text(encoding="utf-8"))


def check_migrations():
    connection = sqlite3.connect(":memory:")
    connection.execute("PRAGMA foreign_keys=ON")
    apply_migrations(connection)
    names = [path.name for path in sorted(MIGRATIONS.glob("*.sql"))]
    assert names[:3] == [
        "001_baseline.sql",
        "002_feature_flags.sql",
        "003_fix_evidence_expiry_and_asset_guard.sql",
    ]
    assert any(name.startswith("004_") for name in names)
    assert any(name.startswith("005_") for name in names)
    assert any(name.startswith("006_") for name in names)
    member_columns = {
        row[1]: row for row in connection.execute('PRAGMA table_info("members")')
    }
    assert member_columns["must_change_password"][3] == 1
    assert member_columns["must_change_password"][4] == "0"

    for table, columns in TIMESTAMP_COLUMNS.items():
        for column in columns:
            values = [row[0] for row in connection.execute(
                f'SELECT "{column}" FROM "{table}" WHERE "{column}" IS NOT NULL')]
            if column not in ("starts_at", "ends_at"):
                assert values, (table, column)
            for value in values:
                assert isinstance(value, str), (table, column, value)
                assert CANONICAL.match(value), (table, column, value)
                assert not OFFSET.search(value), (table, column, value)

    current = connection.execute(
        "SELECT strftime('%Y-%m-%dT%H:%M:%fZ','now')").fetchone()[0]
    future_seed = connection.execute(
        "SELECT count(*) FROM archive_collections "
        "WHERE created_at > '2026-12-10T18:11:24.432906+08:00'").fetchone()[0]
    assert future_seed == 0
    assert connection.execute(
        "SELECT count(*) FROM archive_collections WHERE created_at <= ?",
        (current,)).fetchone()[0] == 7

    connection.execute(
        "UPDATE atlas_regions SET starts_at = ?, ends_at = ? WHERE code = 'foundations'",
        ("2026-12-10T18:11:24.432906+08:00",
         "2026-12-11T18:11:24.432906+08:00"))
    connection.executescript(
        (MIGRATIONS / "004_normalize_reference_timestamps.sql").read_text(
            encoding="utf-8"))
    assert connection.execute(
        "SELECT starts_at, ends_at FROM atlas_regions WHERE code = 'foundations'"
    ).fetchone() == (
        "2026-12-10T10:11:24.432Z", "2026-12-11T10:11:24.432Z")
    connection.executescript(
        (MIGRATIONS / "005_wallet_balance_ledger_guard.sql").read_text(
            encoding="utf-8"))
    assert connection.execute(
        "SELECT created_at FROM archive_collections WHERE id = 1"
    ).fetchone() == ("2026-12-10T10:11:24.432Z",)
    connection.close()


def check_wallet_guard():
    connection = sqlite3.connect(":memory:")
    connection.execute("PRAGMA foreign_keys=ON")
    apply_migrations(connection)
    connection.execute(
        "INSERT INTO organizations (id, slug, name) VALUES (1, 'club', 'Club')")
    connection.execute(
        "INSERT INTO members (id, organization_id, username, display_name) "
        "VALUES (1, 1, 'alice', 'Alice')")
    connection.execute(
        "INSERT INTO wallets (id, organization_id, owner_member_id, kind) "
        "VALUES (1, 1, 1, 'MEMBER')")
    connection.execute(
        "INSERT INTO ledger_transactions (id, organization_id, kind) "
        "VALUES (1, 1, 'ISSUANCE')")
    connection.execute(
        "INSERT INTO ledger_entries (transaction_id, wallet_id, amount) "
        "VALUES (1, 1, 100)")
    assert connection.execute(
        "SELECT balance FROM wallets WHERE id = 1").fetchone() == (100,)
    assert connection.execute(
        "SELECT allowed FROM wallet_write_guard WHERE id = 1").fetchone() == (0,)

    try:
        connection.execute("UPDATE wallets SET balance = 999 WHERE id = 1")
        raise AssertionError("direct wallet balance update was accepted")
    except sqlite3.DatabaseError as error:
        assert "ledger" in str(error)
    assert connection.execute(
        "SELECT balance FROM wallets WHERE id = 1").fetchone() == (100,)
    assert connection.execute(
        "SELECT allowed FROM wallet_write_guard WHERE id = 1").fetchone() == (0,)

    connection.execute("UPDATE wallets SET balance = balance WHERE id = 1")
    connection.execute(
        "INSERT INTO ledger_transactions (id, organization_id, kind) "
        "VALUES (2, 1, 'REFUND')")
    try:
        connection.execute(
            "INSERT INTO ledger_entries (transaction_id, wallet_id, amount) "
            "VALUES (2, 1, -1000)")
        raise AssertionError("negative ledger balance was accepted")
    except sqlite3.DatabaseError as error:
        assert "negative" in str(error)
    assert connection.execute(
        "SELECT balance FROM wallets WHERE id = 1").fetchone() == (100,)
    assert connection.execute(
        "SELECT allowed FROM wallet_write_guard WHERE id = 1").fetchone() == (0,)

    connection.execute(
        "INSERT INTO ledger_transactions (id, organization_id, kind) "
        "VALUES (3, 1, 'REFUND')")
    connection.execute(
        "INSERT INTO ledger_entries (transaction_id, wallet_id, amount) "
        "VALUES (3, 1, -50)")
    assert connection.execute(
        "SELECT balance FROM wallets WHERE id = 1").fetchone() == (50,)
    connection.execute("PRAGMA recursive_triggers=ON")
    connection.execute(
        "INSERT INTO ledger_transactions (id, organization_id, kind) "
        "VALUES (4, 1, 'REFUND')")
    connection.execute(
        "INSERT INTO ledger_entries (transaction_id, wallet_id, amount) "
        "VALUES (4, 1, -25)")
    assert connection.execute(
        "SELECT balance FROM wallets WHERE id = 1").fetchone() == (25,)
    assert connection.execute("PRAGMA integrity_check").fetchone() == ("ok",)
    connection.close()


def load_module(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def check_generator():
    generator = load_module("generate_schema", ROOT / "scripts" / "generate_schema.py")
    assert generator.normalize_timestamp(
        "2026-12-10T18:11:24.432906+08:00") == "2026-12-10T10:11:24.432Z"
    columns = [
        {"table_name": "archive_collections", "column_name": "id",
         "type": "bigint"},
        {"table_name": "archive_collections", "column_name": "created_at",
         "type": "timestamp with time zone"},
    ]
    emitted = generator.emit_reference(
        {"archive_collections": [
            {"id": 1, "created_at": "2026-12-10T18:11:24.432906+08:00"}
        ]}, columns, True)
    assert "'2026-12-10T10:11:24.432Z'" in emitted
    assert "+08:00" not in emitted
    triggers = [{
        "table": "assets",
        "name": "assets_owner_organization",
        "def": "CREATE TRIGGER assets_owner_organization BEFORE INSERT OR "
               "UPDATE OF owner_member_id, organization_id ON assets FOR EACH "
               "ROW EXECUTE FUNCTION check_asset_owner_organization()",
        "always": False,
    }]
    trigger_sql = generator.emit_sqlite_triggers({"assets": []}, triggers)
    assert "assets_owner_organization_update" not in trigger_sql
    assert "feature_flags" in generator.POST_BASELINE_TABLES
    assert "members.must_change_password" in generator.POST_BASELINE_COLUMNS

    def fake_psql_json(_url, sql):
        if "FROM pg_attribute" in sql:
            return [
                {"table_name": "feature_flags", "column_name": "code",
                 "type": "text", "not_null": True, "default_expr": None,
                 "ordinal": 1},
                {"table_name": "schema_migrations", "column_name": "version",
                 "type": "text", "not_null": True, "default_expr": None,
                 "ordinal": 1},
                {"table_name": "members", "column_name": "id",
                 "type": "bigint", "not_null": True, "default_expr": None,
                 "ordinal": 1},
            ]
        if "FROM pg_constraint" in sql:
            return [
                {"table": "feature_flags", "name": "feature_flags_pkey",
                 "type": "p", "def": "PRIMARY KEY (code)"},
                {"table": "members", "name": "members_pkey",
                 "type": "p", "def": "PRIMARY KEY (id)"},
            ]
        if "FROM pg_indexes" in sql:
            return [
                {"name": "feature_flags_pkey",
                 "def": "CREATE UNIQUE INDEX feature_flags_pkey ON "
                        "public.feature_flags USING btree (code)"},
                {"name": "members_pkey",
                 "def": "CREATE UNIQUE INDEX members_pkey ON "
                        "public.members USING btree (id)"},
            ]
        return []
    original = generator.psql_json
    generator.psql_json = fake_psql_json
    try:
        columns, constraints, indexes, triggers, functions = \
            generator.load_catalog("unused")
    finally:
        generator.psql_json = original
    assert all(c["table_name"] != "feature_flags" for c in columns)
    assert all(c["table"] != "feature_flags" for c in constraints)
    assert all("feature_flags" not in i["def"] for i in indexes)
    assert any(c["table_name"] == "members" for c in columns)
    assert any(c["table"] == "members" for c in constraints)
    assert functions == [] and triggers == []


def check_dialect_expression():
    dialect = (ROOT / "server" / "infrastructure" / "database" /
               "Dialect.cpp").read_text(encoding="utf-8")
    assert "substr(strftime('%f', $1), 3)" in dialect
    assert "substr(strftime('%f','now'), 3)" in dialect
    connection = sqlite3.connect(":memory:")
    value = "2026-12-10T18:11:24.432Z"
    result = connection.execute(
        "SELECT CAST(strftime('%s', ?) || substr(strftime('%f', ?), 3) AS REAL)",
        (value, value)).fetchone()[0]
    assert abs(result - 1796926284.432) < 1e-6, result
    connection.close()


def check_restore_drill_helpers():
    restore = load_module("restore_drill", ROOT / "scripts" / "restore-drill.py")
    assert restore.sql_string("C:/path/it's.db") == "'C:/path/it''s.db'"


def main():
    check_migrations()
    check_wallet_guard()
    check_generator()
    check_dialect_expression()
    check_restore_drill_helpers()
    print("sqlite migration regression checks passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
