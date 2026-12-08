#!/usr/bin/env python3
"""Black-box checks for XP provenance, the Archive, and the card market.

Requires a freshly seeded development database and a running server. The
script is intentionally dependency-free so it can run on any contributor
machine with Python 3.

Example:
    .\\build\\dev\\dcms-server.exe --seed-dev
    python scripts/archive-test.py --base-url http://127.0.0.1:8080
"""
from __future__ import annotations

import argparse
import http.cookiejar
import json
import math
import sys
import urllib.error
import urllib.request
import uuid

PASSWORDS = {
    "alice": "ChangeMe!Alice1",
    "bob": "ChangeMe!Bob1",
}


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
        status, payload = self.call(
            "POST",
            "/auth/login",
            {"username": username, "password": PASSWORDS[username]},
            expected=200,
        )
        self.csrf = payload.get("csrf_token", "")
        return payload

    def xp(self):
        _, payload = self.call("GET", "/xp")
        return payload

    def wallet(self):
        _, payload = self.call("GET", "/wallets")
        return payload["items"][0]


def key():
    return str(uuid.uuid4())


def require(condition, message):
    if not condition:
        raise CheckFailure(message)


def run(base_url):
    alice = Client(base_url)
    alice.login("alice")
    failures = 0
    passes = 0

    def check(name, function):
        nonlocal failures, passes
        try:
            function()
            passes += 1
            print(f"PASS  {name}")
        except CheckFailure as error:
            failures += 1
            print(f"FAIL  {name}: {error}")

    def balances():
        xp = alice.xp()
        wallet = alice.wallet()
        return xp, wallet

    def catalog():
        _, payload = alice.call("GET", "/archive/cards?scope=all&limit=200")
        return payload

    def archive_overview():
        xp, wallet = balances()
        require(xp["level"] >= 1, "verified level below 1")
        require(xp["earned"] >= 0 and xp["deterministic"] >= 0,
                "negative XP balance")
        require(wallet["balance"] >= 0, "negative DC balance")
        _, overview = alice.call("GET", "/archive/overview")
        require(len(overview["collections"]) == 7, "expected seven collections")
        require(overview["xp"]["earned"] == xp["earned"], "XP summary mismatch")
        _, cards = alice.call("GET", "/archive/cards?scope=ordinary&limit=200")
        require(cards["total"] >= 60, "catalog has fewer than 60 ordinary cards")

    check("XP and Archive overview", archive_overview)

    def pull_once():
        before = alice.xp()["earned"]
        if before < 100:
            raise CheckFailure("not enough earned XP; reset and reseed")
        idempotency = key()
        _, first = alice.call(
            "POST", "/archive/pulls", {"batch_size": 1}, expected=200,
            idempotency=idempotency,
        )
        _, replay = alice.call(
            "POST", "/archive/pulls", {"batch_size": 1}, expected=200,
            idempotency=idempotency,
        )
        require(first["pull_id"] == replay["pull_id"], "pull replay changed id")
        require(len(first["outcomes"]) == 1, "single pull returned not one card")
        require(alice.xp()["earned"] == before - 100, "pull did not cost 100 earned XP")
        _, binder = alice.call("GET", "/archive/binder?limit=200")
        ids = [item["instance_id"] for item in binder["items"]]
        require(first["outcomes"][0]["instance_id"] in ids,
                "pulled card missing from binder")

    check("single pull, idempotent replay, and binder", pull_once)

    def invalid_batches():
        status, _ = alice.call("POST", "/archive/pulls", {"batch_size": 7},
                               expected=400, idempotency=key())
        require(status == 400, "invalid batch size was accepted")

    check("invalid pull batch rejected", invalid_batches)

    def direct_purchase():
        cards = catalog()
        affordable = [
            card for card in cards["items"]
            if card["purchasable"] and not card["achievement_only"]
            and card["direct_price_xp"] <= alice.xp()["earned"] +
            alice.xp()["deterministic"]
        ]
        if not affordable:
            raise CheckFailure("no affordable ordinary card; reset and reseed")
        card = affordable[0]
        before = alice.xp()
        _, result = alice.call(
            "POST", f"/archive/cards/{card['id']}/purchase", {},
            expected=200, idempotency=key(),
        )
        require(result["instance"]["id"] == card["id"],
                "purchase returned a different definition")
        after = alice.xp()
        require(after["spendable"] == before["spendable"] - card["direct_price_xp"],
                "direct purchase did not consume exactly the catalog price")
        return result["instance"]["instance_id"]

    purchased = []

    def purchase_wrapper():
        purchased.append(direct_purchase())

    check("direct catalog purchase", purchase_wrapper)

    def dismantle():
        if not purchased:
            raise CheckFailure("purchase check did not produce a card")
        _, result = alice.call(
            "POST", f"/archive/instances/{purchased[0]}/dismantle", {},
            expected=200, idempotency=key(),
        )
        require(result["fragments_gained"] > 0, "dismantle yielded no fragments")
        require(result["fragments_balance"] >= result["fragments_gained"],
                "fragment projection did not increase")

    check("duplicate dismantling", dismantle)

    def achievement_purchase_blocked():
        cards = catalog()
        achievement = next(
            (card for card in cards["items"] if card["achievement_only"]), None
        )
        if achievement is None:
            raise CheckFailure("no achievement card in catalog")
        status, payload = alice.call(
            "POST", f"/archive/cards/{achievement['id']}/purchase", {},
            expected=422, idempotency=key(),
        )
        require(status == 422, "achievement card purchase was accepted")

    check("achievement cards cannot be purchased", achievement_purchase_blocked)

    def market_sale():
        _, binder = alice.call("GET", "/archive/binder?limit=200")
        tradable = [
            item for item in binder["items"]
            if item["tradable"] and not item["locked"]
        ]
        if not tradable:
            raise CheckFailure("no tradable card; reset and reseed")
        card = tradable[0]
        price = 50
        _, listing = alice.call(
            "POST", "/card-market/listings",
            {"instance_id": card["instance_id"], "price_xp": price},
            expected=200, idempotency=key(),
        )
        bob = Client(base_url)
        bob.login("bob")
        seller_before = alice.xp()["deterministic"]
        _, sale = bob.call(
            "POST", f"/card-market/listings/{listing['listing']['id']}/buy", {},
            expected=200, idempotency=key(),
        )
        fee = math.ceil(price * 0.05)
        require(sale["listing"]["fee_xp"] == fee, "marketplace fee is not ceil(5%)")
        require(sale["listing"]["seller_xp"] == price - fee,
                "seller proceeds are incorrect")
        require(alice.xp()["deterministic"] == seller_before + price - fee,
                "sale proceeds were not credited as deterministic-use XP")

    check("card market sale and fee", market_sale)

    def notifications_and_achievements():
        _, notifications = alice.call("GET", "/notifications?limit=50")
        require(notifications["total"] > 0, "no notifications were recorded")
        _, achievements = alice.call("GET", "/archive/achievements")
        first_pull = next(
            (item for item in achievements["items"]
             if item["code"] == "FIRST_PULL"), None
        )
        require(first_pull is not None and first_pull["awarded"],
                "FIRST_PULL achievement was not awarded")

    check("notifications and automatic achievement", notifications_and_achievements)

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
