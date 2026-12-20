#!/usr/bin/env python3
"""Restore a PostgreSQL dump into a scratch database and start a second server.

    python scripts/restore-drill.py
"""
from __future__ import annotations

import os
import pathlib
import shutil
import sqlite3
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request
import uuid

ROOT = pathlib.Path(__file__).resolve().parents[1]
TEMP_DUMP = ROOT / ".local" / "restore-drill.dump"


def read_database_url():
    if os.environ.get("DCMS_DATABASE_URL"):
        return os.environ["DCMS_DATABASE_URL"]
    try:
        for line in (ROOT / ".env").read_text(encoding="utf-8").splitlines():
            if line.startswith("DCMS_DATABASE_URL="):
                return line.split("=", 1)[1].strip()
    except OSError:
        pass
    raise RuntimeError("DCMS_DATABASE_URL is unavailable")


def psql_environment(database_url):
    parsed = urllib.parse.urlsplit(database_url)
    environment = dict(os.environ)
    if parsed.password:
        environment["PGPASSWORD"] = urllib.parse.unquote(parsed.password)
    return parsed, environment


def tool(name):
    binary = shutil.which(name)
    if not binary:
        raise RuntimeError(f"{name} is required")
    return binary


def connection_arguments(parsed):
    return [
        "-h",
        parsed.hostname or "127.0.0.1",
        "-p",
        str(parsed.port or 5432),
        "-U",
        urllib.parse.unquote(parsed.username or ""),
    ]


def run(command, environment):
    result = subprocess.run(
        command,
        capture_output=True,
        text=True,
        timeout=300,
        env=environment,
    )
    if result.returncode != 0:
        raise RuntimeError(
            " ".join(command) + " failed: " + (result.stderr or result.stdout)
        )
    return result.stdout.strip()


def count_rows(database_url, table):
    parsed, environment = psql_environment(database_url)
    return run(
        [
            tool("psql"),
            "-w",
            "-v",
            "ON_ERROR_STOP=1",
            "-tAc",
            f"SELECT count(*) FROM {table}",
            *connection_arguments(parsed),
            "-d",
            parsed.path.lstrip("/"),
        ],
        environment,
    )


def wait_for_health(url, process):
    for _ in range(60):
        if process.poll() is not None:
            raise RuntimeError("the restored server exited before becoming ready")
        try:
            with urllib.request.urlopen(url, timeout=2) as response:
                if response.status == 200:
                    return
        except (urllib.error.URLError, TimeoutError):
            time.sleep(0.5)
    raise RuntimeError("the restored server did not become healthy")


def read_database_path():
    if os.environ.get("DCMS_DATABASE_PATH"):
        return os.environ["DCMS_DATABASE_PATH"]
    try:
        for line in (ROOT / ".env").read_text(encoding="utf-8").splitlines():
            if line.startswith("DCMS_DATABASE_PATH="):
                return line.split("=", 1)[1].strip()
    except OSError:
        pass
    return ""


def sqlite_count(path, table):
    connection = sqlite3.connect(path)
    try:
        return connection.execute(f"SELECT count(*) FROM {table}").fetchone()[0]
    finally:
        connection.close()


def sql_string(value):
    return "'" + value.replace("'", "''") + "'"


