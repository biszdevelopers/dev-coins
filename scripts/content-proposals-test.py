#!/usr/bin/env python3
"""Black-box content proposal and bounty integration checks.

    python scripts/content-proposals-test.py --base-url http://127.0.0.1:8080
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
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    alice.login("alice", "ChangeMe!Alice1")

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

    def create():
        status, _ = alice.call(
            "POST",
            "/content/proposals",
            {
                "kind": "NOT_A_KIND",
                "title": "Invalid kind",
                "description": "This proposal uses an unknown kind and must be refused.",
            },
            expected=400,
        )
        require(status == 400, "an invalid content kind was accepted")
        _, payload = alice.call(
            "POST",
            "/content/proposals",
            {
                "kind": "CARD_ART",
                "title": "Foundations reprint art " + tag,
                "description": "An original illustration for a Foundations card, drawn in the club style.",
                "license": "CC BY-SA 4.0",
                "attribution": "Alice",
            },
            expected=201,
        )
        require(payload["status"] == "PROPOSED", "the proposal did not start open")
        require(payload["author"] == "alice", "the author was not recorded")
        state["proposal"] = payload["id"]

    check("members create proposals with a license", create)

    def accept():
        status, _ = alice.call(
            "POST",
            f"/content/proposals/{state['proposal']}/review",
            {"decision": "ACCEPTED", "reward_min": 50, "reward_max": 100},
            expected=403,
        )
        require(status == 403, "a member reviewed a proposal")
        status, _ = admin.call(
            "POST",
            f"/content/proposals/{state['proposal']}/review",
            {
                "decision": "ACCEPTED",
                "reward_min": 100,
                "reward_max": 50,
            },
            expected=400,
        )
        require(status == 400, "an inverted reward range was accepted")
        status, _ = admin.call(
            "POST",
            f"/content/proposals/{state['proposal']}/review",
            {
                "decision": "ACCEPTED",
                "reward_min": 50,
                "reward_max": 1000000000000001,
            },
            expected=400,
        )
        require(status == 400, "an excessive reward was accepted")
        status, _ = admin.call(
            "POST",
            f"/content/proposals/{state['proposal']}/review",
            {
                "decision": "ACCEPTED",
                "reward_min": 50,
                "reward_max": 100,
                "deadline": "not-a-timestamp",
            },
            expected=400,
        )
        require(status == 400, "a malformed deadline was accepted")
        _, accepted = admin.call(
            "POST",
            f"/content/proposals/{state['proposal']}/review",
            {
                "decision": "ACCEPTED",
                "note": "Accepted for the next Foundations set.",
                "reward_min": 50,
                "reward_max": 100,
                "difficulty": "STANDARD",
            },
        )
        require(accepted["status"] == "ACCEPTED", "the proposal was not accepted")
        require(accepted["bounty_id"], "acceptance created no bounty")
        require(accepted["bounty_status"] == "OPEN", "the bounty is not open")
        state["bounty"] = accepted["bounty_id"]
        _, bounties = alice.call("GET", "/bounties")
        match = [
            item for item in bounties["items"] if item["id"] == state["bounty"]
        ]
        require(match, "the accepted bounty is missing from the marketplace")
        require(match[0]["category"] == "MEMBER_CONTENT",
                "the bounty category is wrong")
        status, _ = admin.call(
            "POST",
            f"/content/proposals/{state['proposal']}/review",
            {"decision": "REJECTED", "note": "Attempting a second decision."},
            expected=409,
        )
        require(status == 409, "an accepted proposal was reviewed twice")

    check("acceptance opens a content bounty", accept)

    def reject():
        _, payload = alice.call(
            "POST",
            "/content/proposals",
            {
                "kind": "COSMETIC",
                "title": "Unused cosmetic " + tag,
                "description": "A cosmetic proposal that will be rejected for the test.",
            },
            expected=201,
        )
        proposal_id = payload["id"]
        status, _ = admin.call(
            "POST",
            f"/content/proposals/{proposal_id}/review",
            {"decision": "REJECTED", "note": "short"},
            expected=422,
        )
        require(status == 422, "a short rejection note was accepted")
        _, rejected = admin.call(
            "POST",
            f"/content/proposals/{proposal_id}/review",
            {
                "decision": "REJECTED",
                "note": "The cosmetic direction does not fit the current set.",
            },
        )
        require(rejected["status"] == "REJECTED", "the proposal was not rejected")
        require(rejected["bounty_id"] is None, "rejection created a bounty")

    check("rejection closes a proposal without a bounty", reject)

    def self_review():
        _, payload = admin.call(
            "POST",
            "/content/proposals",
            {
                "kind": "MECHANIC",
                "title": "Administrator proposal " + tag,
                "description": "An administrator proposal that must not be self-reviewed.",
            },
            expected=201,
        )
        status, _ = admin.call(
            "POST",
            f"/content/proposals/{payload['id']}/review",
            {"decision": "REJECTED", "note": "Self review must be refused."},
            expected=403,
        )
        require(status == 403, "a reviewer reviewed their own proposal")

    check("reviewers cannot review their own proposal", self_review)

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
