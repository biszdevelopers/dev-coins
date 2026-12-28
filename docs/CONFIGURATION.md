# Configuration

DCMS is configured through environment variables. The server has no separate
configuration file format: a local `.env` is a convenience for development, and
production passes the same variables through the process manager.

## How values are loaded

1. Process environment variables are read first and always win.
2. In `development` and `test`, the server reads `.env` from the current working
   directory when a variable is not already set.
3. In `production`, `.env` is ignored entirely. Use systemd `EnvironmentFile`,
   Docker `env_file`, or your platform's secret mechanism.
4. Values are literal. Do not quote them, do not use shell expansion, and do not
   put spaces around `=`. A `#` is part of the value, not a comment.

```dotenv
DCMS_ENV=development
DCMS_LISTEN_PORT=8080
DCMS_DATABASE_URL=postgresql://dcms:secret@127.0.0.1:55432/dcms
DCMS_MFA_KEY=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef
```

`make setup` copies `.env.example` to `.env` and generates the database password
and MFA key. It never overwrites an existing `.env`.

## Required values

| Variable | Meaning |
|---|---|
| `DCMS_DATABASE_URL` | PostgreSQL URI, for example `postgresql://dcms:secret@127.0.0.1:55432/dcms` (project-local cluster). Percent-encode reserved characters in the password. |
| `DCMS_DATABASE_PATH` | SQLite database file, for example `/var/lib/dcms/dcms.db`. When set it takes precedence over `DCMS_DATABASE_URL`. |
| `DCMS_SQLITE_SYNCHRONOUS` | `FULL` (default) or `NORMAL`. `NORMAL` can lose recent commits on power loss; use it only when that trade is acceptable. |
| `DCMS_MFA_KEY` | Exactly 64 hexadecimal characters (32 bytes). Encrypts TOTP secrets. Rotating it invalidates existing enrollments. |
| `DCMS_AUDIT_SIGNING_KEY` | Optional, exactly 64 hexadecimal characters (32 bytes). Ed25519 seed for audit snapshot signatures. Defaults to a key derived from `DCMS_MFA_KEY`. |

Generate the key with `openssl rand -hex 32`, `python -c "import secrets; print(secrets.token_hex(32))"`, or `make setup`.

## SQLite deployments

Set `DCMS_DATABASE_PATH` to a writable file and leave `DCMS_DATABASE_URL` empty. The server opens the file in WAL mode with `synchronous=FULL`, `foreign_keys=ON`, and a 5-second busy timeout. One writer is serialized; readers run concurrently. This is the recommended single-node profile, including a club server or a classroom machine.

- Migrations live in `database/migrations-sqlite` and are applied by `dcms-server --migrate`. A release archive installs the same files under `share/dcms/migrations-sqlite`; set `DCMS_MIGRATIONS_DIR` to that directory.
- `DCMS_SQLITE_SYNCHRONOUS=FULL` (default) fsyncs every commit. `NORMAL` removes the per-commit fsync; it cannot corrupt the database, but a power loss can lose the last transactions. Use `NORMAL` when that trade is acceptable.
- Back up with `sqlite3 <file> "VACUUM INTO '<backup>'";` while the server is running.
- Keep the database on a local disk. WAL over NFS or SMB is not supported.
- To move an existing PostgreSQL deployment, use the export/import path documented in `DEPLOYMENT.md`.

Both database engines are compiled into the same binary. PostgreSQL is the right choice for multiple application processes or a database on a separate host; SQLite is the simpler single-node profile. A release installation sets the engine directory explicitly:

```dotenv
# PostgreSQL release install
DCMS_DATABASE_URL=postgresql://dcms:secret@127.0.0.1:5432/dcms
DCMS_MIGRATIONS_DIR=/opt/dcms/current/share/dcms/migrations-postgres

# SQLite release install
DCMS_DATABASE_PATH=/var/lib/dcms/dcms.db
DCMS_MIGRATIONS_DIR=/opt/dcms/current/share/dcms/migrations-sqlite
```

On Windows, replace the prefix with the extracted archive path, for example
`C:\dcms-windows-x86_64\share\dcms\migrations-postgres` or
`C:\dcms-windows-x86_64\share\dcms\migrations-sqlite`.

## Runtime

