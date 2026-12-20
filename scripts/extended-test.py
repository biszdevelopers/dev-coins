#!/usr/bin/env python3
"""Extended DCMS integration checks for less-common but critical workflows.

Requires a freshly seeded development database and a running server. This is a
destructive test on that development database only. It covers password/MFA
lifecycle, bounty revisions, retirement and rejection, exchange cancellation,
self-trade prevention, double-spend races, auction settlement/dispute, and the
verified index path.

Usage:
    python scripts/extended-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import importlib.util
import json
import os
import re
import shutil
import sqlite3
import subprocess
import sys
import threading
import time
import urllib.parse
import uuid
from datetime import datetime, timedelta, timezone

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SMOKE_PATH = os.path.join(ROOT, "scripts", "smoke-test.py")
spec = importlib.util.spec_from_file_location("dcms_smoke", SMOKE_PATH)
smoke = importlib.util.module_from_spec(spec)
spec.loader.exec_module(smoke)

ApiClient = smoke.ApiClient
CheckFailure = smoke.CheckFailure
PASSWORDS = smoke.PASSWORDS
totp = smoke.totp
authenticate = smoke.authenticate
load_secrets = smoke.load_secrets


def require(condition, message):
    if not condition:
        raise CheckFailure(message)


def iso_in(minutes):
    return (datetime.now(timezone.utc) + timedelta(minutes=minutes)).strftime(
        "%Y-%m-%dT%H:%M:%SZ"
    )


def wait_next_step():
    time.sleep(31 - (time.time() % 30))


def read_database_path():
    value = os.environ.get("DCMS_DATABASE_PATH", "")
    if value:
        return value
    path = os.path.join(ROOT, ".env")
    try:
        with open(path, "r", encoding="utf-8") as handle:
            for line in handle:
                if line.startswith("DCMS_DATABASE_PATH="):
                    return line.split("=", 1)[1].strip()
    except OSError:
        pass
    return ""


def sqlite_fixture(path, sql):
    translated = re.sub(
        r"now\(\)\s*([+-])\s*interval\s*'(\d+)\s+(\w+)'",
        lambda match: "strftime('%Y-%m-%dT%H:%M:%fZ','now','"
        + match.group(1) + match.group(2) + " " + match.group(3) + "')",
        sql,
    )
    translated = translated.replace(
        "now()", "strftime('%Y-%m-%dT%H:%M:%fZ','now')")
    translated = re.sub(r"::\w+", "", translated)
    connection = sqlite3.connect(path)
    try:
        if translated.count(";") > 1:
            connection.executescript(translated)
            connection.commit()
            return ""
        cursor = connection.execute(translated)
        rows = cursor.fetchall()
        connection.commit()
    except sqlite3.Error as error:
        raise CheckFailure("sqlite failed: " + str(error))
    finally:
        connection.close()
    if not rows:
        return ""
    return "\n".join(
        "|".join("" if value is None else str(value) for value in row)
        for row in rows
    )


def read_database_url():
    if os.environ.get("DCMS_DATABASE_URL"):
        return os.environ["DCMS_DATABASE_URL"]
    path = os.path.join(ROOT, ".env")
    try:
        with open(path, "r", encoding="utf-8") as handle:
            for line in handle:
                if line.startswith("DCMS_DATABASE_URL="):
                    return line.split("=", 1)[1].strip()
    except OSError:
        pass
    return ""


def psql(sql):
    database_path = read_database_path()
    if database_path:
        return sqlite_fixture(database_path, sql)
    database_url = read_database_url()
    if not database_url:
        raise CheckFailure("DCMS_DATABASE_URL is unavailable for SQL fixture")
    binary = shutil.which("psql")
    if not binary:
        candidate = r"C:\Program Files\PostgreSQL\18\bin\psql.exe"
        if os.path.exists(candidate):
            binary = candidate
    if not binary:
        raise CheckFailure("psql is required for auction/index fixtures")
    parsed = urllib.parse.urlsplit(database_url)
    environment = dict(os.environ)
    if parsed.password:
        environment["PGPASSWORD"] = urllib.parse.unquote(parsed.password)
    result = subprocess.run(
        [
            binary,
            "-w",
            "-v",
            "ON_ERROR_STOP=1",
            "-tAc",
            sql,
            "-h",
            parsed.hostname or "127.0.0.1",
            "-p",
            str(parsed.port or 5432),
            "-U",
            urllib.parse.unquote(parsed.username or ""),
            "-d",
            parsed.path.lstrip("/"),
        ],
        capture_output=True,
        text=True,
        timeout=30,
        env=environment,
    )
    if result.returncode != 0:
        raise CheckFailure("psql failed: " + result.stderr.strip())
    return result.stdout.strip()


class Suite:
    def __init__(self):
        self.passed = []
        self.failed = []

    def check(self, name, function):
        try:
            function()
            self.passed.append(name)
            print(f"PASS  {name}")
        except Exception as error:  # noqa: BLE001
            self.failed.append((name, str(error)))
            print(f"FAIL  {name}: {error}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--base-url", default="http://127.0.0.1:8080")
    args = parser.parse_args()
    secret_path = os.path.join(ROOT, ".local", "smoke-secrets.json")
    secrets = load_secrets(secret_path)
    suite = Suite()

    admin = authenticate(args.base_url, "admin", secrets, secret_path, True)
    evaluator1 = authenticate(
        args.base_url, "evaluator1", secrets, secret_path, True
    )
    evaluator2 = authenticate(
        args.base_url, "evaluator2", secrets, secret_path, True
    )
    alice = authenticate(args.base_url, "alice", secrets, secret_path)
    bob = authenticate(args.base_url, "bob", secrets, secret_path)

    def password_and_mfa_lifecycle():
        username = "flow" + uuid.uuid4().hex[:8]
        initial = "StartPass!1234"
        changed = "ChangedPass!5678"
        _, created = admin.call(
            "POST",
            "/members",
            {
                "username": username,
                "display_name": "Flow Test",
                "password": initial,
                "roles": ["MEMBER"],
            },
            expected=[200, 201],
        )
        member_id = created.get("id")
        require(member_id, "created member id missing")
        user = ApiClient(args.base_url)
        payload, error = user.login(username, initial)
        require(payload is not None, f"new member login failed: {error}")

        user.call(
            "POST",
            "/auth/password",
            {"current_password": initial, "new_password": changed},
            expected=200,
        )
        user.call("POST", "/auth/logout", None, expected=200)
        stale, _ = user.login(username, initial)
        require(stale is None, "old password still works")
        fresh, error = user.login(username, changed)
        require(fresh is not None, f"changed password login failed: {error}")

        _, enrollment = user.call(
            "POST", "/auth/mfa/enroll",
            {"current_password": changed},
            expected=[200, 201]
        )
        secret = enrollment["secret"]
        user.call(
            "POST", "/auth/mfa/confirm", {"code": totp(secret)}, expected=200
        )
        user.call("POST", "/auth/logout", None, expected=200)
        wait_next_step()
        login, error = user.login(username, changed, totp(secret))
        require(login is not None, f"MFA login failed: {error}")

        # A stolen session must not be enough to take over the account.
        wait_next_step()
        changed_password = "AnotherPass!9999"
        user.call(
            "POST",
            "/auth/password",
            {"current_password": changed, "new_password": changed_password},
            expected=[403],
        )
        user.call(
            "POST",
            "/auth/password",
            {
                "current_password": changed,
                "new_password": changed_password,
                "code": totp(secret),
            },
            expected=200,
        )
        changed = changed_password

        wait_next_step()
        user.call(
            "POST",
            "/auth/mfa/disable",
            {"current_password": changed, "code": totp(secret)},
            expected=200,
        )
        user.call("POST", "/auth/logout", None, expected=200)
        login, error = user.login(username, changed)
        require(login is not None, f"login after MFA disable failed: {error}")

        admin.call("POST", f"/members/{member_id}/suspend", None,
                   expected=200)
        user.call("GET", "/auth/me", expected=401)
        admin.call("POST", f"/members/{member_id}/reactivate", None,
                   expected=200)
        login, error = user.login(username, changed)
        require(login is not None, f"login after reactivation failed: {error}")
        admin.call("POST", f"/members/{member_id}/revoke-sessions", None,
                   expected=200)
        user.call("GET", "/auth/me", expected=401)
        login, error = user.login(username, changed)
        require(login is not None, f"login after session revocation failed: {error}")
        admin.call(
            "POST",
            f"/members/{member_id}/anonymize",
            {"confirmation": "ANONYMIZE"},
            expected=200,
        )
        gone, _ = user.login(username, changed)
        require(gone is None, "anonymized member can still sign in")

    suite.check("password, MFA, suspension, and anonymization lifecycle",
                password_and_mfa_lifecycle)

    def mfa_required_throttle():
        username = "mfathrottle" + uuid.uuid4().hex[:8]
        initial = "StartPass!1234"
        admin.call(
            "POST",
            "/members",
            {
                "username": username,
                "display_name": "MFA Throttle Test",
                "password": initial,
                "roles": ["MEMBER"],
            },
            expected=[200, 201],
        )
        member = ApiClient(args.base_url)
        login, error = member.login(username, initial)
        require(login is not None, f"throttle member login failed: {error}")
        _, enrollment = member.call(
            "POST",
            "/auth/mfa/enroll",
            {"current_password": initial},
            expected=[200, 201],
        )
        member.call(
            "POST",
            "/auth/mfa/confirm",
            {"code": totp(enrollment["secret"])},
            expected=200,
        )
        attacker = ApiClient(args.base_url)
        codes = []
        for _ in range(6):
            _, failure = attacker.login(username, initial)
            codes.append((failure or {}).get("code"))
        require(
            codes[-1] == "TOO_MANY_ATTEMPTS",
            f"missing-MFA logins were not throttled: {codes}",
        )

    suite.check("missing-MFA login attempts are throttled",
                mfa_required_throttle)

    def find_envelope():
        _, listing = admin.call(
            "GET", "/governance/proposals?status=APPROVED", expected=200
        )
        for proposal in listing.get("items", []):
            if proposal.get("kind") == "ISSUANCE_ENVELOPE":
                return proposal["id"]
        raise CheckFailure("approved reward envelope not found")

    def bounty_revision():
        envelope_id = find_envelope()
        _, created = evaluator1.call(
            "POST",
            "/bounties",
            {
                "title": "Extended test bounty",
                "description": "Revision workflow test.",
                "objective": "Prove revisions work.",
                "deliverables": "A short note.",
                "acceptance_criteria": "Note is accurate.",
                "category": "PROGRAMMING",
                "difficulty": "STANDARD",
                "reward_min": 100,
                "reward_max": 500,
                "deadline": iso_in(60 * 24 * 7),
                "reviewer_username": "evaluator1",
                "envelope_id": envelope_id,
            },
            expected=[200, 201],
        )
        bounty = created if created.get("id") else created.get("bounty", {})
        bounty_id = bounty.get("id")
        require(bounty_id, "bounty creation returned no id")
        bob.call("POST", f"/bounties/{bounty_id}/claim", None,
                 expected=[200, 201])
        _, submitted = bob.call(
            "POST",
            f"/bounties/{bounty_id}/submissions",
            {"content": "First version."},
            expected=[200, 201],
        )
        submission_id = submitted.get("submission_id")
        require(submission_id, "submission id missing")
        evaluator1.call(
            "POST",
            f"/submissions/{submission_id}/reviews",
            {
                "total_score": 60,
                "comments": "Please expand.",
                "decision": "REVISION_REQUESTED",
            },
            expected=[200, 201],
        )
        _, revised = bob.call(
            "POST",
            f"/bounties/{bounty_id}/submissions",
            {"content": "Second version with the requested detail."},
            expected=[200, 201],
        )
        revised_id = revised.get("submission_id")
        require(revised_id, "revised submission id missing")
        _, before_payload = bob.call("GET", "/wallets", expected=200)
        before = before_payload["items"][0]["balance"]
        evaluator1.call(
            "POST",
            f"/submissions/{revised_id}/reviews",
            {
                "total_score": 95,
                "comments": "Accepted after revision.",
                "decision": "ACCEPTED",
                "reward_amount": 200,
            },
            expected=[200, 201],
        )
        _, after_payload = bob.call("GET", "/wallets", expected=200)
        require(after_payload["items"][0]["balance"] == before + 200,
                "revision acceptance did not grant the reward")

    suite.check("bounty revision and reward", bounty_revision)

    def bounty_team_and_milestones():
        envelope_id = find_envelope()
        _, created = evaluator1.call(
            "POST",
            "/bounties",
            {
                "title": "Extended team bounty",
                "description": "Team allocation and milestone settlement test.",
                "objective": "Prove team shares and milestones settle correctly.",
                "deliverables": "Two milestones and a final product.",
                "acceptance_criteria": "Each milestone is accepted separately.",
                "category": "PROGRAMMING",
                "difficulty": "STANDARD",
                "reward_min": 100,
                "reward_max": 500,
                "max_team_size": 2,
                "deadline": iso_in(60 * 24 * 7),
                "registration_deadline": iso_in(60 * 24 * 5),
                "reviewer_username": "evaluator1",
                "envelope_id": envelope_id,
                "milestones": [
                    {"ordinal": 1, "title": "Specification",
                     "amount_minor": 200},
                    {"ordinal": 2, "title": "Implementation",
                     "amount_minor": 100},
                ],
            },
            expected=[200, 201],
        )
        bounty = created if created.get("id") else created.get("bounty", {})
        bounty_id = bounty.get("id")
        require(bounty_id, "team bounty creation returned no id")
        milestones = created.get("milestones", [])
        require(len(milestones) == 2, "team bounty milestones missing")
        by_ordinal = {item["ordinal"]: item["id"] for item in milestones}
        require(by_ordinal.get(1) and by_ordinal.get(2),
                "milestone ordinals missing")

        alice.call("POST", f"/bounties/{bounty_id}/claim", None,
                   expected=[200, 201])
        bob.call("POST", f"/bounties/{bounty_id}/team/join", None,
                 expected=[200, 201])
        _, team = alice.call("GET", f"/bounties/{bounty_id}/team",
                             expected=200)
        pending = [m for m in team.get("members", [])
                   if m.get("status") == "PENDING"]
        require(len(pending) == 1 and pending[0]["username"] == "bob",
                "join request was not pending")

        alice.call(
            "POST", f"/bounties/{bounty_id}/team/approve",
            {"member_id": pending[0]['member_id']}, expected=[200, 201],
        )
        _, team = alice.call("GET", f"/bounties/{bounty_id}/team",
                             expected=200)
        active = [m for m in team.get("members", [])
                  if m.get("status") == "ACTIVE"]
        require(len(active) == 2, "approved team member is not active")
        shares = {m["username"]: int(m["share_bps"]) for m in active}
        require(shares.get("alice") == 5000 and shares.get("bob") == 5000,
                f"default equal shares are wrong: {shares}")

        _, team = alice.call(
            "POST",
            f"/bounties/{bounty_id}/team/shares",
            {
                "shares": [
                    {"member_id": active[0]["member_id"], "share_bps": 6000},
                    {"member_id": active[1]["member_id"], "share_bps": 4000},
                ]
            },
            expected=[200, 201],
        )
        require(team["allocation_accepted"] is False,
                "changing shares did not reset allocation consent")

        bob.call("POST", f"/bounties/{bounty_id}/team/consent", None,
                 expected=[200, 201])
        _, submitted = bob.call(
            "POST",
            f"/bounties/{bounty_id}/submissions",
            {"content": "Specification milestone.", "milestone_id": by_ordinal[1]},
            expected=[200, 201],
        )
        milestone_submission = submitted.get("submission_id")
        require(milestone_submission, "milestone submission id missing")
        evaluator1.call(
            "POST",
            f"/submissions/{milestone_submission}/reviews",
            {
                "total_score": 90,
                "comments": "Milestone accepted.",
                "decision": "ACCEPTED",
            },
            expected=[409],
        )
        alice.call("POST", f"/bounties/{bounty_id}/team/consent", None,
                   expected=[200, 201])

        _, proposal = evaluator1.call(
            "GET", f"/governance/proposals/{envelope_id}", expected=200
        )
        envelope_before = int(proposal["proposal"]["envelope_consumed"])
        _, alice_before_payload = alice.call("GET", "/wallets", expected=200)
        _, bob_before_payload = bob.call("GET", "/wallets", expected=200)
        alice_before = int(alice_before_payload["items"][0]["balance"])
        bob_before = int(bob_before_payload["items"][0]["balance"])

        evaluator1.call(
            "POST",
            f"/submissions/{milestone_submission}/reviews",
            {
                "total_score": 90,
                "comments": "Milestone accepted.",
                "decision": "ACCEPTED",
            },
            expected=[200, 201],
        )
        _, alice_after_milestone = alice.call("GET", "/wallets", expected=200)
        _, bob_after_milestone = bob.call("GET", "/wallets", expected=200)
        require(
            int(alice_after_milestone["items"][0]["balance"]) == alice_before + 120,
            "milestone share for the leader is wrong",
        )
        require(
            int(bob_after_milestone["items"][0]["balance"]) == bob_before + 80,
            "milestone share for the teammate is wrong",
        )

        _, detail = bob.call("GET", f"/bounties/{bounty_id}", expected=200)
        require(detail["bounty"]["status"] == "CLAIMED",
                "milestone acceptance finalized the bounty")
        first = [m for m in detail["milestones"]
                 if m["id"] == by_ordinal[1]][0]
        require(first["status"] == "ACCEPTED",
                "accepted milestone was not settled")
        _, proposal = evaluator1.call(
            "GET", f"/governance/proposals/{envelope_id}", expected=200
        )
        require(int(proposal["proposal"]["envelope_consumed"]) ==
                envelope_before + 200,
                "milestone did not consume the envelope amount")

        _, final_submission = bob.call(
            "POST",
            f"/bounties/{bounty_id}/submissions",
            {"content": "Final implementation delivered."},
            expected=[200, 201],
        )
        final_id = final_submission.get("submission_id")
        require(final_id, "final submission id missing")
        evaluator1.call(
            "POST",
            f"/submissions/{final_id}/reviews",
            {
                "total_score": 95,
                "comments": "Final acceptance.",
                "decision": "ACCEPTED",
                "reward_amount": 200,
            },
            expected=[200, 201],
        )
        _, alice_after_final = alice.call("GET", "/wallets", expected=200)
        _, bob_after_final = bob.call("GET", "/wallets", expected=200)
        require(
            int(alice_after_final["items"][0]["balance"]) == alice_before + 240,
            "final share for the leader is wrong",
        )
        require(
            int(bob_after_final["items"][0]["balance"]) == bob_before + 160,
            "final share for the teammate is wrong",
        )
        _, detail = alice.call("GET", f"/bounties/{bounty_id}", expected=200)
        require(detail["bounty"]["status"] == "ACCEPTED",
                "final acceptance did not accept the bounty")
        evaluator1.call(
            "POST",
            f"/submissions/{final_id}/reviews",
            {
                "total_score": 95,
                "comments": "Duplicate payment attempt.",
                "decision": "ACCEPTED",
                "reward_amount": 200,
            },
            expected=[409],
        )

    suite.check("bounty team shares and milestone settlement",
                bounty_team_and_milestones)

    def bounty_team_leader_leave():
        envelope_id = find_envelope()
        _, created = evaluator1.call(
            "POST",
            "/bounties",
            {
                "title": "Extended leader handover bounty",
                "description": "Leader leave handover test.",
                "objective": "Verify the claimant moves to the successor leader.",
                "deliverables": "A short handover note.",
                "acceptance_criteria": "The handover note is submitted.",
                "category": "PROGRAMMING",
                "difficulty": "STANDARD",
                "reward_min": 100,
                "reward_max": 100,
                "max_team_size": 2,
                "deadline": iso_in(60 * 24 * 7),
                "registration_deadline": iso_in(60 * 24 * 5),
                "reviewer_username": "evaluator1",
                "envelope_id": envelope_id,
            },
            expected=[200, 201],
        )
        bounty = created if created.get("id") else created.get("bounty", {})
        bounty_id = bounty.get("id")
        require(bounty_id, "handover bounty creation returned no id")
        alice.call("POST", f"/bounties/{bounty_id}/claim", None,
                   expected=[200, 201])
        bob.call("POST", f"/bounties/{bounty_id}/team/join", None,
                 expected=[200, 201])
        _, team = alice.call("GET", f"/bounties/{bounty_id}/team",
                             expected=200)
        pending = [m for m in team.get("members", [])
                   if m.get("status") == "PENDING"]
        require(len(pending) == 1, "handover team join is not pending")
        alice.call("POST", f"/bounties/{bounty_id}/team/approve",
                   {"member_id": pending[0]["member_id"]},
                   expected=[200, 201])
        _, left = alice.call("POST", f"/bounties/{bounty_id}/team/leave",
                             None, expected=[200, 201])
        require(left["viewer_joined"] is False,
                "former leader is still shown as an active member")
        _, bob_team = bob.call("GET", f"/bounties/{bounty_id}/team",
                               expected=200)
        require(bob_team["viewer_is_leader"] is True,
                "successor is not the active leader")
        _, detail = bob.call("GET", f"/bounties/{bounty_id}", expected=200)
        require(detail["bounty"]["claimed_by_username"] == "bob",
                "bounty claimant did not move to the successor leader")
        status, _ = alice.call(
            "POST",
            f"/bounties/{bounty_id}/submissions",
            {"content": "Former leader submission."},
            expected=403,
        )
        require(status == 403, "former leader could still submit")
        _, submitted = bob.call(
            "POST",
            f"/bounties/{bounty_id}/submissions",
            {"content": "Successor handover note."},
            expected=[200, 201],
        )
        require(submitted.get("submission_id"),
                "successor leader submission failed")

    suite.check("bounty team leader leave transfers the claimant",
                bounty_team_leader_leave)

    def supply_snapshot():
        _, supply = admin.call("GET", "/reports/supply", expected=200)
        return supply

    def retirement_and_rejection():
        before = supply_snapshot()
        outstanding_before = int(before.get("outstanding_dc_minor", 0))
        _, created = admin.call(
            "POST",
            "/governance/proposals",
            {
                "kind": "RETIREMENT",
                "category": "RETIREMENT",
                "amount": 1000,
                "title": "Extended retirement test",
                "rationale": "Verify DMC-only retirement.",
                "financial_impact": "Reduces outstanding DC by 10.00",
                "supply_change": "-10.00 DC",
                "purchasing_power_impact": "Not measured",
            },
            expected=[200, 201],
        )
        proposal = created if created.get("id") else created.get("proposal", {})
        proposal_id = proposal.get("id")
        require(proposal_id, "retirement proposal id missing")
        admin.call(
            "POST", f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "test"}, expected=200,
        )
        evaluator1.call(
            "POST", f"/governance/proposals/{proposal_id}/votes",
            {"vote": "APPROVE", "reason": "test"}, expected=200,
        )
        after = supply_snapshot()
        require(int(after.get("outstanding_dc_minor", 0)) == outstanding_before - 1000,
                "retirement did not reduce outstanding supply")

        _, rejected_created = admin.call(
            "POST",
            "/governance/proposals",
            {
                "kind": "ISSUANCE",
                "category": "MONETARY_POLICY",
                "amount": 100,
                "recipient_username": "alice",
                "title": "Extended rejection test",
                "rationale": "Verify rejection path.",
            },
            expected=[200, 201],
        )
        rejected = (rejected_created if rejected_created.get("id")
                    else rejected_created.get("proposal", {}))
        rejected_id = rejected.get("id")
        for voter in (admin, evaluator1, evaluator2):
            voter.call(
                "POST", f"/governance/proposals/{rejected_id}/votes",
                {"vote": "REJECT", "reason": "test rejection"}, expected=200,
            )
        _, detail = admin.call(
            "GET", f"/governance/proposals/{rejected_id}", expected=200
        )
        require(detail["proposal"]["status"] == "REJECTED",
                "unanimous rejection did not reject the proposal")

    suite.check("retirement and rejection", retirement_and_rejection)

    def exchange_cancel_and_self_trade():
        _, markets = alice.call("GET", "/markets", expected=200)
        market_id = markets["items"][0]["id"]
        _, book = alice.call("GET", f"/markets/{market_id}/book", expected=200)
        asks = book.get("asks", [])
        if asks:
            ask_price = int(asks[0]["price"])
            alice.call(
                "POST",
                "/orders",
                {
                    "market_id": market_id,
                    "side": "BUY",
                    "price": ask_price,
                    "quantity": 1,
                },
                idempotency=str(uuid.uuid4()),
                expected=[200, 201],
            )
        _, holdings = alice.call(
            "GET", f"/markets/{market_id}/holdings", expected=200
        )
        quantity = int(holdings.get("quantity", 0))
        require(quantity >= 1, "buyer did not receive a unit")
        _, sell = alice.call(
            "POST",
            "/orders",
            {
                "market_id": market_id,
                "side": "SELL",
                "price": 100,
                "quantity": 1,
            },
            idempotency=str(uuid.uuid4()),
            expected=[200, 201],
        )
        sell_id = sell.get("id") or sell.get("order", {}).get("id")
        _, buy = alice.call(
            "POST",
            "/orders",
            {
                "market_id": market_id,
                "side": "BUY",
                "price": 100,
                "quantity": 1,
            },
            idempotency=str(uuid.uuid4()),
            expected=[200, 201],
        )
        buy_id = buy.get("id") or buy.get("order", {}).get("id")
        _, trades = alice.call(
            "GET", f"/markets/{market_id}/trades", expected=200
        )
        for trade in trades.get("items", []):
            require(trade.get("buyer_username") != trade.get("seller_username"),
                    "self trade was recorded")
        alice.call("DELETE", f"/orders/{sell_id}", None, expected=200)
        alice.call("DELETE", f"/orders/{buy_id}", None, expected=200)

    suite.check("exchange cancellation and self-trade prevention",
                exchange_cancel_and_self_trade)

    def treasury_orders_and_allocations():
        _, markets = admin.call("GET", "/markets", expected=200)
        market_id = markets["items"][0]["id"]
        status, _ = admin.call(
            "POST",
            f"/markets/{market_id}/treasury-orders",
            {"price": 1, "quantity": 1},
            idempotency=str(uuid.uuid4()),
            expected=[422],
        )
        require(status == 422, "below-reference treasury order was accepted")
        key = str(uuid.uuid4())
        _, order = admin.call(
            "POST",
            f"/markets/{market_id}/treasury-orders",
            {"price": 900, "quantity": 1},
            idempotency=key,
            expected=[200, 201],
        )
        order_id = order.get("id") or order.get("order", {}).get("id")
        require(order_id, "treasury order returned no id")
        _, replay = admin.call(
            "POST",
            f"/markets/{market_id}/treasury-orders",
            {"price": 900, "quantity": 1},
            idempotency=key,
            expected=[200, 201],
        )
        replay_id = replay.get("id") or replay.get("order", {}).get("id")
        require(replay_id == order_id, "treasury order idempotency failed")
        admin.call("DELETE", f"/orders/{order_id}", None, expected=200)

        admin.call(
            "POST",
            f"/markets/{market_id}/allocations",
            {"member_username": "admin", "quantity": 1},
            idempotency=str(uuid.uuid4()),
            expected=[403],
        )
        _, holdings_before = alice.call(
            "GET", f"/markets/{market_id}/holdings", expected=200
        )
        _, allocation = admin.call(
            "POST",
            f"/markets/{market_id}/allocations",
            {"member_username": "alice", "quantity": 1},
            idempotency=str(uuid.uuid4()),
            expected=[200, 201],
        )
        require(allocation.get("quantity") == 1, "allocation quantity missing")
        _, holdings_after = alice.call(
            "GET", f"/markets/{market_id}/holdings", expected=200
        )
        require(
            int(holdings_after["quantity"]) ==
            int(holdings_before["quantity"]) + 1,
            "market allocation did not credit the member",
        )

    suite.check("treasury order controls and holdings allocation",
                treasury_orders_and_allocations)

    def double_spend_race():
        _, markets = alice.call("GET", "/markets", expected=200)
        market_id = markets["items"][0]["id"]
        _, wallet = alice.call("GET", "/wallets", expected=200)
        balance = int(wallet["items"][0]["balance"])
        price = 500
        quantity = max(1, balance // price)
        body = {
            "market_id": market_id,
            "side": "BUY",
            "price": price,
            "quantity": quantity,
        }
        clients = []
        for _ in range(2):
            client = ApiClient(args.base_url)
            payload, error = client.login("alice", PASSWORDS["alice"])
            require(payload is not None, f"race login failed: {error}")
            clients.append(client)
        results = []

        def place(client):
            status, payload = client.call(
                "POST", "/orders", body,
                idempotency=str(uuid.uuid4()),
                expected=[200, 201, 422],
            )
            results.append(status)

        threads = [threading.Thread(target=place, args=(client,))
                   for client in clients]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        require(422 in results, f"double spend was not rejected: {results}")
        require(200 in results or 201 in results,
                f"no order succeeded in the race: {results}")
        _, after = alice.call("GET", "/wallets", expected=200)
        require(int(after["items"][0]["balance"]) >= 0,
                "wallet became negative after race")
        _, orders = alice.call("GET", "/orders?mine=1", expected=200)
        for order in orders.get("items", []):
            if order.get("status") in ("OPEN", "PARTIAL"):
                alice.call("DELETE", f"/orders/{order['id']}", None,
                           expected=200)

    suite.check("double-spend concurrency", double_spend_race)

    def create_asset_and_auction(name):
        _, asset = admin.call(
            "POST",
            "/assets",
            {
                "name": name,
                "description": "Extended auction test asset.",
                "category": "Computer hardware",
                "condition_grade": "USED_GOOD",
                "quantity": 1,
                "custodian": "Club Administrator",
                "location": "Test cabinet",
                "fair_market_value_usd_cents": 2500,
            },
            expected=[200, 201],
        )
        asset_id = asset.get("id") or asset.get("asset", {}).get("id")
        require(asset_id, "asset creation returned no id")
        _, auction = admin.call(
            "POST",
            "/auctions",
            {
                "asset_id": asset_id,
                "reserve_price": 2000,
                "min_increment": 100,
                "ends_at": iso_in(6),
            },
            idempotency=str(uuid.uuid4()),
            expected=[200, 201],
        )
        auction_id = auction.get("id") or auction.get("auction", {}).get("id")
        require(auction_id, "auction creation returned no id")
        return asset_id, auction_id

    def auction_lifecycle():
        asset_id, auction_id = create_asset_and_auction("Extended auction asset")
        alice.call(
            "POST", f"/auctions/{auction_id}/bids", {"amount": 2100},
            idempotency=str(uuid.uuid4()), expected=[200, 201],
        )
        bob.call(
            "POST", f"/auctions/{auction_id}/bids", {"amount": 2200},
            idempotency=str(uuid.uuid4()), expected=[200, 201],
        )
        psql(
            "UPDATE auctions SET starts_at = now() - interval '2 minutes', "
            "ends_at = now() - interval '1 minute' "
            f"WHERE id = '{auction_id}'"
        )
        admin.call("POST", f"/auctions/{auction_id}/close", None,
                   expected=200)
        bob.call("POST", f"/auctions/{auction_id}/confirm", None,
                 expected=200)
        _, detail = bob.call("GET", f"/auctions/{auction_id}", expected=200)
        require(detail["auction"]["status"] == "COMPLETED",
                "auction did not complete after receipt confirmation")
        _, asset = bob.call("GET", f"/assets/{asset_id}", expected=200)
        require(asset["asset"]["ownership_status"] == "MEMBER",
                "asset ownership did not transfer to the winner")

    suite.check("auction settlement", auction_lifecycle)

    def automatic_auction_close():
        _, auction_id = create_asset_and_auction("Auto-close auction asset")
        psql(
            "UPDATE auctions SET ends_at = now() + interval '2 seconds' "
            f"WHERE id = '{auction_id}'"
        )
        status = "OPEN"
        deadline = time.time() + 45
        while time.time() < deadline:
            _, detail = admin.call("GET", f"/auctions/{auction_id}",
                                   expected=200)
            status = detail["auction"]["status"]
            if status != "OPEN":
                break
            time.sleep(2)
        require(status == "FAILED",
                f"auction was not auto-closed (status={status})")

    suite.check("automatic auction close", automatic_auction_close)

    def auction_dispute():
        asset_id, auction_id = create_asset_and_auction("Dispute auction asset")
        alice.call(
            "POST", f"/auctions/{auction_id}/bids", {"amount": 2100},
            idempotency=str(uuid.uuid4()), expected=[200, 201],
        )
        psql(
            "UPDATE auctions SET starts_at = now() - interval '2 minutes', "
            "ends_at = now() - interval '1 minute' "
            f"WHERE id = '{auction_id}'"
        )
        admin.call("POST", f"/auctions/{auction_id}/close", None,
                   expected=200)
        alice.call(
            "POST", f"/auctions/{auction_id}/dispute",
            {"reason": "Automated dispute test"}, expected=200,
        )
        evaluator1.call(
            "POST", f"/auctions/{auction_id}/resolve-dispute",
            {"resolution": "RESOLVED_BUYER",
             "notes": "Automated buyer refund."},
            expected=200,
        )
        _, detail = alice.call("GET", f"/auctions/{auction_id}", expected=200)
        require(detail["auction"]["status"] == "FAILED",
                "buyer resolution did not fail the auction")
        _, asset = admin.call("GET", f"/assets/{asset_id}", expected=200)
        require(asset["asset"]["status"] == "IN_INVENTORY",
                "disputed asset did not return to inventory")

    suite.check("auction dispute and refund", auction_dispute)

    def asset_valuation():
        _, assets = admin.call("GET", "/assets", expected=200)
        asset = assets["items"][0]
        asset_id = asset["id"]
        evaluator1.call(
            "POST",
            f"/assets/{asset_id}/valuations",
            {
                "usd_value_cents": 3100,
                "method": "COMPARABLE_SALES",
                "condition_grade": "USED_GOOD",
                "evidence": "Automated comparable-sales valuation.",
            },
            expected=[200, 201],
        )
        _, detail = admin.call("GET", f"/assets/{asset_id}", expected=200)
        require(int(detail["asset"]["fair_market_value_usd_cents"]) == 3100,
                "valuation did not update fair market value")

    suite.check("asset valuation", asset_valuation)

    def verified_index_path():
        _, markets = admin.call("GET", "/markets", expected=200)
        market_id = markets["items"][0]["id"]
        _, basket = admin.call(
            "POST",
            "/index/baskets",
            {
                "name": "Extended verified basket",
                "items": [{"market_id": market_id, "weight_bps": 10000}],
            },
            expected=[200, 201],
        )
        basket_id = basket.get("id") or basket.get("basket", {}).get("id")
        require(basket_id, "basket creation returned no id")
        old = psql(
            "SELECT index_min_trades || ',' || index_min_categories || ',' || "
            "index_min_members FROM organization_settings "
            "WHERE organization_id = (SELECT id FROM organizations "
            "WHERE slug = 'developers-club')"
        )
        psql(
            "UPDATE organization_settings SET index_min_trades = 1, "
            "index_min_categories = 1, index_min_members = 1 "
            "WHERE organization_id = (SELECT id FROM organizations "
            "WHERE slug = 'developers-club')"
        )
        try:
            evaluator1.call("POST", "/index/snapshots", None,
                            expected=[200, 201])
            _, latest = evaluator1.call("GET", "/index", expected=200)
            snapshot = latest.get("snapshot")
            require(snapshot is not None, "verified snapshot missing")
            require(snapshot.get("stale") is False,
                    "sufficient observations still marked stale")
            require(snapshot.get("dcpi_usd_cents_per_dc") not in (None, ""),
                    "verified DCPI value missing")
        finally:
            trades, categories, members = old.split(",")
            psql(
                "UPDATE organization_settings SET index_min_trades = "
                f"{int(trades)}, index_min_categories = {int(categories)}, "
                f"index_min_members = {int(members)} "
                "WHERE organization_id = (SELECT id FROM organizations "
                "WHERE slug = 'developers-club')"
            )

    suite.check("verified index calculation", verified_index_path)

    print()
    print(f"{len(suite.passed)} passed, {len(suite.failed)} failed")
    if suite.failed:
        for name, error in suite.failed:
            print(f"  FAILED {name}: {error}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

