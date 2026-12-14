#!/usr/bin/env python3
"""Copy a legacy UUID-keyed PostgreSQL database into the integer-keyed
PostgreSQL/SQLite schema used by the dual-backend server.

The destination must have the new schema applied and be otherwise empty.
Reference rows inserted by the migration are replaced with the source rows.

    python scripts/transfer-db.py --from postgresql://... --to runtime-data/dcms.db

The source and destination must use the same DCMS_MFA_KEY, because MFA secrets
and audit signatures are copied verbatim.
"""
from __future__ import annotations

import argparse
import datetime as dt
import json
import os
import pathlib
import re
import shutil
import sqlite3
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PSQL = r"C:\Program Files\PostgreSQL\18\bin\psql.exe"

POLYMORPHIC = {
    ("audit_events", "reference_id"): "reference_type",
    ("ledger_transactions", "reference_id"): "reference_type",
    ("deadline_suspensions", "reference_id"): "reference_type",
    ("evidence_items", "association_id"): "association_type",
    ("evidence_uploads", "association_id"): "association_type",
    ("notifications", "reference_id"): "reference_type",
    ("xp_events", "reference_id"): "reference_type",
    ("fragment_events", "reference_id"): "reference_type",
    ("verified_experience_events", "reference_id"): "reference_type",
    ("escrows", "reference_id"): "reference_type",
    ("card_instances", "acquisition_reference"): "acquired_via",
}

TYPE_TO_TABLE = {
    "member": "members",
    "organization": "organizations",
    "organization_settings": "organizations",
    "order": "orders",
    "trade": "trades",
    "market": "markets",
    "wallet": "wallets",
    "transaction": "ledger_transactions",
    "ledger_transaction": "ledger_transactions",
    "card_definition": "card_definitions",
    "card_instance": "card_instances",
    "card_listing": "card_listings",
    "bounty": "bounties",
    "submission": "submissions",
    "asset": "assets",
    "acquisition": "asset_acquisitions",
    "disposal": "asset_disposals",
    "auction": "auctions",
    "proposal": "monetary_proposals",
    "complaint": "complaints",
    "sanction": "member_sanctions",
    "evidence": "evidence_items",
    "evidence_item": "evidence_items",
    "evidence_upload": "evidence_uploads",
    "game_action": "game_actions",
    "game_session": "game_sessions",
    "pull": "archive_pulls",
    "archive_pull": "archive_pulls",
    "xp_event": "xp_events",
    "print_order": "print_orders",
    "print_edition": "print_editions",
    "service_order": "service_orders",
    "service_listing": "service_listings",
    "disclosure": "disclosures",
    "complaint_resolution": "complaints",
    "reward_grant": "reward_grants",
    "bounty_claim": "bounty_claims",
}

UUID_PATTERN = re.compile(
    r"^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-"
    r"[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$")


def psql_json(url: str, sql: str):
    binary = shutil.which("psql")
    if not binary and os.path.exists(PSQL):
        binary = PSQL
    if not binary:
        raise SystemExit("psql is required")
    result = subprocess.run([binary, url, "-tAc", sql],
                            capture_output=True, text=True, encoding="utf-8")
    if result.returncode != 0:
        raise SystemExit(result.stderr.strip())
    payload = result.stdout.strip()
    return json.loads(payload) if payload else []


def load_source(url: str):
    columns = psql_json(url, """
        SELECT json_agg(x) FROM (
          SELECT table_name AS "table", column_name AS "column",
                 data_type AS "type", udt_name AS "udt"
          FROM information_schema.columns
          WHERE table_schema = 'public'
          ORDER BY table_name, ordinal_position
        ) x;
    """)
    constraints = psql_json(url, """
        SELECT json_agg(json_build_object(
                 'table', rel.relname, 'name', c.conname,
                 'type', c.contype, 'def', pg_get_constraintdef(c.oid)))
        FROM pg_constraint c
        JOIN pg_class rel ON rel.oid = c.conrelid
        JOIN pg_namespace n ON n.oid = rel.relnamespace
        WHERE n.nspname = 'public';
    """)
    return columns, constraints


def primary_keys(constraints):
    result = {}
    for item in constraints:
        if item["type"] != "p":
            continue
        match = re.match(r"PRIMARY KEY \((.+)\)", item["def"])
        if not match:
            continue
        result[item["table"]] = [
            part.strip().strip('"') for part in match.group(1).split(",")]
    return result


def foreign_keys(constraints):
    result = []
    for item in constraints:
        if item["type"] != "f":
            continue
        match = re.match(
            r"FOREIGN KEY \((.+)\) REFERENCES ([\w.]+)\((.+)\)", item["def"])
        if not match:
            continue
        columns = [part.strip().strip('"')
                   for part in match.group(1).split(",")]
        target = match.group(2).split(".")[-1].strip('"')
        result.append((item["table"], columns[0], target))
    return result


def ordered_tables(tables, fks):
    depends = {table: set() for table in tables}
    for table, _column, target in fks:
        if table in depends and target in depends and table != target:
            depends[table].add(target)
    ordered, remaining = [], set(tables)
    while remaining:
        ready = sorted(table for table in remaining
                       if not (depends[table] & remaining))
        if not ready:
            ordered.extend(sorted(remaining))
            break
        ordered.extend(ready)
        remaining.difference_update(ready)
    return ordered