| Variable | Default | Notes |
|---|---|---|
| `DCMS_ENV` | `development` | `development`, `test`, or `production`. Production requires secure cookies. |
| `DCMS_LISTEN_ADDRESS` | `127.0.0.1` | Use `0.0.0.0` only inside a container or behind a proxy. |
| `DCMS_LISTEN_PORT` | `8080` | Any free port; the host mapping is separate. |
| `DCMS_COOKIE_SECURE` | `false` | Must be `true` in production. Adds `Secure` to cookies and HSTS. |
| `DCMS_TRUST_PROXY` | `false` | Enable only when a controlled proxy overwrites `X-Forwarded-For`. |
| `DCMS_SESSION_TTL_HOURS` | `12` | Integer from 1 to 720. |
| `DCMS_DATABASE_POOL_SIZE` | `8` | Integer from 1 to 64. Each request uses one connection while it runs. |
| `DCMS_DISABLE_RATE_LIMIT` | `0` | Set to `1` to disable the per-IP API budget for load tests. Ignored in production. |
| `DCMS_HTTP_THREADS` | `0` | `0` lets Drogon choose from the CPU count. |

## Paths

| Variable | Default | Notes |
|---|---|---|
| `DCMS_MIGRATIONS_DIR` | per engine | `database/migrations-postgres` or `database/migrations-sqlite` by default, relative to the working directory. A Linux release uses `/opt/dcms/current/share/dcms/migrations-postgres` or `migrations-sqlite`; a Windows zip uses `<prefix>\share\dcms\migrations-postgres` or `migrations-sqlite`. Set it explicitly for release installs. |
| `DCMS_STATIC_DIR` | `frontend/public` | Frontend document root. A release install uses `/opt/dcms/current/share/dcms/frontend`. Bundled public guide pages live under `guide/` and reference docs under `docs/`; production startup fails if they are missing. |
| `DCMS_ADMIN_GUIDE_DIR` | `<DCMS_STATIC_DIR>/../guide-admin` | Staff-only admin guide and demo media served at `/guide/admin/` after authentication and role checks. A release install uses `/opt/dcms/current/share/dcms/guide-admin`. Production startup fails if the directory or manifest is missing. |
| `DCMS_CONTENT_DIR` | `content` | Build Lab and Atlas content. A release install uses `/opt/dcms/current/share/dcms/content`. |
| `DCMS_EVIDENCE_ROOT` | `runtime-data` | Evidence object store, quarantine, and temporary chunks. Must be writable and outside the static directory. A service install uses `/var/lib/dcms/runtime-data`. |
| `DCMS_EVIDENCE_MAX_BYTES` | `20971520` | Per-file upload limit, capped at 100 MB. Chunk bodies stay under the 1 MB request limit. |

Relative paths are resolved from the working directory the server starts in.
Use absolute paths for services and containers.

## Public endpoints

| Variable | Default | Notes |
|---|---|---|
| `DCMS_PUBLIC_ORG_SLUG` | first organization | Organization used by unauthenticated stats, index, and disclosure routes. Set it when more than one organization exists. It also selects the organization for the CLI and TUI when several exist. |
| `DCMS_ORGANIZATION_NAME` | the slug | Optional human-readable name used only when the first administrator bootstrap creates the organization. In a development `.env`, a name with spaces can break `make db-init`, so export it in the shell. The systemd `EnvironmentFile` in a release install accepts spaces in the value. |

## Local PostgreSQL with no Docker

`make db-init` creates a project-local PostgreSQL cluster in `.local/pgdata`,
starts it on `DCMS_DB_HOST:DCMS_DB_PORT` (default `127.0.0.1:55432`), creates
the role and database from `.env`, and prints the connection URI. It needs the
PostgreSQL server binaries, not only the client.

```bash
make db-init      # create, start, and create the database
make db-status    # check the port
make db-stop      # stop the cluster
make db-start     # start it again
make db-reset FORCE=1   # drop and recreate the database (destructive)
```

The cluster uses SCRAM authentication and the password from
`DCMS_DB_PASSWORD`. The data directory and log are gitignored. To use an
existing PostgreSQL server instead, skip `make db-init`, set
`DCMS_DATABASE_URL`, and run `make migrate`.

`DCMS_PG_BIN` can point at the PostgreSQL `bin` directory when `initdb` is not
on `PATH`:

```dotenv
DCMS_PG_BIN=C:/Program Files/PostgreSQL/18/bin
```

### Install PostgreSQL by platform

**Windows.** Install PostgreSQL 18 with the EDB installer or:

```powershell
winget install PostgreSQL.PostgreSQL.18
```

