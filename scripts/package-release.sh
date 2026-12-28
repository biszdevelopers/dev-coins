#!/usr/bin/env bash
# Package a Linux release of dcms-server with its runtime assets, dependency
# manifest, checksum, and build metadata. This script does not deploy anything.
set -euo pipefail

usage() {
    cat <<'EOF'
Usage: scripts/package-release.sh [options]

Options:
  --build-dir DIR     CMake build directory (default: build/release)
  --output-dir DIR    Output directory (default: dist)
  --version TEXT      Release version label (default: git describe)
  --help              Show this help
EOF
}

build_dir="build/release"
output_dir="dist"
version=""

while [ "$#" -gt 0 ]; do
    case "$1" in
        --build-dir)
            build_dir="${2:?--build-dir requires a value}"
            shift 2
            ;;
        --output-dir)
            output_dir="${2:?--output-dir requires a value}"
            shift 2
            ;;
        --version)
            version="${2:?--version requires a value}"
            shift 2
            ;;
        --help|-h)
            usage
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

if [ "$(uname -s)" != "Linux" ]; then
    echo "This packaging script must run on Linux." >&2
    exit 1
fi
if [ "$(uname -m)" != "x86_64" ]; then
    echo "This packaging script targets x86_64, found $(uname -m)." >&2
    exit 1
fi

binary_source="$build_dir/dcms-server"
if [ ! -x "$binary_source" ]; then
    echo "Missing executable: $binary_source" >&2
    exit 1
fi

if [ -z "$version" ]; then
    version="$(git describe --tags --always --dirty 2>/dev/null || echo unknown)"
fi

mkdir -p "$output_dir"
stage="$output_dir/dcms-linux-x86_64"
archive="$output_dir/dcms-linux-x86_64.tar.gz"
checksum="$archive.sha256"

rm -rf "$stage"
cmake --install "$build_dir" --prefix "$stage" --component dcms >/dev/null

# dcms-sim is a development tool, not part of the production server.
rm -f "$stage/bin/dcms-sim"

binary="$stage/bin/dcms-server"
for required in \
    "$binary" \
    "$stage/share/dcms/frontend/index.html" \
    "$stage/share/dcms/frontend/login.html" \
    "$stage/share/dcms/frontend/assets/app.js" \
    "$stage/share/dcms/frontend/assets/login.js" \
    "$stage/share/dcms/frontend/css/app.css" \
    "$stage/share/dcms/frontend/guide/index.html" \
    "$stage/share/dcms/frontend/guide/manifest.json" \
    "$stage/share/dcms/frontend/guide/search-index.json" \
    "$stage/share/dcms/frontend/guide/guide.css" \
    "$stage/share/dcms/frontend/guide/guide.js" \
    "$stage/share/dcms/frontend/docs/index.html" \
    "$stage/share/dcms/guide-admin/index.html" \
    "$stage/share/dcms/guide-admin/manifest.json" \
    "$stage/share/dcms/guide-admin/search-index.json" \
    "$stage/share/dcms/content/scenarios/launch.json" \
    "$stage/share/dcms/scripts/transfer-db.py"; do
    if [ ! -e "$required" ]; then
        echo "Release is incomplete: $required is missing." >&2
        exit 1
    fi
done
for engine_dir in migrations-postgres migrations-sqlite; do
    if [ -z "$(find "$stage/share/dcms/$engine_dir" -maxdepth 1 -name '*.sql' -print -quit)" ]; then
        echo "Release is incomplete: $engine_dir has no database migrations." >&2
        exit 1
    fi
done

for media_dir in \
    "$stage/share/dcms/frontend/guide/screenshots" \
    "$stage/share/dcms/frontend/guide/media" \
    "$stage/share/dcms/guide-admin/screenshots" \
    "$stage/share/dcms/guide-admin/media"; do
    if [ ! -d "$media_dir" ] || [ -z "$(find "$media_dir" -maxdepth 1 -type f -print -quit)" ]; then
        echo "Release is incomplete: $media_dir has no guide media." >&2
        exit 1
    fi
done

