#!/usr/bin/env python3
"""Black-box Atlas authoring, versioning, and publication checks.

    python scripts/atlas-authoring-test.py --base-url http://127.0.0.1:8080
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
    tag = uuid.uuid4().hex[:8]
    state = {
        "region": "author-region-" + tag,
        "challenge": "author-challenge-" + tag,
        "chapter": "author-chapter-" + tag,
    }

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
        status, _ = alice.call("GET", "/atlas/admin", expected=403)
        require(status == 403, "a member read the Atlas authoring catalogue")
        status, _ = alice.call(
            "POST",
            "/atlas/admin/regions",
            {"code": state["region"], "name": "Unauthorized"},
            expected=403,
        )
        require(status == 403, "a member created Atlas content")

    check("Atlas authoring requires an administrator", authorization)

    def region_draft():
        _, payload = admin.call(
            "POST",
            "/atlas/admin/regions",
            {
                "code": state["region"],
                "name": "Authoring region",
                "description": "A draft region for the authoring test.",
                "sort_order": 99,
            },
            expected=201,
        )
        require(payload["published"] is False, "region was not saved as a draft")
        _, public = alice.call("GET", "/atlas")
        require(
            not any(item["code"] == state["region"] for item in public["regions"]),
            "a draft region is publicly visible",
        )

    check("a draft region is private", region_draft)

    def chapter_needs_region():
        _, challenge = admin.call(
            "POST",
            "/atlas/admin/challenges",
            {
                "code": state["challenge"],
                "title": "Authoring challenge",
                "prompt": "Explain the authoring path.",
                "kind": "WRITING",
                "difficulty": "INTRO",
                "xp_reward": 25,
                "evidence_required": "A short note.",
                "rubric": {
                    "criteria": [
                        {"name": "Clarity", "weight": 100, "description": "Clear."}
                    ]
                },
            },
            expected=201,
        )
        require(challenge["published"] is False, "challenge was not a draft")
        status, _ = admin.call(
            "POST",
            f"/atlas/admin/chapters/{state['challenge']}/publish",
            {},
            expected=404,
        )
        require(status == 404, "an unknown challenge was published")
        _, chapter = admin.call(
            "POST",
            "/atlas/admin/chapters",
            {
                "code": state["chapter"],
                "region_code": state["region"],
                "title": "Authoring chapter",
                "description": "Chapter draft.",
                "knowledge_entry": "Draft knowledge.",
                "sort_order": 1,
                "challenge_code": state["challenge"],
                "xp_reward": 50,
            },
            expected=201,
        )
        require(chapter["published"] is False, "chapter was not a draft")
        status, _ = admin.call(
            "POST",
            f"/atlas/admin/chapters/{state['chapter']}/publish",
            {},
            expected=409,
        )
        require(status == 409, "a chapter published before its region")

    check("chapters require a published region", chapter_needs_region)

    def seasonal_region():
        season_code = "season-" + tag
        admin.call(
            "POST",
            "/atlas/admin/regions",
            {
                "code": season_code,
                "name": "Future season",
                "description": "A season that has not started.",
                "season_code": "spring-2030",
                "starts_at": "2030-01-01T00:00:00Z",
                "ends_at": "2030-03-01T00:00:00Z",
            },
            expected=201,
        )
        admin.call(
            "POST", f"/atlas/admin/regions/{season_code}/publish", {}
        )
        _, public = alice.call("GET", "/atlas")
        require(
            not any(item["code"] == season_code for item in public["regions"]),
            "a future season is publicly visible",
        )
        _, authoring = admin.call("GET", "/atlas/admin")
        match = [item for item in authoring["regions"] if item["code"] == season_code]
        require(match and match[0]["season_code"] == "spring-2030",
                "season metadata was not saved")

        past_code = "past-" + tag
        past_chapter = "past-chapter-" + tag
        admin.call(
            "POST",
            "/atlas/admin/regions",
            {
                "code": past_code,
                "name": "Archived season",
                "description": "A season that has ended.",
                "season_code": "archive-2020",
                "starts_at": "2020-01-01T00:00:00Z",
                "ends_at": "2020-03-01T00:00:00Z",
            },
            expected=201,
        )
        admin.call("POST", f"/atlas/admin/regions/{past_code}/publish", {})
        admin.call(
            "POST",
            "/atlas/admin/chapters",
            {
                "code": past_chapter,
                "region_code": past_code,
                "title": "Archived chapter",
                "description": "A chapter from the ended season.",
                "knowledge_entry": "Archived knowledge.",
                "sort_order": 1,
                "xp_reward": 30,
            },
            expected=201,
        )
        admin.call("POST", f"/atlas/admin/chapters/{past_chapter}/publish", {})
        _, public_again = alice.call("GET", "/atlas")
        archived = [
            item for item in public_again["regions"] if item["code"] == past_code
        ]
        require(archived and archived[0]["ended"] is True,
                "an ended season is not historically visible")
        archived_chapters = {
            item["code"]: item for item in archived[0]["chapters"]
        }
        require(archived_chapters[past_chapter]["status"] == "ARCHIVED",
                "an ended chapter is not archived")
        status, _ = alice.call(
            "POST",
            f"/atlas/chapters/{past_chapter}/complete",
            {},
            expected=409,
        )
        require(status == 409, "an ended chapter still awarded progress")

    check("seasons open, close, and remain in history", seasonal_region)

    def publish():
        admin.call(
            "POST", f"/atlas/admin/regions/{state['region']}/publish", {}
        )
        admin.call(
            "POST", f"/atlas/admin/challenges/{state['challenge']}/publish", {}
        )
        _, chapter = admin.call(
            "POST", f"/atlas/admin/chapters/{state['chapter']}/publish", {}
        )
        require(chapter["published"] is True, "chapter was not published")
        _, public = alice.call("GET", "/atlas")
        require(
            any(item["code"] == state["region"] for item in public["regions"]),
            "published region is missing",
        )
        chapters = {}
        for region in public["regions"]:
            for chapter_item in region["chapters"]:
                chapters[chapter_item["code"]] = chapter_item
        require(state["chapter"] in chapters, "published chapter is missing")

    check("publishing exposes the region, challenge, and chapter", publish)

    def versioning():
        _, payload = admin.call("GET", "/atlas/admin")
        chapter = [
            item for item in payload["chapters"] if item["code"] == state["chapter"]
        ][0]
        require(chapter["version_count"] >= 2,
                "chapter version history is incomplete")
        require(chapter["published"] is True, "chapter state was lost")

    check("the authoring catalogue keeps version history", versioning)

    def cycle():
        second = "author-cycle-" + tag
        admin.call(
            "POST",
            "/atlas/admin/chapters",
            {
                "code": second,
                "region_code": state["region"],
                "title": "Cycle candidate",
                "sort_order": 2,
                "prerequisite_code": state["chapter"],
            },
            expected=201,
        )
        status, _ = admin.call(
            "POST",
            "/atlas/admin/chapters",
            {
                "code": state["chapter"],
                "region_code": state["region"],
                "title": "Authoring chapter",
                "sort_order": 1,
                "prerequisite_code": second,
                "challenge_code": state["challenge"],
                "xp_reward": 50,
            },
            expected=422,
        )
        require(status == 422, "a prerequisite cycle was accepted")

    check("prerequisite cycles are refused", cycle)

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
