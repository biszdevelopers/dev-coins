#!/usr/bin/env python3
"""Black-box ordinary penalty schedule and appeal refund checks.

    python scripts/penalties-test.py --base-url http://127.0.0.1:8080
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

_EXT_SPEC = importlib.util.spec_from_file_location(
    "dcms_extended_test",
    pathlib.Path(__file__).parents[1] / "scripts" / "extended-test.py",
)
_EXTENDED = importlib.util.module_from_spec(_EXT_SPEC)
_EXT_SPEC.loader.exec_module(_EXTENDED)

CheckFailure = _LIFECYCLE.CheckFailure
Client = _LIFECYCLE.Client
require = _LIFECYCLE.require
psql = _EXTENDED.psql


def login_password(client, username, password):
    status, payload = client.raw(
        "POST",
        "/auth/login",
        {"username": username, "password": password},
    )
    if status != 200:
        raise CheckFailure(f"login failed for {username}: {payload}")
    client.csrf = payload.get("csrf_token", "")
    client.member = payload.get("member", {})


def balance(client):
    _, payload = client.call("GET", "/wallets")
    return int(payload["items"][0]["balance"])


def run(base_url):
    admin = Client(base_url)
    member = Client(base_url)
    reviewer = Client(base_url)
    appeals = Client(base_url)
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    reviewer.login("evaluator1", "ChangeMe!Eval1")
    reviewer.enroll_mfa("evaluator1", "ChangeMe!Eval1")
    appeals.login("evaluator2", "ChangeMe!Eval2")

    passes = 0
    failures = 0
    tag = uuid.uuid4().hex[:8]
    username = "penalty" + tag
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

    def setup():
        _, created = admin.call(
            "POST",
            "/members",
            {
                "username": username,
                "display_name": "Penalty Test",
                "password": "ChangeMe!Penalty1",
                "roles": ["MEMBER"],
            },
            expected=[200, 201],
        )
        member_id = created.get("id") or created.get("member", {}).get("id")
        require(member_id, "member id missing")
        state["member"] = member_id
        login_password(member, username, "ChangeMe!Penalty1")
        organization = psql(
            "SELECT organization_id::text FROM members WHERE id = '"
            + member_id
            + "'"
        )
        admin_id = psql(
            "SELECT id::text FROM members WHERE username = 'admin' LIMIT 1"
        )
        for kind in ("RESTRICTION", "SUSPENSION"):
            psql(
                "INSERT INTO member_sanctions "
                "(organization_id, member_id, kind, reason, proposed_by, status, "
                " approved_by, decided_at, starts_at, ends_at, proposed_minutes) "
                "VALUES ('" + organization + "', '" + member_id + "', '"
                + kind + "', 'A prior established violation for the schedule.', '"
                + admin_id + "', 'ACTIVE', '" + admin_id + "', now(), now(), "
                "now() + interval '7 days', 10080)"
            )

    check("a member with two prior violations is prepared", setup)

    def penalty_schedule():
        _, proposal = reviewer.call(
            "POST",
            "/sanctions",
            {
                "member_id": state["member"],
                "kind": "WARNING",
                "reason": "A third established violation after prior warnings.",
                "duration_minutes": 10080,
            },
            expected=201,
        )
        status, _ = admin.call(
            "POST",
            f"/sanctions/{proposal['id']}/approve",
            {
                "note": "Third violation, penalty above the schedule.",
                "penalty_minor": 31,
            },
            expected=422,
        )
        require(status == 422, "a penalty above the schedule was accepted")
        before = balance(member)
        _, approved = admin.call(
            "POST",
            f"/sanctions/{proposal['id']}/approve",
            {
                "note": "Third violation, thirty DC deduction.",
                "penalty_minor": 30,
            },
        )
        require(approved["penalty_minor"] == 30, "the penalty was not recorded")
        require(approved["penalty_ledger_transaction_id"],
                "the penalty ledger transaction is missing")
        require(balance(member) == before - 30, "the penalty was not deducted")
        state["sanction"] = proposal["id"]

    check("the third violation deducts at most thirty DC", penalty_schedule)

    def refund():
        member.call(
            "POST",
            f"/sanctions/{state['sanction']}/appeal",
            {"reason": "The prior findings should not count toward escalation."},
        )
        before = balance(member)
        _, overturned = appeals.call(
            "POST",
            f"/sanctions/{state['sanction']}/appeal-decide",
            {
                "decision": "OVERTURNED",
                "note": "One prior finding was outside the counting window.",
            },
        )
        require(overturned["status"] == "OVERTURNED", "the appeal was not overturned")
        require(overturned["penalty_refund_transaction_id"],
                "the penalty refund transaction is missing")
        require(balance(member) == before + 30, "the penalty was not refunded")

    check("an overturned appeal refunds the penalty exactly once", refund)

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
