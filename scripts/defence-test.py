#!/usr/bin/env python3
"""Black-box bounty demonstration and defence checks.

    python scripts/defence-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import datetime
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


def iso_in(days):
    return (datetime.datetime.now(datetime.timezone.utc) +
            datetime.timedelta(days=days)).strftime("%Y-%m-%dT%H:%M:%SZ")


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
    state = {}
    tag = uuid.uuid4().hex[:8]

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
                "title": "Defence test bounty " + tag,
                "description": "Produce a short explanation of the work.",
                "category": "EDUCATION",
                "reward_min": 10,
                "reward_max": 10,
                "difficulty": "STANDARD",
            },
            expected=[200, 201],
        )
        bounty_id = bounty.get("id") or bounty.get("bounty", {}).get("id")
        require(bounty_id, "bounty id missing")
        alice.call("POST", f"/bounties/{bounty_id}/claim", None, expected=[200, 201])
        _, submission = alice.call(
            "POST",
            f"/bounties/{bounty_id}/submissions",
            {"content": "The work and its explanation are submitted here."},
            expected=[200, 201],
        )
        state["submission"] = (
            submission.get("submission_id")
            or submission.get("id")
            or (submission.get("submission") or {}).get("id")
        )
        require(state["submission"], "submission id missing")

    check("a submission is ready for defence", prepare)

    def schedule():
        status, _ = alice.call(
            "POST",
            f"/bounties/submissions/{state['submission']}/defence",
            {"scheduled_at": iso_in(1)},
            expected=403,
        )
        require(status == 403, "a participant scheduled their own defence")
        status, _ = admin.call(
            "POST",
            f"/bounties/submissions/{state['submission']}/defence",
            {"scheduled_at": iso_in(6)},
            expected=422,
        )
        require(status == 422, "a defence beyond five days was accepted")
        _, defence = admin.call(
            "POST",
            f"/bounties/submissions/{state['submission']}/defence",
            {
                "scheduled_at": iso_in(1),
                "mode": "REMOTE",
                "notes": "Join the remote review room.",
            },
            expected=201,
        )
        require(defence["status"] == "SCHEDULED", "the defence was not scheduled")
        require(defence["mode"] == "REMOTE", "the defence mode is wrong")
        state["defence"] = defence["id"]
        status, _ = admin.call(
            "POST",
            f"/bounties/submissions/{state['submission']}/defence",
            {"scheduled_at": iso_in(1)},
            expected=409,
        )
        require(status == 409, "a second defence was scheduled for the submission")

    check("the assigned reviewer schedules within five days", schedule)

    def questions_and_responses():
        _, question = admin.call(
            "POST",
            f"/defences/{state['defence']}/questions",
            {"question": "Explain why the chosen approach is correct."},
            expected=201,
        )
        state["question"] = question["id"]
        status, _ = bob.call(
            "POST",
            f"/defences/{state['defence']}/responses",
            {"question_id": question["id"], "response": "An unrelated answer."},
            expected=403,
        )
        require(status == 403, "a non-participant answered the question")
        _, response = alice.call(
            "POST",
            f"/defences/{state['defence']}/responses",
            {
                "question_id": question["id"],
                "response": "The approach isolates the failure and verifies the correction.",
            },
        )
        require(response["question_id"] == question["id"], "the response was not recorded")
        _, listing = alice.call("GET", "/defences")
        match = [item for item in listing["items"] if item["id"] == state["defence"]]
        require(match, "the defence is missing from the participant list")
        require(match[0]["questions"][0]["response"].startswith("The approach"),
                "the response is missing from the defence record")

    check("questions and participant responses are recorded",
          questions_and_responses)

    def complete():
        _, completed = admin.call(
            "POST",
            f"/defences/{state['defence']}/complete",
            {
                "understanding_score": 85,
                "outcome_note": "The participant explained the mechanism and the test.",
            },
        )
        require(completed["status"] == "COMPLETED", "the defence was not completed")
        require(completed["understanding_score"] == 85, "the score is wrong")
        status, _ = admin.call(
            "POST",
            f"/defences/{state['defence']}/complete",
            {"understanding_score": 90, "outcome_note": "Second attempt."},
            expected=409,
        )
        require(status == 409, "a completed defence was completed twice")

    check("the reviewer records one understanding score", complete)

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