def sqlite_restore(database_path):
    backup = ROOT / ".local" / "restore-drill.sqlite"
    backup.parent.mkdir(parents=True, exist_ok=True)
    for suffix in ("", "-wal", "-shm"):
        candidate = pathlib.Path(str(backup) + suffix)
        if candidate.exists():
            candidate.unlink()
    binary = shutil.which("sqlite3")
    if not binary:
        candidate = r"C:\msys64\ucrt64\bin\sqlite3.exe"
        if os.path.exists(candidate):
            binary = candidate
    if not binary:
        raise RuntimeError("sqlite3 is required")
    run([binary, database_path,
         f"VACUUM INTO {sql_string(backup.as_posix())}"], dict(os.environ))

    tables = ["members", "ledger_entries", "evidence_items", "audit_events"]
    comparisons = {}
    for table in tables:
        source = sqlite_count(database_path, table)
        restored = sqlite_count(str(backup), table)
        if source != restored:
            raise RuntimeError(
                f"{table} count differs after restore: {source} != {restored}")
        comparisons[table] = source

    server_binary = ROOT / "build" / "dev" / (
        "dcms-server.exe" if sys.platform == "win32" else "dcms-server")
    environment = dict(os.environ)
    environment.pop("DCMS_DATABASE_URL", None)
    environment.update({
        "DCMS_DATABASE_PATH": str(backup),
        "DCMS_LISTEN_ADDRESS": "127.0.0.1",
        "DCMS_LISTEN_PORT": "18081",
        "DCMS_ENV": "test",
        "DCMS_COOKIE_SECURE": "false",
    })
    server = subprocess.Popen(
        [str(server_binary)], cwd=ROOT, env=environment,
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        wait_for_health("http://127.0.0.1:18081/api/v1/health", server)
        print(f"backed up {database_path} to {backup} and started a second server")
        for table, count in comparisons.items():
            print(f"  {table}: {count} rows match")
        print("RESTORE DRILL PASSED")
        return 0
    finally:
        server.terminate()
        try:
            server.wait(timeout=10)
        except subprocess.TimeoutExpired:
            server.kill()


def main():
    database_path = read_database_path()
    if database_path:
        return sqlite_restore(database_path)
    database_url = read_database_url()
    parsed, environment = psql_environment(database_url)
    scratch_name = "dcms_restore_" + uuid.uuid4().hex[:8]
    scratch_url = urllib.parse.urlunsplit(
        (
            parsed.scheme,
            parsed.netloc,
            "/" + scratch_name,
            "",
            "",
        )
    )
    scratch_parsed, scratch_environment = psql_environment(scratch_url)
    server = None
    try:
        run(
            [
                tool("createdb"),
                *connection_arguments(parsed),
                scratch_name,
            ],
            environment,
        )
        TEMP_DUMP.parent.mkdir(parents=True, exist_ok=True)
        run(
            [
                tool("pg_dump"),
                "--format=custom",
                "--no-owner",
                "--no-privileges",
                "--file",
                str(TEMP_DUMP),
                *connection_arguments(parsed),
                "-d",
                parsed.path.lstrip("/"),
            ],
            environment,
        )
        run(
            [
                tool("pg_restore"),
                "--no-owner",
                "--no-privileges",
                "--dbname",
                scratch_name,
                *connection_arguments(scratch_parsed),
                str(TEMP_DUMP),
            ],
            environment,
        )

        tables = ["members", "ledger_entries", "evidence_items", "audit_events"]
        comparisons = {}
        for table in tables:
            source = count_rows(database_url, table)
            restored = count_rows(scratch_url, table)
            if source != restored:
                raise RuntimeError(
                    f"{table} count differs after restore: {source} != {restored}"
                )
            comparisons[table] = int(source)

        binary = ROOT / "build" / "dev" / (
            "dcms-server.exe" if sys.platform == "win32" else "dcms-server"
        )
        server_environment = dict(os.environ)
        server_environment.update(
            {
                "DCMS_DATABASE_URL": scratch_url,
                "DCMS_LISTEN_ADDRESS": "127.0.0.1",
                "DCMS_LISTEN_PORT": "18081",
                "DCMS_ENV": "test",
                "DCMS_COOKIE_SECURE": "false",
            }
        )
        server = subprocess.Popen(
            [str(binary)],
            cwd=ROOT,
            env=server_environment,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        wait_for_health("http://127.0.0.1:18081/api/v1/health", server)
        print(f"restored database {scratch_name} and started a second server")
        for table, count in comparisons.items():
            print(f"  {table}: {count} rows match")
        print("RESTORE DRILL PASSED")
        return 0
    finally:
        if server is not None:
            server.terminate()
            try:
                server.wait(timeout=10)
            except subprocess.TimeoutExpired:
                server.kill()
        try:
            run(
                [
                    tool("dropdb"),
                    *connection_arguments(parsed),
                    "--if-exists",
                    scratch_name,
                ],
                environment,
            )
        except Exception:
            pass
        TEMP_DUMP.unlink(missing_ok=True)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as error:  # noqa: BLE001
        print(f"RESTORE DRILL FAILED: {error}", file=sys.stderr)
        sys.exit(1)
