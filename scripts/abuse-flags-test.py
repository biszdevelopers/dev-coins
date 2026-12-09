#!/usr/bin/env python3
"""Black-box abuse signal detection and review checks.

    python scripts/abuse-flags-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import hashlib
import importlib.util
import pathlib
import sys
import uuid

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

    def authorization():
        status, _ = alice.call("GET", "/abuse/flags", expected=403)
        require(status == 403, "a member read the review queue")
        status, _ = alice.call("POST", "/abuse/scan", {}, expected=403)
        require(status == 403, "a member ran the abuse scan")

    check("only reviewers may read or scan review signals", authorization)

    def detect():
        content = ("abuse-test-" + tag).encode("utf-8")
        state["sha"] = hashlib.sha256(content).hexdigest()
        upload(
            alice,
            state,
            content,
            f"abuse-a-{tag}.txt",
            "text/plain",
            "DOCUMENT",
            "ORGANIZATION",
        )
        upload(
            alice,
            state,
            content,
            f"abuse-b-{tag}.txt",
            "text/plain",
            "DOCUMENT",
            "ORGANIZATION",
        )
        _, scanned = admin.call("POST", "/abuse/scan", {})
        require(scanned["flags_created"] >= 1, "the scan created no flag")
        _, listing = admin.call("GET", "/abuse/flags")
        match = [
            item for item in listing["items"]
            if item["kind"] == "DUPLICATE_EVIDENCE"
            and item["reference_id"] == state["sha"]
        ]
        require(match, "the duplicate evidence was not flagged")
        state["flag"] = match[0]["id"]
        require(match[0]["status"] == "OPEN", "the flag is not open")
        require("share SHA-256" in match[0]["details"],
                "the flag evidence is not descriptive")

    check("duplicate evidence hashes are flagged", detect)

    def deduplicate():
        _, again = admin.call("POST", "/abuse/scan", {})
        require(again["flags_created"] == 0, "a repeated scan duplicated flags")

    check("repeated scans do not duplicate flags", deduplicate)

    def review():
        status, _ = admin.call(
            "POST",
            f"/abuse/flags/{state['flag']}/review",
            {"status": "REVIEWED", "note": "short"},
            expected=422,
        )
        require(status == 422, "a short review note was accepted")
        status, _ = admin.call(
            "POST",
            f"/abuse/flags/{state['flag']}/review",
            {"status": "MAYBE", "note": "This note is long enough."},
            expected=400,
        )
        require(status == 400, "an invalid review status was accepted")
        _, reviewed = admin.call(
            "POST",
            f"/abuse/flags/{state['flag']}/review",
            {
                "status": "REVIEWED",
                "note": "The same reference file was attached to two uploads on purpose.",
            },
        )
        require(reviewed["status"] == "REVIEWED", "the flag was not reviewed")
        require(reviewed["reviewed_by"] == "admin",
                "the reviewing actor was not recorded")
        require(reviewed["reviewed_at"] != "now", "the review timestamp is a placeholder")
        status, _ = admin.call(
            "POST",
            f"/abuse/flags/{state['flag']}/review",
            {"status": "DISMISSED", "note": "Attempting a second review."},
            expected=409,
        )
        require(status == 409, "a reviewed flag was reviewed again")

    check("review decisions require a note and remain immutable", review)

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
