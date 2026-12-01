# DCMS operations

This directory and the repository root scripts provide the developer and
self-hosting operations layer. Nothing here was validated against a deployed
environment. The Docker image was not built on the development machine that
produced these files (Docker was unavailable), so treat the Docker path as
reviewed configuration, not a tested release.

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
- PostgreSQL 18 at `C:\Program Files\PostgreSQL\18` (or `DCMS_PG_BIN`)
- Node.js 24 and pnpm

```powershell
.\dcms.ps1 doctor
.\dcms.ps1 setup
.\dcms.ps1 build
.\dcms.ps1 test
```

`setup` creates `.env` if missing, initializes a project-local PostgreSQL
cluster under `.local/pgdata` on port 55432, applies migrations, configures the
`dev` CMake preset, and installs frontend dependencies with pnpm. It only
changes project-local paths; it does not change machine-wide settings.

### Linux and macOS

```bash
./dcms doctor
./dcms setup
./dcms build
./dcms test
```

The bash entry point uses `initdb`, `pg_ctl` and `psql` when available. When
they are not available it uses an external `DCMS_DATABASE_URL` instead of
creating a local cluster.

### Commands

| Command | Purpose |
| --- | --- |
| `setup` | Environment plus local database plus CMake configure plus frontend install |
| `doctor` | Toolchain, Drogon, PostgreSQL, Node/TypeScript/Rollup, DB and config checks |
| `configure` | `cmake --preset dev` (add `-Release` / `--release` for release) |
| `build` | Build the selected preset |
| `test` | CTest for the selected preset |
| `test:security` | Tests plus the secret scan; sanitizers are in CI |
| `test:browser` | Runs the `test:browser` or `test:e2e` package script |
| `format` | clang-format plus the frontend format script when present |
| `lint` | C++ format check, frontend lint, `bash -n` for shell entry points |
| `dev` | Local database, `dcms-server`, and frontend dev script |
| `package` | Release build staged under `.local/package` |
| `db:init` | Create/start `.local/pgdata` and ensure the `dcms` database |
| `db:migrate` | Apply `database/migrations/*.sql` in lexical order |
| `db:seed` | Run `dcms-server --seed-dev` from the built binary |
| `db:reset` | Drop and recreate the local database; requires `-Force`/`--force` |

The local cluster is development infrastructure. It listens on 127.0.0.1:55432
with SCRAM authentication. Credentials are generated and written to `.env`,
which is gitignored. `db:migrate` checks `schema_migrations.version` before each
file and never records versions on the SQL files' behalf.

## Self-hosting with Docker Compose

This path was not executed here. Verify each step before using it for real data.

1. Copy `.env.example` to `.env`.
2. Set `DCMS_DB_PASSWORD` to a new random value and `DCMS_MFA_KEY` to 64 random
   hexadecimal characters. Use a URL-safe password (hex is simplest) because
   Compose interpolates it into `DCMS_DATABASE_URL`. Do not reuse a development
   key.
3. Build and start:

```bash
docker compose config
docker compose build
docker compose up -d
docker compose ps
curl -fsS http://127.0.0.1:8080/api/v1/health
```

The compose file starts PostgreSQL 18 with a persistent `dcms-pgdata` volume,
waiting for its health check before the app starts. The app runs as UID 10001,
not root. It receives `DCMS_DATABASE_URL` pointing at the `db` service and runs
migrations only when `DCMS_RUN_MIGRATIONS` is enabled (default in compose).

The published database port is `127.0.0.1:55433` to avoid colliding with the
local development cluster on 55432. The app is published on port 8080. Put TLS
and authentication for external traffic in front of the app; the server itself
does not terminate TLS here.

The image is multi-stage: Node 24 builds the frontend, Ubuntu 24.04 with GCC
builds `dcms-server`, and the runtime image contains only the binary, migrations
and static frontend files. The health check probes `GET /api/v1/health`; if that
route changes, update the Dockerfile health check.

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

For the Compose database, the backup can also be produced through the container:

```bash
docker compose exec -T db sh -c \
  'PGPASSWORD="$POSTGRES_PASSWORD" pg_dump -U "$POSTGRES_USER" -d "$POSTGRES_DB" -Fc' > dcms.dump
```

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

- No deployment was performed or verified from this repository.
- The Docker image and compose stack were not built or run on the development
  machine; only their syntax and configuration were reviewed.
- `GET /health` is assumed by the container health check.
- `db:migrate` expects `schema_migrations` to have a `version` column and refuses
  to guess if the column is absent.
- Local migrations are applied as the cluster superuser created by `initdb`.
- Frontend and server start commands depend on scripts that other parts of the
  project own; missing scripts are reported instead of fabricated.
- CI pins action major versions and uses no secrets. Jobs that need a database
  create a throwaway PostgreSQL service with a disposable password.
