#!/usr/bin/env python3
"""Black-box Treasury procurement, budget, member demand, and shop checks.

    python scripts/treasury-test.py --base-url http://127.0.0.1:8080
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


class TreasuryClient(Client):
    def call(self, method, path, body=None, expected=200, idempotency=None):
        headers = {}
        if method != "GET":
            headers["X-CSRF-Token"] = self.csrf
        if idempotency:
            headers["Idempotency-Key"] = idempotency
        status, payload = self.raw(method, path, body, headers)
        allowed = expected if isinstance(expected, (list, tuple, set)) else [expected]
        if status not in allowed:
            raise CheckFailure(f"{method} {path} returned {status}: {str(payload)[:600]}")
        return status, payload


def key():
    return str(uuid.uuid4())


def balance(client):
    _, payload = client.call("GET", "/wallets")
    return int(payload["items"][0]["balance"])


def run(base_url):
    admin = TreasuryClient(base_url)
    alice = TreasuryClient(base_url)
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

    def budget():
        _, payload = admin.call("GET", "/treasury/budget")
        require(
            payload["total_budget_usd_cents"] == 50000,
            "procurement budget is not $500",
        )
        require(
            payload["total_remaining_usd_cents"] == 50000,
            "initial procurement budget is not fully available",
        )

    check("the procurement budget starts at $500", budget)

    def supplier():
        _, payload = admin.call(
            "POST",
            "/treasury/suppliers",
            {"name": "Test Supplier", "contact": "orders@example.invalid"},
            expected=201,
        )
        state["supplier_id"] = payload["id"]
        _, listing = admin.call("GET", "/treasury/suppliers")
        require(listing["items"], "supplier list is empty")

    check("treasury administrators record suppliers", supplier)

    def proposal():
        _, payload = admin.call(
            "POST",
            "/treasury/procurement",
            {
                "category_code": "EQUIPMENT",
                "supplier_id": state["supplier_id"],
                "title": "Test keyboards",
                "description": "Two keyboards for the club room.",
                "quantity": 2,
                "estimated_cost_usd_cents": 10000,
            },
            expected=201,
        )
        state["procurement_id"] = payload["id"]
        require(payload["status"] == "SUBMITTED", "proposal was not submitted")

    check("a procurement proposal is recorded", proposal)

    def over_budget():
        _, payload = admin.call(
            "POST",
            "/treasury/procurement",
            {
                "category_code": "EQUIPMENT",
                "title": "Over budget item",
                "quantity": 1,
                "estimated_cost_usd_cents": 45000,
            },
            expected=201,
        )
        status, _ = admin.call(
            "POST",
            f"/treasury/procurement/{payload['id']}/approve",
            {},
            expected=409,
        )
        require(status == 409, "an over-budget proposal was approved")
        admin.call(
            "POST",
            f"/treasury/procurement/{payload['id']}/cancel",
            {"reason": "over budget"},
            expected=200,
        )

    check("approval enforces the category budget", over_budget)

    def lifecycle():
        _, approved = admin.call(
            "POST",
            f"/treasury/procurement/{state['procurement_id']}/approve",
            {"note": "Approved for the test"},
            expected=200,
        )
        require(approved["status"] == "APPROVED", "proposal was not approved")
        _, ordered = admin.call(
            "POST",
            f"/treasury/procurement/{state['procurement_id']}/order",
            {},
            expected=200,
        )
        require(ordered["status"] == "ORDERED", "proposal was not ordered")
        _, received = admin.call(
            "POST",
            f"/treasury/procurement/{state['procurement_id']}/receive",
            {
                "actual_cost_usd_cents": 9500,
                "receipt_reference": "TEST-RECEIPT-1",
                "location": "Club room",
                "custodian": "Treasury",
                "condition": "NEW",
            },
            expected=200,
        )
        require(received["status"] == "RECEIVED", "proposal was not received")
        require(received.get("created_asset_id"), "inventory asset was not created")
        state["asset_id"] = received["created_asset_id"]
        _, budget_payload = admin.call("GET", "/treasury/budget")
        equipment = [item for item in budget_payload["items"]
                     if item["code"] == "EQUIPMENT"][0]
        require(equipment["spent_usd_cents"] == 9500, "spent budget is wrong")
        require(equipment["remaining_usd_cents"] == 5500, "remaining budget is wrong")

    check("approve, order, and receive reconciles the budget", lifecycle)

    def demand():
        _, request = alice.call(
            "POST",
            "/treasury/requests",
            {
                "title": "A mechanical pencil",
                "description": "For the drawing table.",
                "estimated_cost_usd_cents": 500,
            },
            expected=201,
        )
        _, decided = admin.call(
            "POST",
            f"/treasury/requests/{request['id']}/decide",
            {"status": "ACCEPTED", "note": "Included in the next order"},
            expected=200,
        )
        require(decided["status"] == "ACCEPTED", "request was not accepted")

    check("members request goods and treasury decides", demand)

    def shop_item():
        _, item = admin.call(
            "POST",
            "/shop/items",
            {
                "asset_id": state["asset_id"],
                "title": "Test keyboard",
                "description": "A club-owned keyboard.",
                "condition": "NEW",
                "price_minor": 500,
                "quantity": 2,
            },
            expected=201,
        )
        state["item_id"] = item["id"]
        _, listing = alice.call("GET", "/shop/items")
        require(any(row["id"] == item["id"] for row in listing["items"]),
                "shop listing is not visible")
        status, _ = admin.call(
            "POST",
            "/shop/items",
            {
                "asset_id": state["asset_id"],
                "title": "Overpriced item",
                "price_minor": 100000000001,
                "quantity": 1,
            },
            expected=422,
        )
        require(status == 422, "an out-of-range shop item price was accepted")
        status, _ = alice.call(
            "POST",
            "/shop/items",
            {
                "asset_id": state["asset_id"],
                "title": "Duplicate",
                "price_minor": 100,
                "quantity": 1,
            },
            expected=403,
        )
        require(status == 403, "a member created a shop item")

    check("shop items come from real inventory", shop_item)

    def purchase():
        before = balance(alice)
        _, order = alice.call(
            "POST",
            f"/shop/items/{state['item_id']}/orders",
            {"quantity": 1},
            expected=201,
            idempotency=key(),
        )
        state["order_id"] = order["id"]
        require(order["status"] == "RESERVED", "order was not reserved")
        require(balance(alice) == before - 500, "purchase did not debit DC")
        status, _ = alice.call(
            "POST",
            f"/shop/items/{state['item_id']}/orders",
            {"quantity": 2},
            expected=409,
            idempotency=key(),
        )
        require(status == 409, "an unavailable quantity was ordered")

    check("a shop order reserves stock and debits DC", purchase)

    def delivery():
        _, order = alice.call(
            "POST",
            f"/shop/orders/{state['order_id']}/confirm",
            {"delivery_note": "Handed over at the club"},
            expected=200,
        )
        require(order["status"] == "DELIVERED", "delivery was not recorded")
        _, items = alice.call("GET", "/shop/items")
        item = [row for row in items["items"] if row["id"] == state["item_id"]][0]
        require(item["quantity_available"] == 1, "inventory did not decrement")

    check("delivery confirmation releases inventory", delivery)

    def cancellation():
        before = balance(alice)
        _, order = alice.call(
            "POST",
            f"/shop/items/{state['item_id']}/orders",
            {"quantity": 1},
            expected=201,
            idempotency=key(),
        )
        _, cancelled = alice.call(
            "POST",
            f"/shop/orders/{order['id']}/cancel",
            {},
            expected=200,
        )
        require(cancelled["status"] == "CANCELLED", "order was not cancelled")
        require(balance(alice) == before, "cancellation did not refund DC")

    check("cancellation refunds DC and releases stock", cancellation)

    def dispute():
        before = balance(alice)
        _, order = alice.call(
            "POST",
            f"/shop/items/{state['item_id']}/orders",
            {"quantity": 1},
            expected=201,
            idempotency=key(),
        )
        alice.call(
            "POST",
            f"/shop/orders/{order['id']}/dispute",
            {"reason": "The delivery did not arrive"},
            expected=200,
        )
        _, resolved = admin.call(
            "POST",
            f"/shop/orders/{order['id']}/resolve",
            {"action": "REFUND", "note": "Refunded after review"},
            expected=200,
        )
        require(resolved["status"] == "CANCELLED", "dispute was not refunded")
        require(balance(alice) == before, "dispute refund did not restore DC")

    check("a disputed order can be refunded", dispute)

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
