#!/usr/bin/env python3
"""Black-box physical print edition and fulfillment checks.

    python scripts/printing-test.py --base-url http://127.0.0.1:8080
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


class PrintClient(Client):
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
    admin = PrintClient(base_url)
    alice = PrintClient(base_url)
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    alice.login("alice", "ChangeMe!Alice1")

    passes = 0
    failures = 0
    state = {}
    tag = uuid.uuid4().hex[:8]
    state["edition_code"] = "test-print-" + tag
    state["batch"] = "BATCH-" + tag

    def check(name, function):
        nonlocal passes, failures
        try:
            function()
            passes += 1
            print(f"PASS  {name}")
        except CheckFailure as error:
            failures += 1
            print(f"FAIL  {name}: {error}")

    def find_card():
        _, payload = alice.call("GET", "/archive/cards?limit=200")
        cards = payload.get("items", [])
        match = [card for card in cards if card.get("code") == "atl-composition"]
        require(match, "print-eligible achievement card not found")
        state["card_id"] = match[0]["id"]

    check("find a print-eligible card", find_card)

    def create():
        status, _ = alice.call(
            "POST",
            "/print/editions",
            {
                "card_definition_id": state["card_id"],
                "code": state["edition_code"],
                "name": "Test print edition",
                "price_minor": 1000,
                "quantity_limit": 2,
            },
            expected=403,
        )
        require(status == 403, "a member created a print edition")
        _, payload = admin.call(
            "POST",
            "/print/editions",
            {
                "card_definition_id": state["card_id"],
                "code": state["edition_code"],
                "name": "Test print edition",
                "price_minor": 1000,
                "quantity_limit": 2,
                "design": {
                    "trimmed_mm": "63x88",
                    "bleed_mm": 3,
                    "orientation": "PORTRAIT",
                    "raster_dpi": 300,
                },
            },
            expected=201,
        )
        state["edition_id"] = payload["id"]
        require(payload["status"] == "DRAFT", "edition is not a draft")
        status, _ = admin.call(
            "POST",
            "/print/editions",
            {
                "card_definition_id": state["card_id"],
                "code": state["edition_code"] + "-large",
                "name": "Overpriced print edition",
                "price_minor": 100000000001,
                "quantity_limit": 1,
            },
            expected=422,
        )
        require(status == 422, "an out-of-range print edition price was accepted")
        _, listing = alice.call("GET", "/print/editions")
        require(
            not any(item["id"] == payload["id"] for item in listing["items"]),
            "a draft edition is publicly visible",
        )

    check("draft print editions are administrator-only", create)

    def activate():
        _, payload = admin.call(
            "POST",
            f"/print/editions/{state['edition_id']}/status",
            {"status": "ACTIVE", "authorization_reference": "TEST-AUTH-1"},
        )
        require(payload["status"] == "ACTIVE", "edition was not activated")
        _, listing = alice.call("GET", "/print/editions")
        require(
            any(item["id"] == state["edition_id"] for item in listing["items"]),
            "activated edition is not visible",
        )

    check("production activation records authorization", activate)

    def order_lifecycle():
        before = balance(alice)
        _, order = alice.call(
            "POST",
            f"/print/editions/{state['edition_id']}/orders",
            {"quantity": 1, "delivery_address": "=Club room, test shelf"},
            expected=201,
            idempotency=key(),
        )
        state["order_id"] = order["id"]
        require(order["status"] == "SUBMITTED", "order was not submitted")
        require(balance(alice) == before - 1000, "print order did not debit DC")
        status, _ = alice.call(
            "POST",
            f"/print/editions/{state['edition_id']}/orders",
            {"quantity": 3, "delivery_address": "Club room, test shelf"},
            expected=422,
            idempotency=key(),
        )
        require(status == 422, "an over-limit quantity was accepted")
        admin.call(
            "POST", f"/print/orders/{state['order_id']}/approve", {}
        )
        admin.call(
            "POST",
            f"/print/orders/{state['order_id']}/batch",
            {"batch_code": state["batch"]},
        )
        admin.call(
            "POST", f"/print/orders/{state['order_id']}/ready", {}
        )
        status, _ = alice.call(
            "POST",
            f"/print/orders/{state['order_id']}/shipment",
            {"carrier": "Test Carrier", "tracking_number": "TRACK-1"},
            expected=403,
        )
        require(status == 403, "a member set shipment details")
        status, _ = alice.call(
            "GET", f"/print/batches/{state['batch']}/export", expected=403
        )
        require(status == 403, "a member exported a production batch")
        _, shipped = admin.call(
            "POST",
            f"/print/orders/{state['order_id']}/shipment",
            {
                "carrier": "Test Carrier",
                "tracking_number": "TRACK-1",
                "external_order_reference": "VENDOR-1",
            },
        )
        require(shipped["carrier"] == "Test Carrier", "carrier was not recorded")
        require(shipped["tracking_number"] == "TRACK-1",
                "tracking number was not recorded")
        status, csv_text = admin.call(
            "GET", f"/print/batches/{state['batch']}/export"
        )
        require(status == 200, "batch export failed")
        require("order_id" in csv_text, "batch export is missing a header")
        require("TRACK-1" in csv_text, "batch export is missing the tracking number")
        require("Club room" in csv_text, "batch export is missing the address")
        require("'=Club room" in csv_text,
                "a formula-like delivery address was not neutralized in CSV")
        _, delivered = admin.call(
            "POST",
            f"/print/orders/{state['order_id']}/deliver",
            {"note": "Handed to the member"},
        )
        require(delivered["status"] == "DELIVERED", "order was not delivered")

    check("a print order is paid, produced, and delivered", order_lifecycle)

    def reprint():
        _, requested = alice.call(
            "POST",
            f"/print/orders/{state['order_id']}/reprint",
            {"defect_note": "The corner was creased"},
        )
        require(
            requested["status"] == "REPRINT_REQUESTED",
            "reprint was not requested",
        )
        _, approved = admin.call(
            "POST",
            f"/print/orders/{state['order_id']}/resolve",
            {"action": "REPRINT", "note": "Reprinting the card"},
        )
        require(approved["status"] == "APPROVED", "reprint was not authorized")
        admin.call(
            "POST",
            f"/print/orders/{state['order_id']}/batch",
            {"batch_code": "BATCH-2"},
        )
        admin.call("POST", f"/print/orders/{state['order_id']}/ready", {})
        _, delivered = admin.call(
            "POST", f"/print/orders/{state['order_id']}/deliver", {}
        )
        require(delivered["status"] == "DELIVERED", "reprint was not delivered")

    check("a defective print can be reprinted", reprint)

    def cancellation():
        before = balance(alice)
        _, order = alice.call(
            "POST",
            f"/print/editions/{state['edition_id']}/orders",
            {"quantity": 1, "delivery_address": "Club room, test shelf"},
            expected=201,
            idempotency=key(),
        )
        _, cancelled = alice.call(
            "POST", f"/print/orders/{order['id']}/cancel", {}
        )
        require(cancelled["status"] == "REFUNDED", "order was not refunded")
        require(balance(alice) == before, "cancellation did not restore DC")

    check("cancellation refunds the print payment", cancellation)

    def pause():
        _, paused = admin.call(
            "POST",
            f"/print/editions/{state['edition_id']}/status",
            {"status": "PAUSED"},
        )
        require(paused["status"] == "PAUSED", "edition was not paused")
        status, _ = alice.call(
            "POST",
            f"/print/editions/{state['edition_id']}/orders",
            {"quantity": 1, "delivery_address": "Club room, test shelf"},
            expected=409,
            idempotency=key(),
        )
        require(status == 409, "a paused edition accepted an order")

    check("a paused edition refuses new orders", pause)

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
