#!/usr/bin/env python3
"""Copy a legacy UUID-keyed PostgreSQL database into the integer-keyed
PostgreSQL/SQLite schema used by the dual-backend server.

The destination must have the new schema applied and be otherwise empty.
Reference rows inserted by the migration are replaced with the source rows.

    python scripts/transfer-db.py --from postgresql://... --to runtime-data/dcms.db
    python scripts/transfer-db.py --from postgresql://... --to postgresql://...

The source and destination must use the same DCMS_MFA_KEY, because MFA secrets
are copied unchanged. Audit event hashes are recomputed for the remapped
integer identities; legacy audit snapshots are copied unchanged and warned
about.
"""
from __future__ import annotations

import argparse
import datetime as dt
import hashlib
import json
import os
import pathlib
import re
import shutil
import sqlite3
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
PSQL = r"C:\Program Files\PostgreSQL\18\bin\psql.exe"

REFERENCE_TABLES = {
    "roles",
    "mastery_tracks",
    "mastery_stages",
    "archive_collections",
    "card_definitions",
    "achievements",
    "procurement_categories",
    "atlas_regions",
    "atlas_challenges",
    "atlas_chapters",
}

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


def qident(name: str) -> str:
    return '"' + name.replace('"', '""') + '"'


def sql_string(value: str) -> str:
    return "'" + value.replace("'", "''") + "'"


def psql_binary() -> str:
    binary = shutil.which("psql")
    if not binary and os.path.exists(PSQL):
        binary = PSQL
    if not binary:
        raise SystemExit("psql is required")
    return binary


def psql_json(url: str, sql: str):
    result = subprocess.run(
        [psql_binary(), "-X", url, "-tAc", sql],
        capture_output=True, text=True, encoding="utf-8")
    if result.returncode != 0:
        raise SystemExit(result.stderr.strip())
    payload = result.stdout.strip()
    return json.loads(payload) if payload else []


def psql_run_file(url: str, path: str) -> None:
    result = subprocess.run(
        [psql_binary(), "-X", "-q", "-v", "ON_ERROR_STOP=1", "-f", path, url],
        capture_output=True, text=True, encoding="utf-8")
    if result.returncode != 0:
        message = result.stderr.strip() or result.stdout.strip()
        raise SystemExit(message)


