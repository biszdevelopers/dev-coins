# DCMS operations

This directory and the repository root scripts provide the developer and
self-hosting operations layer. Nothing here was validated against a deployed
environment. The Docker image was not built on the development machine that
produced these files (Docker was unavailable), so treat the Docker path as
reviewed configuration, not a tested release. The native Linux `tar.gz` and
Windows `zip` GitHub Release artifacts are the supported server deployment path
for PostgreSQL 18 or SQLite 3; see
[docs/DEPLOYMENT.md](../docs/DEPLOYMENT.md).

Validation status: the PowerShell entry point and `doctor` were exercised on
Windows with PostgreSQL 18; `bash -n` passed for `dcms` and all shell helpers;
the backup wrappers produced and verified a custom-format dump; YAML files were
parsed locally. Not validated: Docker build, `docker compose config`, image startup, Compose
networking, container health check, container migration path, and restore into
a live database.

## Local development

### Windows 11

Prerequisites detected by `doctor`, not installed automatically:

- MSYS2 UCRT64 GCC, CMake and Ninja at `C:\msys64\ucrt64\bin`
- PostgreSQL 18 client/server libraries
- Node.js 20+ and pnpm

```bash
make doctor
make setup
make
make test
```

`make setup` creates `.env` if missing, generates the database password and MFA
key, and installs frontend dependencies. It does not create a database. Use
`make db-init` for project-local PostgreSQL on 55432, or `make db-up` for the
Compose PostgreSQL service on 55433 (update the port in `DCMS_DATABASE_URL` in
`.env` to 55433 for host commands), then run `make migrate`. It only changes
project-local paths; it does not change machine-wide settings.

### Linux and macOS

The same commands work. Make and CMake discover system libraries; pass
`-DCMAKE_PREFIX_PATH=...` when they are installed elsewhere.

### Commands

| Command | Purpose |
| --- | --- |
| `make setup` | `.env` with generated secrets and frontend dependencies |
| `make doctor` | Toolchain, PostgreSQL, Node, pnpm, Docker, and config report |
| `make` / `make build` | C++ binaries plus ES5 assets |
| `make compile` | C++ only |
| `make assets` | Frontend only |
| `make test` | CTest |
| `make run` | Build and start the server |
| `make bootstrap` | Setup, Compose database, migrate, seed, build |
| `make db-up` / `db-down` / `db-logs` | Compose PostgreSQL lifecycle |
| `make migrate` / `make seed` | Apply migrations or development seed |
| `make e2e` | Playwright browser suite |
| `make format` / `make lint` | Formatting and lint |
| `make package` | Release install under `dist/` and a tarball |
| `make docs` | Build the VitePress site |

Database commands read `.env` through the server. `.env.example` points
`DCMS_DATABASE_URL` at the project-local cluster on `127.0.0.1:55432`; the
Compose database listens on `127.0.0.1:55433` with the generated password.
Credentials are gitignored. To use the Compose database from host commands,
change the port in `DCMS_DATABASE_URL` to `55433` (the `DCMS_DB_HOST_PORT`
default). `make migrate` uses the server migration runner, which records
versions transactionally.

## Self-hosting with Docker Compose

This path was not executed here. Verify each step before using it for real data.
Two compose files are provided: `docker-compose.yml` starts PostgreSQL 18 plus
the application, and `docker-compose.sqlite.yml` starts only the application
with a persistent SQLite volume.

1. Copy `.env.example` to `.env`.
2. Set `DCMS_DB_PASSWORD` to a new random value and `DCMS_MFA_KEY` to 64 random
   hexadecimal characters. Use a URL-safe password (hex is simplest) because
   Compose interpolates it into `DCMS_DATABASE_URL`. Do not reuse a development
   key. Leave `DCMS_MIGRATIONS_DIR` unset in `.env`; the container's default
   resolves to `/app/database/migrations-postgres` or
   `/app/database/migrations-sqlite` from the selected engine.
3. Build and start with PostgreSQL (default):