Add `C:\Program Files\PostgreSQL\18\bin` to `PATH`, or set `DCMS_PG_BIN` in
`.env`. Run `make` from the MSYS2 UCRT64 shell. `make db-init` creates its own
cluster; the Windows service is not required.

**macOS.** With Homebrew:

```bash
brew install postgresql@18
brew services start postgresql@18
```

Either use the service and point `DCMS_DATABASE_URL` at it, or run
`make db-init` for an isolated cluster. If `pg_config` points at a different
PostgreSQL, set `DCMS_PG_BIN="$(brew --prefix postgresql@18)/bin"`.

**Ubuntu / Debian.** The supported production target is PostgreSQL 18. On
Ubuntu 24.04, install PostgreSQL 18 from the official PostgreSQL repository;
the repository setup is in [Server deployment](DEPLOYMENT.md).

```bash
# After adding the PGDG repository and running apt-get update:
sudo apt-get install -y postgresql-18 postgresql-client-18
sudo systemctl enable --now postgresql
```

Create the role and database with `sudo -u postgres psql`, or run
`make db-init` to create an isolated cluster on port 55432. `libpq-dev` is
needed only on a build host, not on the release server. The release server needs
`postgresql-client-18` for `psql`, `pg_dump`, and `pg_restore`, plus the runtime
packages listed in the artifact's `RUNTIME-DEPENDENCIES.txt`.

**Fedora / RHEL.**

```bash
sudo dnf install -y postgresql-server postgresql-devel
sudo postgresql-setup --initdb
sudo systemctl enable --now postgresql
```

**Arch Linux.**

```bash
sudo pacman -S postgresql
sudo -u postgres initdb -D /var/lib/postgres/data
sudo systemctl enable --now postgresql
```

### Create the role and database manually

When using a system PostgreSQL service:

```bash
sudo -u postgres psql <<'SQL'
CREATE ROLE dcms LOGIN PASSWORD 'choose-a-password';
CREATE DATABASE dcms OWNER dcms;
SQL
```

Then set:

```dotenv
DCMS_DATABASE_URL=postgresql://dcms:choose-a-password@127.0.0.1:5432/dcms
```

Port 5432 is the usual service port; `make db-init` uses 55432 to avoid
conflicts with an installed service, and Compose publishes 55433.

## Docker Compose

Docker Compose is a local development and single-host convenience. Both engine
compose files are provided: `docker-compose.yml` uses PostgreSQL and
`docker-compose.sqlite.yml` uses SQLite. The supported production install is the
GitHub Release artifact with systemd on Linux or a service wrapper on Windows;
see [Server deployment](DEPLOYMENT.md).

These variables are consumed by `docker-compose.yml`, not by the server process
inside the container. Compose builds `DCMS_DATABASE_URL` for the app service.

| Variable | Default | Notes |
|---|---|---|
| `DCMS_DB_USER` | `dcms` | PostgreSQL role created on first start. |
| `DCMS_DB_PASSWORD` | required | PostgreSQL password. `make setup` generates it. |
| `DCMS_DB_NAME` | `dcms` | Database created on first start. |
| `DCMS_DB_HOST` | `127.0.0.1` | Local cluster and direct client host. |
| `DCMS_DB_PORT` | `55432` | Local cluster port; must match `DCMS_DATABASE_URL`. |
| `DCMS_DB_HOST_PORT` | `55433` | Host port mapped to container port 5432. |
| `DCMS_HOST_PORT` | `8080` | Host port mapped to the container listener. |
| `DCMS_DB_BIND_ADDRESS` | `127.0.0.1` | Host bind address for PostgreSQL. |
| `DCMS_APP_BIND_ADDRESS` | `127.0.0.1` | Host bind address for the app. |
| `DCMS_RUN_MIGRATIONS` | `1` | Container entrypoint applies migrations before start. |
| `DCMS_BACKUP_DIR` | `backups` | Backup output directory; the container uses `/backups`. |
| `DCMS_COMPOSE_ENV` | `production` | Compose-only override for `DCMS_ENV`; development values in `.env` do not leak in. |
| `DCMS_COMPOSE_COOKIE_SECURE` | `true` | Compose-only override for `DCMS_COOKIE_SECURE`. |
| `DCMS_COMPOSE_TRUST_PROXY` | `true` | Compose-only override for `DCMS_TRUST_PROXY`. |