# Confirm the installed binary starts and that every shared library resolves.
"$binary" --help >/dev/null
ldd_output="$(ldd "$binary")"
if printf '%s\n' "$ldd_output" | grep -q 'not found'; then
    echo "The packaged binary has unresolved shared libraries:" >&2
    printf '%s\n' "$ldd_output" >&2
    exit 1
fi
build_abs="$(readlink -f "$build_dir")"
if [[ "$ldd_output" == *"$build_abs"* ]]; then
    echo "The packaged binary depends on a library from the build tree:" >&2
    printf '%s\n' "$ldd_output" >&2
    exit 1
fi

commit="$(git rev-parse HEAD 2>/dev/null || echo unknown)"
commit_date="$(git show -s --format=%cI HEAD 2>/dev/null || date -u +%Y-%m-%dT%H:%M:%SZ)"
epoch="$(git show -s --format=%ct HEAD 2>/dev/null || date -u +%s)"
os_name="$(. /etc/os-release 2>/dev/null && printf '%s' "${PRETTY_NAME:-unknown}" || echo unknown)"
glibc_version="$(getconf GNU_LIBC_VERSION 2>/dev/null || echo unknown)"
compiler="$(command -v "${CXX:-g++}" >/dev/null 2>&1 && "${CXX:-g++}" --version | head -n1 || echo unknown)"
cmake_version="$(cmake --version 2>/dev/null | head -n1 || echo unknown)"
ninja_version="$(ninja --version 2>/dev/null || echo unknown)"
drogon_version="$(awk '/drogonframework\/drogon/ {found=1} found && /GIT_TAG/ {print $2; exit}' CMakeLists.txt 2>/dev/null | tr -d '\r' || echo unknown)"
run_url=""
if [ -n "${GITHUB_RUN_ID:-}" ]; then
    run_url="${GITHUB_SERVER_URL:-https://github.com}/${GITHUB_REPOSITORY:-unknown}/actions/runs/${GITHUB_RUN_ID}"
fi

packages_file="$(mktemp)"
trap 'rm -f "$packages_file"' EXIT
unknown_package=0

{
    echo "DCMS release: $version"
    echo "Git commit: $commit"
    echo "Commit date: $commit_date"
    echo "Build host: $os_name"
    echo "Architecture: $(uname -m)"
    echo "Compiler: $compiler"
    echo "C++ standard: C++17"
    echo "Build configuration: Release"
    echo "CMake: $cmake_version"
    echo "Ninja: $ninja_version"
    echo "Drogon: $drogon_version (statically linked)"
    echo "Trantor: bundled with Drogon (statically linked)"
    echo "Database backends: PostgreSQL 18 and SQLite 3"
    echo "C++ runtime: the executable links libstdc++ and libgcc statically;"
    echo "  shared libraries may still require libstdc++6 or libgcc-s1."
    echo "System C library: $glibc_version"
    if [ -n "$run_url" ]; then
        echo "GitHub Actions run: $run_url"
    fi
    echo
    echo "Contents:"
    echo "  bin/dcms-server"
    echo "  share/dcms/frontend"
    echo "  share/dcms/migrations-postgres"
    echo "  share/dcms/migrations-sqlite"
    echo "  share/dcms/content"
    echo "  share/dcms/scripts/transfer-db.py"
    echo "  RUNTIME-DEPENDENCIES.txt"
    echo "  verify-runtime.sh"
} > "$stage/BUILD-INFO.txt"

{
    echo "Runtime dependencies for dcms-server"
    echo "===================================="
    echo
    echo "Built on: $os_name ($(uname -m))"
    echo "System C library: $glibc_version"
    echo "The binary requires glibc 2.39 or newer (Ubuntu 24.04 or newer)."
    echo
    echo "Linked statically into the executable:"
    echo "  Drogon $drogon_version, trantor, libstdc++, libgcc"
    echo
    echo "Shared libraries may still require libstdc++6 or libgcc-s1; those"
    echo "packages are listed below when the dynamic loader resolves them."
    echo
    echo "The base system library is libc6 (glibc, libm, libresolv, and the"
    echo "dynamic loader). The remaining shared libraries are runtime packages"
    echo "that may need to be installed on a minimal host. Build-only tools"
    echo "(CMake, Ninja, GCC, and Drogon headers) are not included or required."
    echo
    echo "The same executable runs on either database backend:"
    echo "  PostgreSQL 18 (libpq client library below; database server separate)"
    echo "  SQLite 3 (embedded; libsqlite3 library below)"
    echo
    echo "Shared libraries resolved at build time:"
    printf '%-30s %-24s %-32s %s\n' "Library" "Package" "Version" "Resolved path"
} > "$stage/RUNTIME-DEPENDENCIES.txt"