def source_rows(url: str, table: str, columns):
    numeric = [column["column"] for column in columns
               if column["type"] == "numeric"]
    select = []
    for column in columns:
        name = column["column"]
        if name in numeric:
            select.append(f'"{name}"::text AS "{name}"')
        else:
            select.append(f'"{name}"')
    sql = (f'SELECT COALESCE(json_agg(row_to_json(x)), \'[]\') FROM '
           f'(SELECT {", ".join(select)} FROM "{table}") x')
    payload = psql_json(url, sql)
    return payload if isinstance(payload, list) else []


def normalize_timestamp(value):
    if not isinstance(value, str):
        return value
    try:
        parsed = dt.datetime.fromisoformat(value.replace("Z", "+00:00"))
    except ValueError:
        return value
    if parsed.tzinfo is None:
        parsed = parsed.replace(tzinfo=dt.timezone.utc)
    return parsed.astimezone(dt.timezone.utc).strftime(
        "%Y-%m-%dT%H:%M:%S.") + f"{parsed.microsecond // 1000:03d}Z"


def normalize(value, column, sqlite_type):
    if value is None:
        return None
    if isinstance(value, bool):
        return 1 if value else 0
    if isinstance(value, (dict, list)):
        return json.dumps(value, ensure_ascii=False, separators=(",", ":"))
    if sqlite_type and "timestamp" in sqlite_type.lower():
        return normalize_timestamp(value)
    return value


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--from", dest="source", required=True)
    parser.add_argument("--to", dest="target", required=True)
    parser.add_argument("--dry-run", action="store_true")
    arguments = parser.parse_args()

    if not os.path.exists(arguments.target):
        raise SystemExit("destination does not exist; run --migrate first")
    columns, constraints = load_source(arguments.source)
    by_table = {}
    for column in columns:
        by_table.setdefault(column["table"], []).append(column)
    pks = primary_keys(constraints)
    fks = foreign_keys(constraints)
    fk_map = {}
    for table, column, target in fks:
        fk_map[(table, column)] = target

    connection = sqlite3.connect(arguments.target)
    connection.execute("PRAGMA foreign_keys=OFF")
    destination = {}
    for (table,) in connection.execute(
            "SELECT name FROM sqlite_master WHERE type='table'"):
        destination[table] = [
            row[1] for row in connection.execute(f'PRAGMA table_info("{table}")')]

    tables = [table for table in by_table
              if table in destination and table != "schema_migrations"]
    id_maps = {}
    rows_by_table = {}
    for table in ordered_tables(tables, fks):
        rows = source_rows(arguments.source, table, by_table[table])
        rows_by_table[table] = rows
        pk = pks.get(table, [])
        if len(pk) == 1:
            source_pk = next((column for column in by_table[table]
                              if column["column"] == pk[0]), None)
            if source_pk and source_pk["udt"] == "uuid":
                id_maps[table] = {
                    str(row[pk[0]]): index + 1
                    for index, row in enumerate(rows)}

    for table in ordered_tables(tables, fks):
        rows = rows_by_table[table]
        pk = pks.get(table, [])
        destination_columns = destination[table]
        source_names = {column["column"] for column in by_table[table]}
        usable = [name for name in destination_columns
                  if name in source_names or name in pk]
        if not usable:
            print(f"skip   {table} (no shared columns)")
            continue
        if not arguments.dry_run:
            connection.execute(f'DELETE FROM "{table}"')
        inserted = 0
        for row in rows:
            values = []
            for name in usable:
                value = row.get(name)
                source_column = next(
                    (column for column in by_table[table]
                     if column["column"] == name), None)
                if name in pk and table in id_maps:
                    value = id_maps[table].get(str(value))
                elif (table, name) in fk_map and isinstance(value, str):
                    target_map = id_maps.get(fk_map[(table, name)])
                    if target_map is not None:
                        value = target_map.get(value, None)
                elif isinstance(value, str) and UUID_PATTERN.match(value):
                    type_column = POLYMORPHIC.get((table, name))
                    reference_type = row.get(type_column, "") if type_column else ""
                    target = TYPE_TO_TABLE.get(str(reference_type).lower())
                    if target and target in id_maps:
                        value = id_maps[target].get(value)
                values.append(normalize(
                    value, name,
                    source_column["type"] if source_column else ""))
            if arguments.dry_run:
                inserted += 1
                continue
            placeholders = ", ".join("?" for _ in usable)
            listed = ", ".join(f'"{name}"' for name in usable)
            connection.execute(
                f'INSERT INTO "{table}" ({listed}) VALUES ({placeholders})',
                values)
            inserted += 1
        if not arguments.dry_run:
            connection.commit()
        print(f"copy   {table:<40} {inserted:>6}")

    if not arguments.dry_run:
        connection.execute("PRAGMA foreign_keys=ON")
        violations = list(connection.execute("PRAGMA foreign_key_check"))
        connection.commit()
        if violations:
            print(f"foreign key violations: {len(violations)}", file=sys.stderr)
            for violation in violations[:20]:
                print(violation, file=sys.stderr)
            connection.close()
            return 1
        print("foreign key check: ok")
    connection.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