Changing `DCMS_DB_PASSWORD` after the volume exists does not change the password
inside PostgreSQL. Recreate the development volume deliberately with
`docker compose down -v` (this deletes its data), or run `ALTER ROLE`.

`docker compose` defaults to `DCMS_ENV=production`, `DCMS_COOKIE_SECURE=true`,
and `DCMS_TRUST_PROXY=true` regardless of the local `.env` values. To opt out
explicitly, set `DCMS_COMPOSE_ENV`, `DCMS_COMPOSE_COOKIE_SECURE`, or
`DCMS_COMPOSE_TRUST_PROXY` (for example `DCMS_COMPOSE_ENV=development` and
`DCMS_COMPOSE_COOKIE_SECURE=false` for a LAN address over plain HTTP). Browsers
treat `http://localhost` as a secure context, so a local compose stack still
works with the defaults. Terminate TLS at a proxy in front of the app.

Both compose files set `DCMS_EVIDENCE_ROOT=/var/lib/dcms/runtime-data` on a
persistent volume (`dcms-data` for PostgreSQL, `dcms-sqlite` for SQLite). The
PostgreSQL compose file clears `DCMS_DATABASE_PATH` and the SQLite compose file
clears `DCMS_DATABASE_URL`, so the selected engine cannot be overridden by the
other engine's `.env` setting.

After `docker compose up -d`, the database is migrated but no accounts exist;
`--seed-dev` is refused in production. Bootstrap the first administrator and at
least two council seats inside the app container (password minimum 12
characters):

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

Use `docker compose -f docker-compose.sqlite.yml exec ...` with the SQLite
compose file. Sign in at <http://127.0.0.1:8080/>, change the password, and
enroll MFA.

## Examples

### Local development with Docker PostgreSQL

```bash
make setup
# Edit .env so DCMS_DATABASE_URL uses 127.0.0.1:55433 (the Compose host port)
make db-up
make migrate
make seed
make run
```

`make setup` generates the password and key. `make db-up` starts PostgreSQL on
`127.0.0.1:55433` (the `DCMS_DB_HOST_PORT` default) and waits for its health
check. `.env.example` points `DCMS_DATABASE_URL` at the project-local cluster on
55432, so change that port to 55433 for this Docker path.

### Local development with an existing PostgreSQL

Create the database and role, then point the URI at it:

```sql
CREATE ROLE dcms LOGIN PASSWORD 'choose-a-password';
CREATE DATABASE dcms OWNER dcms;
```

```dotenv
DCMS_DATABASE_URL=postgresql://dcms:choose-a-password@127.0.0.1:5432/dcms
```

Then:

```bash
make migrate
make seed
make run
```

### Production with systemd

The supported production installation is a published release: the Linux
`tar.gz` or Windows `zip`. Do not install a compiler toolchain or run CMake on
the production host. Download the release from GitHub, verify its checksum, and
extract it under `/opt/dcms/releases/<version>` on Linux (or a directory such as
`C:\dcms-windows-x86_64` on Windows); `/opt/dcms/current` is a symlink to the
active release. The complete runbook, including PostgreSQL and SQLite setup,
database roles, migrations, upgrades, rollback, backups, TLS, and verification,
is [Server deployment](DEPLOYMENT.md).

Create the service account and directories:

```bash
sudo useradd --system --home-dir /var/lib/dcms \
  --shell /usr/sbin/nologin --user-group dcms
sudo install -d -o root -g root -m 0755 /opt/dcms /opt/dcms/releases
sudo install -d -o dcms -g dcms -m 0750 /var/lib/dcms /var/lib/dcms/runtime-data
sudo install -d -o root -g dcms -m 0750 /etc/dcms
```

`/etc/dcms/env` (owned by root, mode 0640, group `dcms`):

```dotenv
DCMS_ENV=production
DCMS_COOKIE_SECURE=true
DCMS_LISTEN_ADDRESS=127.0.0.1
DCMS_LISTEN_PORT=8080
DCMS_DATABASE_URL=postgresql://dcms_runtime:secret@127.0.0.1:5432/dcms
DCMS_MFA_KEY=<64 hex characters>
DCMS_AUDIT_SIGNING_KEY=<64 hex characters>
DCMS_STATIC_DIR=/opt/dcms/current/share/dcms/frontend
DCMS_CONTENT_DIR=/opt/dcms/current/share/dcms/content
DCMS_EVIDENCE_ROOT=/var/lib/dcms/runtime-data
DCMS_PUBLIC_ORG_SLUG=developers-club
DCMS_ORGANIZATION_NAME=Developers Club
DCMS_TRUST_PROXY=true
```

