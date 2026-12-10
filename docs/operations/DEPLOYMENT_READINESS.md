# Deployment readiness

This document is the operating checklist for a self-hosted DCMS pilot. It
records the configuration and the remaining operator gates. It does not claim
that a production deployment has been performed.

The supported installation is the published Linux release. GitHub Actions
builds, tests, and publishes the artifact; it never connects to the target
server and has no production credentials. Downloading, transferring, installing,
migrating, and starting the service are manual actions. The full runbook is
[Server deployment](../DEPLOYMENT.md). Build and release details are in
[BUILDING.md](https://github.com/biszdevelopers/dev-coins/blob/main/BUILDING.md).

## Release artifact

- Published at <https://github.com/biszdevelopers/dev-coins/releases>.
- Assets: `dcms-linux-x86_64.tar.gz` and
  `dcms-linux-x86_64.tar.gz.sha256`.
- Target: Ubuntu 24.04 LTS, x86-64, glibc 2.39 or newer.
- The archive contains `bin/dcms-server`, the built frontend, the migrations,
  the Build Lab content, `BUILD-INFO.txt`, `RUNTIME-DEPENDENCIES.txt`, and
  `verify-runtime.sh`.
- Verify with `sha256sum -c dcms-linux-x86_64.tar.gz.sha256` and run
  `verify-runtime.sh` on the server.
- The checksum is not a digital signature. Download from the expected
  repository, review the tag and commit, and protect the GitHub account that
  publishes releases.

## Server prerequisites

- [ ] Ubuntu 24.04 or a newer distribution with glibc 2.39 or newer.
- [ ] A dedicated `dcms` system account with no login shell.
- [ ] `/opt/dcms/releases` for immutable releases and `/opt/dcms/current` as a
  symlink to the active release.
- [ ] `/var/lib/dcms` owned by `dcms:dcms`, mode `0750`, with a writable
  `runtime-data` evidence directory.
- [ ] `/etc/dcms` owned by `root:dcms`, mode `0750`, with `0640` environment
  files for runtime, migration, and backup credentials.
- [ ] PostgreSQL 18, either local or on a private network, with separate owner,
  runtime, and backup roles.
- [ ] `postgresql-client-18` for `psql`, `pg_dump`, and `pg_restore`.
- [ ] All runtime packages from the release manifest.
- [ ] DNS name, TLS certificate, firewall, NTP, and an off-host backup target.

## Deployment sequence

1. Download and verify the release checksum and `BUILD-INFO.txt`.
2. Install the runtime packages from `RUNTIME-DEPENDENCIES.txt`.
3. Extract the release under `/opt/dcms/releases/<version>` and point
   `/opt/dcms/current` at it.
4. Create the PostgreSQL owner, runtime, and backup roles and the database.
5. Run migrations with the owner role and apply `/etc/dcms/grants.sql`.
6. Create the first administrator and at least two `DMC_MEMBER,EVALUATOR`
   council seats. Do not seed production.
7. Start the systemd service on loopback.
8. Put TLS in front of the service and verify headers, cookies, redirects, and
   upload limits.
9. Sign in, change the bootstrap password, and enroll MFA.
10. Run the verification checklist in [Server deployment](../DEPLOYMENT.md).
11. Record the tag, commit, checksum, operator, and time in the deployment log.
12. Take a database and evidence backup, and test a restore.

## TLS reverse proxy

Terminate TLS at nginx, Caddy, or a managed load balancer. Keep the application
on loopback. Set `DCMS_ENV=production` and `DCMS_COOKIE_SECURE=true`; the server
refuses to start in production with insecure cookies. Set
`DCMS_TRUST_PROXY=true` only when the proxy overwrites `X-Forwarded-For` with
the real client address.

A minimal nginx starting point:

```nginx
server {
    listen 80;
    server_name dcms.example.edu;
    return 301 https://$host$request_uri;
}

server {
    listen 443 ssl http2;
    server_name dcms.example.edu;

    ssl_certificate     /etc/letsencrypt/live/dcms.example.edu/fullchain.pem;
    ssl_certificate_key /etc/letsencrypt/live/dcms.example.edu/privkey.pem;
    ssl_protocols       TLSv1.2 TLSv1.3;

    client_max_body_size 2m;
    proxy_read_timeout   120s;

    location / {
        proxy_pass http://127.0.0.1:8080;
        proxy_http_version 1.1;
        proxy_set_header Host $host;
        proxy_set_header X-Forwarded-For $remote_addr;
        proxy_set_header X-Forwarded-Proto $scheme;
        proxy_set_header Upgrade $http_upgrade;
        proxy_set_header Connection "upgrade";
    }
}
```

Verify after deployment: secure cookie flags, HSTS, CSP and the other security
headers, HTTPS redirects, CSRF rejection, upload limits, the WebSocket upgrade
path, and the proxy rate limits. The application's own global request limiter is
600 requests per minute per client IP; keep a proxy limit as well. Do not expose
port 8080 or PostgreSQL publicly.

## Upgrade and rollback

Use a new `/opt/dcms/releases/<version>` directory for every release. Keep the
previous release until the new one is verified. Before switching, back up the
database, evidence store, and `/etc/dcms`, then run the new release's migrations
with the owner role and rerun the grants file. Switch the `/opt/dcms/current`
symlink only after the new binary passes `verify-runtime.sh`.

Application-only rollback switches the symlink back and restarts the service. If
a migration changed the schema incompatibly, restore the pre-upgrade database
backup and install the matching release. Migrations are forward-only; there is
no down-migration command. The exact commands are in
[Server deployment](../DEPLOYMENT.md).

## Backup and restore

`pg_dump` custom-format backups are the database recovery path. Use the backup
role, encrypt the dump, and copy it off the database host. Back up the evidence
store and the environment files separately; `DCMS_MFA_KEY` and
`DCMS_AUDIT_SIGNING_KEY` are as important as the database.

A restore is not verified until it has been performed against a scratch
database. Count organizations, members, ledger transactions, and audit events,
and check the audit chain. A dated restore drill is recorded in
[TEST_RESULTS.md](https://github.com/biszdevelopers/dev-coins/blob/main/TEST_RESULTS.md).

Production backups must be encrypted and stored outside the application host.
The restore drill does not replace a retention or off-site policy.

## High availability decision

The accepted topology is a single PostgreSQL primary for club scale. The
decision and residual risk are in
[DECISIONS.md](../development/DECISIONS.md#adr-013-single-postgresql-primary-for-club-scale).
If a deployment requires automatic failover, add a streaming replica and a
managed failover procedure before claiming high availability. Until then, the
measured restore drill is the recovery path.

Run one `dcms-server` process per database unless the schedulers, outbox worker,
and in-process rate limiter have been reviewed for multiple instances. The
supported topology is a single application process against a single primary.

## Evidence scanning

Set `DCMS_EVIDENCE_SCANNER` to an installed scanner command that accepts a file
path and exits non-zero for a detection. The scheduler scans a small batch each
minute; `dcms-server --scan-evidence <command>` runs a bounded manual pass.
Uploads remain quarantined and `NOT_SCANNED` when no command is configured.
The scanner must be executable by the `dcms` service user and able to read the
evidence file under `/var/lib/dcms/runtime-data`.

## Rate limiting and sessions

- Login, MFA, and lifecycle actions have separate in-process throttles.
- The global API limiter is in-process. A restart resets the counters.
- If the deployment runs multiple application processes or requires durable
  throttles, move both to a shared store before scaling out.
- Keep proxy-level connection and request limits as a second layer.

## Accessibility

`pnpm test:browser` includes an axe-core scan of the login page and the member
sections using WCAG 2.0/2.1 A and AA tags, in light and dark themes. It is an
automated check, not a substitute for a manual assistive-technology review.

## Load result

On 2026-12-09, `python scripts/load-test.py --requests 200 --concurrency 8`
against the local authenticated `/wallets` path returned 0 errors, 744 requests
per second, p50 5.78 ms, p95 24.92 ms, and max 68.13 ms. This is a single-host
development measurement, not a production capacity claim.

## Browser support

The ES5 bundle is parse-checked. Automated browser tests cover current Chromium.
IE11 runtime support is explicitly not claimed; see
[DECISIONS.md](../development/DECISIONS.md#adr-012-ie11-is-not-a-runtime-target).

## Deployment gates

Before operating with real participants, personal data, or physical assets:

- [ ] Independent security and privacy reviews are complete.
- [ ] Jurisdiction-specific legal, tax, and education reviews are complete.
- [ ] TLS, headers, cookies, redirects, upload limits, and proxy limits are
  verified on the actual host.
- [ ] A manual assistive-technology review is complete.
- [ ] Backup and restore have been tested, and the retention policy is recorded.
- [ ] Incident response, contacts, and the patch procedure are recorded.
- [ ] The deployment owner has accepted the limitations in
  [KNOWN_LIMITATIONS.md](../development/KNOWN_LIMITATIONS.md).
- [ ] The release tag, commit, checksum, and dependency manifest are recorded.
