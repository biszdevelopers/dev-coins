#!/usr/bin/env python3
"""Black-box evidence retention and scanner adapter checks.

    python scripts/evidence-retention-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import importlib.util
import os
import pathlib
import subprocess
import sys
import uuid

_ROOT = pathlib.Path(__file__).resolve().parents[1]

_SPEC = importlib.util.spec_from_file_location(
    "dcms_member_lifecycle",
    pathlib.Path(__file__).with_name("member-lifecycle-test.py"),
)
_LIFECYCLE = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(_LIFECYCLE)

_EVIDENCE_SPEC = importlib.util.spec_from_file_location(
    "dcms_evidence_test",
    pathlib.Path(__file__).with_name("evidence-test.py"),
)
_EVIDENCE = importlib.util.module_from_spec(_EVIDENCE_SPEC)
_EVIDENCE_SPEC.loader.exec_module(_EVIDENCE)

CheckFailure = _LIFECYCLE.CheckFailure
Client = _LIFECYCLE.Client
EvidenceClient = _EVIDENCE.EvidenceClient
require = _LIFECYCLE.require
upload = _EVIDENCE.upload


def server_binary() -> str:
    configured = os.environ.get("DCMS_SERVER_BINARY", "")
    if configured:
        return configured
    name = "dcms-server.exe" if sys.platform == "win32" else "dcms-server"
    return str(_ROOT / "build" / "dev" / name)


def run_command(arguments):
    result = subprocess.run(
        [server_binary(), *arguments],
        cwd=_ROOT,
        capture_output=True,
        text=True,
        timeout=120,
    )
    if result.returncode != 0:
        raise CheckFailure(
            f"{' '.join(arguments)} failed: {result.stderr or result.stdout}"
        )
    return result.stdout


def run(base_url):
    admin = Client(base_url)
    alice = EvidenceClient(base_url)
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    alice.login("alice", "ChangeMe!Alice1")

    passes = 0
    failures = 0
    state = {}
    tag = uuid.uuid4().hex[:10]

    def check(name, function):
        nonlocal passes, failures
        try:
            function()
            passes += 1
            print(f"PASS  {name}")
        except CheckFailure as error:
            failures += 1
            print(f"FAIL  {name}: {error}")

    def upload_pair():
        content = ("retention-test-" + tag).encode("utf-8")
        state["expired"] = upload(
            alice,
            state,
            content,
            f"retention-expired-{tag}.txt",
            "text/plain",
            "DOCUMENT",
            "PRIVATE",
        )["id"]
        state["held"] = upload(
            alice,
            state,
            content + b"-held",
            f"retention-held-{tag}.txt",
            "text/plain",
            "DOCUMENT",
            "PRIVATE",
        )["id"]
        state["cleared"] = upload(
            alice,
            state,
            content + b"-cleared",
            f"retention-cleared-{tag}.txt",
            "text/plain",
            "DOCUMENT",
            "PRIVATE",
        )["id"]

    check("evidence objects are uploaded", upload_pair)

    def retention():
        status, _ = alice.call(
            "POST",
            f"/evidence/{state['expired']}/retention",
            {"retention_until": "2020-01-01T00:00:00Z"},
            expected=403,
        )
        require(status == 403, "a member changed retention")
        _, payload = admin.call(
            "POST",
            f"/evidence/{state['expired']}/retention",
            {"retention_until": "2020-01-01T00:00:00Z"},
        )
        require(payload["retention_hold"] is False, "retention hold was set")
        _, held = admin.call(
            "POST",
            f"/evidence/{state['held']}/retention",
            {
                "retention_hold": True,
                "retention_until": "2020-01-01T00:00:00Z",
            },
        )
        require(held["retention_hold"] is True, "the legal hold was not set")
        admin.call(
            "POST",
            f"/evidence/{state['cleared']}/retention",
            {"retention_until": "2030-01-01T00:00:00Z"},
        )
        _, cleared = admin.call(
            "POST",
            f"/evidence/{state['cleared']}/retention",
            {"retention_until": ""},
        )
        require(cleared["retention_until"] is not None
                and not str(cleared["retention_until"]).startswith("2030-01-01"),
                "an explicit empty retention_until did not reset the date")

    check("administrators set retention and legal holds", retention)

    def garbage_collection():
        run_command(["--collect-evidence-garbage"])
        _, listing = admin.call("GET", "/evidence?limit=200")
        ids = [item["id"] for item in listing["items"]]
        require(state["expired"] not in ids, "expired evidence was not deleted")
        require(state["held"] in ids, "held evidence was deleted")
        status, _ = admin.call(
            "GET", f"/evidence/{state['expired']}/download", expected=404
        )
        require(status == 404, "deleted evidence is still downloadable")

    check("garbage collection respects holds and tombstones", garbage_collection)

    def scanner():
        command = "cmd /c echo" if sys.platform == "win32" else "/bin/true"
        run_command(["--scan-evidence", command])
        _, listing = admin.call("GET", "/evidence?limit=200")
        match = [item for item in listing["items"] if item["id"] == state["held"]]
        require(match, "the held evidence disappeared")
        require(match[0]["scan_status"] == "PASSED",
                "the scanner adapter did not record a pass")

    check("the configured scanner adapter records a result", scanner)

    print()
    print(f"{passes} passed, {failures} failed")
    return 1 if failures else 0


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--base-url", default="http://127.0.0.1:8080")
    arguments = parser.parse_args()
    try:
        return run(arguments.base_url)
    except CheckFailure as error:
        print(f"FAIL  setup: {error}")
        return 1


if __name__ == "__main__":
    sys.exit(main())