while IFS= read -r library; do
    [ -n "$library" ] || continue
    case "$library" in
        linux-vdso.so.*) continue ;;
    esac
    name="$(basename "$library")"
    resolved="$(readlink -f "$library" 2>/dev/null || printf '%s' "$library")"
    package="$(dpkg-query -S "$resolved" 2>/dev/null | head -n1 | cut -d: -f1 || true)"
    if [ -z "$package" ]; then
        package="UNKNOWN"
        unknown_package=1
        package_version="unknown"
    else
        package_version="$(dpkg-query -W -f='${Version}' "$package" 2>/dev/null || echo unknown)"
        printf '%s\n' "$package" >> "$packages_file"
    fi
    printf '%-30s %-24s %-32s %s\n' \
        "$name" "$package" "$package_version" "$resolved" \
        >> "$stage/RUNTIME-DEPENDENCIES.txt"
done < <(printf '%s\n' "$ldd_output" | awk '/=> \// {print $3} /^\// {print $1}')

if [ "$unknown_package" -ne 0 ]; then
    echo "A shared library does not belong to an installed package; the" >&2
    echo "release would not be portable. Inspect the manifest and the build." >&2
    exit 1
fi

{
    echo
    echo "Required Ubuntu 24.04 runtime packages:"
    sort -u "$packages_file" | sed 's/^/  /'
    echo
    echo "Install them with:"
    echo "  sudo apt-get install -y $(sort -u "$packages_file" | tr '\n' ' ')"
    echo
    echo "Install layout:"
    echo "  <prefix>/bin/dcms-server"
    echo "  <prefix>/share/dcms/frontend"
    echo "  <prefix>/share/dcms/migrations-postgres"
    echo "  <prefix>/share/dcms/migrations-sqlite"
    echo "  <prefix>/share/dcms/content"
    echo "  <prefix>/share/dcms/scripts/transfer-db.py"
    echo
    echo "Required environment at minimum (PostgreSQL):"
    echo "  DCMS_DATABASE_URL=postgresql://user:password@host:5432/dcms"
    echo "  DCMS_MIGRATIONS_DIR=<prefix>/share/dcms/migrations-postgres"
    echo
    echo "Or with SQLite (single node, no database service):"
    echo "  DCMS_DATABASE_PATH=/var/lib/dcms/dcms.db"
    echo "  DCMS_MIGRATIONS_DIR=<prefix>/share/dcms/migrations-sqlite"
    echo
    echo "Common environment:"
    echo "  DCMS_MFA_KEY=<64 hexadecimal characters>"
    echo "  DCMS_STATIC_DIR=<prefix>/share/dcms/frontend"
    echo "  DCMS_CONTENT_DIR=<prefix>/share/dcms/content"
    echo
    echo "Apply migrations with the engine's migration directory selected:"
    echo "  dcms-server --migrate"
    echo "before starting the server."
} >> "$stage/RUNTIME-DEPENDENCIES.txt"

cat > "$stage/verify-runtime.sh" <<'EOF'
#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
binary="$root/bin/dcms-server"
ldd_output=$(ldd "$binary")
missing=$(printf '%s\n' "$ldd_output" | grep 'not found' || true)
if [ -n "$missing" ]; then
    echo "Missing shared libraries:" >&2
    printf '%s\n' "$missing" >&2
    exit 1
fi
"$binary" --help >/dev/null
echo "All shared libraries resolved and dcms-server --help succeeded."
EOF
chmod 755 "$stage/verify-runtime.sh"

# Reproducible archive: stable file order, ownership, and timestamps.
tar --sort=name \
    --mtime="@$epoch" \
    --owner=0 \
    --group=0 \
    --numeric-owner \
    -C "$output_dir" \
    -cf - dcms-linux-x86_64 | gzip -9 -n > "$archive"

