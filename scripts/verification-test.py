#!/usr/bin/env python3
"""Black-box bounty software-verification record checks.

    python scripts/verification-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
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

CheckFailure = _LIFECYCLE.CheckFailure
Client = _LIFECYCLE.Client
require = _LIFECYCLE.require


def run(base_url):
    admin = Client(base_url)
    alice = Client(base_url)
    bob = Client(base_url)
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    alice.login("alice", "ChangeMe!Alice1")
    bob.login("bob", "ChangeMe!Bob1")

    passes = 0
    failures = 0
    tag = uuid.uuid4().hex[:8]
    state = {}

    def check(name, function):
        nonlocal passes, failures
        try:
            function()
            passes += 1
            print(f"PASS  {name}")
        except CheckFailure as error:
            failures += 1
            print(f"FAIL  {name}: {error}")

    def prepare():
        _, bounty = admin.call(
            "POST",
            "/bounties",
            {
                "title": "Verification test bounty " + tag,
                "description": "Produce a verifiable change.",
                "category": "EDUCATION",
                "reward_min": 10,
                "reward_max": 10,
                "difficulty": "STANDARD",
            },
            expected=[200, 201],
        )
        bounty_id = bounty.get("id") or bounty.get("bounty", {}).get("id")
        alice.call("POST", f"/bounties/{bounty_id}/claim", None, expected=[200, 201])
        _, submission = alice.call(
            "POST",
            f"/bounties/{bounty_id}/submissions",
            {"content": "A verified change with a test record."},
            expected=[200, 201],
        )
        state["submission"] = (
            submission.get("submission_id")
            or submission.get("id")
            or (submission.get("submission") or {}).get("id")
        )
        require(state["submission"], "submission id missing")
        _, empty = admin.call(
            "GET", f"/bounties/submissions/{state['submission']}/verification"
        )
        require(empty is None, "an empty verification record was not null")

    check("a submission has no verification record initially", prepare)

    def save():
        status, _ = alice.call(
            "PUT",
            f"/bounties/submissions/{state['submission']}/verification",
            {"manual_test_record": "Ran the test suite."},
            expected=403,
        )
        require(status == 403, "a participant wrote the reviewer verification")
        payload = {
            "manual_test_record": "Ran the full suite and the manual acceptance steps.",
            "acceptance_checklist": "Build, unit tests, backup restore, and audit check.",
            "source_inspection": "The change stays inside the service boundary.",
            "benchmark_evidence": "200 authenticated reads, p95 under 30 ms.",
            "reproducibility_record": "Same seed, same result, two runs.",
            "isolated_execution": "Automatic isolated execution is not enabled; manual only.",
        }
        _, saved = admin.call(
            "PUT",
            f"/bounties/submissions/{state['submission']}/verification",
            payload,
        )
        require(saved["manual_test_record"] == payload["manual_test_record"],
                "the manual test record was not saved")
        _, readback = alice.call(
            "GET", f"/bounties/submissions/{state['submission']}/verification"
        )
        require(readback["acceptance_checklist"] == payload["acceptance_checklist"],
                "the checklist was not readable by the participant")
        status, _ = bob.call(
            "GET",
            f"/bounties/submissions/{state['submission']}/verification",
            expected=403,
        )
        require(status == 403, "an unrelated member read the verification record")

    check("the assigned reviewer records structured verification evidence", save)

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
