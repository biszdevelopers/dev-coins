# Deployment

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
    +-- static frontend/public         +-- project-local or managed database
```

DCMS is a modular monolith. PostgreSQL is the authoritative ledger, order book,
governance record, and audit store. There is no Redis, Kafka, or external
matching engine.

## Build

Prerequisites: C++17 compiler, CMake 3.24+, Ninja, PostgreSQL client/server
libraries, libsodium, OpenSSL, Node.js 24, pnpm 12.

```bash
./dcms setup
./dcms configure
./dcms build
./dcms test
```

Windows equivalents are in `dcms.ps1`. The build produces
`.build/dev/dcms-server` (or `.exe`), `dcms-sim`, `dcms-tests`, and
`dcms-domain-tests`. The frontend build produces
`frontend/public/assets/{app,login}.js` and `frontend/public/css/app.css`.

## Configuration

Runtime configuration comes from environment variables. A local `.env` is
loaded only outside production; production must supply environment variables
through the process manager or container secret mechanism.

| Variable | Purpose | Default |
|---|---|---|
| `DCMS_DATABASE_URL` | PostgreSQL connection URI | required |
| `DCMS_LISTEN_ADDRESS` | Bind address | `127.0.0.1` |
| `DCMS_LISTEN_PORT` | HTTP listener port | `8080` |
| `DCMS_ENV` | `development`, `test`, or `production` | `development` |
| `DCMS_COOKIE_SECURE` | Add `Secure` to cookies and HSTS | `false` |
| `DCMS_TRUST_PROXY` | Trust `X-Forwarded-For` from a controlled proxy | `false` |
| `DCMS_MFA_KEY` | 32-byte TOTP secret-encryption key, 64 hex characters | required |
| `DCMS_SESSION_TTL_HOURS` | Session lifetime | `12` |
| `DCMS_DATABASE_POOL_SIZE` | ORM connection pool | `8` |
| `DCMS_HTTP_THREADS` | Drogon worker threads | hardware-based |
| `DCMS_PUBLIC_ORG_SLUG` | Organisation for unauthenticated stats/index | single org |
| `DCMS_RUN_MIGRATIONS` | Container entrypoint migration switch | `1` |
| `DCMS_HOST_PORT` | Compose host port for the app | `8080` |
| `DCMS_DB_HOST_PORT` | Compose host port for PostgreSQL | `55433` |

Store `DCMS_MFA_KEY` in a secret manager. Rotating it makes existing MFA
enrollments undecryptable; plan re-enrollment before rotation.

In production, `DCMS_ENV=production` requires `DCMS_COOKIE_SECURE=true`; the
server refuses to start otherwise. Terminate TLS at a trusted proxy and set
`DCMS_TRUST_PROXY=true` only when that proxy overwrites `X-Forwarded-For`.

## Database

Create a database and a least-privilege runtime role. Run migrations with the
server binary (the migration runner records versions transactionally):

```bash
DCMS_DATABASE_URL='postgresql://dcms:MIGRATOR_PASSWORD@db:5432/dcms' \
  ./.build/dev/dcms-server --migrate
```

Then start the server with a runtime role that has only `SELECT`, `INSERT`,
`UPDATE`, `DELETE` on application tables and sequence usage. Do not run the
application as a PostgreSQL superuser in production. Migration 007 enables
append-only triggers in `ALWAYS` mode and blocks `TRUNCATE` for the main
financial/audit tables, but database-owner privileges remain outside the
application threat model.

The Docker Compose file is a convenience development topology. It maps
`DCMS_HOST_PORT` and `DCMS_DB_HOST_PORT`, and defaults to development cookies.
For production, set `DCMS_ENV=production`, `DCMS_COOKIE_SECURE=true`, and expose
the app only through the TLS proxy. The Docker image and Compose networking are
reviewed configuration, not a tested production release in this tree.

## Frontend

```bash
pnpm install --frozen-lockfile
pnpm build
```

The server serves `frontend/public`. The bundle is minified ES5 with an IIFE
format and no framework. Serve it through the same origin as the API; there is
no wildcard CORS.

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
3. Create the initial organisation and DMC seats with a controlled bootstrap
   (seed data is development-only and refuses production).
4. Create the treasury/control wallets and record a genesis decision.
5. Configure `DCMS_PUBLIC_ORG_SLUG` if more than one organisation exists.
6. Put TLS in front of the app and verify Secure cookies/HSTS.
7. Run `doctor`, the API smoke suite, the browser suite, and a backup restore.
8. Obtain independent security, privacy, legal, and tax review before real
   participants or assets.
