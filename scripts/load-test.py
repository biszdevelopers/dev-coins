#!/usr/bin/env python3
"""Measure a small authenticated read load against a running server.

    python scripts/load-test.py --requests 200 --concurrency 8
"""
from __future__ import annotations

import argparse
import concurrent.futures
import http.cookiejar
import json
import sys
import time
import urllib.error
import urllib.request


def login(base_url, username, password):
    jar = http.cookiejar.CookieJar()
    opener = urllib.request.build_opener(
        urllib.request.HTTPCookieProcessor(jar)
    )
    request = urllib.request.Request(
        base_url.rstrip("/") + "/api/v1/auth/login",
        data=json.dumps({"username": username, "password": password}).encode("utf-8"),
        headers={"Content-Type": "application/json", "Accept": "application/json"},
        method="POST",
    )
    with opener.open(request, timeout=30) as response:
        if response.status != 200:
            raise RuntimeError(f"login returned {response.status}")
    for cookie in jar:
        if cookie.name.endswith("dcms_session"):
            return cookie.value
    raise RuntimeError("session cookie was not issued")


def fetch(base_url, path, session):
    request = urllib.request.Request(
        base_url.rstrip("/") + "/api/v1" + path,
        headers={
            "Accept": "application/json",
            "Cookie": "dcms_session=" + session,
        },
    )
    started = time.perf_counter()
    try:
        with urllib.request.urlopen(request, timeout=30) as response:
            response.read()
            status = response.status
    except urllib.error.HTTPError as error:
        error.read()
        status = error.code
    return status, (time.perf_counter() - started) * 1000.0


def percentile(values, fraction):
    ordered = sorted(values)
    index = min(len(ordered) - 1, max(0, int(len(ordered) * fraction) - 1))
    return ordered[index]


def run():
    parser = argparse.ArgumentParser()
    parser.add_argument("--base-url", default="http://127.0.0.1:8080")
    parser.add_argument("--requests", type=int, default=200)
    parser.add_argument("--concurrency", type=int, default=8)
    parser.add_argument("--path", default="/wallets")
    parser.add_argument("--username", default="alice")
    parser.add_argument(
        "--password",
        default="ChangeMe!Alice1",
    )
    arguments = parser.parse_args()
    if arguments.requests < 1 or arguments.concurrency < 1:
        print("requests and concurrency must be positive", file=sys.stderr)
        return 2

    session = login(arguments.base_url, arguments.username, arguments.password)
    started = time.perf_counter()
    latencies = []
    errors = 0

    def one_request():
        status, elapsed = fetch(arguments.base_url, arguments.path, session)
        return status, elapsed

    with concurrent.futures.ThreadPoolExecutor(
        max_workers=arguments.concurrency
    ) as executor:
        futures = [
            executor.submit(one_request) for _ in range(arguments.requests)
        ]
        for future in concurrent.futures.as_completed(futures):
            status, elapsed = future.result()
            latencies.append(elapsed)
            if status != 200:
                errors += 1

    duration = time.perf_counter() - started
    report = {
        "path": arguments.path,
        "requests": arguments.requests,
        "concurrency": arguments.concurrency,
        "errors": errors,
        "duration_seconds": round(duration, 3),
        "requests_per_second": round(arguments.requests / duration, 2),
        "latency_ms": {
            "p50": round(percentile(latencies, 0.50), 2),
            "p95": round(percentile(latencies, 0.95), 2),
            "max": round(max(latencies), 2),
        },
    }
    print(json.dumps(report, indent=2))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(run())