(
    cd "$output_dir"
    sha256sum dcms-linux-x86_64.tar.gz > dcms-linux-x86_64.tar.gz.sha256
)

cat > "$output_dir/RELEASE-NOTES.md" <<EOF
# DCMS $version - Linux x86_64

Native Linux x86_64 release built from commit \`$commit\`. The same binary
supports PostgreSQL 18 and SQLite 3.

- Build host: $os_name
- Compiler: $compiler
- Build configuration: Release (C++17)
- Drogon: $drogon_version, statically linked
- Runtime requirements: see \`RUNTIME-DEPENDENCIES.txt\` inside the archive

## Download from a shell

\`\`\`sh
VERSION=$version
mkdir -p "/tmp/dcms-\$VERSION" && cd "/tmp/dcms-\$VERSION"
curl -fL -O "https://github.com/biszdevelopers/dev-coins/releases/download/\$VERSION/dcms-linux-x86_64.tar.gz"
curl -fL -O "https://github.com/biszdevelopers/dev-coins/releases/download/\$VERSION/dcms-linux-x86_64.tar.gz.sha256"
\`\`\`

\`wget\` works too (\`wget -q https://github.com/.../dcms-linux-x86_64.tar.gz\`),
as does the GitHub CLI:

\`\`\`sh
gh release download "$version" --repo biszdevelopers/dev-coins \\
  --pattern 'dcms-linux-x86_64.tar.gz*' --dir "/tmp/dcms-$version"
\`\`\`

## Verify and inspect

\`\`\`sh
sha256sum -c dcms-linux-x86_64.tar.gz.sha256
tar -xzf dcms-linux-x86_64.tar.gz
cat dcms-linux-x86_64/BUILD-INFO.txt
cat dcms-linux-x86_64/RUNTIME-DEPENDENCIES.txt
./dcms-linux-x86_64/verify-runtime.sh
\`\`\`

## Install

Install the runtime packages listed in \`RUNTIME-DEPENDENCIES.txt\`, then
place the tree under a prefix such as \`/opt/dcms\`:

\`\`\`sh
sudo mkdir -p /opt/dcms
sudo tar -xzf dcms-linux-x86_64.tar.gz --strip-components=1 -C /opt/dcms
\`\`\`

## Run with SQLite

\`\`\`sh
export DCMS_DATABASE_PATH=/var/lib/dcms/dcms.db
export DCMS_MIGRATIONS_DIR=/opt/dcms/share/dcms/migrations-sqlite
export DCMS_STATIC_DIR=/opt/dcms/share/dcms/frontend
export DCMS_CONTENT_DIR=/opt/dcms/share/dcms/content
export DCMS_MFA_KEY="\$(openssl rand -hex 32)"   # keep this value stable
/opt/dcms/bin/dcms-server --migrate
/opt/dcms/bin/dcms-server
\`\`\`

## Run with PostgreSQL

\`\`\`sh
export DCMS_DATABASE_URL=postgresql://dcms:secret@127.0.0.1:5432/dcms
export DCMS_MIGRATIONS_DIR=/opt/dcms/share/dcms/migrations-postgres
export DCMS_STATIC_DIR=/opt/dcms/share/dcms/frontend
export DCMS_CONTENT_DIR=/opt/dcms/share/dcms/content
export DCMS_MFA_KEY="\$(openssl rand -hex 32)"   # keep this value stable
/opt/dcms/bin/dcms-server --migrate
/opt/dcms/bin/dcms-server
\`\`\`

For a production service set \`DCMS_ENV=production\`,
\`DCMS_COOKIE_SECURE=true\`, terminate TLS at a reverse proxy, and follow the
server deployment runbook in the repository (\`docs/DEPLOYMENT.md\`). The
workflow never connects to a production server; installation and service
management are manual.

A Windows x86_64 build is published from the same tag as
\`dcms-windows-x86_64.zip\` with its own checksum.
EOF

echo "Packaged $archive"
cat "$output_dir/dcms-linux-x86_64.tar.gz.sha256"
