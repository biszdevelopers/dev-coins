#!/usr/bin/env python3
"""Black-box profile privacy, mastery awards, and leaderboard checks.

    python scripts/profiles-test.py --base-url http://127.0.0.1:8080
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


def run(base_url):
    admin = Client(base_url)
    alice = Client(base_url)
    bob = Client(base_url)
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    alice.login("alice", "ChangeMe!Alice1")
    login_password(bob, "bob", "ChangeMe!Bob1")

    passes = 0
    failures = 0

    def check(name, function):
        nonlocal passes, failures
        try:
            function()
            passes += 1
            print(f"PASS  {name}")
        except CheckFailure as error:
            failures += 1
            print(f"FAIL  {name}: {error}")

    def private_default():
        _, own = alice.call("GET", "/profiles/me")
        require(own["username"] == "alice", "wrong profile identity")
        alice.call(
            "PUT",
            "/profiles/me",
            {
                "biography": "Private by default.",
                "profile_visibility": "PRIVATE",
                "show_contributions": False,
                "show_collection": False,
                "show_achievements": False,
                "selected_mastery_tracks": [],
            },
        )
        _, viewed = bob.call("GET", "/profiles/member/alice")
        require(viewed["private"] is True, "a private profile exposed details")
        require("contributions" not in viewed, "private contributions leaked")

    check("profiles are private until published", private_default)

    def publish():
        _, own = alice.call(
            "PUT",
            "/profiles/me",
            {
                "biography": "Student developer working on infrastructure.",
                "profile_visibility": "MEMBERS",
                "show_contributions": True,
                "show_collection": True,
                "show_achievements": True,
                "selected_mastery_tracks": ["programming", "security"],
            },
        )
        require(own["biography"].startswith("Student developer"),
                "biography was not saved")
        require(own["profile_visibility"] == "MEMBERS",
                "visibility was not saved")
        _, viewed = bob.call("GET", "/profiles/member/alice")
        require(viewed["private"] is False, "a published profile stayed private")
        require(viewed["biography"].startswith("Student developer"),
                "the published biography is missing")
        require(len(viewed["mastery"]) == 2,
                "selected mastery tracks were not returned")
        require("contributions" in viewed, "the contribution portfolio is missing")
        require("collection" in viewed, "the collection display is missing")

    check("published profiles expose only consent-controlled sections", publish)

    def validation():
        status, _ = alice.call(
            "PUT",
            "/profiles/me",
            {"profile_visibility": "PRIVATE", "avatar_evidence_id": str(uuid.uuid4())},
            expected=422,
        )
        require(status == 422, "an unapproved avatar was accepted")
        status, _ = alice.call(
            "PUT",
            "/profiles/me",
            {"favorite_card_code": "not-a-card"},
            expected=422,
        )
        require(status == 422, "an unknown favorite card was accepted")
        status, _ = alice.call(
            "PUT",
            "/profiles/me",
            {"selected_mastery_tracks": ["invented-track"]},
            expected=400,
        )
        require(status == 400, "an unknown mastery track was accepted")
        alice.call(
            "PUT",
            "/profiles/me",
            {
                "biography": "Student developer working on infrastructure.",
                "profile_visibility": "MEMBERS",
                "show_contributions": True,
                "show_collection": True,
                "show_achievements": True,
                "selected_mastery_tracks": ["programming", "security"],
            },
        )

    check("profile inputs are validated", validation)

    def award():
        status, _ = alice.call(
            "POST",
            "/profiles/mastery",
            {
                "member_id": alice.member["id"],
                "track_code": "programming",
                "stage": 2,
                "evidence": "Reviewed implementation work across three accepted bounties.",
            },
            expected=403,
        )
        require(status == 403, "a member awarded their own mastery")
        status, _ = admin.call(
            "POST",
            "/profiles/mastery",
            {
                "member_id": alice.member["id"],
                "track_code": "programming",
                "stage": 2,
                "evidence": "short",
            },
            expected=422,
        )
        require(status == 422, "short mastery evidence was accepted")
        _, awarded = admin.call(
            "POST",
            "/profiles/mastery",
            {
                "member_id": alice.member["id"],
                "track_code": "programming",
                "stage": 2,
                "evidence": "Reviewed implementation work across three accepted bounties.",
            },
            expected=201,
        )
        require(awarded["stage"] == 2, "the mastery stage was not recorded")
        require(awarded["awarded_at"] != "now",
                "the mastery timestamp is a placeholder")
        _, viewed = bob.call("GET", "/profiles/member/alice")
        programming = [
            item for item in viewed["mastery"] if item["code"] == "programming"
        ]
        require(programming and programming[0]["stage"] == 2,
                "the awarded stage is missing from the profile")
        require(programming[0]["stage_name"] == "Practitioner",
                "the stage name is missing")

    check("administrators award evidence-backed mastery", award)

    def leaderboard():
        _, data = alice.call("GET", "/profiles/leaderboard")
        names = [item["username"] if "username" in item else item["display_name"]
                 for item in data["items"]]
        require(any(item.get("display_name") == alice.member["display_name"]
                    for item in data["items"]),
                "a published profile is missing from the leaderboard")
        require(all("verified_xp" in item for item in data["items"]),
                "the leaderboard is not based on verified experience")

    check("the leaderboard lists published profiles by verified experience",
          leaderboard)

    def withdraw():
        alice.call(
            "PUT",
            "/profiles/me",
            {
                "biography": "Private by default.",
                "profile_visibility": "PRIVATE",
                "show_contributions": True,
                "show_collection": True,
                "show_achievements": True,
                "selected_mastery_tracks": ["programming"],
            },
        )
        _, viewed = bob.call("GET", "/profiles/member/alice")
        require(viewed["private"] is True, "withdrawing the profile did not hide it")
        _, data = alice.call("GET", "/profiles/leaderboard")
        require(not any(item.get("display_name") == alice.member["display_name"]
                        for item in data["items"]),
                "a private profile remained on the leaderboard")

    check("withdrawing publication removes the profile from view", withdraw)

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
