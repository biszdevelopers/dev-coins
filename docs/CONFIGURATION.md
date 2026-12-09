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
DCMS_DATABASE_URL=postgresql://dcms:secret@127.0.0.1:55433/dcms
DCMS_MFA_KEY=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef
```

`make setup` copies `.env.example` to `.env` and generates the database password
and MFA key. It never overwrites an existing `.env`.

## Required values

| Variable | Meaning |
|---|---|
| `DCMS_DATABASE_URL` | PostgreSQL URI, for example `postgresql://dcms:secret@127.0.0.1:55433/dcms`. Percent-encode reserved characters in the password. |
| `DCMS_MFA_KEY` | Exactly 64 hexadecimal characters (32 bytes). Encrypts TOTP secrets. Rotating it invalidates existing enrolments. |
| `DCMS_AUDIT_SIGNING_KEY` | Optional, exactly 64 hexadecimal characters (32 bytes). Ed25519 seed for audit snapshot signatures. Defaults to a key derived from `DCMS_MFA_KEY`. |

Generate the key with `openssl rand -hex 32`, `python -c "import secrets; print(secrets.token_hex(32))"`, or `make setup`.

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
| `DCMS_HTTP_THREADS` | `0` | `0` lets Drogon choose from the CPU count. |

## Paths

| Variable | Default | Notes |
|---|---|---|
| `DCMS_MIGRATIONS_DIR` | `database/migrations` | Used by `dcms-server --migrate` and `make migrate`. |
| `DCMS_STATIC_DIR` | `frontend/public` | Frontend document root. Installed packages normally use `/usr/local/share/dcms/frontend`. |
| `DCMS_EVIDENCE_ROOT` | `runtime-data` | Evidence object store and temporary chunks. Must be writable and outside the static directory. |
| `DCMS_EVIDENCE_MAX_BYTES` | `20971520` | Per-file upload limit, capped at 100 MB. Chunk bodies stay under the 1 MB request limit. |

Relative paths are resolved from the working directory the server starts in.
Use absolute paths for services and containers.

## Public endpoints

| Variable | Default | Notes |
|---|---|---|
| `DCMS_PUBLIC_ORG_SLUG` | first organisation | Organisation used by unauthenticated stats, index, and disclosure routes. Set it when more than one organisation exists. It also selects the organisation for the CLI and TUI when several exist. |
| `DCMS_ORGANIZATION_NAME` | the slug | Optional human-readable name used only when the first administrator bootstrap creates the organisation. For a name with spaces, export it in the shell; `make db-init` sources `.env`, so `.env` values must stay free of spaces. |

## Local PostgreSQL with no Docker

`make db-init` creates a project-local PostgreSQL cluster in `.local/pgdata`,
starts it on `DCMS_DB_HOST:DCMS_DB_PORT` (default `127.0.0.1:55433`), creates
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

**Ubuntu / Debian.**

```bash
sudo apt update
sudo apt install -y postgresql postgresql-client libpq-dev
sudo systemctl enable --now postgresql
```

Create the role and database with `sudo -u postgres psql`, or run
`make db-init` to create an isolated cluster on port 55433. The `libpq-dev`
package is required to build the server.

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

Port 5432 is the usual service port; `make db-init` uses 55433 to avoid
conflicts with an installed service.

## Docker Compose

These variables are consumed by `docker-compose.yml`, not by the server process
inside the container. Compose builds `DCMS_DATABASE_URL` for the app service.

