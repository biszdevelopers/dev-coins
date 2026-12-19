# Deployment readiness

This document is the operating checklist for a self-hosted DCMS pilot. It
records the configuration and the remaining operator gates. It does not claim
that a production deployment has been performed.

The supported installation is the published Linux `tar.gz` or Windows `zip`
release. GitHub Actions builds, tests, and publishes both artifacts; it never
connects to the target server and has no production credentials. Downloading,
transferring, installing, migrating, and starting the service are manual
actions. The full runbook is [Server deployment](../DEPLOYMENT.md). Build and
release details are in
[BUILDING.md](https://github.com/biszdevelopers/dev-coins/blob/main/BUILDING.md).

## Release artifact

- Published at <https://github.com/biszdevelopers/dev-coins/releases>.
- Assets: `dcms-linux-x86_64.tar.gz`,
  `dcms-linux-x86_64.tar.gz.sha256`, `dcms-windows-x86_64.zip`,
  `dcms-windows-x86_64.zip.sha256`, and combined `SHA256SUMS`.
- Linux target: Ubuntu 24.04 LTS, x86-64, glibc 2.39 or newer.
- Windows target: Windows 10 or 11 x86-64; all non-system DLLs are bundled in
  `bin/`, so no MSYS2, MinGW, or compiler is needed on the target.
- Both archives contain `dcms-server` (or `dcms-server.exe`), the built
  frontend, `share/dcms/migrations-postgres`, `share/dcms/migrations-sqlite`,
  the Build Lab and Atlas content, `BUILD-INFO.txt`, `RUNTIME-DEPENDENCIES.txt`,
  and `verify-runtime.sh` or `verify-runtime.cmd`.
- Download from a shell with `curl`/`wget`/`gh` on Linux or
  `Invoke-WebRequest`/`curl.exe`/`gh` on Windows; verify with
  `sha256sum -c dcms-linux-x86_64.tar.gz.sha256` or
  `Get-FileHash .\dcms-windows-x86_64.zip -Algorithm SHA256`.
- The checksum is not a digital signature. Download from the expected
  repository, review the tag and commit, and protect the GitHub account that
  publishes releases.

## Server prerequisites

- [ ] Linux: Ubuntu 24.04 or a newer distribution with glibc 2.39 or newer, or
  Windows: Windows 10/11 x86-64.
- [ ] A dedicated `dcms` system account (Linux service user or Windows service
  account) restricted to the install and data directories.
- [ ] Linux: `/opt/dcms/releases` for immutable releases and
  `/opt/dcms/current` as a symlink to the active release. Windows: an install
  directory such as `C:\dcms-windows-x86_64` with data written separately.
- [ ] A writable evidence directory (`/var/lib/dcms/runtime-data` on Linux or
  `DCMS_EVIDENCE_ROOT` on Windows).
- [ ] Environment configuration with `DCMS_MFA_KEY`; production ignores `.env`,
  so use systemd `EnvironmentFile` on Linux or the Windows service environment.
- [ ] Database choice:
  - PostgreSQL 18, local or on a private network, with separate owner, runtime,
    and backup roles, and `postgresql-client-18` for `psql`/`pg_dump`/`pg_restore`;
    or
  - SQLite 3 on local disk (WAL mode, no database service, no roles), with the
    database file and its backups protected and never placed on NFS/SMB.
- [ ] Migrations directory selected explicitly:
  `share/dcms/migrations-postgres` or `share/dcms/migrations-sqlite`.
- [ ] Linux: all runtime packages from the release manifest. Windows: none
  beyond Windows 10/11.
- [ ] DNS name, TLS certificate, firewall, NTP, and an off-host encrypted
  backup target.

## Deployment sequence

1. Download and verify the release checksum (Linux and Windows assets) and
   read `BUILD-INFO.txt` and `RUNTIME-DEPENDENCIES.txt`.
2. Linux: install the runtime packages from `RUNTIME-DEPENDENCIES.txt` and
   extract under `/opt/dcms/releases/<version>`, pointing `/opt/dcms/current`
   at it. Windows: extract the zip, run `verify-runtime.cmd`, and place it at a
   stable path such as `C:\dcms-windows-x86_64`.
3. For PostgreSQL, create the owner, runtime, and backup roles and the
   database. For SQLite, create the writable data directory instead; skip role
   and grants steps.
4. Run migrations with `DCMS_MIGRATIONS_DIR` pointing at the engine's directory.
   For PostgreSQL, apply `/etc/dcms/grants.sql` afterward.
5. Create the first administrator and at least two `DMC_MEMBER,EVALUATOR`
   council seats. Do not seed production.
6. Start the service: systemd on Linux, or NSSM/Task Scheduler with TLS
   reverse proxy on Windows.
7. Put TLS in front of the service and verify headers, cookies, redirects, and
   upload limits.
8. Sign in, change the bootstrap password, and enroll MFA.
9. Run the verification checklist in [Server deployment](../DEPLOYMENT.md).
10. Record the tag, commit, checksum, operator, and time in the deployment log.
11. Take a database and evidence backup, and test a restore. For SQLite use
    `VACUUM INTO` and verify the copy with `PRAGMA integrity_check` and
    `PRAGMA foreign_key_check`; for PostgreSQL use `pg_dump` custom format and a
    scratch restore.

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

Use a new `/opt/dcms/releases/<version>` directory for every Linux release (and a
new directory for every Windows zip). Keep the previous release until the new
one is verified. Before switching, back up the database, evidence store, and
configuration, then run the new release's migrations with
`DCMS_MIGRATIONS_DIR` pointing at the engine directory and, for PostgreSQL,
rerun the grants file. Switch the `/opt/dcms/current` symlink or Windows
service path only after the new binary passes `verify-runtime.sh` or
`verify-runtime.cmd`.

Application-only rollback switches the symlink back (or restores the previous
directory) and restarts the service. If a migration changed the schema
incompatibly, restore the pre-upgrade database backup and install the matching
release. Migrations are forward-only; there is no down-migration command. The
exact commands are in [Server deployment](../DEPLOYMENT.md).

## Backup and restore

`pg_dump` custom-format backups are the PostgreSQL recovery path. Use the backup
role, encrypt the dump, and copy it off the database host. Back up the evidence
store and the environment files separately; `DCMS_MFA_KEY` and
`DCMS_AUDIT_SIGNING_KEY` are as important as the database. For SQLite, back up
online with `sqlite3 /var/lib/dcms/dcms.db "VACUUM INTO '<copy>'"`, verify the
copy with `PRAGMA integrity_check` and `PRAGMA foreign_key_check`, and store an
encrypted copy off-host. SQLite's `-wal` and `-shm` sidecars belong with the
database if copying a stopped service.

A restore is not verified until it has been performed against a scratch
database. Count organizations, members, ledger transactions, and audit events,
and check the audit chain. A dated restore drill is recorded in
[TEST_RESULTS.md](https://github.com/biszdevelopers/dev-coins/blob/main/TEST_RESULTS.md).
The repository also includes `scripts/restore-drill.py` for a SQLite restore
drill.

Production backups must be encrypted and stored outside the application host.
The restore drill does not replace a retention or off-site policy.

## High availability decision

The accepted topology is a single PostgreSQL primary or a single-node SQLite
file for club scale. The decision and residual risk are in
[DECISIONS.md](../development/DECISIONS.md#adr-013-single-postgresql-primary-for-club-scale).
If a deployment requires automatic failover, add a streaming replica and a
managed failover procedure before claiming high availability. Until then, the
measured restore drill is the recovery path.

Run one `dcms-server` process per database unless the schedulers, outbox worker,
and in-process rate limiter have been reviewed for multiple instances. The
supported topology is a single application process against a single primary
(PostgreSQL) or one local SQLite database file.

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

`pnpm test:browser` includes axe-core scans of the login page, every member
page and tab, and the admin control plane using WCAG 2.0/2.1 A and AA tags in
light and dark themes, plus dark-surface, mobile overflow, CSP, cache, and
login-flow checks. `make screenshots` captures every page and tab in both
themes (41 views per theme). These are automated checks, not a substitute for
a manual assistive-technology review.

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
