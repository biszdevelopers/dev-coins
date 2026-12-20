#!/usr/bin/env python3
"""Black-box evidence upload, quarantine, download, and review checks.

    python scripts/evidence-test.py --base-url http://127.0.0.1:8080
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


class EvidenceClient(Client):
    def raw_bytes(self, method, path, data=None, content_type="application/octet-stream", chunk_index=""):
        import urllib.request

        headers = {
            "Accept": "application/json",
            "X-CSRF-Token": self.csrf,
            "Content-Type": content_type,
            "X-DCMS-Chunk-Index": chunk_index,
        }
        request = urllib.request.Request(
            self.base_url + "/api/v1" + path,
            data=data,
            headers=headers,
            method=method,
        )
        try:
            with self.opener.open(request, timeout=30) as response:
                payload = response.read()
                return response.status, payload
        except urllib.error.HTTPError as error:
            return error.code, error.read()

    def call_bytes(self, method, path, data, expected=200, chunk_index=""):
        status, payload = self.raw_bytes(method, path, data, chunk_index=chunk_index)
        if status != expected:
            raise CheckFailure(f"{method} {path} returned {status}: {payload[:400]!r}")
        return status, payload


def upload(client, state, content, filename, content_type, category, visibility, association_type="GENERAL", association_id=""):
    body = {
        "filename": filename,
        "content_type": content_type,
        "category": category,
        "visibility": visibility,
        "association_type": association_type,
        "expected_size": len(content),
        "chunk_size": 65536,
    }
    if association_id:
        body["association_id"] = association_id
    _, created = client.call("POST", "/evidence/uploads", body, expected=201)
    upload_id = created["upload_id"]
    chunk_size = int(created["chunk_size"])
    index = 0
    for offset in range(0, len(content), chunk_size):
        client.call_bytes(
            "PUT",
            f"/evidence/uploads/{upload_id}/chunks",
            content[offset : offset + chunk_size],
            chunk_index=str(index),
        )
        index += 1
    _, completed = client.call(
        "POST", f"/evidence/uploads/{upload_id}/complete", {}, expected=201
    )
    require(completed["status"] == "QUARANTINED", "upload was not quarantined")
    require(completed["scan_status"] == "NOT_SCANNED", "upload was labelled scanned")
    return completed


def download(client, evidence_id, expected=200):
    status, payload = client.raw_bytes("GET", f"/evidence/{evidence_id}/download")
    if status != expected:
        raise CheckFailure(f"download returned {status}")
    return payload


def run(base_url):
    alice = EvidenceClient(base_url)
    bob = EvidenceClient(base_url)
    admin = EvidenceClient(base_url)
    reviewer = EvidenceClient(base_url)
    alice.login("alice", "ChangeMe!Alice1")
    bob.login("bob", "ChangeMe!Bob1")
    admin.login("admin", "ChangeMe!Admin1")
    admin.enroll_mfa("admin", "ChangeMe!Admin1")
    reviewer.login("evaluator1", "ChangeMe!Eval1")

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

    def upload_and_hash():
        content = b"evidence bytes for the DCMS test suite\n" * 10
        state["content"] = content
        item = upload(
            alice,
            state,
            content,
            "notes.txt",
            "text/plain",
            "DOCUMENT",
            "PRIVATE",
        )
        state["private_id"] = item["id"]
        require(len(item["sha256"]) == 64, "sha256 was not recorded")
        require(item["size_bytes"] == len(content), "size was not recorded")

    check("chunked upload creates a quarantined, hashed item", upload_and_hash)

    def owner_download():
        payload = download(alice, state["private_id"])
        require(payload == state["content"], "download bytes changed")

    check("the uploader can download own evidence", owner_download)

    def others_blocked():
        download(bob, state["private_id"], expected=403)
        download(EvidenceClient(base_url), state["private_id"], expected=401)

    check("quarantined private evidence is not public", others_blocked)

    def review_verify():
        status, _ = alice.call(
            "POST",
            f"/evidence/{state['private_id']}/review",
            {"status": "VERIFIED"},
            expected=403,
        )
        require(status == 403, "a member reviewed their own evidence")
        _, reviewed = admin.call(
            "POST",
            f"/evidence/{state['private_id']}/review",
            {"status": "VERIFIED"},
        )
        require(reviewed["status"] == "VERIFIED", "evidence was not verified")

    check("only an administrator can verify evidence", review_verify)

    def uploader_cannot_review():
        item = upload(
            admin,
            state,
            b"administrator evidence that must not be self-reviewed\n",
            "admin-self-review.txt",
            "text/plain",
            "DOCUMENT",
            "PRIVATE",
        )
        status, _ = admin.call(
            "POST",
            f"/evidence/{item['id']}/review",
            {"status": "VERIFIED"},
            expected=403,
        )
        require(status == 403, "an uploader reviewed their own evidence")

    check("uploaders cannot review their own evidence", uploader_cannot_review)

    def private_still_restricted():
        download(bob, state["private_id"], expected=403)

    check("private verified evidence stays restricted", private_still_restricted)

    def reviewer_visibility():
        item = upload(
            alice,
            state,
            b"reviewer visible evidence\n",
            "review.txt",
            "text/plain",
            "DOCUMENT",
            "REVIEWERS",
        )
        admin.call(
            "POST", f"/evidence/{item['id']}/review", {"status": "VERIFIED"}
        )
        payload = download(reviewer, item["id"])
        require(payload.startswith(b"reviewer visible"), "reviewer download failed")
        state["reviewer_visible_id"] = item["id"]

    check("reviewer-visible evidence is available to reviewers", reviewer_visibility)

    def rejection_reason():
        item = upload(
            alice,
            state,
            b"reject me\n",
            "reject.txt",
            "text/plain",
            "DOCUMENT",
            "PRIVATE",
        )
        status, _ = admin.call(
            "POST",
            f"/evidence/{item['id']}/review",
            {"status": "REJECTED"},
            expected=422,
        )
        require(status == 422, "a rejection without a reason was accepted")
        _, rejected = admin.call(
            "POST",
            f"/evidence/{item['id']}/review",
            {"status": "REJECTED", "reason": "Not relevant to the claim"},
        )
        require(rejected["status"] == "REJECTED", "evidence was not rejected")
        _, listing = alice.call("GET", "/evidence?limit=100")
        match = [row for row in listing["items"] if row["id"] == item["id"]]
        require(match and match[0]["rejection_reason"], "reason was not stored")

    check("rejection requires and stores a reason", rejection_reason)

    def deduplication():
        content = b"same content, independent authorization\n"
        first = upload(alice, state, content, "a.txt", "text/plain", "DOCUMENT", "PRIVATE")
        second = upload(alice, state, content, "b.txt", "text/plain", "DOCUMENT", "PRIVATE")
        require(first["sha256"] == second["sha256"], "hashes differ")
        require(first["id"] != second["id"], "metadata was collapsed")

    check("duplicate content keeps independent metadata", deduplication)

    def invalid_type():
        status, _ = alice.call(
            "POST",
            "/evidence/uploads",
            {
                "filename": "run.exe",
                "content_type": "application/x-msdownload",
                "category": "EXECUTABLE",
                "expected_size": 10,
            },
            expected=422,
        )
        require(status == 422, "an executable content type was accepted")

    check("unsupported content types are refused", invalid_type)

    def invalid_filename():
        status, _ = alice.call(
            "POST",
            "/evidence/uploads",
            {
                "filename": "../secret.txt",
                "content_type": "text/plain",
                "category": "DOCUMENT",
                "expected_size": 10,
            },
            expected=422,
        )
        require(status == 422, "a traversal filename was accepted")

    check("traversal filenames are refused", invalid_filename)

    def cancel():
        body = {
            "filename": "cancel.txt",
            "content_type": "text/plain",
            "category": "DOCUMENT",
            "expected_size": 4,
        }
        _, created = alice.call("POST", "/evidence/uploads", body, expected=201)
        upload_id = created["upload_id"]
        status, _ = alice.raw_bytes(
            "PUT", f"/evidence/uploads/{upload_id}/chunks", b"data",
            chunk_index="0junk",
        )
        require(status == 400, f"malformed chunk index accepted ({status})")
        alice.call_bytes("PUT", f"/evidence/uploads/{upload_id}/chunks", b"data", chunk_index="0")
        _, cancelled = alice.call(
            "DELETE", f"/evidence/uploads/{upload_id}", expected=200
        )
        require(cancelled["status"] == "CANCELLED", "upload was not cancelled")
        status, _ = alice.raw_bytes(
            "PUT", f"/evidence/uploads/{upload_id}/chunks", b"data", chunk_index="0"
        )
        require(status in (404, 409, 410), f"cancelled upload accepted a chunk ({status})")

    check("uploads can be cancelled", cancel)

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
