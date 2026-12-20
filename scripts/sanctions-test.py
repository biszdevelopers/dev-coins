#!/usr/bin/env python3
"""Black-box sanction proposal, approval, appeal, and expiry checks.

    python scripts/sanctions-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import importlib.util
import pathlib
import sys
import time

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
    reviewer = Client(base_url)
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    alice.login("alice", "ChangeMe!Alice1")
    bob.login("bob", "ChangeMe!Bob1")
    reviewer.login("evaluator1", "ChangeMe!Eval1")
    reviewer.enroll_mfa("evaluator1", "ChangeMe!Eval1")

    passes = 0
    failures = 0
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

    def authorization():
        status, _ = alice.call(
            "POST",
            "/sanctions",
            {
                "member_id": bob.member["id"],
                "kind": "WARNING",
                "reason": "Unauthorized warning attempt by a member.",
            },
            expected=403,
        )
        require(status == 403, "a member proposed a sanction")

    check("only reviewers propose sanctions", authorization)

    def propose_warning():
        _, payload = reviewer.call(
            "POST",
            "/sanctions",
            {
                "member_id": bob.member["id"],
                "kind": "WARNING",
                "reason": "Repeatedly missed the agreed review deadline.",
                "evidence": "Two recorded deadline reminders.",
                "duration_minutes": 1,
            },
            expected=201,
        )
        state["warning_id"] = payload["id"]
        require(payload["status"] == "PROPOSED", "warning was not proposed")
        status, _ = reviewer.call(
            "POST",
            "/sanctions",
            {
                "member_id": bob.member["id"],
                "kind": "WARNING",
                "reason": "A duplicate active warning should be refused.",
            },
            expected=409,
        )
        require(status == 409, "a duplicate active warning was accepted")

    check("a warning is proposed with evidence", propose_warning)

    def approve():
        status, _ = bob.call(
            "POST",
            f"/sanctions/{state['warning_id']}/approve",
            {"note": "not authorized"},
            expected=403,
        )
        require(status == 403, "a member approved a sanction")
        _, own = admin.call(
            "POST",
            "/sanctions",
            {
                "member_id": bob.member["id"],
                "kind": "RESTRICTION",
                "reason": "A restriction proposed for the self-approval check.",
            },
            expected=201,
        )
        status, _ = admin.call(
            "POST",
            f"/sanctions/{own['id']}/approve",
            {"note": "Self approval must be refused."},
            expected=403,
        )
        require(status == 403, "a proposer approved their own sanction")
        admin.call(
            "POST",
            f"/sanctions/{own['id']}/reject",
            {"note": "Withdrawn after the self-approval check."},
        )
        _, payload = admin.call(
            "POST",
            f"/sanctions/{state['warning_id']}/approve",
            {"note": "Warning approved after reviewing the record."},
        )
        require(payload["status"] == "ACTIVE", "warning was not activated")
        require(payload["ends_at"], "warning has no end time")
        _, listing = bob.call("GET", "/sanctions")
        require(any(item["id"] == state["warning_id"] for item in listing["items"]),
                "the subject cannot see the sanction")

    check("approval activates the warning", approve)

    def appeal():
        _, payload = bob.call(
            "POST",
            f"/sanctions/{state['warning_id']}/appeal",
            {
                "reason": "The deadline reminder reached the wrong address.",
                "evidence": "Message log export.",
            },
        )
        require(payload["status"] == "APPEALED", "appeal was not recorded")
        status, _ = bob.call(
            "POST",
            f"/sanctions/{state['warning_id']}/appeal-decide",
            {"decision": "OVERTURNED", "note": "self"},
            expected=403,
        )
        require(status == 403, "a member decided their own appeal")
        status, _ = reviewer.call(
            "POST",
            f"/sanctions/{state['warning_id']}/appeal-decide",
            {"decision": "OVERTURNED", "note": "The proposer decided the appeal."},
            expected=403,
        )
        require(status == 403, "the proposer decided the appeal")
        _, decided = admin.call(
            "POST",
            f"/sanctions/{state['warning_id']}/appeal-decide",
            {"decision": "OVERTURNED", "note": "The notice was sent to the wrong address."},
        )
        require(decided["status"] == "OVERTURNED", "appeal was not overturned")

    check("an independent appeal can overturn a sanction", appeal)

    def suspension_expiry():
        _, payload = reviewer.call(
            "POST",
            "/sanctions",
            {
                "member_id": bob.member["id"],
                "kind": "SUSPENSION",
                "reason": "Short test suspension for the scheduler.",
                "duration_minutes": 1,
            },
            expected=201,
        )
        suspension_id = payload["id"]
        admin.call(
            "POST",
            f"/sanctions/{suspension_id}/approve",
            {"note": "Suspension approved for the test."},
        )
        status, _ = bob.call("GET", "/auth/me", expected=[200, 401])
        require(status == 401, "suspended member kept a session")
        deadline = time.time() + 90
        match = None
        while time.time() < deadline:
            _, after = admin.call("GET", "/sanctions")
            match = [item for item in after["items"] if item["id"] == suspension_id]
            if match and match[0]["status"] == "EXPIRED":
                break
            time.sleep(3)
        require(match and match[0]["status"] == "EXPIRED",
                "the suspension did not expire")
        _, login = bob.call(
            "POST", "/auth/login",
            {"username": "bob", "password": "ChangeMe!Bob1"},
            expected=200,
        )
        require(login.get("csrf_token"), "the member could not sign in after expiry")

    check("an expired suspension reactivates the member", suspension_expiry)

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
