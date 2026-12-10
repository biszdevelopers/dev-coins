#!/usr/bin/env python3
"""Black-box asset lifecycle, custody, and disposal checks.

    python scripts/asset-lifecycle-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import importlib.util
import os
import pathlib
import subprocess
import sys
import uuid

_ROOT = pathlib.Path(__file__).resolve().parents[1]

_PASSWORD = "ChangeMe!Asset1"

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


def create_asset(admin, tag, quantity=5):
    _, payload = admin.call(
        "POST",
        "/assets",
        {
            "name": "Lifecycle test asset " + tag,
            "description": "An asset for lifecycle testing.",
            "category": "COMPONENTS",
            "condition_grade": "NEW",
            "quantity": quantity,
            "custodian": "Treasury",
            "location": "Store room",
            "fair_market_value_usd_cents": 10000,
            "acquisition_cost_usd_cents": 8000,
        },
        expected=201,
    )
    return payload["asset"]["id"]


def run(base_url):
    admin = Client(base_url)
    alice = Client(base_url)
    second = Client(base_url)
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    alice.login("alice", "ChangeMe!Alice1")

    passes = 0
    failures = 0
    tag = uuid.uuid4().hex[:8]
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

    def second_admin():
        username = "assetadmin" + tag
        password = _PASSWORD
        binary = _ROOT / "build" / "dev" / (
            "dcms-server.exe" if sys.platform == "win32" else "dcms-server"
        )
        environment = dict(os.environ)
        environment["DCMS_ADMIN_PASSWORD"] = password
        result = subprocess.run(
            [str(binary), "--add-admin", username, "Asset Approver"],
            cwd=_ROOT,
            env=environment,
            capture_output=True,
            text=True,
            timeout=120,
        )
        if result.returncode != 0:
            raise CheckFailure("could not bootstrap a second administrator: " +
                               (result.stderr or result.stdout))
        login_password(second, username, password)
        second.enroll_mfa(username, password)

    check("a second administrator is available for disposal approval",
          second_admin)

    def create():
        state["asset"] = create_asset(admin, tag)
        _, detail = alice.call("GET", f"/assets/{state['asset']}")
        require(detail["asset"]["quantity"] == 5, "the asset quantity is wrong")
        require(detail["asset"]["fair_market_value_usd_cents"] == 10000,
                "the asset value is wrong")

    check("a fungible Club asset is registered", create)

    def events():
        status, _ = alice.call(
            "POST",
            f"/assets/{state['asset']}/events",
            {"kind": "INSPECTION", "note": "Checked the packaging and contents."},
            expected=403,
        )
        require(status == 403, "a member recorded a treasury event")
        _, inspected = admin.call(
            "POST",
            f"/assets/{state['asset']}/events",
            {"kind": "INSPECTION", "note": "Checked the packaging and contents."},
            expected=201,
        )
        require(inspected["kind"] == "INSPECTION", "the inspection was not recorded")
        _, custody = admin.call(
            "POST",
            f"/assets/{state['asset']}/events",
            {
                "kind": "CUSTODY_TRANSFER",
                "to_custodian": "Treasury shelf",
                "to_location": "Room 2",
                "note": "Moved to the locked shelf.",
            },
            expected=201,
        )
        require(custody["to_custodian"] == "Treasury shelf",
                "the custodian was not recorded")
        _, condition = admin.call(
            "POST",
            f"/assets/{state['asset']}/events",
            {
                "kind": "CONDITION_CHANGE",
                "to_condition": "USED_FAIR",
                "note": "The box was opened during inspection.",
            },
            expected=201,
        )
        require(condition["to_condition"] == "USED_FAIR",
                "the condition was not recorded")
        _, depreciation = admin.call(
            "POST",
            f"/assets/{state['asset']}/events",
            {
                "kind": "DEPRECIATION",
                "value_delta_usd_cents": -2000,
                "note": "Annual depreciation.",
            },
            expected=201,
        )
        require(depreciation["value_delta_usd_cents"] == -2000,
                "the depreciation delta is wrong")
        _, lost = admin.call(
            "POST",
            f"/assets/{state['asset']}/events",
            {"kind": "LOSS", "quantity": 1, "note": "One unit was lost in transit."},
            expected=201,
        )
        require(lost["quantity_delta"] == -1, "the loss delta is wrong")
        _, counted = admin.call(
            "POST",
            f"/assets/{state['asset']}/events",
            {
                "kind": "RECONCILIATION",
                "counted_quantity": 3,
                "note": "Physical count found three units.",
            },
            expected=201,
        )
        require(counted["quantity_delta"] == -1, "the reconciliation delta is wrong")
        _, detail = alice.call("GET", f"/assets/{state['asset']}")
        require(detail["asset"]["quantity"] == 3, "the reconciled quantity is wrong")
        require(detail["asset"]["fair_market_value_usd_cents"] == 8000,
                "the depreciated value is wrong")
        _, history = alice.call("GET", f"/assets/{state['asset']}/events")
        require(len(history["items"]) == 6, "the event history is incomplete")

    check("inspection, custody, condition, depreciation, loss, and reconciliation",
          events)

    def disposal():
        _, proposed = admin.call(
            "POST",
            f"/assets/{state['asset']}/disposals",
            {
                "reason": "The remaining units are beyond economical repair.",
                "expected_proceeds_usd_cents": 500,
            },
            expected=201,
        )
        require(proposed["status"] == "PROPOSED", "the disposal was not proposed")
        status, _ = admin.call(
            "POST",
            f"/assets/disposals/{proposed['id']}/decide",
            {"decision": "APPROVED", "note": "Self approval must be refused."},
            expected=403,
        )
        require(status == 403, "the proposer approved their own disposal")
        _, approved = second.call(
            "POST",
            f"/assets/disposals/{proposed['id']}/decide",
            {"decision": "APPROVED", "note": "Approved after reviewing the condition."},
        )
        require(approved["status"] == "APPROVED", "the disposal was not approved")
        _, detail = alice.call("GET", f"/assets/{state['asset']}")
        require(detail["asset"]["status"] == "DISPOSED", "the asset was not disposed")
        status, _ = second.call(
            "POST",
            f"/assets/disposals/{proposed['id']}/decide",
            {"decision": "REJECTED", "note": "Attempting a second decision."},
            expected=409,
        )
        require(status == 409, "the disposal was decided twice")

    check("disposal requires an independent administrator", disposal)

    def rejection():
        asset = create_asset(admin, tag + "-reject", quantity=2)
        _, proposed = admin.call(
            "POST",
            f"/assets/{asset}/disposals",
            {"reason": "Testing a rejected disposal proposal."},
            expected=201,
        )
        _, rejected = second.call(
            "POST",
            f"/assets/disposals/{proposed['id']}/decide",
            {"decision": "REJECTED", "note": "Keep the asset for spare parts."},
        )
        require(rejected["status"] == "REJECTED", "the disposal was not rejected")
        _, detail = alice.call("GET", f"/assets/{asset}")
        require(detail["asset"]["status"] == "IN_INVENTORY",
                "a rejected disposal changed the asset status")

    check("a rejected disposal leaves the asset in inventory", rejection)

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
