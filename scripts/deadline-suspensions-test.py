#!/usr/bin/env python3
"""Black-box deadline suspension and extension checks.

    python scripts/deadline-suspensions-test.py --base-url http://127.0.0.1:8080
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
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    alice.login("alice", "ChangeMe!Alice1")

    passes = 0
    failures = 0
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

    def organization_suspension():
        status, _ = alice.call(
            "POST",
            "/deadlines/suspensions",
            {
                "scope": "ORGANIZATION",
                "original_deadline": iso_in(1),
                "revised_deadline": iso_in(2),
                "reason": "A member cannot suspend the organization deadlines.",
            },
            expected=403,
        )
        require(status == 403, "a member recorded a suspension")
        status, _ = admin.call(
            "POST",
            "/deadlines/suspensions",
            {
                "scope": "ORGANIZATION",
                "original_deadline": iso_in(2),
                "revised_deadline": iso_in(1),
                "reason": "The revised deadline is before the original one.",
            },
            expected=422,
        )
        require(status == 422, "an inverted suspension was accepted")
        _, payload = admin.call(
            "POST",
            "/deadlines/suspensions",
            {
                "scope": "ORGANIZATION",
                "original_deadline": iso_in(1),
                "revised_deadline": iso_in(2),
                "reason": "Organization-wide examination period extension " + tag,
            },
            expected=201,
        )
        require(payload["scope"] == "ORGANIZATION", "the scope is wrong")
        require(payload["revised_deadline"] > payload["original_deadline"],
                "the revised deadline is not later")
        _, listing = alice.call("GET", "/deadlines/suspensions")
        require(any(item["id"] == payload["id"] for item in listing["items"]),
                "the announcement is not visible")

    check("an organization-wide suspension is announced", organization_suspension)

    def reference_validation():
        for scope in ("BOUNTY", "MILESTONE"):
            status, _ = admin.call(
                "POST",
                "/deadlines/suspensions",
                {
                    "scope": scope,
                    "reference_id": str(uuid.uuid4()),
                    "original_deadline": iso_in(1),
                    "revised_deadline": iso_in(2),
                    "reason": "A suspension must reference an existing obligation " + tag,
                },
                expected=404,
            )
            require(status == 404, f"unknown {scope} reference was accepted")

    check("bounty and milestone references must exist", reference_validation)

    def individual_suspension():
        _, members = admin.call("GET", "/members")
        match = [item for item in members["items"] if item["username"] == "bob"]
        require(match, "bob was not found")
        _, payload = admin.call(
            "POST",
            "/deadlines/suspensions",
            {
                "scope": "INDIVIDUAL",
                "member_id": match[0]["id"],
                "original_deadline": iso_in(1),
                "revised_deadline": iso_in(3),
                "reason": "An approved individual examination extension " + tag,
            },
            expected=201,
        )
        require(payload["member"] == "bob", "the affected member is wrong")
        _, listing = alice.call("GET", "/deadlines/suspensions")
        require(any(item["id"] == payload["id"] and item["member"] == "bob"
                    for item in listing["items"]),
                "the individual extension is not visible")

    check("an individual extension records the affected member",
          individual_suspension)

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
