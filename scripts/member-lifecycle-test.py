#!/usr/bin/env python3
"""Black-box checks for invitations, registration, and account recovery.

Requires a development database and a running server. The admin account may
enrol MFA during the run; its secret is stored in .local/smoke-secrets.json.

    python scripts/member-lifecycle-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import hmac
import http.cookiejar
import json
import os
import struct
import sys
import time
import urllib.error
import urllib.request
import uuid

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SECRETS = os.path.join(ROOT, ".local", "smoke-secrets.json")
PASSWORDS = {
    "admin": "ChangeMe!Admin1",
    "alice": "ChangeMe!Alice1",
}


class CheckFailure(Exception):
    pass


def base32_decode(text: str) -> bytes:
    alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"
    buffer = 0
    bits = 0
    output = bytearray()
    for character in text.strip().replace("=", "").upper():
        index = alphabet.index(character)
        buffer = (buffer << 5) | index
        bits += 5
        if bits >= 8:
            output.append((buffer >> (bits - 8)) & 0xFF)
            bits -= 8
    return bytes(output)


def totp(secret: str, at=None) -> str:
    counter = int((at if at is not None else time.time()) / 30)
    message = struct.pack(">Q", counter)
    digest = hmac.new(base32_decode(secret), message, hashlib.sha256).digest()
    offset = digest[-1] & 0x0F
    value = struct.unpack(">I", digest[offset : offset + 4])[0] & 0x7FFFFFFF
    return f"{value % 1000000:06d}"


def wait_next_step():
    time.sleep(31 - (time.time() % 30))


def load_secrets():
    try:
        with open(SECRETS, "r", encoding="utf-8") as handle:
            return json.load(handle)
    except (OSError, json.JSONDecodeError):
        return {}


def save_secret(username, secret):
    secrets = load_secrets()
    secrets[username] = secret
    os.makedirs(os.path.dirname(SECRETS), exist_ok=True)
    with open(SECRETS, "w", encoding="utf-8") as handle:
        json.dump(secrets, handle, indent=2)


class Client:
    def __init__(self, base_url: str):
        self.base_url = base_url.rstrip("/")
        self.jar = http.cookiejar.CookieJar()
        self.opener = urllib.request.build_opener(
            urllib.request.HTTPCookieProcessor(self.jar)
        )
        self.csrf = ""
        self.member = {}

    def raw(self, method, path, body=None, headers=None):
        request_headers = {"Accept": "application/json"}
        data = None
        if body is not None:
            data = json.dumps(body).encode("utf-8")
            request_headers["Content-Type"] = "application/json"
        if headers:
            request_headers.update(headers)
        request = urllib.request.Request(
            self.base_url + "/api/v1" + path,
            data=data,
            headers=request_headers,
            method=method,
        )
        try:
            with self.opener.open(request, timeout=30) as response:
                payload = response.read().decode("utf-8")
                try:
                    return response.status, json.loads(payload) if payload else None
                except json.JSONDecodeError:
                    return response.status, payload
        except urllib.error.HTTPError as error:
            payload = error.read().decode("utf-8")
            try:
                parsed = json.loads(payload) if payload else None
            except json.JSONDecodeError:
                parsed = {"raw": payload}
            return error.code, parsed

    def call(self, method, path, body=None, expected=200):
        headers = {}
        if method != "GET":
            headers["X-CSRF-Token"] = self.csrf
        status, payload = self.raw(method, path, body, headers)
        allowed = expected if isinstance(expected, (list, tuple, set)) else [expected]
        if status not in allowed:
            raise CheckFailure(
                f"{method} {path} returned {status}: {json.dumps(payload)[:600]}"
            )
        return status, payload

    def login(self, username, password, mfa_secret=""):
        body = {"username": username, "password": password}
        if mfa_secret:
            body["code"] = totp(mfa_secret, time.time() + 30)
        status, payload = self.call(
            "POST", "/auth/login", body, expected=[200, 401]
        )
        if status != 200 and payload.get("error", {}).get("code") == "MFA_REQUIRED":
            secrets = load_secrets()
            secret = mfa_secret or secrets.get(username, "")
            if not secret:
                raise CheckFailure(f"MFA secret unavailable for {username}")
            for attempt in range(2):
                if attempt:
                    wait_next_step()
                status, payload = self.call(
                    "POST",
                    "/auth/login",
                    {
                        "username": username,
                        "password": password,
                        "code": totp(secret, time.time() + 30),
                    },
                    expected=[200, 401],
                )
                if status == 200:
                    break
        if status != 200:
            raise CheckFailure(f"login failed for {username}: {payload}")
        self.csrf = payload.get("csrf_token", "")
        self.member = payload.get("member", {})
        return payload

    def enroll_mfa(self, username, password):
        if self.member.get("mfa_enabled"):
            return
        _, payload = self.call(
            "POST",
            "/auth/mfa/enroll",
            {"current_password": password},
            expected=[200, 201],
        )
        secret = payload["secret"]
        self.call(
            "POST",
            "/auth/mfa/confirm",
            {"code": totp(secret)},
            expected=[200, 201],
        )
        save_secret(username, secret)
        self.member["mfa_enabled"] = True


def require(condition, message):
    if not condition:
        raise CheckFailure(message)


def run(base_url):
    admin = Client(base_url)
    alice = Client(base_url)
    admin.login("admin", PASSWORDS["admin"])
    admin.enroll_mfa("admin", PASSWORDS["admin"])
    alice.login("alice", PASSWORDS["alice"])

    run_tag = uuid.uuid4().hex[:8]
    state = {}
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

    def create_invitation(roles=None):
        _, payload = admin.call(
            "POST",
            "/members/invitations",
            {"roles": roles or ["MEMBER"], "expires_in_hours": 1},
            expected=201,
        )
        require(payload.get("token"), "invitation token missing")
        return payload

    def invitation_and_registration():
        payload = create_invitation()
        state["invitation"] = payload["invitation"]
        state["invitation_token"] = payload["token"]
        state["username"] = f"lifecycle_{run_tag}"
        _, registered = Client(base_url).call(
            "POST",
            "/auth/register",
            {
                "token": payload["token"],
                "username": state["username"],
                "display_name": "Lifecycle Test",
                "password": "OpeningPass!1234",
            },
            expected=201,
        )
        require(
            registered["member"]["username"] == state["username"],
            "registration returned the wrong member",
        )
        member = Client(base_url)
        member.login(state["username"], "OpeningPass!1234")
        state["member"] = member
        _, xp = member.call("GET", "/xp")
        require(int(xp["earned"]) == 300, f"earned XP was {xp['earned']}")
        _, wallets = member.call("GET", "/wallets")
        items = wallets.get("items", [])
        require(len(items) == 1, "new member did not receive one wallet")
        require(
            int(items[0].get("balance", 0)) == 20000,
            f"opening DC was {items[0].get('balance')}",
        )
        _, me = member.call("GET", "/auth/me")
        require(me["member"]["mfa_enabled"] is False, "new member has MFA enabled")

    check("invitation registration grants the opening position", invitation_and_registration)

    def token_single_use():
        status, _ = Client(base_url).call(
            "POST",
            "/auth/register",
            {
                "token": state["invitation_token"],
                "username": f"again_{run_tag}",
                "display_name": "Again",
                "password": "OpeningPass!1234",
            },
            expected=410,
        )
        require(status == 410, "used invitation was accepted")

    check("an invitation works once", token_single_use)

    def duplicate_username_preserves_token():
        payload = create_invitation()
        state["duplicate_token"] = payload["token"]
        status, _ = Client(base_url).call(
            "POST",
            "/auth/register",
            {
                "token": payload["token"],
                "username": state["username"],
                "display_name": "Duplicate",
                "password": "OpeningPass!1234",
            },
            expected=409,
        )
        require(status == 409, "duplicate username was accepted")
        Client(base_url).call(
            "POST",
            "/auth/register",
            {
                "token": payload["token"],
                "username": f"duplicate_{run_tag}",
                "display_name": "Duplicate Retry",
                "password": "OpeningPass!1234",
            },
            expected=201,
        )

    check("a failed registration does not consume the invitation", duplicate_username_preserves_token)

    def revoked_invitation():
        payload = create_invitation()
        admin.call(
            "POST",
            f"/members/invitations/{payload['invitation']['id']}/revoke",
            None,
        )
        _, listing = admin.call("GET", "/members/invitations")
        match = [
            item
            for item in listing["items"]
            if item["id"] == payload["invitation"]["id"]
        ]
        require(match and match[0]["status"] == "REVOKED", "invitation not revoked")
        status, _ = Client(base_url).call(
            "POST",
            "/auth/register",
            {
                "token": payload["token"],
                "username": f"revoked_{run_tag}",
                "display_name": "Revoked",
                "password": "OpeningPass!1234",
            },
            expected=410,
        )
        require(status == 410, "revoked invitation was accepted")

    check("revoked invitations are refused", revoked_invitation)

    def invitation_list_hides_tokens():
        _, listing = admin.call("GET", "/members/invitations")
        require(listing.get("items"), "invitation list is empty")
        for item in listing["items"]:
            require("token" not in item, "listing leaked an invitation token")

    check("invitation listing hides tokens", invitation_list_hides_tokens)

    def only_admin_can_invite():
        status, _ = alice.call(
            "POST", "/members/invitations", {"roles": ["MEMBER"]}, expected=403
        )
        require(status == 403, "a member created an invitation")

    check("only administrators issue invitations", only_admin_can_invite)

    def recovery_flow():
        member = state["member"]
        member.enroll_mfa(state["username"], "OpeningPass!1234")
        member_id = member.member["id"]
        _, issued = admin.call(
            "POST",
            f"/members/{member_id}/recovery",
            {"expires_in_minutes": 30, "reset_mfa": True},
            expected=201,
        )
        token = issued["token"]
        state["recovery_token"] = token
        require(issued["reset_mfa"] is True, "recovery did not request MFA reset")
        Client(base_url).call(
            "POST",
            "/auth/recover",
            {"token": token, "new_password": "Recovered!12345"},
            expected=200,
        )
        status, _ = member.call("GET", "/auth/me", expected=401)
        require(status == 401, "the old session was not revoked")
        replacement = Client(base_url)
        replacement.login(state["username"], "Recovered!12345")
        _, profile = replacement.call("GET", "/auth/me")
        require(profile["member"]["mfa_enabled"] is False, "MFA was not reset")
        old = Client(base_url)
        status, _ = old.raw(
            "POST",
            "/auth/login",
            {"username": state["username"], "password": "OpeningPass!1234"},
        )
        require(status == 401, "the old password still works")

    check("recovery resets the password, MFA, and sessions", recovery_flow)

    def recovery_single_use():
        status, _ = Client(base_url).call(
            "POST",
            "/auth/recover",
            {
                "token": state["recovery_token"],
                "new_password": "Recovered!99999",
            },
            expected=410,
        )
        require(status == 410, "used recovery code was accepted")

    check("a recovery code works once", recovery_single_use)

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
