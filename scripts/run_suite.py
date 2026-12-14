#!/usr/bin/env python3
"""Run one HTTP suite against a freshly migrated and seeded SQLite database.

    python scripts/run_suite.py scripts/archive-test.py
"""
from __future__ import annotations

import argparse
import os
import pathlib
import subprocess
import sys
import time
import urllib.error
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent.parent
BINARY = ROOT / "build" / "dev" / (
    "dcms-server.exe" if os.name == "nt" else "dcms-server")
DATABASE = ROOT / ".local" / "suite.db"
PORT = "8090"


def run(command, env, **kwargs):
    return subprocess.run(command, env=env, cwd=str(ROOT), **kwargs)


def wait_for_health(timeout=30):
    deadline = time.time() + timeout
    url = f"http://127.0.0.1:{PORT}/api/v1/health"
    while time.time() < deadline:
        try:
            with urllib.request.urlopen(url, timeout=2) as response:
                if response.status == 200:
                    return True
        except (urllib.error.URLError, OSError):
            pass
        time.sleep(0.5)
    return False


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("suite")
    parser.add_argument("--keep", action="store_true")
    arguments = parser.parse_args()

    for suffix in ("", "-wal", "-shm"):
        candidate = pathlib.Path(str(DATABASE) + suffix)
        if candidate.exists():
            candidate.unlink()

    env = os.environ.copy()
    env["DCMS_DATABASE_PATH"] = str(DATABASE)
    env["DCMS_LISTEN_PORT"] = PORT
    env["DCMS_DISABLE_RATE_LIMIT"] = "1"
    env["DCMS_ENV"] = "test"

    if run([str(BINARY), "--migrate"], env).returncode != 0:
        print("migration failed", file=sys.stderr)
        return 2
    if run([str(BINARY), "--seed-dev"], env).returncode != 0:
        print("seed failed", file=sys.stderr)
        return 2

    log_path = ROOT / ".local" / "suite-server.log"
    log = open(log_path, "w", encoding="utf-8")
    server = subprocess.Popen([str(BINARY)], env=env, cwd=str(ROOT),
                              stdout=log, stderr=subprocess.STDOUT)
    try:
        if not wait_for_health():
            print("server did not become healthy", file=sys.stderr)
            return 2
        suite = ROOT / arguments.suite
        result = subprocess.run(
            [sys.executable, str(suite),
             "--base-url", f"http://127.0.0.1:{PORT}"],
            cwd=str(ROOT), env=env, text=True, capture_output=True)
        print(result.stdout)
        if result.stderr:
            print(result.stderr, file=sys.stderr)
        if result.returncode != 0:
            print(f"--- server log ({log_path}) ---")
            log.flush()
            with open(log_path, "r", encoding="utf-8", errors="replace") as handle:
                lines = handle.readlines()
            print("".join(lines[-60:]))
        return result.returncode
    finally:
        server.terminate()
        try:
            server.wait(timeout=15)
        except subprocess.TimeoutExpired:
            server.kill()
        log.close()


if __name__ == "__main__":
    sys.exit(main())
