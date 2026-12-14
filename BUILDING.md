# Building and releasing DCMS on GitHub Actions

DCMS is compiled, tested, and packaged by GitHub Actions. You do not need a C++
toolchain, CMake, Ninja, Drogon, PostgreSQL development headers, or Node.js on
the machine you use to run the workflows. The workflows never connect to a
production server and never run a deployment step.

## Target environment

- Ubuntu 24.04, x86-64. GitHub's `ubuntu-24.04` runner is the build host.
- GCC 13, CMake, Ninja, and C++17, matching `CMakeLists.txt`.
- Drogon v1.9.9 and GoogleTest v1.14.0, fetched by CMake `FetchContent` at the
  versions pinned in `CMakeLists.txt`. Drogon is built with PostgreSQL and
  SQLite support; MySQL and Redis remain disabled.
- SQLite development headers (`libsqlite3-dev` on Ubuntu) in addition to the
  PostgreSQL client headers. The release runtime needs `libsqlite3-0`.
- PostgreSQL 18 from the official PostgreSQL APT repository for migration and
  integration tests.
- A Release build. The release binary is dynamically linked to the glibc and
  shared libraries listed in its runtime manifest. It requires glibc 2.39 or
  newer, so use Ubuntu 24.04 or a newer compatible distribution.

No Docker, Docker Compose, Kubernetes, SSH, or production credentials are used.

## Two paths

- **Source checkout:** clone the repository, install the development toolchain,
  and run the application locally. Use this for development, review, tests, and
  demos. The complete clone/build/test/run instructions are in
  [docs/development/SOURCE_CHECKOUT.md](docs/development/SOURCE_CHECKOUT.md).
- **Published release:** download the native Linux artifact built by this
  workflow, verify its checksum, and install it on a server. The full server
  runbook is [docs/DEPLOYMENT.md](docs/DEPLOYMENT.md).

## Workflows

### Continuous integration: `.github/workflows/ci.yml`

CI runs on:

- every push to `main`;
- every pull request;
- manual dispatch from the Actions tab.

The Linux job installs the native build and PostgreSQL dependencies, restores a
ccache compiler cache, configures CMake with Ninja in Release mode, builds every
target, runs the complete CTest suite, and then runs the black-box smoke suite
against a temporary PostgreSQL 18 cluster. The smoke job applies the real
migrations, loads development seed data, starts the server, and calls the API.
The Windows, frontend, and documentation jobs remain independent.

To trigger a manual CI run:

1. Open **Actions** in the GitHub repository.
2. Select **CI**.
3. Select **Run workflow** on the `main` branch.

Or use the GitHub CLI:

```bash
gh workflow run ci.yml --ref main
```

### Release: `.github/workflows/release.yml`

The release job runs when a tag beginning with `v` is pushed, for example
`v1.0.0`. It performs the same Release build and tests, builds the ES5 frontend,
packages the production server with its runtime assets and migrations, writes
the dependency manifest, and creates a GitHub Release.

The workflow ends at the GitHub Release. It does not install the service, run
migrations on a server, or connect to production. The detailed server runbook,
including PostgreSQL setup, database roles, systemd, TLS, upgrades, rollback,
backups, and verification, is [docs/DEPLOYMENT.md](docs/DEPLOYMENT.md).

The release workflow can also be started manually from the Actions tab. A manual
run on a branch builds and packages the artifact but does not publish a release;
only a `v*` tag publishes.

## Dependencies

The Linux jobs install these Ubuntu packages before configuring CMake:

- `build-essential`, `cmake`, `ninja-build`, `pkg-config`, `git`, `ccache`;
- `libpq-dev`, `libsodium-dev`, `libssl-dev`, `libjsoncpp-dev`;
- `uuid-dev`, `zlib1g-dev`, `libbrotli-dev`, `libc-ares-dev`;
- `postgresql-18`, `postgresql-client-18`, `python3`, `curl`.

PostgreSQL 18 comes from the official `apt.postgresql.org` repository because
Ubuntu 24.04 ships an older major version and the application is tested against
18. The workflow installs the PostgreSQL 18 server and client packages and uses
the libpq development package from the same repository. The exact libpq version
used for the release is recorded in `RUNTIME-DEPENDENCIES.txt`; the production
host must provide a `libpq5` package compatible with PostgreSQL 18 or newer. The
test cluster is created under `$RUNNER_TEMP` on port 55432 and is destroyed with
the job. It never uses an external database or production credentials.

CMake downloads Drogon and GoogleTest from their pinned Git tags. The build uses
ccache with a key that includes the operating system, compiler, C++ standard,
build configuration, dependency versions, and the current CMake files. A cache
hit only reuses compiler output whose inputs and compiler command line match;
stale objects cannot silently enter a release.

