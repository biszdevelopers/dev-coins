#!/usr/bin/env python3
"""Feature flag and admin control-plane checks.

Runs against a seeded development database. Enrolls the administrator in MFA
(the secret is stored next to the smoke-test secrets) because every feature
change requires a verified second factor.
"""
from __future__ import annotations

import argparse
import importlib.util
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SMOKE_PATH = os.path.join(ROOT, "scripts", "smoke-test.py")
SECRETS_PATH = os.path.join(ROOT, ".local", "smoke-secrets.json")


def load_smoke():
    spec = importlib.util.spec_from_file_location("dcms_smoke", SMOKE_PATH)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--base-url", default="http://127.0.0.1:8080")
    arguments = parser.parse_args()

    smoke = load_smoke()
    secrets = smoke.load_secrets(SECRETS_PATH)
    client = smoke.authenticate(
        arguments.base_url, "admin", secrets, SECRETS_PATH, enroll_mfa=True)

    passed = []
    failed = []

    def check(name, function):
        try:
            function()
            passed.append(name)
            print(f"PASS  {name}")
        except Exception as error:  # noqa: BLE001 - report every failure
            failed.append((name, str(error)))
            print(f"FAIL  {name}: {error}")

    def feature_list():
        status, payload = client.call("GET", "/admin/features", expected=200)
        assert isinstance(payload, list) and len(payload) > 5, payload

    def public_map():
        status, payload = client.call("GET", "/features", csrf=False, expected=200)
        features = payload["features"]
        assert features["printing"] is True, features["printing"]

    def disable_feature():
        status, payload = client.call(
            "PUT", "/admin/features/printing",
            {"enabled": False, "reason": "features-test"},
            expected=200)
        assert payload["enabled"] is False, payload

    def disabled_route_blocked():
        status, payload = client.call("GET", "/print/editions", expected=403)
        assert payload["error"]["code"] == "FEATURE_DISABLED", payload

    def public_map_reflects_disable():
        status, payload = client.call("GET", "/features", csrf=False, expected=200)
        assert payload["features"]["printing"] is False, payload

    def enable_feature():
        status, payload = client.call(
            "PUT", "/admin/features/printing",
            {"enabled": True, "reason": "features-test"},
            expected=200)
        assert payload["enabled"] is True, payload
        client.call("GET", "/print/editions", expected=200)

    def maintenance_blocks_traffic():
        client.call(
            "PUT", "/admin/features/maintenance_mode",
            {"enabled": True, "reason": "features-test"},
            expected=200)
        status, payload = client.call("GET", "/wallets", expected=503)
        assert payload["error"]["code"] == "SERVICE_UNAVAILABLE", payload
        client.call(
            "PUT", "/admin/features/maintenance_mode",
            {"enabled": False, "reason": "features-test"},
            expected=200)
        client.call("GET", "/wallets", expected=200)

    def audit_records_changes():
        status, payload = client.call("GET", "/admin/audit?limit=100", expected=200)
        assert isinstance(payload, list), payload
        matching = [item for item in payload
                    if item["event_type"] in ("FEATURE_DISABLED", "FEATURE_ENABLED")
                    and item["reference_id"] == "printing"]
        assert matching, "feature events missing from the audit trail"

    def overview_reports_engine():
        status, payload = client.call("GET", "/admin/overview", expected=200)
        assert payload["engine"] in ("postgresql", "sqlite"), payload
        assert payload["integrity"] == "ok", payload
        assert payload["members"] >= 1, payload

    def members_search():
        status, payload = client.call("GET", "/admin/members?query=ali", expected=200)
        assert payload["total"] >= 1, payload
        assert any(item["username"] == "alice" for item in payload["items"]), payload

    def settings_round_trip():
        status, current = client.call("GET", "/admin/settings", expected=200)
        client.call("PUT", "/admin/settings",
                    {"xp_rate_milli": current["xp_rate_milli"]}, expected=200)
        status, again = client.call("GET", "/admin/settings", expected=200)
        assert again["xp_rate_milli"] == current["xp_rate_milli"], again

    def roles_round_trip():
        status, listing = client.call("GET", "/admin/members?query=bob", expected=200)
        target = next(item for item in listing["items"]
                      if item["username"] == "bob")
        original = sorted(target["roles"])
        status, _ = client.call(
            "PUT", f"/admin/members/{target['id']}/roles",
            {"roles": sorted(set(original) | {"ADMIN"})}, expected=403)
        assert status == 403, "privileged ADMIN role was grantable"
        status, _ = client.call(
            "PUT", f"/admin/members/{target['id']}/roles",
            {"roles": sorted(set(original) | {"DMC_MEMBER"})}, expected=403)
        assert status == 403, "privileged DMC_MEMBER role was grantable"
        status, _ = client.call(
            "PUT", f"/admin/members/{client.member['id']}/roles",
            {"roles": ["ADMIN"]}, expected=403)
        assert status == 403, "an administrator changed their own roles"
        updated = sorted(set(original) | {"AUDITOR"})
        client.call("PUT", f"/admin/members/{target['id']}/roles",
                    {"roles": updated}, expected=200)
        status, listing = client.call("GET", "/admin/members?query=bob", expected=200)
        target = next(item for item in listing["items"]
                      if item["username"] == "bob")
        assert sorted(target["roles"]) == updated, target["roles"]
        client.call("PUT", f"/admin/members/{target['id']}/roles",
                    {"roles": original}, expected=200)

    check("feature catalogue", feature_list)
    check("public feature map", public_map)
    check("disable feature", disable_feature)
    check("disabled route blocked", disabled_route_blocked)
    check("public map reflects disable", public_map_reflects_disable)
    check("enable feature", enable_feature)
    check("maintenance mode", maintenance_blocks_traffic)
    check("audit records changes", audit_records_changes)
    check("overview reports engine", overview_reports_engine)
    check("member search", members_search)
    check("settings round trip", settings_round_trip)
    check("roles round trip", roles_round_trip)

    print()
    print(f"{len(passed)} passed, {len(failed)} failed")
    for name, error in failed:
        print(f"  FAILED {name}: {error}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