def load_metadata(url: str):
    columns = psql_json(url, """
        SELECT COALESCE(json_agg(x), '[]') FROM (
          SELECT table_name AS "table", column_name AS "column",
                 data_type AS "type", udt_name AS "udt"
          FROM information_schema.columns
          WHERE table_schema = 'public'
          ORDER BY table_name, ordinal_position
        ) x;
    """)
    constraints = psql_json(url, """
        SELECT COALESCE(json_agg(json_build_object(
                 'table', rel.relname, 'name', c.conname,
                 'type', c.contype, 'def', pg_get_constraintdef(c.oid))), '[]')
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
        target_columns = [part.strip().strip('"')
                          for part in match.group(3).split(",")]
        result.extend(
            (item["table"], column, target, target_column)
            for column, target_column in zip(columns, target_columns))
    return result


def ordered_tables(tables, fks):
    depends = {table: set() for table in tables}
    for table, _column, target, _target_column in fks:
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


def normalize(value, sqlite_type):
    if value is None:
        return None
    if isinstance(value, bool):
        return 1 if value else 0
    if isinstance(value, (dict, list)):
        return json.dumps(value, ensure_ascii=False, separators=(",", ":"))
    if sqlite_type and "timestamp" in sqlite_type.lower():
        return normalize_timestamp(value)
    return value


def pg_literal(value) -> str:
    if value is None:
        return "NULL"
    if isinstance(value, bool):
        return "TRUE" if value else "FALSE"
    if isinstance(value, (int, float)):
        return str(value)
    if isinstance(value, (dict, list)):
        value = json.dumps(value, ensure_ascii=False, separators=(",", ":"))
    return sql_string(str(value))


def map_value(table, name, value, row, pk, id_maps, global_map, fk_map):
    if name in pk and table in id_maps:
        mapped = id_maps[table].get(str(value))
        if mapped is not None:
            return mapped
    if (table, name) in fk_map and isinstance(value, str):
        target, _target_column = fk_map[(table, name)]
        if target in id_maps:
            mapped = id_maps[target].get(value)
            if mapped is not None:
                return mapped
    if isinstance(value, str) and UUID_PATTERN.match(value):
        type_column = POLYMORPHIC.get((table, name))
        reference_type = row.get(type_column, "") if type_column else ""
        target = TYPE_TO_TABLE.get(str(reference_type).lower())
        if target in id_maps:
            mapped = id_maps[target].get(value)
            if mapped is not None:
                return mapped
        if value in global_map:
            return global_map[value]
    return value


def prepare(source_url, tables, source_columns, source_pks, fks,
            destination_columns):
    by_table = {}
    for column in source_columns:
        by_table.setdefault(column["table"], []).append(column)
    columns_by_table = {
        column["table"]: {column["column"]: column
                          for column in by_table.get(column["table"], [])}
        for column in source_columns
    }
    order = ordered_tables(tables, fks)
    fk_columns = {(table, column) for table, column, _target, _tcol in fks}
    rows_by_table = {}
    id_maps = {}
    for table in order:
        rows = source_rows(source_url, table, by_table[table])
        rows_by_table[table] = rows
        pk = source_pks.get(table, [])
        if len(pk) == 1 and (table, pk[0]) not in fk_columns:
            source_pk = next((column for column in by_table[table]
                              if column["column"] == pk[0]), None)
            if source_pk and source_pk["udt"] == "uuid":
                id_maps[table] = {
                    str(row[pk[0]]): index + 1
                    for index, row in enumerate(rows)}

    fk_map = {}
    for table, column, target, target_column in fks:
        target_pk = source_pks.get(target, [])
        mapped = target if (
            target in id_maps and len(target_pk) == 1
            and target_column == target_pk[0]) else None
        fk_map[(table, column)] = (mapped, target_column)

    global_map = {}
    for mapping in id_maps.values():
        global_map.update(mapping)

    mapped = {}
    usable_by_table = {}
    for table in order:
        pk = source_pks.get(table, [])
        source_names = set(columns_by_table[table])
        usable = [name for name in destination_columns.get(table, [])
                  if name in source_names or name in pk]
        usable_by_table[table] = usable
        mapped_rows = []
        for row in rows_by_table[table]:
            values = []
            for name in usable:
                value = row.get(name)
                value = map_value(table, name, value, row, pk, id_maps,
                                  global_map, fk_map)
                values.append(value)
            mapped_rows.append(values)
        mapped[table] = mapped_rows
    return order, usable_by_table, mapped, columns_by_table


def rechain_audit_events(mapped, usable_by_table) -> None:
    if "audit_events" not in mapped:
        return
    usable = usable_by_table["audit_events"]
    columns = {name: index for index, name in enumerate(usable)}
    required = {"organization_id", "seq", "actor_member_id", "event_type",
                "reference_type", "reference_id", "occurred_at_text",
                "payload_text", "prev_hash", "hash"}
    if not required.issubset(columns):
        return

    def text(values, name):
        value = values[columns[name]]
        return "" if value is None else str(value)

    groups = {}
    for values in mapped["audit_events"]:
        groups.setdefault(text(values, "organization_id"), []).append(values)
    heads = {}
    for organization_id, rows in groups.items():
        rows.sort(key=lambda values: int(values[columns["seq"]]))
        previous = "0" * 64
        for values in rows:
            digest = hashlib.sha256(("|".join((
                previous,
                organization_id,
                text(values, "seq"),
                text(values, "actor_member_id"),
                text(values, "event_type"),
                text(values, "reference_type"),
                text(values, "reference_id"),
                text(values, "occurred_at_text"),
                text(values, "payload_text"),
            ))).encode("utf-8")).hexdigest()
            values[columns["prev_hash"]] = previous
            values[columns["hash"]] = digest
            previous = digest
        heads[organization_id] = (int(text(rows[-1], "seq")), previous)

    if "audit_heads" not in mapped:
        return
    head_columns = {name: index
                    for index, name in enumerate(usable_by_table["audit_heads"])}
    if not {"organization_id", "last_seq", "last_hash"}.issubset(head_columns):
        return
    for values in mapped["audit_heads"]:
        organization_id = str(values[head_columns["organization_id"]])
        if organization_id in heads:
            seq, digest = heads[organization_id]
            values[head_columns["last_seq"]] = seq
            values[head_columns["last_hash"]] = digest

    snapshots = mapped.get("audit_snapshots", [])
    if snapshots:
        print(
            f"warning: {len(snapshots)} legacy audit snapshot(s) copied; "
            "their signatures cover the old UUID chain and must be "
            "re-created or treated as historical", file=sys.stderr)


def ensure_fresh_sqlite(connection, tables):
    for table in tables:
        if table in REFERENCE_TABLES:
            continue
        count = connection.execute(
            f"SELECT COUNT(*) FROM {qident(table)}").fetchone()[0]
        if count:
            raise SystemExit(
                f"destination table {table} is not empty; "
                "use a freshly migrated database")


def ensure_fresh_postgres(target_url, tables):
    checks = [
        f"SELECT {sql_string(table)} AS table_name, COUNT(*) AS row_count "
        f"FROM {qident(table)}"
        for table in tables if table not in REFERENCE_TABLES
    ]
    if not checks:
        return
    query = (
        "SELECT COALESCE(json_agg(x), '[]') FROM ("
        + " UNION ALL ".join(checks)
        + ") x WHERE row_count > 0"
    )
    occupied = psql_json(target_url, query)
    if occupied:
        names = ", ".join(item["table_name"] for item in occupied[:10])
        raise SystemExit(
            f"destination tables are not empty ({names}); "
            "use a freshly migrated database")


def transfer_sqlite(target, source_url, columns, constraints, dry_run):
    if not os.path.exists(target):
        raise SystemExit("destination does not exist; run --migrate first")
    destination_columns = {}
    connection = sqlite3.connect(target)
    try:
        for (table,) in connection.execute(
                "SELECT name FROM sqlite_master WHERE type='table'"):
            destination_columns[table] = [
                row[1] for row in connection.execute(
                    f'PRAGMA table_info("{table}")')]
        if "organizations" not in destination_columns:
            raise SystemExit(
                "destination does not have the migrated schema; "
                "run --migrate first")

        by_table = {}
        for column in columns:
            by_table.setdefault(column["table"], []).append(column)
        pks = primary_keys(constraints)
        fks = foreign_keys(constraints)
        tables = [table for table in by_table
                  if table in destination_columns
                  and table != "schema_migrations"]
        order, usable_by_table, mapped, source_columns = prepare(
            source_url, tables, columns, pks, fks, destination_columns)
        rechain_audit_events(mapped, usable_by_table)
        ensure_fresh_sqlite(connection, order)

        if dry_run:
            for table in order:
                print(f"copy   {table:<40} {len(mapped[table]):>6}")
            return 0

        triggers = list(connection.execute(
            "SELECT name, sql FROM sqlite_master "
            "WHERE type='trigger' AND sql IS NOT NULL"))
        connection.execute("PRAGMA foreign_keys=OFF")
        connection.execute("BEGIN IMMEDIATE")
        try:
            for name, _sql in triggers:
                connection.execute(f"DROP TRIGGER IF EXISTS {qident(name)}")
            for table in reversed(order):
                connection.execute(f"DELETE FROM {qident(table)}")
            for table in order:
                usable = usable_by_table[table]
                if not usable:
                    continue
                listed = ", ".join(qident(name) for name in usable)
                placeholders = ", ".join("?" for _ in usable)
                insert_sql = (
                    f"INSERT INTO {qident(table)} ({listed}) "
                    f"VALUES ({placeholders})")
                for values in mapped[table]:
                    source_names = source_columns[table]
                    normalized = [
                        normalize(value, source_names[name]["type"])
                        for name, value in zip(usable, values)
                    ]
                    connection.execute(insert_sql, normalized)
            for _name, sql in triggers:
                connection.execute(sql)
            violations = list(connection.execute("PRAGMA foreign_key_check"))
            if violations:
                print(f"foreign key violations: {len(violations)}",
                      file=sys.stderr)
                for violation in violations[:20]:
                    print(violation, file=sys.stderr)
                connection.execute("ROLLBACK")
                return 1
            connection.execute("COMMIT")
        except Exception:
            connection.execute("ROLLBACK")
            raise
        connection.execute("PRAGMA foreign_keys=ON")
        for table in order:
            print(f"copy   {table:<40} {len(mapped[table]):>6}")
        print("foreign key check: ok")
        return 0
    finally:
        connection.close()


def load_postgres_user_triggers(target_url, tables):
    triggers = psql_json(target_url, """
        SELECT COALESCE(json_agg(json_build_object(
                 'table', c.relname, 'name', t.tgname,
                 'mode', t.tgenabled)), '[]')
        FROM pg_trigger t
        JOIN pg_class c ON c.oid = t.tgrelid
        JOIN pg_namespace n ON n.oid = c.relnamespace
        WHERE n.nspname = 'public'
          AND NOT t.tgisinternal
          AND t.tgconstraint = 0
          AND t.tgenabled <> 'D';
    """)
    allowed = set(tables)
    return [item for item in triggers if item["table"] in allowed]


def reset_postgres_sequences(order, destination_pks, destination_types):
    lines = []
    for table in order:
        pk = destination_pks.get(table, [])
        if len(pk) != 1:
            continue
        column = pk[0]
        column_type = destination_types.get(table, {}).get(column, "")
        if not any(token in column_type.lower()
                   for token in ("int", "serial")):
            continue
        sequence = (f"pg_get_serial_sequence("
                    f"{sql_string('public.' + qident(table))}, "
                    f"{sql_string(column)})")
        lines.append(
            f"SELECT setval({sequence}, "
            f"COALESCE((SELECT MAX({qident(column)}) "
            f"FROM {qident(table)}), 1), "
            f"EXISTS (SELECT 1 FROM {qident(table)})) "
            f"WHERE {sequence} IS NOT NULL;"
        )
    return lines


def transfer_postgres(target_url, source_url, columns, constraints, dry_run):
    destination_columns, destination_constraints = load_metadata(target_url)
    destination_by_table = {}
    for column in destination_columns:
        destination_by_table.setdefault(
            column["table"], []).append(column["column"])
    if "organizations" not in destination_by_table:
        raise SystemExit(
            "destination does not have the migrated schema; "
            "run --migrate first")

    by_table = {}
    for column in columns:
        by_table.setdefault(column["table"], []).append(column)
    pks = primary_keys(constraints)
    fks = foreign_keys(constraints)
    tables = [table for table in by_table
              if table in destination_by_table
              and table != "schema_migrations"]
    order, usable_by_table, mapped, _source_columns = prepare(
        source_url, tables, columns, pks, fks, destination_by_table)
    rechain_audit_events(mapped, usable_by_table)
    ensure_fresh_postgres(target_url, order)

    if dry_run:
        for table in order:
            print(f"copy   {table:<40} {len(mapped[table]):>6}")
        return 0

    destination_pks = primary_keys(destination_constraints)
    destination_types = {}
    for column in destination_columns:
        destination_types.setdefault(
            column["table"], {})[column["column"]] = column["type"]
    triggers = load_postgres_user_triggers(target_url, order)
    order_set = set(order)
    foreign_key_constraints = [
        item for item in destination_constraints
        if item["type"] == "f" and item["table"] in order_set
    ]

    handle = tempfile.NamedTemporaryFile(
        mode="w", suffix=".sql", delete=False, encoding="utf-8")
    try:
        with handle:
            handle.write("SET client_min_messages = warning;\n")
            handle.write("BEGIN;\n")
            handle.write("SET LOCAL standard_conforming_strings = on;\n")
            for item in foreign_key_constraints:
                handle.write(
                    f"ALTER TABLE {qident(item['table'])} "
                    f"DROP CONSTRAINT {qident(item['name'])};\n")
            for trigger in triggers:
                handle.write(
                    f"ALTER TABLE {qident(trigger['table'])} "
                    f"DISABLE TRIGGER {qident(trigger['name'])};\n")
            for table in reversed(order):
                handle.write(f"DELETE FROM {qident(table)};\n")
            for table in order:
                usable = usable_by_table[table]
                if not usable:
                    continue
                listed = ", ".join(qident(name) for name in usable)
                for values in mapped[table]:
                    literals = ", ".join(pg_literal(value) for value in values)
                    handle.write(
                        f"INSERT INTO {qident(table)} ({listed}) "
                        f"VALUES ({literals});\n")
            for line in reset_postgres_sequences(
                    order, destination_pks, destination_types):
                handle.write(line + "\n")
            handle.write("SET CONSTRAINTS ALL IMMEDIATE;\n")
            for trigger in triggers:
                enable = ("ENABLE ALWAYS TRIGGER"
                          if trigger.get("mode") == "A"
                          else "ENABLE TRIGGER")
                handle.write(
                    f"ALTER TABLE {qident(trigger['table'])} "
                    f"{enable} {qident(trigger['name'])};\n")
            for item in foreign_key_constraints:
                handle.write(
                    f"ALTER TABLE {qident(item['table'])} "
                    f"ADD CONSTRAINT {qident(item['name'])} {item['def']};\n")
            handle.write("SET CONSTRAINTS ALL IMMEDIATE;\n")
            handle.write("COMMIT;\n")
        psql_run_file(target_url, handle.name)
    finally:
        try:
            os.unlink(handle.name)
        except OSError:
            pass

    for table in order:
        print(f"copy   {table:<40} {len(mapped[table]):>6}")
    print("foreign key check: ok")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--from", dest="source", required=True)
    parser.add_argument("--to", dest="target", required=True)
    parser.add_argument("--dry-run", action="store_true")
    arguments = parser.parse_args()

    columns, constraints = load_metadata(arguments.source)
    if arguments.target.startswith(("postgresql://", "postgres://")):
        return transfer_postgres(
            arguments.target, arguments.source, columns, constraints,
            arguments.dry_run)
    return transfer_sqlite(
        arguments.target, arguments.source, columns, constraints,
        arguments.dry_run)


if __name__ == "__main__":
    sys.exit(main())
