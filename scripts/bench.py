#!/usr/bin/env python3
"""Closed-loop benchmark for the DCMS API.

Reads and writes are measured separately so SQLite and PostgreSQL can be
compared on the same workload. Each worker logs in before the timed phase.

    python scripts/bench.py --base-url http://127.0.0.1:8080 --scenario mixed
"""
from __future__ import annotations

import argparse
import importlib.util
import json
import os
import statistics
import sys
import threading
import time
import uuid

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SMOKE_PATH = os.path.join(ROOT, "scripts", "smoke-test.py")
SECRETS_PATH = os.path.join(ROOT, ".local", "smoke-secrets.json")


def load_smoke():
    spec = importlib.util.spec_from_file_location("dcms_smoke", SMOKE_PATH)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def percentile(values, fraction):
    if not values:
        return 0.0
    ordered = sorted(values)
    index = min(len(ordered) - 1, max(0, int(len(ordered) * fraction) - 1))
    return ordered[index]


def worker_read(smoke, base_url, secrets, requests, results, name):
    client = smoke.authenticate(base_url, name, secrets, SECRETS_PATH)
    latencies = []
    errors = 0
    started = time.perf_counter()
    for _ in range(requests):
        begin = time.perf_counter()
        status, _ = client.call("GET", "/wallets", csrf=False,
                                expected=[200, 429, 500, 503])
        latencies.append((time.perf_counter() - begin) * 1000.0)
        if status != 200:
            errors += 1
    results.append((latencies, errors, time.perf_counter() - started))


def worker_write(smoke, base_url, secrets, requests, results, index):
    alice = smoke.authenticate(base_url, "alice", secrets, SECRETS_PATH)
    bob = smoke.authenticate(base_url, "bob", secrets, SECRETS_PATH)
    clients = [alice, bob]
    latencies = []
    errors = 0
    started = time.perf_counter()
    for step in range(requests):
        sender = clients[(index + step) % 2]
        recipient = "bob" if sender is alice else "alice"
        begin = time.perf_counter()
        status, _ = sender.call(
            "POST", "/transfers",
            {"recipient_username": recipient, "amount": 1,
             "description": "benchmark"},
            idempotency=str(uuid.uuid4()),
            expected=[200, 201, 409, 422, 429, 500, 503])
        latencies.append((time.perf_counter() - begin) * 1000.0)
        if status not in (200, 201):
            errors += 1
    results.append((latencies, errors, time.perf_counter() - started))


def run_phase(label, workers, concurrency):
    results = []
    threads = []
    for index in range(concurrency):
        thread = threading.Thread(
            target=workers, args=(index, results))
        thread.start()
        threads.append(thread)
    for thread in threads:
        thread.join()
    latencies = []
    errors = 0
    elapsed = 0.0
    for item in results:
        latencies.extend(item[0])
        errors += item[1]
        elapsed = max(elapsed, item[2])
    total = len(latencies)
    report = {
        "phase": label,
        "requests": total,
        "errors": errors,
        "seconds": round(elapsed, 3),
        "throughput_rps": round(total / elapsed, 1) if elapsed else 0.0,
        "p50_ms": round(percentile(latencies, 0.50), 2),
        "p95_ms": round(percentile(latencies, 0.95), 2),
        "p99_ms": round(percentile(latencies, 0.99), 2),
        "mean_ms": round(statistics.mean(latencies), 2) if latencies else 0.0,
    }
    print(json.dumps(report))
    return report


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--base-url", default="http://127.0.0.1:8080")
    parser.add_argument("--scenario", choices=["read", "write", "mixed"],
                        default="mixed")
    parser.add_argument("--requests", type=int, default=400)
    parser.add_argument("--concurrency", type=int, default=8)
    parser.add_argument("--json", default="")
    arguments = parser.parse_args()

    smoke = load_smoke()
    secrets = smoke.load_secrets(SECRETS_PATH)
    per_worker = max(1, arguments.requests // arguments.concurrency)
    reports = []

    if arguments.scenario in ("read", "mixed"):
        reports.append(run_phase(
            "read",
            lambda index, results: worker_read(
                smoke, arguments.base_url, secrets, per_worker, results,
                "alice" if index % 2 == 0 else "bob"),
            arguments.concurrency))
    if arguments.scenario in ("write", "mixed"):
        reports.append(run_phase(
            "write",
            lambda index, results: worker_write(
                smoke, arguments.base_url, secrets, per_worker, results,
                index),
            arguments.concurrency))

    if arguments.json:
        with open(arguments.json, "w", encoding="utf-8") as handle:
            json.dump(reports, handle, indent=2)
    return 0


if __name__ == "__main__":
    sys.exit(main())
