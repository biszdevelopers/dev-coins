#!/usr/bin/env python3
"""Black-box checks for administrator temporary-password resets.

Requires a development database and a running server. The admin account may
enrol MFA during the run; its secret is stored in .local/smoke-secrets.json.

    python scripts/admin-password-reset-test.py --base-url http://127.0.0.1:8080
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

    def call(self, method, path, body=None, csrf=True, expected=200):
        headers = {}
        if csrf and method != "GET":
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
            "POST", "/auth/login", body, csrf=False, expected=[200, 401]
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
                    csrf=False,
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
    admin.login("admin", PASSWORDS["admin"])
    admin.enroll_mfa("admin", PASSWORDS["admin"])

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

    username = f"reset_{run_tag}"
    old_password = "TargetPass!1234"
    _, created = admin.call(
        "POST",
        "/members",
        {
            "username": username,
            "display_name": "Reset Target",
            "password": old_password,
            "roles": ["MEMBER"],
        },
        expected=201,
    )
    member_id = created.get("id") or created.get("member", {}).get("id")
    if not member_id:
        raise CheckFailure("member creation returned no id")
    state["member_id"] = member_id
    state["username"] = username
    state["old_password"] = old_password

    target = Client(base_url)
    target.login(username, old_password)
    target.enroll_mfa(username, old_password)

    def admin_reset_succeeds():
        status, payload = admin.call(
            "POST",
            f"/members/{member_id}/password-reset",
            {"reset_mfa": True},
            expected=201,
        )
        require(status == 201, "reset did not return 201")
        require(payload.get("member_id") == member_id, "wrong member_id")
        require(payload.get("username") == username, "wrong username")
        require(payload.get("reset_mfa") is True, "reset_mfa was not echoed")
        require(
            payload.get("must_change_password") is True,
            "must_change_password was not true",
        )
        temporary = payload.get("temporary_password")
        require(isinstance(temporary, str), "temporary password missing")
        require(len(temporary) >= 16, "temporary password is shorter than 16")
        require(
            any(c.isupper() for c in temporary)
            and any(c.islower() for c in temporary)
            and any(c.isdigit() for c in temporary),
            "temporary password lacks an upper/lower/digit character",
        )
        require(temporary != old_password, "temporary password reused old password")
        state["temporary_password"] = temporary

    check("admin MFA-verified password reset succeeds", admin_reset_succeeds)

    def target_sessions_revoked():
        status, _ = target.call("GET", "/auth/me", expected=401)
        require(status == 401, "target session survived the reset")
        old = Client(base_url)
        status, _ = old.raw(
            "POST",
            "/auth/login",
            {"username": username, "password": state["old_password"]},
        )
        require(status == 401, "the old password still works")

    check("reset revokes target sessions and old password", target_sessions_revoked)

    def temporary_password_login_and_me():
        temporary = state.get("temporary_password")
        require(temporary, "no temporary password from previous check")
        client = Client(base_url)
        payload = client.login(username, temporary)
        require(
            payload.get("member", {}).get("password_change_required") is True,
            "login profile did not report password_change_required",
        )
        require(
            payload.get("member", {}).get("mfa_enabled") is False,
            "reset_mfa=true did not clear MFA",
        )
        _, me = client.call("GET", "/auth/me")
        require(
            me.get("member", {}).get("password_change_required") is True,
            "/auth/me did not report password_change_required",
        )
        state["temporary_client"] = client

    check("temporary password logs in and /auth/me requires a change", temporary_password_login_and_me)

    def blocked_api_requires_password_change():
        client = state.get("temporary_client")
        require(client, "no temporary-password session")
        status, payload = client.call("GET", "/xp", expected=403)
        require(status == 403, "blocked API was not forbidden")
        error = payload.get("error", {})
        require(
            error.get("code") == "PASSWORD_CHANGE_REQUIRED",
            f"unexpected error code: {error.get('code')}",
        )
        require(
            error.get("message")
            == "You must choose a new password before continuing.",
            f"unexpected error message: {error.get('message')}",
        )
        status, payload = client.call(
            "POST",
            "/complaints",
            {"subject": "blocked", "body": "blocked"},
            csrf=False,
            expected=403,
        )
        require(
            payload.get("error", {}).get("code") == "CSRF_FAILED",
            "CSRF was not checked before the password-change block",
        )
        status, payload = client.call(
            "POST",
            "/complaints",
            {"subject": "blocked", "body": "blocked"},
            expected=403,
        )
        require(
            payload.get("error", {}).get("code") == "PASSWORD_CHANGE_REQUIRED",
            "state-changing call was not blocked",
        )

    check("blocked API returns PASSWORD_CHANGE_REQUIRED", blocked_api_requires_password_change)

    def password_change_clears_flag():
        client = state.get("temporary_client")
        require(client, "no temporary-password session")
        temporary = state["temporary_password"]
        new_password = "AfterReset!Pass1234"
        state["new_password"] = new_password
        client.call(
            "POST",
            "/auth/password",
            {"current_password": temporary, "new_password": new_password},
            expected=200,
        )
        _, me = client.call("GET", "/auth/me")
        require(
            me.get("member", {}).get("password_change_required") is False,
            "password_change_required was not cleared",
        )
        client.call("GET", "/xp", expected=200)
        old = Client(base_url)
        status, _ = old.raw(
            "POST",
            "/auth/login",
            {"username": username, "password": temporary},
        )
        require(status == 401, "the temporary password still works")
        relogin = Client(base_url)
        relogin.login(username, new_password)
        state["member_client"] = relogin

    check("password change clears the flag and unblocks the API", password_change_clears_flag)

    def self_and_system_rejected():
        status, payload = admin.call(
            "POST",
            f"/members/{admin.member['id']}/password-reset",
            {"reset_mfa": True},
            expected=422,
        )
        require(
            payload.get("error", {}).get("code") == "CANNOT_RESET_SELF",
            "self reset was not rejected",
        )
        _, listing = admin.call("GET", "/admin/members?query=__treasury__&limit=20")
        system_members = [
            item
            for item in listing.get("items", [])
            if item.get("username") == "__treasury__"
        ]
        require(system_members, "seeded system account not found")
        status, payload = admin.call(
            "POST",
            f"/members/{system_members[0]['id']}/password-reset",
            {"reset_mfa": True},
            expected=422,
        )
        require(
            payload.get("error", {}).get("code") == "SYSTEM_MEMBER",
            "system account reset was not rejected",
        )
        status, payload = admin.call(
            "POST",
            "/members/999999999/password-reset",
            {"reset_mfa": True},
            expected=404,
        )
        require(
            payload.get("error", {}).get("code") == "MEMBER_NOT_FOUND",
            "unknown member was not rejected",
        )

    check("self, system and unknown member resets are rejected", self_and_system_rejected)

    def audit_and_notification_hide_password():
        temporary = state["temporary_password"]
        member_client = state.get("member_client")
        require(member_client, "no member session")
        _, notifications = member_client.call("GET", "/notifications?limit=100")
        notification_text = json.dumps(notifications)
        require(
            temporary not in notification_text,
            "notification leaked the temporary password",
        )
        require(
            any(
                item.get("kind") == "SECURITY"
                for item in notifications.get("items", [])
            ),
            "security notification missing",
        )
        _, audit = admin.call("GET", "/reports/audit?limit=200")
        audit_text = json.dumps(audit)
        require(temporary not in audit_text, "audit leaked the temporary password")
        matches = [
            item
            for item in audit.get("items", [])
            if item.get("event_type") == "ADMIN_PASSWORD_RESET"
            and str(item.get("reference_id")) == member_id
        ]
        require(matches, "ADMIN_PASSWORD_RESET audit event missing")
        payload = matches[0].get("payload", {})
        require(
            set(payload.keys()) == {"member_id", "reset_mfa"},
            f"unexpected audit payload keys: {sorted(payload.keys())}",
        )
        require(str(payload.get("member_id")) == member_id, "wrong payload member_id")
        require(payload.get("reset_mfa") is True, "wrong payload reset_mfa")

    check("audit and notification contain no temporary password", audit_and_notification_hide_password)

    def recovery_clears_forced_change():
        _, reset = admin.call(
            "POST",
            f"/members/{member_id}/password-reset",
            {},
            expected=201,
        )
        second_temporary = reset["temporary_password"]
        state["second_temporary_password"] = second_temporary
        temporary_client = Client(base_url)
        login_payload = temporary_client.login(username, second_temporary)
        require(
            login_payload.get("member", {}).get("password_change_required") is True,
            "second reset did not force a password change",
        )
        _, issued = admin.call(
            "POST",
            f"/members/{member_id}/recovery",
            {"expires_in_minutes": 30, "reset_mfa": True},
            expected=201,
        )
        recovered_password = "Recovered!AfterReset1"
        Client(base_url).call(
            "POST",
            "/auth/recover",
            {"token": issued["token"], "new_password": recovered_password},
            csrf=False,
            expected=200,
        )
        recovered = Client(base_url)
        recovered_payload = recovered.login(username, recovered_password)
        require(
            recovered_payload.get("member", {}).get("password_change_required") is False,
            "recovery did not clear password_change_required",
        )
        recovered.call("GET", "/xp", expected=200)

    check("account recovery clears the forced password change", recovery_clears_forced_change)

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