| Variable | Default | Notes |
|---|---|---|
| `DCMS_DB_USER` | `dcms` | PostgreSQL role created on first start. |
| `DCMS_DB_PASSWORD` | required | PostgreSQL password. `make setup` generates it. |
| `DCMS_DB_NAME` | `dcms` | Database created on first start. |
| `DCMS_DB_HOST` | `127.0.0.1` | Local cluster and direct client host. |
| `DCMS_DB_PORT` | `55433` | Local cluster port; must match `DCMS_DATABASE_URL`. |
| `DCMS_DB_HOST_PORT` | `55433` | Host port mapped to container port 5432. |
| `DCMS_HOST_PORT` | `8080` | Host port mapped to the container listener. |
| `DCMS_DB_BIND_ADDRESS` | `127.0.0.1` | Host bind address for PostgreSQL. |
| `DCMS_APP_BIND_ADDRESS` | `127.0.0.1` | Host bind address for the app. |
| `DCMS_RUN_MIGRATIONS` | `1` | Container entrypoint applies migrations before start. |
| `DCMS_BACKUP_DIR` | `backups` | Backup output directory; the container uses `/backups`. |

Changing `DCMS_DB_PASSWORD` after the volume exists does not change the password
inside PostgreSQL. Recreate the development volume deliberately with
`docker compose down -v` (this deletes its data), or run `ALTER ROLE`.

`docker compose` defaults to `DCMS_ENV=production` and
`DCMS_COOKIE_SECURE=true`. Browsers treat `http://localhost` as a secure
context, so a local compose stack still works. A host on a LAN address over
plain HTTP must opt out explicitly (`DCMS_ENV=development`,
`DCMS_COOKIE_SECURE=false`) or, preferably, terminate TLS in front of it.

## Examples

### Local development with Docker PostgreSQL

```bash
make setup
make db-up
make migrate
make seed
make run
```

`make setup` generates the password and key. `make db-up` starts PostgreSQL on
`127.0.0.1:55433` and waits for its health check. The default
`DCMS_DATABASE_URL` already points there.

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

`/etc/dcms/env` (owned by root, mode 0600):

```dotenv
DCMS_ENV=production
DCMS_COOKIE_SECURE=true
DCMS_LISTEN_ADDRESS=127.0.0.1
DCMS_LISTEN_PORT=8080
DCMS_DATABASE_URL=postgresql://dcms:secret@127.0.0.1:5432/dcms
DCMS_MFA_KEY=<64 hex characters>
DCMS_STATIC_DIR=/usr/local/share/dcms/frontend
DCMS_MIGRATIONS_DIR=/usr/local/share/dcms/migrations
DCMS_PUBLIC_ORG_SLUG=developers-club
DCMS_ORGANIZATION_NAME=Developers-Club
```

`/etc/systemd/system/dcms.service`:

```ini
[Unit]
Description=DCMS server
After=network-online.target postgresql.service
Wants=network-online.target

[Service]
Type=simple
User=dcms
Group=dcms
WorkingDirectory=/var/lib/dcms
EnvironmentFile=/etc/dcms/env
ExecStart=/usr/local/bin/dcms-server
Restart=on-failure
RestartSec=3
NoNewPrivileges=true
PrivateTmp=true

[Install]
WantedBy=multi-user.target
```

Install the binary, frontend, and migrations with `sudo cmake --install
build/release --prefix /usr/local`, then `sudo systemctl enable --now dcms`.

### Reverse proxy

Terminate TLS at Caddy, nginx, or a managed load balancer. The application
already sends CSP, frame, nosniff, referrer, permissions, and (with secure
cookies) HSTS headers. Set `DCMS_TRUST_PROXY=true` only if the proxy overwrites
`X-Forwarded-For`.

```caddyfile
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
| Login works but MFA codes fail after a restore | `DCMS_MFA_KEY` differs from the backup | Restore the original key; otherwise users must re-enrol. |
| UI loads without CSS or JavaScript | Frontend assets were not built or `DCMS_STATIC_DIR` is wrong | `make assets`; verify the path. |

Run `make doctor` for toolchain and configuration status, and
`GET /api/v1/health` for a live database probe. `dcms-server --migrate` validates
the database URI and key before applying migrations.

See [Deployment](DEPLOYMENT.md) for packaging, TLS, backups, and operations.
