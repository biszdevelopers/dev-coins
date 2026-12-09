#!/usr/bin/env python3
"""Black-box Build Lab checks.

Requires a freshly seeded development database with loaded scenarios:
    dcms-server --seed-dev
    dcms-server --load-content
    python scripts/buildlab-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import http.cookiejar
import json
import sys
import time
import urllib.error
import urllib.request
import uuid

PASSWORDS = {"alice": "ChangeMe!Alice1", "bob": "ChangeMe!Bob1"}


class CheckFailure(Exception):
    pass


class Client:
    def __init__(self, base_url: str):
        self.base_url = base_url.rstrip("/")
        self.jar = http.cookiejar.CookieJar()
        self.opener = urllib.request.build_opener(
            urllib.request.HTTPCookieProcessor(self.jar)
        )
        self.csrf = ""

    def call(self, method, path, body=None, expected=200, idempotency=None):
        headers = {"Accept": "application/json"}
        data = None
        if body is not None:
            data = json.dumps(body).encode("utf-8")
            headers["Content-Type"] = "application/json"
        if method != "GET":
            headers["X-CSRF-Token"] = self.csrf
        if idempotency:
            headers["Idempotency-Key"] = idempotency
        request = urllib.request.Request(
            self.base_url + "/api/v1" + path,
            data=data,
            headers=headers,
            method=method,
        )
        try:
            with self.opener.open(request, timeout=30) as response:
                payload = response.read().decode("utf-8")
                return response.status, json.loads(payload) if payload else None
        except urllib.error.HTTPError as error:
            payload = error.read().decode("utf-8")
            try:
                parsed = json.loads(payload) if payload else None
            except json.JSONDecodeError:
                parsed = {"raw": payload}
            allowed = expected if isinstance(expected, (list, tuple, set)) else [expected]
            if error.code not in allowed:
                raise CheckFailure(
                    f"{method} {path} returned {error.code}: "
                    f"{json.dumps(parsed)[:600]}"
                ) from error
            return error.code, parsed

    def login(self, username):
        _, payload = self.call(
            "POST",
            "/auth/login",
            {"username": username, "password": PASSWORDS[username]},
            expected=200,
        )
        self.csrf = payload.get("csrf_token", "")

    def xp(self):
        _, payload = self.call("GET", "/xp")
        return payload


def key():
    return str(uuid.uuid4())


def require(condition, message):
    if not condition:
        raise CheckFailure(message)


def run(base_url):
    alice = Client(base_url)
    alice.login("alice")
    bob = Client(base_url)
    bob.login("bob")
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

    session = {}

    def scenarios():
        _, payload = alice.call("GET", "/build-lab/scenarios")
        require(len(payload["items"]) >= 20, "fewer than 20 scenarios")
        _, cards = alice.call("GET", "/build-lab/cards")
        require(len(cards["items"]) >= 15, "functional card library is incomplete")
        require(cards["deck_size"] == 12, "deck size is not 12")

    check("scenario and card content", scenarios)

    def start():
        _, payload = alice.call(
            "POST",
            "/build-lab/sessions",
            {"scenario_code": "first-incident", "mode": "SOLO"},
            expected=201,
            idempotency=key(),
        )
        session.update(payload)
        require(payload["session"]["status"] == "ACTIVE", "solo session did not start")
        require(len(payload["state"]["hand"]) == 4, "starting hand size is not 4")
        require(payload["state"]["action_points"] == 3, "action points are not 3")
        require(payload["state"]["hidden_defects"] >= 1, "hidden defects leaked")
        require(len(payload["state"]["defects"]) == 0, "hidden defects leaked")
        require(payload["session"]["title"] == "The first incident", "wrong scenario")

    check("start a solo session", start)

    def action(card, target, idempotency=None):
        status, payload = alice.call(
            "POST",
            f"/build-lab/sessions/{session['session']['id']}/actions",
            {"card_code": card, "target_id": target},
            expected=200,
            idempotency=idempotency,
        )
        session.update(payload)
        return payload

    def investigate():
        payload = action("debugger", "web", key())
        require(len(payload["state"]["defects"]) == 1, "debugger revealed no defect")
        require(payload["state"]["hidden_defects"] == 1, "hidden defect count is wrong")
        require(payload["state"]["action_points"] == 2, "debugger cost is wrong")

    check("investigate and reveal a defect", investigate)

    def replay():
        idempotency = key()
        first = action("patch", "crash-loop", idempotency)
        second = action("patch", "crash-loop", idempotency)
        require(first["state"]["stability"] == second["state"]["stability"],
                "idempotent replay changed the state")
        require(second["state"]["defects"][0]["fixed"], "patch did not fix the defect")
        require(second["state"]["action_points"] == 1, "patch cost is wrong")

    check("patch and idempotent replay", replay)

    def verify():
        payload = action("regression_test", "crash-loop", key())
        require(payload["state"]["defects"][0]["verified"], "fix was not verified")
        _, end = alice.call(
            "POST",
            f"/build-lab/sessions/{session['session']['id']}/end-turn",
            {},
            expected=200,
            idempotency=key(),
        )
        session.update(end)
        require(end["state"]["turn"] == 2, "turn did not advance")
        require(end["state"]["action_points"] == 3, "action points did not reset")

    check("verify and end turn", verify)

    def complete():
        action("rollback", "", key())
        _, end = alice.call(
            "POST",
            f"/build-lab/sessions/{session['session']['id']}/end-turn",
            {},
            expected=200,
            idempotency=key(),
        )
        session.update(end)
        payload = action("load_balancer", "", key())
        require(payload["session"]["status"] == "COMPLETED",
                "scenario did not complete")
        require(payload["state"]["score"] > 0, "completion score is zero")
        _, replay_payload = alice.call(
            "GET", f"/build-lab/sessions/{session['session']['id']}/replay"
        )
        require(len(replay_payload["actions"]) >= 7, "replay is incomplete")
        require("checkpoint" in replay_payload,
                "replay is missing checkpoint data")
        require("actions_after_checkpoint" in replay_payload,
                "replay is missing the post-checkpoint action list")

    check("complete a scenario and record the replay", complete)

    def hidden_state():
        _, payload = alice.call("GET", f"/build-lab/sessions/{session['session']['id']}")
        require(payload["state"]["defects"][0]["verified"],
                "server state lost the verified defect")
        require(payload["state"]["hidden_defects"] == 1,
                "hidden defect count changed")

    check("server state remains authoritative", hidden_state)

    def invalid_action():
        status, _ = alice.call(
            "POST",
            f"/build-lab/sessions/{session['session']['id']}/actions",
            {"card_code": "debugger", "target_id": ""},
            expected=409,
            idempotency=key(),
        )
        require(status == 409, "finished session accepted another action")

    check("finished sessions reject actions", invalid_action)

    def competitive_scoring():
        _, created = alice.call(
            "POST",
            "/build-lab/sessions",
            {"scenario_code": "first-incident", "mode": "COMPETITIVE"},
            expected=201,
            idempotency=key(),
        )
        session_id = created["session"]["id"]
        require(created["session"]["status"] == "LOBBY",
                "competitive session did not open a lobby")
        bob.call("POST", f"/build-lab/sessions/{session_id}/join", None)
        _, started = alice.call(
            "POST", f"/build-lab/sessions/{session_id}/start", {},
            idempotency=key(),
        )
        require(started["session"]["status"] == "ACTIVE",
                "competitive session did not start")

        def act(client, card, target=""):
            _, payload = client.call(
                "POST",
                f"/build-lab/sessions/{session_id}/actions",
                {"card_code": card, "target_id": target},
                idempotency=key(),
            )
            return payload

        def end_turn(client):
            _, payload = client.call(
                "POST",
                f"/build-lab/sessions/{session_id}/end-turn",
                {},
                idempotency=key(),
            )
            return payload

        act(alice, "debugger", "web")
        act(alice, "patch", "crash-loop")
        end_turn(alice)
        act(bob, "regression_test", "crash-loop")
        act(bob, "rollback", "")
        end_turn(bob)
        finished = act(alice, "load_balancer", "")
        require(finished["session"]["status"] == "COMPLETED",
                "competitive scenario did not complete")
        players = {
            item["username"]: item for item in finished["players"]
        }
        require(players["alice"]["score"] > 0,
                "the host has no independent score")
        require(players["bob"]["score"] > 0,
                "the guest has no independent score")
        require(players["alice"]["score"] != players["bob"]["score"],
                "competitive scores were not independent")
        require(players["alice"]["result"]["points"] ==
                players["alice"]["score"],
                "competitive result and score disagree")

    check("competitive players receive independent scores", competitive_scoring)

    def asynchronous_timeout():
        _, created = alice.call(
            "POST",
            "/build-lab/sessions",
            {
                "scenario_code": "first-incident",
                "mode": "COMPETITIVE",
                "turn_timeout_seconds": 5,
            },
            expected=201,
            idempotency=key(),
        )
        session_id = created["session"]["id"]
        bob.call("POST", f"/build-lab/sessions/{session_id}/join", None)
        alice.call(
            "POST", f"/build-lab/sessions/{session_id}/start", {},
            idempotency=key(),
        )
        deadline = time.time() + 40
        payload = None
        while time.time() < deadline:
            _, payload = alice.call("GET", f"/build-lab/sessions/{session_id}")
            if payload["session"]["turn_number"] >= 2:
                break
            time.sleep(2)
        require(payload is not None and payload["session"]["turn_number"] >= 2,
                "the stalled turn did not advance")
        require(payload["session"]["turn_deadline_at"],
                "the new turn has no deadline")
        alice.call(
            "POST", f"/build-lab/sessions/{session_id}/abandon", {},
            idempotency=key(),
        )

    check("a stalled async turn advances on its deadline", asynchronous_timeout)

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
