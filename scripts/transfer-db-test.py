#!/usr/bin/env python3
"""Regression checks for scripts/transfer-db.py mapping without PostgreSQL."""
from __future__ import annotations

import contextlib
import importlib.util
import io
import pathlib
import sqlite3
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent


def load_transfer():
    spec = importlib.util.spec_from_file_location(
        "transfer_db", ROOT / "scripts" / "transfer-db.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


CARD_UUID = "11111111-1111-4111-8111-111111111111"
ORG_UUID = "22222222-2222-4222-8222-222222222222"
MEMBER_UUID = "33333333-3333-4333-8333-333333333333"
RG_UUID = "44444444-4444-4444-8444-444444444444"
BOUNTY_UUID = "55555555-5555-4555-8555-555555555555"
TX_UUID = "66666666-6666-4666-8666-666666666666"
MISSING_UUID = "77777777-7777-4777-8777-777777777777"


SOURCE_COLUMNS = [
    {"table": "organizations", "column": "id", "type": "uuid", "udt": "uuid"},
    {"table": "card_definitions", "column": "id", "type": "uuid", "udt": "uuid"},
    {"table": "card_definitions", "column": "code", "type": "text", "udt": "text"},
    {"table": "members", "column": "id", "type": "uuid", "udt": "uuid"},
    {"table": "members", "column": "organization_id", "type": "uuid", "udt": "uuid"},
    {"table": "members", "column": "favorite_card_code", "type": "text", "udt": "text"},
    {"table": "achievements", "column": "code", "type": "text", "udt": "text"},
    {"table": "achievements", "column": "card_code", "type": "text", "udt": "text"},
    {"table": "bounties", "column": "id", "type": "uuid", "udt": "uuid"},
    {"table": "reward_grants", "column": "id", "type": "uuid", "udt": "uuid"},
    {"table": "reward_grants", "column": "bounty_id", "type": "uuid", "udt": "uuid"},
    {"table": "ledger_transactions", "column": "id", "type": "uuid", "udt": "uuid"},
    {"table": "ledger_transactions", "column": "reference_type", "type": "text", "udt": "text"},
    {"table": "ledger_transactions", "column": "reference_id", "type": "text", "udt": "text"},
]

SOURCE_CONSTRAINTS = [
    {"table": "organizations", "type": "p", "def": "PRIMARY KEY (id)"},
    {"table": "card_definitions", "type": "p", "def": "PRIMARY KEY (id)"},
    {"table": "members", "type": "p", "def": "PRIMARY KEY (id)"},
    {"table": "achievements", "type": "p", "def": "PRIMARY KEY (code)"},
    {"table": "bounties", "type": "p", "def": "PRIMARY KEY (id)"},
    {"table": "reward_grants", "type": "p", "def": "PRIMARY KEY (id)"},
    {"table": "ledger_transactions", "type": "p", "def": "PRIMARY KEY (id)"},
    {"table": "members", "type": "f",
     "def": "FOREIGN KEY (organization_id) REFERENCES organizations(id)"},
    {"table": "members", "type": "f",
     "def": "FOREIGN KEY (favorite_card_code) REFERENCES card_definitions(code)"},
    {"table": "achievements", "type": "f",
     "def": "FOREIGN KEY (card_code) REFERENCES card_definitions(code)"},
    {"table": "reward_grants", "type": "f",
     "def": "FOREIGN KEY (bounty_id) REFERENCES bounties(id)"},
]

SOURCE_ROWS = {
    "organizations": [{"id": ORG_UUID}],
    "card_definitions": [{"id": CARD_UUID, "code": "card-code-1"}],
    "members": [{
        "id": MEMBER_UUID,
        "organization_id": ORG_UUID,
        "favorite_card_code": "card-code-1",
    }],
    "achievements": [{"code": "ACH_ONE", "card_code": "card-code-1"}],
    "bounties": [{"id": BOUNTY_UUID}],
    "reward_grants": [{"id": RG_UUID, "bounty_id": BOUNTY_UUID}],
    "ledger_transactions": [{
        "id": TX_UUID,
        "reference_type": "REWARD_GRANT",
        "reference_id": RG_UUID,
    }],
}

DESTINATION_TABLES = """
CREATE TABLE organizations (id INTEGER PRIMARY KEY);
CREATE TABLE card_definitions (id INTEGER PRIMARY KEY, code TEXT UNIQUE NOT NULL);
CREATE TABLE members (
    id INTEGER PRIMARY KEY,
    organization_id INTEGER REFERENCES organizations(id),
    favorite_card_code TEXT REFERENCES card_definitions(code)
);
CREATE TABLE achievements (
    code TEXT PRIMARY KEY,
    card_code TEXT REFERENCES card_definitions(code)
);
CREATE TABLE bounties (id INTEGER PRIMARY KEY);
CREATE TABLE reward_grants (
    id INTEGER PRIMARY KEY,
    bounty_id INTEGER REFERENCES bounties(id)
);
CREATE TABLE ledger_transactions (
    id INTEGER PRIMARY KEY,
    reference_type TEXT,
    reference_id TEXT
);
"""


def check_map_value(transfer):
    id_maps = {
        "organizations": {ORG_UUID: 1},
        "card_definitions": {CARD_UUID: 1},
        "members": {MEMBER_UUID: 1},
        "bounties": {BOUNTY_UUID: 1},
        "reward_grants": {RG_UUID: 1},
    }
    global_map = {}
    for mapping in id_maps.values():
        global_map.update(mapping)
    fk_map = {
        ("members", "organization_id"): ("organizations", "id"),
        ("members", "favorite_card_code"): (None, "code"),
        ("achievements", "card_code"): (None, "code"),
        ("reward_grants", "bounty_id"): ("bounties", "id"),
    }
    assert transfer.map_value(
        "members", "favorite_card_code", "card-code-1", {},
        ["id"], id_maps, global_map, fk_map) == "card-code-1"
    assert transfer.map_value(
        "achievements", "card_code", "ach-first-contribution", {},
        ["code"], id_maps, global_map, fk_map) == "ach-first-contribution"
    assert transfer.map_value(
        "members", "favorite_card_code", None, {},
        ["id"], id_maps, global_map, fk_map) is None
    assert transfer.map_value(
        "ledger_transactions", "reference_id", RG_UUID,
        {"reference_type": "REWARD_GRANT"},
        ["id"], id_maps, global_map, fk_map) == 1
    assert transfer.map_value(
        "ledger_transactions", "reference_id", MISSING_UUID,
        {"reference_type": "REWARD_GRANT"},
        ["id"], id_maps, global_map, fk_map) == MISSING_UUID
    assert transfer.map_value(
        "card_definitions", "id", MISSING_UUID, {},
        ["id"], id_maps, global_map, fk_map) == MISSING_UUID
    assert transfer.map_value(
        "reward_grants", "bounty_id", BOUNTY_UUID, {},
        ["id"], id_maps, global_map, fk_map) == 1
    assert transfer.map_value(
        "members", "organization_id", ORG_UUID, {},
        ["id"], id_maps, global_map, fk_map) == 1


def check_prepare(transfer):
    fks = transfer.foreign_keys(SOURCE_CONSTRAINTS)
    assert ("achievements", "card_code", "card_definitions", "code") in fks
    assert ("members", "organization_id", "organizations", "id") in fks
    pks = transfer.primary_keys(SOURCE_CONSTRAINTS)
    destination_columns = {}
    for column in SOURCE_COLUMNS:
        destination_columns.setdefault(column["table"], []).append(column["column"])
    original = transfer.source_rows
    transfer.source_rows = lambda _url, table, _columns: SOURCE_ROWS[table]
    try:
        order, _usable, mapped, _cols = transfer.prepare(
            "unused", list(SOURCE_ROWS), SOURCE_COLUMNS, pks, fks,
            destination_columns)
    finally:
        transfer.source_rows = original
    assert set(order) == set(SOURCE_ROWS)
    assert mapped["members"][0][2] == "card-code-1"
    assert mapped["achievements"][0][1] == "card-code-1"
    assert mapped["members"][0][1] == 1
    assert mapped["reward_grants"][0][1] == 1
    assert mapped["ledger_transactions"][0][2] == 1


def check_sqlite_transfer(transfer):
    fks = transfer.foreign_keys(SOURCE_CONSTRAINTS)
    pks = transfer.primary_keys(SOURCE_CONSTRAINTS)
    original = transfer.source_rows
    transfer.source_rows = lambda _url, table, _columns: SOURCE_ROWS[table]
    try:
        with tempfile.TemporaryDirectory() as temporary:
            target = pathlib.Path(temporary) / "target.db"
            connection = sqlite3.connect(target)
            connection.executescript(DESTINATION_TABLES)
            connection.close()
            with contextlib.redirect_stdout(io.StringIO()):
                result = transfer.transfer_sqlite(
                    str(target), "unused", SOURCE_COLUMNS,
                    SOURCE_CONSTRAINTS, False)
            assert result == 0, result
            connection = sqlite3.connect(target)
            try:
                assert connection.execute(
                    "SELECT favorite_card_code FROM members").fetchone() == (
                        "card-code-1",)
                assert connection.execute(
                    "SELECT card_code FROM achievements").fetchone() == (
                        "card-code-1",)
                assert connection.execute(
                    "SELECT CAST(reference_id AS TEXT) FROM ledger_transactions"
                ).fetchone() == ("1",)
                assert connection.execute(
                    "SELECT count(*) FROM reward_grants").fetchone() == (1,)
                assert connection.execute(
                    "PRAGMA foreign_key_check").fetchall() == []
            finally:
                connection.close()
    finally:
        transfer.source_rows = original
    assert pks["members"] == ["id"]
    assert fks


def main():
    transfer = load_transfer()
    check_map_value(transfer)
    check_prepare(transfer)
    check_sqlite_transfer(transfer)
    print("transfer-db regression checks passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
