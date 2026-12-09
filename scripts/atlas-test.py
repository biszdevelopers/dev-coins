#!/usr/bin/env python3
"""Black-box Atlas campaign and challenge checks.

Requires a freshly seeded development database with loaded scenarios.

    python scripts/atlas-test.py --base-url http://127.0.0.1:8080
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


def key():
    return str(uuid.uuid4())


class AtlasClient(Client):
    def call(self, method, path, body=None, expected=200, idempotency=None):
        headers = {}
        if method != "GET":
            headers["X-CSRF-Token"] = self.csrf
        if idempotency:
            headers["Idempotency-Key"] = idempotency
        status, payload = self.raw(method, path, body, headers)
        allowed = expected if isinstance(expected, (list, tuple, set)) else [expected]
        if status not in allowed:
            raise CheckFailure(
                f"{method} {path} returned {status}: "
                + str(payload)[:600]
            )
        return status, payload


def xp(client):
    _, payload = client.call("GET", "/xp")
    return int(payload["earned"])


def run(base_url):
    alice = AtlasClient(base_url)
    reviewer = AtlasClient(base_url)
    alice.login("alice", "ChangeMe!Alice1")
    reviewer.login("evaluator1", "ChangeMe!Eval1")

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

    def overview():
        _, payload = alice.call("GET", "/atlas")
        require(len(payload["regions"]) >= 3, "wrong region count")
        require(payload["total_chapters"] >= 6, "wrong chapter count")
        chapters = {}
        for region in payload["regions"]:
            for chapter in region["chapters"]:
                chapters[chapter["code"]] = chapter
        require(chapters["atlas-welcome"]["status"] == "AVAILABLE",
                "welcome chapter is not available")
        require(chapters["first-deployment"]["status"] == "LOCKED",
                "later chapter is not locked")
        state["chapters"] = chapters

    check("Atlas overview exposes regions and prerequisites", overview)

    def welcome():
        before = xp(alice)
        _, payload = alice.call(
            "POST", "/atlas/chapters/atlas-welcome/complete", {}
        )
        require(payload["status"] == "COMPLETED", "welcome did not complete")
        require(payload["xp_awarded"] == 50, "welcome XP is wrong")
        require(xp(alice) == before + 50, "welcome XP was not granted")
        _, replay = alice.call(
            "POST", "/atlas/chapters/atlas-welcome/complete", {}
        )
        require(replay["already_completed"] is True,
                "repeated completion was not idempotent")
        require(xp(alice) == before + 50, "repeated completion paid XP again")

    check("knowledge chapters complete once and pay once", welcome)

    def scenario_required():
        status, _ = alice.call(
            "POST", "/atlas/chapters/first-deployment/complete", {},
            expected=409,
        )
        require(status == 409, "chapter completed without the scenario")

    check("scenario chapters require a verified result", scenario_required)

    def play_scenario():
        _, payload = alice.call(
            "POST",
            "/build-lab/sessions",
            {"scenario_code": "first-incident", "mode": "SOLO"},
            expected=201,
            idempotency=key(),
        )
        session = payload
        state["session"] = session

        def act(card, target):
            _, next_state = alice.call(
                "POST",
                f"/build-lab/sessions/{session['session']['id']}/actions",
                {"card_code": card, "target_id": target},
                idempotency=key(),
            )
            session.update(next_state)

        act("debugger", "web")
        act("patch", "crash-loop")
        act("regression_test", "crash-loop")
        _, turn = alice.call(
            "POST",
            f"/build-lab/sessions/{session['session']['id']}/end-turn",
            {},
            idempotency=key(),
        )
        session.update(turn)
        act("rollback", "")
        _, turn = alice.call(
            "POST",
            f"/build-lab/sessions/{session['session']['id']}/end-turn",
            {},
            idempotency=key(),
        )
        session.update(turn)
        act("load_balancer", "")
        require(session["session"]["status"] == "COMPLETED",
                "scenario did not complete")

    check("complete the linked Build Lab scenario", play_scenario)

    def complete_scenario_chapter():
        before = xp(alice)
        _, payload = alice.call(
            "POST", "/atlas/chapters/first-deployment/complete", {}
        )
        require(payload["status"] == "COMPLETED",
                "scenario chapter did not complete")
        require(xp(alice) == before + payload["xp_awarded"],
                "scenario chapter XP is wrong")

    check("a verified scenario completes its chapter", complete_scenario_chapter)

    def challenge_submit():
        _, payload = alice.call(
            "POST",
            "/atlas/challenges/explain-root-cause/submissions",
            {
                "content": (
                    "The API crashed because a nullable response field was "
                    "dereferenced after the upstream timeout. The logs show the "
                    "timeout and the stack trace shows the dereference. I added "
                    "an explicit null check and a regression test that replays "
                    "the timeout response."
                )
            },
            expected=201,
        )
        state["submission"] = payload["id"]
        require(payload["status"] == "SUBMITTED", "submission was not recorded")

    check("members submit challenge evidence", challenge_submit)

    def self_review():
        status, _ = alice.call(
            "POST",
            f"/atlas/submissions/{state['submission']}/review",
            {"decision": "ACCEPTED", "score": 100, "feedback": "self"},
            expected=403,
        )
        require(status == 403, "a member reviewed their own challenge")

    check("self review is rejected", self_review)

    def review_and_auto_complete():
        before = xp(alice)
        _, payload = reviewer.call(
            "POST",
            f"/atlas/submissions/{state['submission']}/review",
            {
                "decision": "ACCEPTED",
                "score": 90,
                "feedback": "The note separates the trigger from the cause.",
            },
        )
        require(payload["status"] == "ACCEPTED", "submission was not accepted")
        require(payload["score"] == 90, "score was not recorded")
        _, overview = alice.call("GET", "/atlas")
        chapters = {}
        for region in overview["regions"]:
            for chapter in region["chapters"]:
                chapters[chapter["code"]] = chapter
        require(chapters["root-cause-report"]["status"] == "COMPLETED",
                "challenge chapter was not auto-completed")
        require(chapters["regression-proof"]["status"] == "AVAILABLE",
                "next chapter did not unlock")
        require(xp(alice) > before, "challenge or chapter XP was not granted")

    check("an accepted challenge completes its chapter", review_and_auto_complete)

    def duplicate_accepted():
        status, _ = alice.call(
            "POST",
            "/atlas/challenges/explain-root-cause/submissions",
            {"content": "Another attempt that should be refused by the server."},
            expected=409,
        )
        require(status == 409, "an accepted challenge accepted another attempt")

    check("accepted challenges refuse further submissions", duplicate_accepted)

    def reviewer_queue():
        _, payload = reviewer.call(
            "GET", "/atlas/submissions?limit=50"
        )
        require(payload["can_review"] is True, "reviewer cannot review")
        require(
            any(item["id"] == state["submission"] for item in payload["items"]),
            "reviewer queue lost the submission",
        )

    check("reviewers see the challenge queue", reviewer_queue)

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
