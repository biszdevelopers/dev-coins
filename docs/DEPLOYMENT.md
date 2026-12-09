# Deployment

The condensed operating checklist, TLS sample, HA decision, scanner
configuration, load result, and accessibility result are in
[operations/DEPLOYMENT_READINESS.md](operations/DEPLOYMENT_READINESS.md).

This guide covers a self-hosted DCMS pilot. It is not a certification and does
not replace a security, privacy, legal, or tax review. Read
[SECURITY.md](../SECURITY.md) and the
[threat model](security/THREAT_MODEL.md) before exposing the service.

## Topology

```text
Client browser
    |
    v
TLS reverse proxy (Caddy, nginx, Apache, or a managed load balancer)
    |
    v
dcms-server (Drogon, C++17)  --->  PostgreSQL 18
    |                                  |
    +-- static frontend/public         +-- managed or Compose database
```

DCMS is a modular monolith. PostgreSQL is the authoritative ledger, order book,
governance record, and audit store. There is no Redis, Kafka, or external
matching engine.

## Build

Prerequisites: C++17 compiler, CMake 3.24+, Ninja, PostgreSQL client/server
libraries, libsodium, OpenSSL, Node.js 20+, pnpm 10+. GNU Make is optional but
used by the short commands below.

```bash
make setup       # copies .env.example, generates secrets, installs pnpm deps
make             # CMake dev build plus ES5 frontend assets
make test        # CTest
```

CMake works without Make:

```bash
cmake --preset dev
cmake --build --preset dev --parallel
ctest --preset dev --output-on-failure
```

The build produces `build/dev/dcms-server` (or `.exe`), `dcms-sim`,
`dcms-tests`, and `dcms-domain-tests`. The frontend build produces
`frontend/public/assets/{app,login}.js` and `frontend/public/css/app.css`.

Release, install, and package:

```bash
make release                     # optimized binaries without tests
sudo cmake --install build/release --prefix /usr/local
make package                     # installs into dist/ and writes a .tar.gz
```

The installed layout is:

```text
bin/dcms-server
bin/dcms-sim
share/dcms/frontend/
share/dcms/migrations/
```

Set `DCMS_STATIC_DIR=/usr/local/share/dcms/frontend` and
`DCMS_MIGRATIONS_DIR=/usr/local/share/dcms/migrations` when the server does not
run from a repository checkout.

## Configuration

Configuration is entirely environment-based. The complete reference, examples,
and troubleshooting table live in [Configuration](CONFIGURATION.md).

The two required values are:

```dotenv
DCMS_DATABASE_URL=postgresql://dcms:secret@127.0.0.1:55433/dcms
DCMS_MFA_KEY=<64 hexadecimal characters>
```

Other frequently changed values:

| Variable | Purpose | Default |
|---|---|---|
| `DCMS_ENV` | `development`, `test`, or `production` | `development` |
| `DCMS_LISTEN_ADDRESS` | Bind address | `127.0.0.1` |
| `DCMS_LISTEN_PORT` | HTTP listener port | `8080` |
| `DCMS_COOKIE_SECURE` | Add `Secure` to cookies and HSTS | `false` |
| `DCMS_TRUST_PROXY` | Trust `X-Forwarded-For` from a controlled proxy | `false` |
| `DCMS_STATIC_DIR` | Frontend document root | `frontend/public` |
| `DCMS_MIGRATIONS_DIR` | Migration directory | `database/migrations` |
| `DCMS_SESSION_TTL_HOURS` | Session lifetime | `12` |
| `DCMS_DATABASE_POOL_SIZE` | Connection pool | `8` |
| `DCMS_PUBLIC_ORG_SLUG` | Organisation for public endpoints | single org |

A local `.env` is read only outside production. Production must supply the same
variables through systemd `EnvironmentFile`, Compose, or a secret manager.
Values are literal: no quotes, no shell expansion, no spaces around `=`.

Store `DCMS_MFA_KEY` in a secret manager. Rotating it makes existing MFA
enrolments undecryptable; plan re-enrolment before rotation.

In production, `DCMS_ENV=production` requires `DCMS_COOKIE_SECURE=true`; the
server refuses to start otherwise. Terminate TLS at a trusted proxy and set
`DCMS_TRUST_PROXY=true` only when that proxy overwrites `X-Forwarded-For`.

## Database

Create a database and a least-privilege runtime role. Run migrations with the
server binary (the migration runner records versions transactionally):

```bash
DCMS_DATABASE_URL='postgresql://dcms:MIGRATOR_PASSWORD@db:5432/dcms' \
  ./build/dev/dcms-server --migrate
```

