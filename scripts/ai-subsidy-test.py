#!/usr/bin/env python3
"""Black-box AI subsidy checks.

Requires a freshly seeded development database. The script creates a bounty
submission, accepts it with the assigned reviewer, registers test model prices,
submits an AI claim, and settles it. It intentionally uses test prices only.

    python scripts/ai-subsidy-test.py --base-url http://127.0.0.1:8080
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
    "evaluator1": "ChangeMe!Eval1",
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
                return response.status, json.loads(payload) if payload else None
        except urllib.error.HTTPError as error:
            payload = error.read().decode("utf-8")
            try:
                parsed = json.loads(payload) if payload else None
            except json.JSONDecodeError:
                parsed = {"raw": payload}
            return error.code, parsed

    def call(self, method, path, body=None, expected=200, idempotency=None):
        headers = {}
        if method != "GET":
            headers["X-CSRF-Token"] = self.csrf
        if idempotency:
            headers["Idempotency-Key"] = idempotency
        status, payload = self.raw(method, path, body, headers)
        allowed = expected if isinstance(expected, (list, tuple, set)) else [expected]
        if status not in allowed:
            raise CheckFailure(
                f"{method} {path} returned {status}: {json.dumps(payload)[:600]}"
            )
        return status, payload

    def login(self, username):
        status, payload = self.call(
            "POST",
            "/auth/login",
            {"username": username, "password": PASSWORDS[username]},
            expected=[200, 401],
        )
        if status != 200 and payload.get("error", {}).get("code") == "MFA_REQUIRED":
            try:
                with open(SECRETS, "r", encoding="utf-8") as handle:
                    secret = json.load(handle)[username]
            except (OSError, KeyError, json.JSONDecodeError) as error:
                raise CheckFailure(f"MFA secret unavailable for {username}") from error
            for attempt in range(2):
                if attempt:
                    wait_next_step()
                status, payload = self.call(
                    "POST",
                    "/auth/login",
                    {
                        "username": username,
                        "password": PASSWORDS[username],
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

    def enroll_mfa(self, username):
        if self.member.get("mfa_enabled"):
            return
        _, payload = self.call(
            "POST",
            "/auth/mfa/enroll",
            {"current_password": PASSWORDS[username]},
            expected=[200, 201],
        )
        secret = payload["secret"]
        self.call(
            "POST",
            "/auth/mfa/confirm",
            {"code": totp(secret)},
            expected=[200, 201],
        )
        try:
            with open(SECRETS, "r", encoding="utf-8") as handle:
                secrets = json.load(handle)
        except (OSError, json.JSONDecodeError):
            secrets = {}
        secrets[username] = secret
        os.makedirs(os.path.dirname(SECRETS), exist_ok=True)
        with open(SECRETS, "w", encoding="utf-8") as handle:
            json.dump(secrets, handle, indent=2)
        self.member["mfa_enabled"] = True


def key():
    return str(uuid.uuid4())


def require(condition, message):
    if not condition:
        raise CheckFailure(message)


def run(base_url):
    admin = Client(base_url)
    alice = Client(base_url)
    reviewer = Client(base_url)
    admin.login("admin")
    admin.enroll_mfa("admin")
    alice.login("alice")
    reviewer.login("evaluator1")
    reviewer.enroll_mfa("evaluator1")

    run_tag = uuid.uuid4().hex[:10]
    model_id = ""
    comparator_id = ""
    submission_id = ""
    bounty_id = ""
    claim_id = ""
    envelope_id = ""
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

    def register_models():
        nonlocal model_id, comparator_id
        _, expensive = admin.call(
            "POST",
            "/ai/models",
            {
                "provider": "test-suite",
                "model_name": "expensive",
                "model_version": run_tag,
                "input_price_micro_per_mtok": 3000000,
                "output_price_micro_per_mtok": 15000000,
                "official_reference": "test suite fixture",
            },
            expected=201,
        )
        _, cheap = admin.call(
            "POST",
            "/ai/models",
            {
                "provider": "test-suite",
                "model_name": "cheap",
                "model_version": run_tag,
                "input_price_micro_per_mtok": 300000,
                "output_price_micro_per_mtok": 1500000,
                "official_reference": "test suite fixture",
            },
            expected=201,
        )
        model_id = expensive["model"]["id"]
        comparator_id = cheap["model"]["id"]
        require(model_id and comparator_id, "model registration failed")

    check("register test model prices", register_models)

    def model_validation():
        status, _ = admin.call(
            "POST",
            "/ai/models",
            {
                "provider": "test-suite",
                "model_name": "invalid-discount",
                "discount_bps": 10001,
            },
            expected=400,
        )
        require(status == 400, "an out-of-range discount was accepted")
        status, _ = admin.call(
            "POST",
            "/ai/models",
            {
                "provider": "test-suite",
                "model_name": "invalid-price",
                "input_price_micro_per_mtok": 1000000000000001,
            },
            expected=400,
        )
        require(status == 400, "an excessive model price was accepted")

    check("model pricing inputs are bounded", model_validation)

    def find_envelope():
        nonlocal envelope_id
        _, proposals = admin.call("GET", "/governance/proposals?status=APPROVED&limit=200")
        for proposal in proposals.get("items", []):
            if (
                proposal.get("kind") == "ISSUANCE_ENVELOPE"
                and int(proposal.get("envelope_remaining") or 0) > 0
            ):
                envelope_id = proposal["id"]
                break
        require(envelope_id, "no approved funding envelope with room")

    check("find an approved envelope", find_envelope)

    def create_funded_bounty():
        nonlocal bounty_id
        _, created = admin.call(
            "POST",
            "/bounties",
            {
                "title": "AI subsidy test bounty " + run_tag,
                "description": "Black-box fixture for the AI subsidy suite",
                "category": "ENGINEERING",
                "difficulty": "INTRO",
                "reward_min": 100,
                "reward_max": 1000,
                "envelope_id": envelope_id,
                "reviewer_username": "evaluator1",
            },
            expected=201,
        )
        bounty_id = created["bounty"]["id"]
        require(bounty_id, "test bounty was not created")

    check("create a funded test bounty", create_funded_bounty)

    def create_accepted_submission():
        nonlocal submission_id
        alice.call("POST", f"/bounties/{bounty_id}/claim", None)
        _, submission = alice.call(
            "POST",
            f"/bounties/{bounty_id}/submissions",
            {"content": "AI subsidy test submission " + run_tag},
            expected=201,
        )
        submission_id = submission["submission_id"]
        _, review = reviewer.call(
            "POST",
            f"/submissions/{submission_id}/reviews",
            {
                "total_score": 90,
                "decision": "ACCEPTED",
                "reward_amount": 1000,
                "comments": "Accepted for the AI subsidy test",
            },
        )
        require(review["submission_status"] == "ACCEPTED", "submission not accepted")

    check("create and accept a submission", create_accepted_submission)

    def submit_claim():
        nonlocal claim_id
        idempotency = key()
        _, payload = alice.call(
            "POST",
            "/ai/claims",
            {
                "bounty_id": bounty_id,
                "submission_id": submission_id,
                "model_id": model_id,
                "comparator_model_id": comparator_id,
                "period_start": "2026-12-01",
                "period_end": "2026-12-07",
                "input_tokens": 1000000,
                "output_tokens": 500000,
                "functionality": 35,
                "quality": 25,
                "understanding": 25,
                "evidence": "Redacted usage export",
                "explanation": "Usage for the accepted submission",
            },
            expected=201,
            idempotency=idempotency,
        )
        claim_id = payload["claim"]["id"]
        require(payload["claim"]["status"] == "SUBMITTED", "claim not submitted")
        require(payload["claim"]["subsidy"] > 0, "calculated subsidy is zero")
        _, replay = alice.call(
            "POST",
            "/ai/claims",
            {
                "bounty_id": bounty_id,
                "submission_id": submission_id,
                "model_id": model_id,
                "comparator_model_id": comparator_id,
                "period_start": "2026-12-01",
                "period_end": "2026-12-07",
                "input_tokens": 1000000,
                "output_tokens": 500000,
                "functionality": 35,
                "quality": 25,
                "understanding": 25,
            },
            expected=201,
            idempotency=idempotency,
        )
        require(replay["claim"]["id"] == claim_id, "idempotent claim replay changed id")

    check("submit a claim and replay it", submit_claim)

    def duplicate_rejected():
        status, _ = alice.call(
            "POST",
            "/ai/claims",
            {
                "bounty_id": bounty_id,
                "submission_id": submission_id,
                "model_id": model_id,
                "comparator_model_id": comparator_id,
                "period_start": "2026-12-01",
                "period_end": "2026-12-07",
                "input_tokens": 1000000,
                "output_tokens": 500000,
                "functionality": 35,
                "quality": 25,
                "understanding": 25,
            },
            expected=409,
            idempotency=key(),
        )
        require(status == 409, "duplicate usage claim accepted")

    check("duplicate usage is rejected", duplicate_rejected)

    def claim_validation():
        status, _ = alice.call(
            "POST",
            "/ai/claims",
            {
                "bounty_id": bounty_id,
                "submission_id": submission_id,
                "model_id": model_id,
                "comparator_model_id": comparator_id,
                "period_start": "2027-01-01",
                "period_end": "2027-01-07",
                "input_tokens": 1,
                "functionality": 4294967297,
                "quality": 1,
                "understanding": 1,
            },
            expected=400,
            idempotency=key(),
        )
        require(status == 400, "an overflowing quality score was accepted")

    check("claim inputs are bounded", claim_validation)

    def self_review_rejected():
        status, _ = alice.call(
            "POST",
            f"/ai/claims/{claim_id}/review",
            {"action": "approve", "envelope_id": envelope_id, "note": "self"},
            expected=403,
        )
        require(status == 403, "self review was accepted")

    check("self review is rejected", self_review_rejected)

    def approve_and_settle():
        _, payload = admin.call(
            "POST",
            f"/ai/claims/{claim_id}/review",
            {
                "action": "approve",
                "envelope_id": envelope_id,
                "note": "Usage, prices, and comparator verified",
                "functionality": 35,
                "quality": 25,
                "understanding": 25,
            },
        )
        require(payload["claim"]["status"] == "SETTLED", "claim not settled")
        require(payload["claim"]["subsidy"] > 0, "settled subsidy is zero")
        require(payload["xp_awarded"] > 0, "no XP was issued")
        require(payload["ledger_transaction_id"], "no ledger transaction")

    check("approve and settle", approve_and_settle)

    def read_back():
        _, payload = alice.call("GET", f"/ai/claims/{claim_id}")
        require(payload["claim"]["status"] == "SETTLED", "claim lost its status")
        _, claims = alice.call("GET", "/ai/claims?limit=50")
        require(any(item["id"] == claim_id for item in claims["items"]),
                "claim missing from the member list")

    check("read back the settled claim", read_back)

    def appeal_flow():
        nonlocal appeal_id
        _, before_wallet = alice.call("GET", "/wallets")
        before = int(before_wallet["items"][0]["balance"])
        _, created = alice.call(
            "POST",
            f"/ai/claims/{claim_id}/appeals",
            {
                "reason": "The comparator price used in the determination was out of date.",
                "evidence": "Official price page captured on the correct date.",
            },
            expected=201,
        )
        appeal_id = created["id"]
        status, _ = alice.call(
            "POST",
            f"/ai/claims/{claim_id}/appeals",
            {
                "reason": "The comparator price used in the determination was out of date.",
            },
            expected=409,
        )
        require(status == 409, "a duplicate open appeal was accepted")
        status, _ = alice.call(
            "POST",
            f"/ai/appeals/{appeal_id}/decide",
            {"decision": "UPHELD", "note": "self"},
            expected=403,
        )
        require(status == 403, "a claimant decided their own appeal")
        _, decided = reviewer.call(
            "POST",
            f"/ai/appeals/{appeal_id}/decide",
            {
                "decision": "OVERTURNED",
                "note": "The comparator source was stale; a correction is due.",
                "adjustment_minor": 100,
                "envelope_id": envelope_id,
            },
        )
        require(decided["status"] == "OVERTURNED", "appeal was not overturned")
        require(decided["adjustment_transaction_id"], "no adjustment transaction")
        _, after_wallet = alice.call("GET", "/wallets")
        require(
            int(after_wallet["items"][0]["balance"]) == before + 100,
            "appeal adjustment did not reach the member",
        )
        _, appeals = alice.call("GET", "/ai/appeals?limit=50")
        require(any(item["id"] == appeal_id for item in appeals["items"]),
                "appeal missing from the list")

    appeal_id = ""
    check("appeals support an independent correction", appeal_flow)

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
