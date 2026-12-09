#!/usr/bin/env python3
"""Black-box smoke and security checks for a running DCMS server.

Requires a freshly seeded development database (dcms-server --seed-dev) and a
server listening on the given base URL. Uses only the Python standard library.

Example:
    .\\Makefile dev            # in another terminal
    python scripts/smoke-test.py --base-url http://127.0.0.1:8080

MFA secrets are stored in .local/smoke-secrets.json so the checks can be rerun
against the same database. This is a local test artifact and is gitignored.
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
DEFAULT_SECRETS = os.path.join(ROOT, ".local", "smoke-secrets.json")
PASSWORDS = {
    "admin": "ChangeMe!Admin1",
    "evaluator1": "ChangeMe!Eval1",
    "evaluator2": "ChangeMe!Eval2",
    "alice": "ChangeMe!Alice1",
    "bob": "ChangeMe!Bob1",
}


class CheckFailure(Exception):
    pass


class ApiClient:
    def __init__(self, base_url: str):
        self.base_url = base_url.rstrip("/")
        self.jar = http.cookiejar.CookieJar()
        self.opener = urllib.request.build_opener(
            urllib.request.HTTPCookieProcessor(self.jar)
        )
        self.csrf = ""
        self.username = ""
        self.member = {}

    def raw(self, method, path, body=None, headers=None, timeout=30):
        url = self.base_url + path
        data = None
        request_headers = {"Accept": "application/json"}
        if body is not None:
            data = json.dumps(body).encode("utf-8")
            request_headers["Content-Type"] = "application/json"
        if headers:
            request_headers.update(headers)
        request = urllib.request.Request(
            url, data=data, headers=request_headers, method=method
        )
        try:
            with self.opener.open(request, timeout=timeout) as response:
                payload = response.read().decode("utf-8")
                parsed = json.loads(payload) if payload else None
                return response.status, parsed, dict(response.headers)
        except urllib.error.HTTPError as error:
            payload = error.read().decode("utf-8")
            try:
                parsed = json.loads(payload) if payload else None
            except json.JSONDecodeError:
                parsed = {"raw": payload}
            return error.code, parsed, dict(error.headers)

    def call(self, method, path, body=None, csrf=True, idempotency=None,
             expected=None):
        headers = {}
        if csrf and method in ("POST", "PUT", "PATCH", "DELETE"):
            headers["X-CSRF-Token"] = self.csrf
        if idempotency:
            headers["Idempotency-Key"] = idempotency
        status, payload, _ = self.raw(method, "/api/v1" + path, body, headers)
        if expected is not None and status not in (
            expected if isinstance(expected, (list, tuple, set)) else [expected]
        ):
            raise CheckFailure(
                f"{method} {path} returned {status}: {json.dumps(payload)[:600]}"
            )
        return status, payload

    def login(self, username, password, code=None):
        body = {"username": username, "password": password}
        if code:
            body["code"] = code
        status, payload = self.call(
            "POST", "/auth/login", body, csrf=False, expected=[200, 401, 429]
        )
        if status != 200:
            error = (payload or {}).get("error", {})
            return None, error
        self.csrf = payload.get("csrf_token", "")
        self.member = payload.get("member", {})
        self.username = username
        return payload, None


def load_secrets(path):
    try:
        with open(path, "r", encoding="utf-8") as handle:
            return json.load(handle)
    except (OSError, json.JSONDecodeError):
        return {}


def save_secrets(path, secrets):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as handle:
        json.dump(secrets, handle, indent=2, sort_keys=True)
    try:
        os.chmod(path, 0o600)
    except OSError:
        pass


def base32_decode(text):
    alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567"
    buffer = 0
    bits = 0
    output = bytearray()
    for char in text.strip().replace(" ", "").upper():
        if char == "=":
            continue
        index = alphabet.find(char)
        if index < 0:
            raise ValueError("invalid base32 secret")
        buffer = (buffer << 5) | index
        bits += 5
        if bits >= 8:
            output.append((buffer >> (bits - 8)) & 0xFF)
            bits -= 8
    return bytes(output)


def totp(secret, at=None):
    counter = int((at if at is not None else time.time()) / 30)
    message = struct.pack(">Q", counter)
    digest = hmac.new(base32_decode(secret), message, hashlib.sha256).digest()
    offset = digest[-1] & 0x0F
    value = struct.unpack(">I", digest[offset:offset + 4])[0] & 0x7FFFFFFF
    return f"{value % 1000000:06d}"


def authenticate(base_url, username, secrets, secret_path, enroll_mfa=False):
    client = ApiClient(base_url)
    stored = secrets.get(username)
    payload, error = client.login(username, PASSWORDS[username],
                                  totp(stored, time.time() + 30) if stored else None)
    if payload is not None:
        if enroll_mfa and not client.member.get("mfa_enabled"):
            status, enrollment = client.call(
                "POST", "/auth/mfa/enroll",
                {"current_password": PASSWORDS[username]},
                expected=[200, 201]
            )
            secret = enrollment["secret"]
            status, _ = client.call(
                "POST", "/auth/mfa/confirm", {"code": totp(secret)},
                expected=[200, 201],
            )
            secrets[username] = secret
            save_secrets(secret_path, secrets)
        return client
    if error and error.get("code") == "MFA_REQUIRED":
        raise CheckFailure(
            f"{username} has MFA enabled but no secret is stored in "
            f"{secret_path}. Provide the existing TOTP secret or reset the "
            "development database."
        )
    raise CheckFailure(f"login failed for {username}: {error}")


class Suite:
    def __init__(self):
        self.passed = []
        self.failed = []

    def check(self, name, function):
        try:
            function()
            self.passed.append(name)
            print(f"PASS  {name}")
        except Exception as error:  # noqa: BLE001 - report every failure
            self.failed.append((name, str(error)))
            print(f"FAIL  {name}: {error}")


def require(condition, message):
    if not condition:
        raise CheckFailure(message)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--base-url", default="http://127.0.0.1:8080")
    parser.add_argument("--secrets", default=DEFAULT_SECRETS)
    parser.add_argument("--keep-secrets", action="store_true")
    args = parser.parse_args()

    if not args.keep_secrets and os.path.exists(args.secrets):
        # Reuse is the default; only warn when it exists.
        pass
    secrets = load_secrets(args.secrets)
    suite = Suite()

    anonymous = ApiClient(args.base_url)
    suite.check(
        "health endpoint",
        lambda: require(
            anonymous.call("GET", "/health", expected=200)[0] == 200,
            "health failed",
        ),
    )

    try:
        admin = authenticate(args.base_url, "admin", secrets, args.secrets,
                              enroll_mfa=True)
        alice = authenticate(args.base_url, "alice", secrets, args.secrets)
        bob = authenticate(args.base_url, "bob", secrets, args.secrets)
        evaluator1 = authenticate(
            args.base_url, "evaluator1", secrets, args.secrets,
            enroll_mfa=True
        )
        evaluator2 = authenticate(
            args.base_url, "evaluator2", secrets, args.secrets,
            enroll_mfa=True
        )
    except CheckFailure as error:
        print(f"FATAL: {error}")
        return 2

    def me_and_roles():
        status, payload = alice.call("GET", "/auth/me", expected=200)
        require(payload["member"]["username"] == "alice", "wrong member")
        require("MEMBER" in payload["member"]["roles"], "missing MEMBER role")
        require(payload.get("csrf_token"), "missing CSRF token")

    suite.check("session and roles", me_and_roles)

    def csrf_required():
        status, _ = alice.call(
            "POST", "/complaints", {"subject": "csrf", "body": "csrf"},
            csrf=False, expected=403,
        )
        require(status == 403, "CSRF must be enforced")

    suite.check("CSRF enforcement", csrf_required)

    def sql_injection_login():
        attacker = ApiClient(args.base_url)
        payload, error = attacker.login("' OR 1=1 --", "x")
        require(payload is None, "SQL injection login succeeded")
        require(error and error.get("code") == "INVALID_CREDENTIALS",
                "unexpected login error")

    suite.check("SQL injection login rejected", sql_injection_login)

    def wallet_privacy():
        status, _ = alice.call(
            "GET", "/wallets?member_username=admin", expected=403
        )
        require(status == 403, "member inspected another wallet")

    suite.check("wallet IDOR blocked", wallet_privacy)

    def transfer():
        status, wallets = alice.call("GET", "/wallets", expected=200)
        before = wallets["items"][0]["balance"]
        status, payload = bob.call("GET", "/wallets", expected=200)
        bob_before = payload["items"][0]["balance"]
        key = str(uuid.uuid4())
        status, result = alice.call(
            "POST",
            "/transfers",
            {
                "recipient_username": "bob",
                "amount": 250,
                "description": "Smoke test transfer",
            },
            idempotency=key,
            expected=[200, 201],
        )
        first_id = result.get("transaction_id")
        require(first_id, "transfer returned no transaction id")
        status, replay = alice.call(
            "POST",
            "/transfers",
            {"recipient_username": "bob", "amount": 250},
            idempotency=key,
            expected=[200, 201, 409],
        )
        if status != 409:
            require(replay.get("transaction_id") == first_id,
                    "idempotent replay created a new transaction")
        _, wallets_after = alice.call("GET", "/wallets", expected=200)
        _, bob_after = bob.call("GET", "/wallets", expected=200)
        require(wallets_after["items"][0]["balance"] == before - 250,
                "sender balance did not decrease exactly once")
        require(bob_after["items"][0]["balance"] == bob_before + 250,
                "recipient balance did not increase")

    suite.check("transfer and idempotency", transfer)

    def proposal_creation():
        status, payload = admin.call(
            "POST",
            "/governance/proposals",
            {
                "kind": "ISSUANCE",
                "category": "MONETARY_POLICY",
                "amount": 5000,
                "recipient_username": "bob",
                "title": "Smoke test issuance",
                "rationale": "Automated integration test of authorised issuance.",
                "financial_impact": "Test only",
                "supply_change": "+50 DC",
                "purchasing_power_impact": "Not measured in test",
            },
            expected=[200, 201],
        )
        require(payload.get("id") or (payload.get("proposal") or {}).get("id"),
                "proposal returned no id")
        proposal = payload if payload.get("id") else payload["proposal"]
        return proposal["id"]

    try:
        proposal_id = proposal_creation()
        suite.passed.append("DMC proposal creation")
        print("PASS  DMC proposal creation")
    except Exception as error:  # noqa: BLE001
        proposal_id = None
        suite.failed.append(("DMC proposal creation", str(error)))
        print(f"FAIL  DMC proposal creation: {error}")

    if proposal_id:
        def proposal_votes():
            _, bob_before_payload = bob.call("GET", "/wallets", expected=200)
            bob_before = bob_before_payload["items"][0]["balance"]
            admin.call("POST", f"/governance/proposals/{proposal_id}/votes",
                       {"vote": "APPROVE", "reason": "smoke"}, expected=200)
            evaluator1.call(
                "POST", f"/governance/proposals/{proposal_id}/votes",
                {"vote": "APPROVE", "reason": "smoke"}, expected=200
            )
            evaluator2.call(
                "POST", f"/governance/proposals/{proposal_id}/votes",
                {"vote": "APPROVE", "reason": "smoke"}, expected=200
            )
            _, bob_after_payload = bob.call("GET", "/wallets", expected=200)
            require(
                bob_after_payload["items"][0]["balance"] == bob_before + 5000,
                "approved proposal did not issue exactly 5000 minor units",
            )
            status, _ = evaluator2.call(
                "POST", f"/governance/proposals/{proposal_id}/votes",
                {"vote": "APPROVE", "reason": "late"}, expected=[200, 409]
            )
            require(status == 409, "voting continued after execution")

        suite.check("DMC threshold and atomic issuance", proposal_votes)

    def bounty_flow():
        _, listing = alice.call("GET", "/bounties?status=OPEN", expected=200)
        items = listing.get("items", [])
        require(items, "no open bounty in the seed")
        bounty = items[0]
        alice.call("POST", f"/bounties/{bounty['id']}/claim", None,
                   expected=[200, 201])
        _, submission = alice.call(
            "POST",
            f"/bounties/{bounty['id']}/submissions",
            {"content": "Smoke-test submission explaining the fix."},
            expected=[200, 201],
        )
        submission_id = submission.get("submission_id") or submission.get(
            "id"
        ) or (submission.get("submission") or {}).get("id")
        require(submission_id, "submission returned no id")
        _, before_payload = alice.call("GET", "/wallets", expected=200)
        before = before_payload["items"][0]["balance"]
        evaluator1.call(
            "POST",
            f"/submissions/{submission_id}/reviews",
            {
                "total_score": 90,
                "comments": "Verified in smoke test.",
                "decision": "ACCEPTED",
                "reward_amount": 1000,
            },
            expected=[200, 201],
        )
        _, after_payload = alice.call("GET", "/wallets", expected=200)
        require(after_payload["items"][0]["balance"] == before + 1000,
                "accepted bounty did not grant the authorised reward")

    suite.check("bounty lifecycle and reward envelope", bounty_flow)

    def market_flow():
        _, listing = alice.call("GET", "/markets", expected=200)
        markets = listing.get("items", [])
        require(markets, "no market in the seed")
        market = markets[0]
        _, before_payload = alice.call("GET", "/wallets", expected=200)
        before = before_payload["items"][0]["balance"]
        _, order = alice.call(
            "POST",
            "/orders",
            {
                "market_id": market["id"],
                "side": "BUY",
                "price": 900,
                "quantity": 1,
            },
            idempotency=str(uuid.uuid4()),
            expected=[200, 201],
        )
        require(order.get("id") or (order.get("order") or {}).get("id"),
                "order returned no id")
        _, after_payload = alice.call("GET", "/wallets", expected=200)
        after = after_payload["items"][0]["balance"]
        require(after == before - 900,
                "buy order did not debit the resting ask price")
        _, holdings = alice.call(
            "GET", f"/markets/{market['id']}/holdings", expected=200
        )
        require(holdings.get("quantity", 0) >= 1,
                "buyer did not receive commodity holdings")

    suite.check("order matching and settlement", market_flow)

    def asset_acquisition():
        _, before_payload = alice.call("GET", "/wallets", expected=200)
        before = before_payload["items"][0]["balance"]
        _, proposal = admin.call(
            "POST",
            "/governance/proposals",
            {
                "kind": "ASSET_ACQUISITION",
                "category": "ASSET_ACQUISITION",
                "amount": 1800,
                "recipient_username": "alice",
                "title": "Smoke test asset acquisition approval",
                "rationale": "Approve the acquisition of a test USB hub.",
                "financial_impact": "Issues exactly 18.00 DC to the seller.",
                "supply_change": "+18.00 DC",
                "purchasing_power_impact": "Not measured in test",
            },
            expected=[200, 201],
        )
        proposal_id = proposal.get("id") or (
            proposal.get("proposal") or {}
        ).get("id")
        require(proposal_id, "acquisition proposal returned no id")
        admin.call(
            "POST", f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "smoke acquisition"},
            expected=200,
        )
        evaluator1.call(
            "POST", f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "smoke acquisition"},
            expected=200,
        )
        status, result = admin.call(
            "POST",
            "/assets/acquisitions",
            {
                "proposal_id": proposal_id,
                "seller_username": "alice",
                "asset": {
                    "name": "Smoke test USB hub",
                    "description": "Used hub acquired in automated test.",
                    "category": "Computer peripherals",
                    "condition_grade": "USED_GOOD",
                    "custodian": "Club Administrator",
                    "location": "Test shelf",
                },
                "usd_value_cents": 2000,
                "haircut_bps": 1000,
                "procurement": True,
                "evidence": "Automated smoke test comparable-sales evidence.",
            },
            idempotency=str(uuid.uuid4()),
            expected=[200, 201],
        )
        _, after_payload = alice.call("GET", "/wallets", expected=200)
        after = after_payload["items"][0]["balance"]
        require(after == before + 1800,
                f"asset acquisition issued {after - before} instead of 1800")
        admin.call("GET", "/inventory", expected=200)

    suite.check("treasury asset acquisition and issuance", asset_acquisition)

    def auction_flow():
        _, listing = alice.call("GET", "/auctions", expected=200)
        auctions = [item for item in listing.get("items", [])
                    if item.get("status") == "OPEN"]
        require(auctions, "no open auction in the seed")
        auction = auctions[0]
        alice.call(
            "POST", f"/auctions/{auction['id']}/bids", {"amount": 1500},
            idempotency=str(uuid.uuid4()), expected=[200, 201]
        )
        status, _ = bob.call(
            "POST", f"/auctions/{auction['id']}/bids", {"amount": 1600},
            idempotency=str(uuid.uuid4()), expected=[200, 201]
        )
        _, detail = alice.call("GET", f"/auctions/{auction['id']}",
                               expected=200)
        bids = detail.get("bids", [])
        require(bids, "auction detail has no bids")
        require(max(bid["amount"] for bid in bids) == 1600,
                "highest bid was not recorded")

    suite.check("auction bidding and escrow", auction_flow)

    def index_flow():
        status, payload = anonymous.call("GET", "/index", expected=[200, 404])
        if status == 404:
            return
        evaluator1.call("POST", "/index/snapshots", None,
                        expected=[200, 201])
        _, latest = evaluator1.call("GET", "/index", expected=200)
        snapshot = latest.get("snapshot")
        require(snapshot is not None, "snapshot was not created")
        require(snapshot.get("stale") is True,
                "index should be stale with seeded observation counts")
        require(snapshot.get("observation_count", 0) >= 1,
                "observation count missing")

    suite.check("index does not fabricate values", index_flow)

    def reports():
        _, supply = evaluator1.call("GET", "/reports/supply", expected=200)
        reconciliation = supply.get("reconciliation", {})
        require(reconciliation.get("unbalanced_transactions", 0) == 0,
                "unbalanced ledger transaction found")
        evaluator1.call("GET", "/reports/analytics", expected=200)
        evaluator1.call("GET", "/reports/audit?limit=50", expected=200)
        _ = evaluator2.call("GET", "/reports/audit?limit=50", expected=200)
        status, _ = alice.call("GET", "/reports/supply", expected=403)
        require(status == 403, "member accessed supply report")

    suite.check("reports and audit authorization", reports)

    def audit_chain():
        _, result = evaluator1.call("GET", "/audit/verify", expected=200)
        require(result.get("valid") is True, "audit chain is not valid")

    suite.check("audit hash chain", audit_chain)

    def privacy():
        _, exported = alice.call("GET", "/privacy/export", expected=200)
        require(exported["member"]["username"] == "alice",
                "export did not contain the member")
        _, complaint = alice.call(
            "POST", "/privacy/deletion-request",
            {"reason": "smoke test"}, expected=[200, 202]
        )
        complaint_id = complaint.get("complaint_id")
        require(complaint_id, "deletion request returned no complaint id")
        admin.call(
            "POST", f"/complaints/{complaint_id}/resolve",
            {"resolution": "Test request reviewed and closed."},
            expected=200,
        )

    suite.check("privacy export and deletion request", privacy)

    def admin_member():
        username = "smoke" + uuid.uuid4().hex[:8]
        admin.call(
            "POST", "/members",
            {
                "username": username,
                "display_name": "Smoke Member",
                "password": "SmokeTest!1234",
                "roles": ["MEMBER"],
            },
            expected=[200, 201],
        )
        candidate = ApiClient(args.base_url)
        payload, error = candidate.login(username, "SmokeTest!1234")
        require(payload is not None, f"new member login failed: {error}")
        status, _ = admin.call(
            "POST", "/members",
            {
                "username": "puppet" + uuid.uuid4().hex[:8],
                "display_name": "Puppet",
                "password": "PuppetPass!1234",
                "roles": ["DMC_MEMBER"],
            },
            expected=[422],
        )
        require(status == 422, "administrator could grant a DMC seat")

    suite.check("admin member creation", admin_member)

    def disclosures():
        status, _ = anonymous.call("GET", "/disclosures", expected=200)
        require(status == 200, "public disclosures failed")

    suite.check("public disclosures", disclosures)

    def privilege_escalation():
        for method, path, body in [
            ("POST", "/members", {"username": "intruder", "display_name": "X",
                                  "password": "Intruder!1234", "roles": []}),
            ("POST", "/bounties", {"title": "x", "description": "x",
                                   "category": "x", "reward_min": 1,
                                   "reward_max": 1}),
            ("POST", "/governance/proposals", {"kind": "ISSUANCE",
                                                "category": "GENESIS",
                                                "amount": 1, "title": "x",
                                                "rationale": "x"}),
            ("POST", "/index/snapshots", None),
            ("GET", "/audit/verify", None),
        ]:
            status, _ = alice.call(method, path, body, expected=403)
            require(status == 403, f"{method} {path} was not forbidden")

    suite.check("privilege escalation blocked", privilege_escalation)

    def stored_xss_is_plain_text():
        payload = "<script>alert('xss')</script>"
        status, complaint = alice.call(
            "POST", "/complaints",
            {"subject": payload, "body": "<img src=x onerror=alert(1)>"},
            expected=[200, 201],
        )
        complaint_id = complaint.get("id") or (
            complaint.get("complaint") or {}
        ).get("id")
        require(complaint_id, "complaint id missing")
        status, listing = admin.call("GET", "/complaints?limit=100",
                                     expected=200)
        found = [item for item in listing.get("items", [])
                 if item.get("id") == complaint_id]
        require(found and found[0]["subject"] == payload,
                "stored content was altered or missing")
        admin.call("POST", f"/complaints/{complaint_id}/resolve",
                   {"resolution": "XSS test closed."}, expected=200)

    suite.check("stored content remains plain text", stored_xss_is_plain_text)

    def oversized_request_rejected():
        huge = "x" * (1024 * 1024 + 100)
        status, _ = anonymous.call(
            "POST", "/auth/login",
            {"username": huge, "password": "irrelevant"},
            csrf=False, expected=[413, 400],
        )
        require(status == 413, f"oversized body returned {status}")

    suite.check("oversized request rejected", oversized_request_rejected)

    def login_throttle():
        attacker = ApiClient(args.base_url)
        username = "nobody" + uuid.uuid4().hex[:8]
        statuses = []
        for _ in range(6):
            _, error = attacker.login(username, "wrong-password")
            statuses.append(
                (error or {}).get("code") if isinstance(error, dict) else None
            )
        require(statuses[-1] == "TOO_MANY_ATTEMPTS",
                f"login throttle not applied: {statuses}")

    suite.check("login throttling", login_throttle)

    def logout_invalidates_session():
        victim = ApiClient(args.base_url)
        payload, error = victim.login("bob", PASSWORDS["bob"])
        require(payload is not None, f"logout test login failed: {error}")
        victim.call("POST", "/auth/logout", None, expected=200)
        status, _ = victim.call("GET", "/auth/me", expected=401)
        require(status == 401, "session remained valid after logout")

    suite.check("logout invalidates session", logout_invalidates_session)

    print()
    print(f"{len(suite.passed)} passed, {len(suite.failed)} failed")
    if suite.failed:
        for name, error in suite.failed:
            print(f"  FAILED {name}: {error}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