or, with the local `.env`:

```bash
make migrate
```

Then start the server with a runtime role that does not own the tables and has
only `SELECT`, `INSERT`, `UPDATE`, `DELETE` on application tables plus sequence
usage. Do not run the application as a PostgreSQL superuser or as the table
owner in production. Migration 007 enables append-only triggers in `ALWAYS`
mode and migration 009 blocks `TRUNCATE` and direct balance writes, but
ownership privileges remain outside the application threat model.

A minimal separation, run as the migration/owner role:

```sql
CREATE ROLE dcms_runtime LOGIN PASSWORD '...';
GRANT CONNECT ON DATABASE dcms TO dcms_runtime;
GRANT USAGE ON SCHEMA public TO dcms_runtime;
GRANT SELECT, INSERT, UPDATE, DELETE ON ALL TABLES IN SCHEMA public TO dcms_runtime;
GRANT USAGE, SELECT ON ALL SEQUENCES IN SCHEMA public TO dcms_runtime;

-- History must be append-only for the runtime role as well.
REVOKE UPDATE, DELETE ON audit_events, audit_snapshots, ledger_entries,
  ledger_transactions, trades, governance_votes, reward_grants,
  asset_valuations, index_snapshots, disclosures FROM dcms_runtime;
```

Use this role for `DCMS_DATABASE_URL` when running the server, and the owner
role only for `--migrate`. With the runtime role unable to `UPDATE` or `DELETE`
history, the triggers and the grants defend the same invariant independently.

The Docker Compose file is a convenience topology. Its app service defaults to
`DCMS_ENV=production` and `DCMS_COOKIE_SECURE=true`; values in `.env` still win.
It maps `DCMS_HOST_PORT` and `DCMS_DB_HOST_PORT`. For production, expose the app
only through the TLS proxy. The Docker image and Compose networking are
reviewed configuration, not a tested production release in this tree.

## Frontend

```bash
make assets
```

The server serves `frontend/public` by default; set `DCMS_STATIC_DIR` for an
installed layout. The bundle is minified ES5 with an IIFE format and no
framework. Serve it through the same origin as the API; there is no wildcard
CORS.

## TLS and headers

The reverse proxy should:

- redirect HTTP to HTTPS;
- use TLS 1.2 or newer;
- set HSTS, `X-Content-Type-Options`, `X-Frame-Options`, Referrer-Policy, and a
  restrictive Permissions-Policy;
- apply request-size, timeout, and rate limits;
- forward the original client IP only if `DCMS_TRUST_PROXY=true`.

The application itself emits CSP, frame, nosniff, referrer, permissions, and
HSTS (when secure cookies are enabled) headers on API and static responses.

## Backups and recovery

Use `scripts/db-backup.sh` or `scripts/db-backup.ps1` to produce custom-format
PostgreSQL dumps. Store encrypted copies off the database host. Test restoration
into a scratch database before relying on a backup. A dated restore drill is
recorded in [TEST_RESULTS.md](../TEST_RESULTS.md).

## Health and operations

- Liveness/readiness: `GET /api/v1/health` (includes a database probe).
- Logs: structured application logs; failed authentication and authorization
  events are logged without passwords or tokens.
- Audit verification: DMC/evaluator/auditor role, `GET /api/v1/audit/verify`.
- Metrics: no bundled metrics endpoint; collect proxy/database metrics and
  application logs. Add a reviewed monitoring endpoint before scale-up.

## First-run checklist

1. Set production environment variables and a real MFA key.
2. Run migrations as the migration role.
3. Create the first administrator and at least two
   `DMC_MEMBER,EVALUATOR` council seats. Do not seed production. Use
   `pnpm run db:tui` or:
   `dcms-server --add-admin admin "Club Administrator"` and
   `dcms-server --bootstrap-member evaluator1 "Evaluator One" DMC_MEMBER,EVALUATOR`.
   The password comes from `DCMS_ADMIN_PASSWORD`; see
   [First Run](FIRST_RUN.md).
4. Sign in, change every bootstrap password, and enrol MFA.
5. Record a genesis decision through governance. Treasury and control wallets
   are created by the bootstrap; supply starts at zero.
6. Configure `DCMS_PUBLIC_ORG_SLUG` if more than one organisation exists.
7. Put TLS in front of the app and verify Secure cookies/HSTS.
8. Run `make doctor`, the API smoke suite, the browser suite, and a backup
   restore.
9. Obtain independent security, privacy, legal, and tax review before real
   participants or assets.

