#!/usr/bin/env python3
"""Black-box Build Lab authoring, draft preview, publication, and checkpoints.

    python scripts/buildlab-authoring-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import copy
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


def run(base_url):
    admin = Client(base_url)
    alice = Client(base_url)
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    alice.login("alice", "ChangeMe!Alice1")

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

    def base_definition():
        _, payload = admin.call("GET", "/build-lab/admin/scenarios")
        require(payload.get("items"), "no authoring scenarios")
        source = payload["items"][0]
        definition = copy.deepcopy(source["definition"])
        state["code"] = "author-" + uuid.uuid4().hex[:8]
        state["definition"] = definition
        state["title"] = "Authoring test " + state["code"]

    check("read the authoring catalogue", base_definition)

    def authorization():
        status, _ = alice.call(
            "GET", "/build-lab/admin/scenarios", expected=403
        )
        require(status == 403, "a member read the authoring catalogue")
        status, _ = alice.call(
            "POST",
            "/build-lab/admin/scenarios",
            {"code": state["code"], "title": state["title"], "mode": "INCIDENT",
             "difficulty": "INTRO", "definition": state["definition"]},
            expected=403,
        )
        require(status == 403, "a member authored a scenario")

    check("authoring requires an administrator", authorization)

    def invalid_definition():
        status, _ = admin.call(
            "POST",
            "/build-lab/admin/scenarios",
            {
                "code": state["code"],
                "title": state["title"],
                "mode": "INCIDENT",
                "difficulty": "INTRO",
                "definition": {"rules": {}},
            },
            expected=422,
        )
        require(status == 422, "an invalid definition was accepted")

    check("invalid definitions are refused", invalid_definition)

    def create_draft():
        _, payload = admin.call(
            "POST",
            "/build-lab/admin/scenarios",
            {
                "code": state["code"],
                "title": state["title"],
                "mode": "INCIDENT",
                "difficulty": "INTRO",
                "description": "Authoring test scenario.",
                "reward_xp": 25,
                "definition": state["definition"],
            },
            expected=201,
        )
        require(payload["content_version"] == 1, "new draft version is wrong")
        require(payload["published"] is False, "new draft was published")
        status, _ = alice.call(
            "GET", f"/build-lab/scenarios/{state['code']}", expected=404
        )
        require(status == 404, "a draft leaked into the public catalogue")

    check("saving creates an unpublished draft", create_draft)

    def preview():
        status, payload = admin.raw(
            "POST",
            "/build-lab/sessions",
            {
                "scenario_code": state["code"],
                "mode": "SANDBOX",
                "preview": True,
            },
            {"X-CSRF-Token": admin.csrf, "Idempotency-Key": key()},
        )
        if status != 201:
            raise CheckFailure(f"draft preview returned {status}: {payload}")
        state["session"] = payload["session"]["id"]
        require(payload["session"]["status"] == "ACTIVE",
                "draft preview did not start")
        require(payload["session"]["mode"] == "SANDBOX",
                "draft preview was not sandboxed")
        _, checkpoints = admin.call(
            "GET", f"/build-lab/sessions/{state['session']}/checkpoints"
        )
        require("items" in checkpoints, "checkpoint response is missing items")

    check("administrators can preview a draft without rewards", preview)

    def publish():
        _, published = admin.call(
            "POST", f"/build-lab/admin/scenarios/{state['code']}/publish", {}
        )
        require(published["published"] is True, "publish did not set the flag")
        _, public = alice.call(
            "GET", f"/build-lab/scenarios/{state['code']}"
        )
        require(public["content_version"] == 1, "published version is wrong")

    check("publishing makes the draft visible", publish)

    def versioning():
        _, updated = admin.call(
            "PUT",
            f"/build-lab/admin/scenarios/{state['code']}",
            {
                "title": state["title"] + " revised",
                "mode": "INCIDENT",
                "difficulty": "INTRO",
                "reward_xp": 30,
                "definition": state["definition"],
            },
        )
        require(updated["content_version"] == 2, "revision version is wrong")
        require(updated["published"] is False, "revision stayed published")
        status, _ = alice.call(
            "GET", f"/build-lab/scenarios/{state['code']}", expected=404
        )
        require(status == 404, "a revised draft stayed publicly visible")
        admin.call(
            "POST", f"/build-lab/admin/scenarios/{state['code']}/publish", {}
        )
        _, public = alice.call(
            "GET", f"/build-lab/scenarios/{state['code']}"
        )
        require(public["content_version"] == 2, "republished version is wrong")

    check("revisions create versions and require republication", versioning)

    def catalogue():
        _, payload = admin.call("GET", "/build-lab/admin/scenarios")
        match = [item for item in payload["items"] if item["code"] == state["code"]]
        require(match, "authored scenario missing from the catalogue")
        require(match[0]["version_count"] == 2, "version history count is wrong")
        require(match[0]["created_by"] == "admin", "author is not recorded")

    check("the catalogue keeps version history and authorship", catalogue)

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
