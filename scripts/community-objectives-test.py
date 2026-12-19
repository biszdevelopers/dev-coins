#!/usr/bin/env python3
"""Black-box community objective creation, progress, settlement, and expiry.

    python scripts/community-objectives-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import importlib.util
import pathlib
import sys
import time
import uuid
from datetime import datetime, timedelta, timezone

_SPEC = importlib.util.spec_from_file_location(
    "dcms_member_lifecycle",
    pathlib.Path(__file__).with_name("member-lifecycle-test.py"),
)
_LIFECYCLE = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(_LIFECYCLE)

CheckFailure = _LIFECYCLE.CheckFailure
Client = _LIFECYCLE.Client
require = _LIFECYCLE.require


def xp(client):
    _, payload = client.call("GET", "/xp")
    return payload["earned"]


def idempotent(client, path, body, expected=200):
    status, payload = client.raw(
        "POST",
        path,
        body,
        {
            "X-CSRF-Token": client.csrf,
            "Idempotency-Key": str(uuid.uuid4()),
        },
    )
    if status != expected:
        raise CheckFailure(f"POST {path} returned {status}: {payload}")
    return payload


def complete_scenario(alice):
    started = idempotent(
        alice,
        "/build-lab/sessions",
        {"scenario_code": "first-incident", "mode": "SOLO"},
        expected=201,
    )
    session_id = started["session"]["id"]

    def play(card, target):
        idempotent(
            alice,
            f"/build-lab/sessions/{session_id}/actions",
            {"card_code": card, "target_id": target},
        )

    play("debugger", "web")
    play("patch", "crash-loop")
    play("regression_test", "crash-loop")
    idempotent(alice, f"/build-lab/sessions/{session_id}/end-turn", {})
    play("rollback", "")
    idempotent(alice, f"/build-lab/sessions/{session_id}/end-turn", {})
    finished = idempotent(
        alice,
        f"/build-lab/sessions/{session_id}/actions",
        {"card_code": "load_balancer", "target_id": ""},
    )
    require(finished["session"]["status"] == "COMPLETED",
            "the test scenario did not complete")
    return session_id


def run(base_url):
    admin = Client(base_url)
    alice = Client(base_url)
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    alice.login("alice", "ChangeMe!Alice1")

    passes = 0
    failures = 0
    state = {}
    suffix = uuid.uuid4().hex[:8]

    def check(name, function):
        nonlocal passes, failures
        try:
            function()
            passes += 1
            print(f"PASS  {name}")
        except CheckFailure as error:
            failures += 1
            print(f"FAIL  {name}: {error}")

    def create_objective():
        status, _ = alice.call(
            "POST",
            "/community/objectives",
            {
                "code": "members-only-" + suffix,
                "title": "Members cannot create goals",
                "source_type": "BUILD_LAB_COMPLETED",
                "threshold": 1,
                "reward_xp": 100,
            },
            expected=403,
        )
        require(status == 403, "a member created a community objective")
        status, _ = admin.call(
            "POST",
            "/community/objectives",
            {
                "code": "bad-reward-" + suffix,
                "title": "Bad reward",
                "source_type": "BUILD_LAB_COMPLETED",
                "threshold": 1,
                "reward_xp": 50,
            },
            expected=422,
        )
        require(status == 422, "an out-of-schedule reward was accepted")
        _, payload = admin.call(
            "POST",
            "/community/objectives",
            {
                "code": "first-steps-" + suffix,
                "title": "Complete the first incident",
                "description": "A cooperative goal for the introductory scenario.",
                "source_type": "BUILD_LAB_COMPLETED",
                "source_filter": "SOLO",
                "threshold": 1,
                "reward_xp": 100,
            },
            expected=201,
        )
        require(payload["status"] == "ACTIVE", "the objective did not start")
        state["objective"] = payload["id"]

    check("administrators create objectives within the XP schedule",
          create_objective)

    def member_progress():
        complete_scenario(alice)
        _, listing = alice.call("GET", "/community/objectives")
        match = [
            item for item in listing["items"] if item["id"] == state["objective"]
        ]
        require(match, "the objective is missing from the list")
        require(match[0]["progress"] >= 1, "verified completion did not count")
        require(match[0]["own_contribution"] >= 1,
                "the contributor was not credited")
        require(match[0]["status"] == "ACTIVE", "the goal completed too early")

    check("verified records drive collective progress", member_progress)

    def settle():
        status, _ = alice.call(
            "POST",
            f"/community/objectives/{state['objective']}/settle",
            {},
            expected=403,
        )
        require(status == 403, "a member settled the objective")
        before = xp(alice)
        _, settled = admin.call(
            "POST",
            f"/community/objectives/{state['objective']}/settle",
            {},
        )
        require(settled["status"] == "COMPLETED", "the objective did not complete")
        require(settled["rewards_awarded"] >= 1, "no participant was rewarded")
        after = xp(alice)
        require(after - before == 100, "the participant did not receive 100 XP")
        _, again = admin.call(
            "POST",
            f"/community/objectives/{state['objective']}/settle",
            {},
        )
        require(again["rewards_awarded"] == settled["rewards_awarded"],
                "settlement paid twice")
        require(xp(alice) == after, "a second settlement issued XP")

    check("settlement rewards each participant exactly once", settle)

    def cancel():
        _, payload = admin.call(
            "POST",
            "/community/objectives",
            {
                "code": "unreached-" + suffix,
                "title": "An unreached objective",
                "source_type": "BUILD_LAB_COMPLETED",
                "source_filter": "COOPERATIVE",
                "threshold": 50,
                "reward_xp": 100,
            },
            expected=201,
        )
        objective_id = payload["id"]
        _, checked = admin.call(
            "POST",
            f"/community/objectives/{objective_id}/settle",
            {},
        )
        require(checked["status"] == "ACTIVE", "an unreached objective completed")
        require(checked["rewards_awarded"] == 0, "an unreached objective paid")
        _, cancelled = admin.call(
            "POST",
            f"/community/objectives/{objective_id}/cancel",
            {},
        )
        require(cancelled["status"] == "CANCELLED", "the objective was not cancelled")
        status, _ = admin.call(
            "POST",
            f"/community/objectives/{objective_id}/cancel",
            {},
            expected=409,
        )
        require(status == 409, "a cancelled objective was cancelled twice")

    check("unreached objectives can be cancelled without payment", cancel)

    def expired_objective():
        ends_at = (datetime.now(timezone.utc) + timedelta(seconds=2)).isoformat(
            timespec="seconds"
        ).replace("+00:00", "Z")
        _, payload = admin.call(
            "POST",
            "/community/objectives",
            {
                "code": "expired-" + suffix,
                "title": "An objective that will expire",
                "source_type": "BUILD_LAB_COMPLETED",
                "source_filter": "SOLO",
                "threshold": 1,
                "reward_xp": 100,
                "ends_at": ends_at,
            },
            expected=201,
        )
        objective_id = payload["id"]
        time.sleep(2.5)
        status, _ = admin.call(
            "POST",
            f"/community/objectives/{objective_id}/settle",
            {},
            expected=409,
        )
        require(status == 409, "an expired objective was settled")
        _, listing = admin.call("GET", "/community/objectives", expected=200)
        match = [item for item in listing["items"] if item["id"] == objective_id]
        require(match and match[0]["status"] == "EXPIRED",
                "the expired status was rolled back")

    check("settling an expired objective persists EXPIRED", expired_objective)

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