```bash
docker compose config
docker compose build
docker compose up -d
docker compose ps
curl -fsS http://127.0.0.1:8080/api/v1/health
```

For SQLite instead:

```bash
docker compose -f docker-compose.sqlite.yml config
docker compose -f docker-compose.sqlite.yml build
docker compose -f docker-compose.sqlite.yml up -d
curl -fsS http://127.0.0.1:8080/api/v1/health
```

The PostgreSQL compose file starts PostgreSQL 18 with a persistent
`dcms-pgdata` volume mounted at `/var/lib/postgresql` (where the PostgreSQL 18
image stores `/var/lib/postgresql/18/docker`), waiting for its health check
before the app starts. The app runs as UID 10001, not root. It receives
`DCMS_DATABASE_URL` pointing at the `db` service, clears `DCMS_DATABASE_PATH`,
and runs migrations only when `DCMS_RUN_MIGRATIONS` is enabled (default in
compose). The SQLite compose file sets `DCMS_DATABASE_PATH` to
`/var/lib/dcms/dcms.db` on the `dcms-sqlite` volume, clears
`DCMS_DATABASE_URL`, and uses the same entrypoint to run the SQLite migrations
before starting the server. Both compose files set
`DCMS_EVIDENCE_ROOT=/var/lib/dcms/runtime-data` on a persistent volume
(`dcms-data` for PostgreSQL, `dcms-sqlite` for SQLite).

Compose ignores the development `DCMS_ENV`, `DCMS_COOKIE_SECURE`, and
`DCMS_TRUST_PROXY` values in `.env` and defaults to `production`, secure
cookies, and a trusted proxy. Set `DCMS_COMPOSE_ENV`, `DCMS_COMPOSE_COOKIE_SECURE`,
or `DCMS_COMPOSE_TRUST_PROXY` explicitly to opt out.

After `docker compose up -d`, the database is migrated but has no accounts.
Bootstrap the first administrator and at least two council seats inside the app
container (the password must be at least 12 characters; `--seed-dev` is refused
in production):

```bash
read -rsp 'Bootstrap password: ' DCMS_ADMIN_PASSWORD; echo
docker compose exec -e DCMS_ADMIN_PASSWORD="$DCMS_ADMIN_PASSWORD" app \
  dcms-server --add-admin admin "Club Administrator"
docker compose exec -e DCMS_ADMIN_PASSWORD="$DCMS_ADMIN_PASSWORD" app \
  dcms-server --bootstrap-member evaluator1 "Evaluator One" DMC_MEMBER,EVALUATOR
docker compose exec -e DCMS_ADMIN_PASSWORD="$DCMS_ADMIN_PASSWORD" app \
  dcms-server --bootstrap-member evaluator2 "Evaluator Two" DMC_MEMBER,EVALUATOR
unset DCMS_ADMIN_PASSWORD
```

For the SQLite compose file, add `-f docker-compose.sqlite.yml` to each
`docker compose` command.

The published database port is `127.0.0.1:55433` to avoid colliding with the
local development cluster on 55432. The app is published on port 8080. Put TLS
and authentication for external traffic in front of the app; the server itself
does not terminate TLS here.

The image is multi-stage: Node 24 builds the frontend, Ubuntu 24.04 with GCC
builds `dcms-server` with PostgreSQL and SQLite support, and the runtime image
contains only the binary, both migration directories, static frontend files,
and the `sqlite3` and `psql` CLIs used by the documented operations. The health
check probes `GET /api/v1/health`; if that route changes, update the Dockerfile
health check.

The runtime image installs Ubuntu 24.04's `postgresql-client` (version 16) for
`psql`, which the entrypoint uses for readiness checks. Its `pg_dump` and
`pg_restore` are version 16 and refuse a PostgreSQL 18 server: do not use them
for PostgreSQL backups. Use the PostgreSQL 18 tools in the `db` container (as
shown below) or install `postgresql-client-18` on the host.

### C++ dependency preference

