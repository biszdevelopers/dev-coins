#!/usr/bin/env python3
"""Black-box governance notice, voting-deadline, and effective-date checks.

    python scripts/governance-timers-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import datetime
import importlib.util
import pathlib
import sys
import time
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


def iso(seconds_from_now):
    moment = datetime.datetime.now(datetime.timezone.utc) + datetime.timedelta(
        seconds=seconds_from_now
    )
    return moment.replace(microsecond=0).isoformat().replace("+00:00", "Z")


def balance(client):
    _, payload = client.call("GET", "/wallets")
    return int(payload["items"][0]["balance"])


def run(base_url):
    admin = Client(base_url)
    evaluator = Client(base_url)
    evaluator2 = Client(base_url)
    bob = Client(base_url)
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    evaluator.login("evaluator1", "ChangeMe!Eval1")
    evaluator.enroll_mfa("evaluator1", "ChangeMe!Eval1")
    evaluator2.login("evaluator2", "ChangeMe!Eval2")
    evaluator2.enroll_mfa("evaluator2", "ChangeMe!Eval2")
    bob.login("bob", "ChangeMe!Bob1")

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

    def proposal(tag, amount, starts=None, ends=None, effective=None):
        body = {
            "kind": "ISSUANCE",
            "category": "MONETARY_POLICY",
            "amount": amount,
            "recipient_username": "bob",
            "title": "Timer test " + tag,
            "rationale": "Black-box governance timing test.",
            "financial_impact": "Test only",
            "supply_change": "Test only",
            "purchasing_power_impact": "Test only",
        }
        if starts:
            body["voting_starts_at"] = starts
        if ends:
            body["voting_ends_at"] = ends
        if effective:
            body["effective_at"] = effective
        _, payload = admin.call(
            "POST", "/governance/proposals", body, expected=[200, 201]
        )
        proposal_value = payload if payload.get("id") else payload.get("proposal", {})
        require(proposal_value.get("id"), "proposal id missing")
        return proposal_value["id"]

    def notice_period():
        proposal_id = proposal(
            "notice", 1000, starts=iso(60), ends=iso(120), effective=iso(120)
        )
        state["notice_id"] = proposal_id
        status, payload = evaluator.call(
            "POST",
            f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "too early"},
            expected=409,
        )
        require(status == 409, "vote before notice end was accepted")
        require(
            payload.get("error", {}).get("code") == "VOTING_NOT_OPEN",
            "wrong notice error",
        )
        admin.call(
            "POST", f"/governance/proposals/{proposal_id}/cancel",
            {"reason": "test complete"}, expected=200,
        )

    check("a notice period blocks early votes", notice_period)

    def voting_deadline():
        proposal_id = proposal("deadline", 1000, ends=iso(2), effective=iso(2))
        state["deadline_id"] = proposal_id
        time.sleep(3)
        status, payload = evaluator.call(
            "POST",
            f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "too late"},
            expected=409,
        )
        require(status == 409, "vote after the deadline was accepted")
        require(
            payload.get("error", {}).get("code")
            in ("VOTING_CLOSED", "PROPOSAL_NOT_OPEN"),
            "wrong deadline error",
        )

        deadline = time.time() + 25
        while time.time() < deadline:
            _, detail = admin.call(
                "GET", f"/governance/proposals/{proposal_id}"
            )
            if detail["proposal"]["status"] == "REJECTED":
                require(
                    detail["proposal"]["decision_note"],
                    "expiry did not record a note",
                )
                return
            time.sleep(2)
        raise CheckFailure("expired proposal was not rejected by the scheduler")

    check("an expired voting window is rejected by the scheduler", voting_deadline)

    def effective_date():
        before = balance(bob)
        proposal_id = proposal(
            "effective",
            2500,
            ends=iso(3600),
            effective=iso(4),
        )
        state["effective_id"] = proposal_id
        admin.call(
            "POST",
            f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "timer"},
            expected=200,
        )
        _, result = evaluator.call(
            "POST",
            f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "timer"},
            expected=200,
        )
        evaluator2.call(
            "POST",
            f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "timer"},
            expected=200,
        )
        _, detail = admin.call("GET", f"/governance/proposals/{proposal_id}")
        require(
            detail["proposal"]["status"] == "SCHEDULED",
            f"proposal was not scheduled: {detail['proposal']['status']}",
        )
        require(balance(bob) == before, "issuance happened before the effective date")

        deadline = time.time() + 30
        while time.time() < deadline:
            _, detail = admin.call(
                "GET", f"/governance/proposals/{proposal_id}"
            )
            if detail["proposal"]["status"] == "EXECUTED":
                require(
                    balance(bob) == before + 2500,
                    "scheduled issuance did not reach the recipient",
                )
                return
            time.sleep(2)
        raise CheckFailure("scheduled proposal was not executed")

    check("a future effective date delays execution", effective_date)

    def cancel_scheduled():
        proposal_id = proposal(
            "cancel",
            1000,
            ends=iso(3600),
            effective=iso(3600),
        )
        admin.call(
            "POST",
            f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "cancel test"},
            expected=200,
        )
        evaluator.call(
            "POST",
            f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "cancel test"},
            expected=200,
        )
        evaluator2.call(
            "POST",
            f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "cancel test"},
            expected=200,
        )
        _, cancelled = admin.call(
            "POST",
            f"/governance/proposals/{proposal_id}/cancel",
            {"reason": "withdrawn before execution"},
            expected=200,
        )
        require(
            cancelled["proposal"]["status"] == "CANCELLED",
            "scheduled proposal was not cancelled",
        )

    check("a scheduled proposal can still be cancelled", cancel_scheduled)

    def invalid_windows():
        body = {
            "kind": "ISSUANCE",
            "category": "MONETARY_POLICY",
            "amount": 100,
            "recipient_username": "bob",
            "title": "Bad window",
            "rationale": "Reject an inconsistent window.",
            "voting_starts_at": iso(120),
            "voting_ends_at": iso(60),
        }
        status, _ = admin.call(
            "POST", "/governance/proposals", body, expected=422
        )
        require(status == 422, "inconsistent window was accepted")

    check("inconsistent voting windows are refused", invalid_windows)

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