## Creating a release

Commit the version you want to release, then create and push an annotated tag:

```bash
git tag -a v1.0.0 -m "DCMS v1.0.0"
git push origin v1.0.0
```

The tag push starts `.github/workflows/release.yml` from that exact tagged
commit. When the build and tests pass, the workflow publishes a GitHub Release
at:

```text
https://github.com/biszdevelopers/dev-coins/releases
```

The release contains:

- `dcms-linux-x86_64.tar.gz`
- `dcms-linux-x86_64.tar.gz.sha256`
- a workflow artifact with the same files, retained for 14 days.

The archive contains:

```text
dcms-linux-x86_64/
  bin/dcms-server
  share/dcms/frontend/
  share/dcms/migrations/
  share/dcms/content/
  BUILD-INFO.txt
  RUNTIME-DEPENDENCIES.txt
  verify-runtime.sh
```

`BUILD-INFO.txt` records the release version, Git commit, build host,
architecture, compiler, C++ standard, build configuration, Drogon version, and
the workflow run. `RUNTIME-DEPENDENCIES.txt` records every shared library, the
Ubuntu package that provides it, the package version, and the exact
`apt-get install` command for the production host.

## Download and verify

Download the archive and checksum from the GitHub Release, then verify:

```bash
mkdir -p /tmp/dcms-v0.2.0
gh release download v0.2.0 \
  --pattern 'dcms-linux-x86_64.tar.gz*' \
  --dir /tmp/dcms-v0.2.0
cd /tmp/dcms-v0.2.0
sha256sum -c dcms-linux-x86_64.tar.gz.sha256
```

The release page is
<https://github.com/biszdevelopers/dev-coins/releases>. A browser download of
the same two assets works without `gh`.

Extract and inspect the package:

```bash
tar -xzf dcms-linux-x86_64.tar.gz
cd dcms-linux-x86_64
cat BUILD-INFO.txt
cat RUNTIME-DEPENDENCIES.txt
./verify-runtime.sh
```

`verify-runtime.sh` runs `ldd` and fails if any shared library is missing. The
package does not bundle glibc, OpenSSL, libpq, or the other system libraries
listed in the manifest; install the listed packages on the production host.

## Install on the production server

This is a manual step. The workflows do not copy files or run remote commands.
The short installation below uses a versioned release tree and the
`/opt/dcms/current` symlink. The authoritative runbook, including PostgreSQL
roles, migrations, systemd, TLS, upgrades, rollback, and backups, is
[docs/DEPLOYMENT.md](docs/DEPLOYMENT.md).

A typical layout is `/opt/dcms`:

```bash
VERSION=v0.2.0
RELEASE_DIR="/opt/dcms/releases/$VERSION"
sudo install -d -o root -g root -m 0755 /opt/dcms /opt/dcms/releases "$RELEASE_DIR"
sudo tar -xzf dcms-linux-x86_64.tar.gz --strip-components=1 -C "$RELEASE_DIR"
sudo ln -sfn "$RELEASE_DIR" /opt/dcms/current
```

Set the runtime environment before starting the server. At minimum:

```dotenv
DCMS_ENV=production
DCMS_COOKIE_SECURE=true
DCMS_LISTEN_ADDRESS=127.0.0.1
DCMS_LISTEN_PORT=8080
DCMS_DATABASE_URL=postgresql://dcms_runtime:secret@127.0.0.1:5432/dcms
DCMS_MFA_KEY=<64 hexadecimal characters>
DCMS_STATIC_DIR=/opt/dcms/current/share/dcms/frontend
DCMS_CONTENT_DIR=/opt/dcms/current/share/dcms/content
DCMS_EVIDENCE_ROOT=/var/lib/dcms/runtime-data
```

Create `/var/lib/dcms/runtime-data` with write access for the service account.
Migrations must run with the schema-owner role, not the runtime role. Put the
owner URL and `/opt/dcms/current/share/dcms/migrations` in
`/etc/dcms/migrate.env`, then run:

```bash
sudo -u dcms bash -c '
  set -a
  . /etc/dcms/migrate.env
  set +a
  /opt/dcms/current/bin/dcms-server --migrate
'
```

The full runbook covers the separate owner, runtime, and backup roles, the
`/etc/dcms/env`, `/etc/dcms/migrate.env`, and `/etc/dcms/backup.env` files,
the systemd unit, the nginx/Caddy TLS configuration, the verification checklist,
and the upgrade/rollback procedure.

## Verification boundary

The workflows verify compilation, CTest, migrations, seed data, server startup,
the API smoke suite, frontend asset generation, package contents, dynamic
library resolution, and the SHA-256 checksum. They do not verify the production
host, network, TLS proxy, backup policy, or a live deployment. Those remain
manual operational steps.