Keep the migration and backup credentials in separate files:
`/etc/dcms/migrate.env` uses the schema-owner role and
`/etc/dcms/backup.env` uses the read-only backup role. Do not use the schema
owner or a PostgreSQL superuser for the server process. See
[Server deployment](DEPLOYMENT.md) for the role grants and the exact migration
and backup commands.

`/etc/systemd/system/dcms.service`:

```ini
[Unit]
Description=DevCoin Monetary System
After=network-online.target postgresql.service
Wants=network-online.target postgresql.service

[Service]
Type=simple
User=dcms
Group=dcms
WorkingDirectory=/var/lib/dcms
EnvironmentFile=/etc/dcms/env
ExecStart=/opt/dcms/current/bin/dcms-server
Restart=on-failure
RestartSec=3s
TimeoutStopSec=30s
UMask=0027
LimitNOFILE=65536
StateDirectory=dcms
StateDirectoryMode=0750
ReadWritePaths=/var/lib/dcms
NoNewPrivileges=true
PrivateTmp=true
ProtectSystem=strict
ProtectHome=true
ProtectKernelTunables=true
ProtectKernelModules=true
ProtectControlGroups=true
RestrictAddressFamilies=AF_INET AF_INET6 AF_UNIX AF_NETLINK
RestrictNamespaces=true
LockPersonality=true
RestrictSUIDSGID=true
RemoveIPC=true

[Install]
WantedBy=multi-user.target
```

After applying migrations with the owner role as described in
[Server deployment](DEPLOYMENT.md), load and start the service:

```bash
sudo systemctl daemon-reload
sudo systemctl enable --now dcms
sudo systemctl status dcms --no-pager
curl -fsS http://127.0.0.1:8080/api/v1/health
```

Do not run `make seed` in production. Create the first administrator and council
seats with the release binary; see
[First Run](FIRST_RUN.md#path-b-production-bootstrap).

### Reverse proxy

Terminate TLS at Caddy, nginx, or a managed load balancer. The application
already sends CSP, frame, nosniff, referrer, permissions, and (with secure
cookies) HSTS headers. Set `DCMS_TRUST_PROXY=true` only if the proxy overwrites
`X-Forwarded-For`.

```text
dcms.example.org {
    reverse_proxy 127.0.0.1:8080
}
```

## Ports

Nothing is hard-coded to 8080:

- The server listens on `DCMS_LISTEN_ADDRESS:DCMS_LISTEN_PORT`.
- Compose maps `${DCMS_APP_BIND_ADDRESS}:${DCMS_HOST_PORT}` to the container.
- Tests and screenshots accept `--base-url` or `DCMS_BASE_URL`.

To run locally on port 9090 without changing files:

```bash
DCMS_LISTEN_PORT=9090 make run
```

In PowerShell:

```powershell
$env:DCMS_LISTEN_PORT = "9090"; make run
```

## Validation and troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| `DCMS_DATABASE_URL is not set` | Missing variable or `.env` not in the working directory | Run `make setup` from the repository root, or export the variable. |
| `DCMS_MFA_KEY must be 64 hexadecimal characters` | Placeholder or wrong length | Run `make setup`, or replace it with `openssl rand -hex 32`. |
| `DCMS_COOKIE_SECURE must be true in production` | `DCMS_ENV=production` with insecure cookies | Terminate TLS and set `DCMS_COOKIE_SECURE=true`. |
| Connection refused on port 55433 | Compose database is not running | `make db-up`, then `make doctor`. |
| `password authentication failed` | Password changed after the database volume was created | Restore the old password, `ALTER ROLE`, or recreate the development volume. |
| Login works but MFA codes fail after a restore | `DCMS_MFA_KEY` differs from the backup | Restore the original key; otherwise users must re-enroll. |
| UI loads without CSS or JavaScript | Frontend assets were not built or `DCMS_STATIC_DIR` is wrong | `make assets`; verify the path. |

Run `make doctor` for toolchain and configuration status, and
`GET /api/v1/health` for a live database probe. `dcms-server --migrate` validates
the selected database URI or path before applying migrations; the server
validates `DCMS_MFA_KEY` and production cookie settings at startup.

See [Deployment](DEPLOYMENT.md) for packaging, TLS, backups, and operations.
