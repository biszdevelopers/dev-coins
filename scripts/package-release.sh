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
    "$stage/share/dcms/frontend/assets/app.js" \
    "$stage/share/dcms/frontend/css/app.css" \
    "$stage/share/dcms/content/scenarios/launch.json"; do
    if [ ! -e "$required" ]; then
        echo "Release is incomplete: $required is missing." >&2
        exit 1
    fi
done
if [ -z "$(find "$stage/share/dcms/migrations" -maxdepth 1 -name '*.sql' -print -quit)" ]; then
    echo "Release is incomplete: no database migrations were installed." >&2
    exit 1
fi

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
drogon_version="$(awk '/drogonframework\/drogon/ {found=1} found && /GIT_TAG/ {print $2; exit}' CMakeLists.txt 2>/dev/null || echo unknown)"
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
    echo "  share/dcms/migrations"
    echo "  share/dcms/content"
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
    echo "  <prefix>/share/dcms/migrations"
    echo "  <prefix>/share/dcms/content"
    echo
    echo "Required environment at minimum:"
    echo "  DCMS_DATABASE_URL"
    echo "  DCMS_MFA_KEY"
    echo "  DCMS_STATIC_DIR=<prefix>/share/dcms/frontend"
    echo "  DCMS_MIGRATIONS_DIR=<prefix>/share/dcms/migrations"
    echo "  DCMS_CONTENT_DIR=<prefix>/share/dcms/content"
    echo
    echo "The server also requires a PostgreSQL 18 database server. The"
    echo "libpq client library is listed above. Apply migrations with"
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
echo "All shared libraries resolved."
printf '%s\n' "$ldd_output"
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
# DCMS $version

Native Linux x86_64 release built from commit \`$commit\`.

- Build host: $os_name
- Compiler: $compiler
- Build configuration: Release (C++17)
- Drogon: $drogon_version, statically linked
- Runtime requirements: see \`RUNTIME-DEPENDENCIES.txt\` inside the archive

## Verify the download

\`\`\`sh
sha256sum -c dcms-linux-x86_64.tar.gz.sha256
\`\`\`

## Inspect the package

\`\`\`sh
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

Set \`DCMS_DATABASE_URL\`, \`DCMS_MFA_KEY\`, \`DCMS_STATIC_DIR\`,
\`DCMS_MIGRATIONS_DIR\`, and \`DCMS_CONTENT_DIR\` as described in
\`RUNTIME-DEPENDENCIES.txt\`. With \`DCMS_DATABASE_URL\` and
\`DCMS_MIGRATIONS_DIR\` set, apply migrations before the first start:

\`\`\`sh
/opt/dcms/bin/dcms-server --migrate
\`\`\`

The workflow never connects to a production server; installation and service
management are manual.
EOF

echo "Packaged $archive"
cat "$output_dir/dcms-linux-x86_64.tar.gz.sha256"