`CMakeLists.txt` uses `find_package(Drogon)`, then FetchContent for Drogon
v1.9.9 when it is not installed. The `vcpkg.json` manifest is provided for users
who prefer vcpkg (`drogon[postgresql]`, `libsodium`, `gtest`). No vcpkg baseline
is pinned; run `vcpkg x-update-baseline` if reproducible vcpkg builds are
required. The current CMake build does not consume the manifest automatically.

## Backup and restore

The wrappers call `pg_dump`/`pg_restore` in custom format. They fail if the
tools, connection settings, or output file are missing. Passwords and connection
strings are not echoed.

```bash
# Linux/macOS, uses .env
scripts/db-backup.sh backups
scripts/db-restore.sh backups/dcms-<timestamp>.dump --yes

# Windows
powershell -File scripts/db-backup.ps1 backups
powershell -File scripts/db-restore.ps1 backups\dcms-<timestamp>.dump -Force
```

Restore is destructive and requires explicit confirmation. `--clean --if-exists`
drops existing objects in the target database. Stop the app during a restore,
and verify a backup by restoring it into a scratch database before relying on
it.

For the Compose database, the backup can also be produced through the container
(the `db` image carries PostgreSQL 18 tools; the app image's `pg_dump` is
version 16):

```bash
docker compose exec -T db sh -c \
  'PGPASSWORD="$POSTGRES_PASSWORD" pg_dump -U "$POSTGRES_USER" -d "$POSTGRES_DB" -Fc' > dcms.dump
```

For SQLite backups, use a consistent online copy. On a host service install:

```bash
sudo -u dcms sqlite3 /var/lib/dcms/dcms.db \
  "VACUUM INTO '/var/backups/dcms/dcms-$(date -u +%Y%m%dT%H%M%SZ).db'"
```

In the SQLite Compose container, run `sqlite3` through the app container against
`/var/lib/dcms/dcms.db`; the output lands on the mounted `dcms-backups` volume:

```bash
docker compose -f docker-compose.sqlite.yml exec -T app \
  sqlite3 /var/lib/dcms/dcms.db "VACUUM INTO '/backups/dcms-$(date +%F).db'"
```

Verify copies with
`sqlite3 <copy> "PRAGMA integrity_check; PRAGMA foreign_key_check;"` (on the
host, or inside the app container at `/backups/<copy>`).

Backups are not encrypted by these scripts. Encrypt them at rest or use an
encrypted volume. See `scripts/secret-scan.sh` and `scripts/generate-sbom.sh`
for the security and inventory helpers.

## Security notes

- `.env` is gitignored. Never put production secrets in `.env.example`, tests,
  CI files, or committed configuration.
- Rotating `DCMS_MFA_KEY` is not transparent: existing MFA secrets were
  encrypted with the old key and will no longer decrypt. Plan a re-enrolment
  path or keep the old key available during a controlled rotation.
- The local PostgreSQL cluster is for development only. Do not expose port
  55432 beyond loopback or reuse its generated credentials in production.
- The Docker database password is passed through environment variables. Docker
  secrets or an external secret manager are preferable for shared deployments.
- Set `DCMS_COOKIE_SECURE=true` when the app is served over HTTPS. The example
  file defaults to `false` for local HTTP development.
- The container runs as a non-root user, but it still needs DDL privileges for
  migrations. Do not grant it more database privileges than the application
  needs.
- The secret scan is pattern-based and is not a substitute for a full secret
  manager or history scan.

## Limitations

- No production deployment was performed from this repository.
- The Docker image and compose stack were not built or run on the development
  machine; only their syntax and configuration were reviewed.
- The container health check uses `GET /api/v1/health`.
- `make migrate` expects `schema_migrations` to have a `version` column and
  refuses to guess if the column is absent.
- Migrations run as the role in `DCMS_DATABASE_URL`; grant only the privileges
  that role needs.
- Frontend and server start commands depend on scripts that other parts of the
  project own; missing scripts are reported instead of fabricated.
- CI pins action major versions and uses no secrets. Jobs that need a database
  create a throwaway PostgreSQL service with a disposable password.
