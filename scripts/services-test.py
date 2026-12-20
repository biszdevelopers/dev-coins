#!/usr/bin/env python3
"""Black-box service marketplace escrow and dispute checks.

    python scripts/services-test.py --base-url http://127.0.0.1:8080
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


def balance(client):
    _, payload = client.call("GET", "/wallets")
    return int(payload["items"][0]["balance"])


def listing_body(tag, price=50):
    return {
        "title": "Service test " + tag,
        "scope": "Review a small patch and explain the findings.",
        "deliverable": "A written review note.",
        "completion_conditions": "The buyer confirms the note addresses the patch.",
        "price_minor": price,
        "policy_attested": True,
    }


def run(base_url):
    admin = Client(base_url)
    alice = Client(base_url)
    bob = Client(base_url)
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    alice.login("alice", "ChangeMe!Alice1")
    login_password(bob, "bob", "ChangeMe!Bob1")

    passes = 0
    failures = 0
    state = {}
    tag = uuid.uuid4().hex[:8]

    def check(name, function):
        nonlocal passes, failures
        try:
            function()
            passes += 1
            print(f"PASS  {name}")
        except CheckFailure as error:
            failures += 1
            print(f"FAIL  {name}: {error}")

    def create():
        status, _ = alice.call(
            "POST",
            "/services/listings",
            {
                "title": "No attestation",
                "scope": "A service without the required attestation.",
                "deliverable": "Nothing.",
                "completion_conditions": "Never.",
                "price_minor": 10,
            },
            expected=422,
        )
        require(status == 422, "a listing without attestation was accepted")
        _, payload = alice.call(
            "POST",
            "/services/listings",
            listing_body(tag),
            expected=201,
        )
        require(payload["status"] == "OPEN", "the listing is not open")
        state["listing"] = payload["id"]

    check("members create attested service listings", create)

    def order_and_complete():
        alice_before = balance(alice)
        bob_before = balance(bob)
        _, order = bob.call(
            "POST",
            f"/services/listings/{state['listing']}/orders",
            {},
            expected=201,
        )
        require(order["status"] == "HELD", "the order did not enter escrow")
        require(balance(bob) == bob_before - 50, "the buyer was not debited")
        state["order"] = order["id"]
        status, _ = bob.call(
            "POST",
            f"/services/orders/{state['order']}/deliver",
            {"note": "Trying to deliver as the buyer."},
            expected=409,
        )
        require(status == 409, "the buyer delivered the service")
        _, delivered = alice.call(
            "POST",
            f"/services/orders/{state['order']}/deliver",
            {"note": "Review note posted."},
        )
        require(delivered["status"] == "DELIVERED", "delivery was not recorded")
        status, _ = admin.call(
            "POST",
            f"/services/orders/{state['order']}/resolve",
            {
                "decision": "RELEASE",
                "note": "Attempting to resolve a delivered order.",
            },
            expected=409,
        )
        require(status == 409, "an undisisputed order was resolved")
        status, _ = alice.call(
            "POST",
            f"/services/orders/{state['order']}/complete",
            {},
            expected=403,
        )
        require(status == 403, "the provider completed the order")
        _, completed = bob.call(
            "POST", f"/services/orders/{state['order']}/complete", {}
        )
        require(completed["status"] == "COMPLETED", "the order did not complete")
        require(balance(alice) == alice_before + 50,
                "the provider did not receive the escrow")
        require(balance(bob) == bob_before - 50,
                "the buyer balance changed after completion")

    check("a service order is escrowed and released on completion",
          order_and_complete)

    def dispute_and_refund():
        _, listing = bob.call(
            "POST", "/services/listings", listing_body(tag + "-refund"), expected=201
        )
        _, order = alice.call(
            "POST",
            f"/services/listings/{listing['id']}/orders",
            {},
            expected=201,
        )
        bob.call(
            "POST",
            f"/services/orders/{order['id']}/deliver",
            {"note": "Delivered before the dispute."},
        )
        status, _ = alice.call(
            "POST",
            f"/services/orders/{order['id']}/dispute",
            {"reason": "short"},
            expected=422,
        )
        require(status == 422, "a short dispute reason was accepted")
        alice_before = balance(alice)
        _, disputed = alice.call(
            "POST",
            f"/services/orders/{order['id']}/dispute",
            {"reason": "The delivered note did not address the patch."},
        )
        require(disputed["status"] == "DISPUTED", "the dispute was not recorded")
        status, _ = bob.call(
            "POST",
            f"/services/orders/{order['id']}/complete",
            {},
            expected=403,
        )
        require(status == 403, "the provider completed a disputed order")
        status, _ = bob.call(
            "POST",
            f"/services/orders/{order['id']}/resolve",
            {"decision": "REFUND", "note": "Attempting self-resolution."},
            expected=403,
        )
        require(status == 403, "a party resolved their own dispute")
        _, resolved = admin.call(
            "POST",
            f"/services/orders/{order['id']}/resolve",
            {
                "decision": "REFUND",
                "note": "The note did not meet the stated completion conditions.",
            },
        )
        require(resolved["status"] == "REFUNDED", "the order was not refunded")
        require(balance(alice) == alice_before + 50,
                "the buyer did not receive the refund")

    check("an independent reviewer can refund a disputed service",
          dispute_and_refund)

    def resolver_recusal():
        _, listing = admin.call(
            "POST",
            "/services/listings",
            listing_body(tag + "-admin", 1),
            expected=201,
        )
        _, order = bob.call(
            "POST",
            f"/services/listings/{listing['id']}/orders",
            {},
            expected=201,
        )
        admin.call(
            "POST",
            f"/services/orders/{order['id']}/deliver",
            {"note": "Delivered by the administrator."},
        )
        bob.call(
            "POST",
            f"/services/orders/{order['id']}/dispute",
            {"reason": "The delivered work did not match the listing."},
        )
        status, _ = admin.call(
            "POST",
            f"/services/orders/{order['id']}/resolve",
            {
                "decision": "REFUND",
                "note": "Attempting to resolve a dispute as a party.",
            },
            expected=403,
        )
        require(status == 403, "a party resolved their own dispute")

    check("a reviewer party to an order cannot resolve its dispute",
          resolver_recusal)

    def guardrails():
        _, listing = alice.call(
            "POST", "/services/listings", listing_body(tag + "-cancel"), expected=201
        )
        status, _ = bob.call(
            "POST",
            f"/services/listings/{listing['id']}/cancel",
            {},
            expected=409,
        )
        require(status == 409, "a non-provider cancelled the listing")
        _, cancelled = alice.call(
            "POST",
            f"/services/listings/{listing['id']}/cancel",
            {},
        )
        require(cancelled["status"] == "CANCELLED", "the listing was not cancelled")
        _, own = alice.call(
            "POST", "/services/listings", listing_body(tag + "-self"), expected=201
        )
        status, _ = alice.call(
            "POST",
            f"/services/listings/{own['id']}/orders",
            {},
            expected=422,
        )
        require(status == 422, "a provider bought their own service")

    check("cancellation and self-order guardrails hold", guardrails)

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
