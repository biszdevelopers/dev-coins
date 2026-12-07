#!/usr/bin/env bash
# Create a custom-format pg_dump backup of the configured DCMS database.
# Usage: scripts/db-backup.sh [output-directory]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

if [ "${1:-}" = "--help" ] || [ "${1:-}" = "-h" ]; then
    echo "Usage: scripts/db-backup.sh [output-directory]"
    echo "Reads DCMS_DATABASE_URL / DCMS_DB_* from .env or the environment."
    exit 0
fi

if [ -f .env ]; then
    set -a
    # shellcheck disable=SC1091
    . ./.env
    set +a
fi

find_pg_dump() {
    if [ -n "${DCMS_PG_BIN:-}" ]; then
        if [ -x "$DCMS_PG_BIN/pg_dump.exe" ]; then
            printf '%s' "$DCMS_PG_BIN/pg_dump.exe"; return 0
        fi
        if [ -x "$DCMS_PG_BIN/pg_dump" ]; then
            printf '%s' "$DCMS_PG_BIN/pg_dump"; return 0
        fi
    fi
    if command -v pg_dump >/dev/null 2>&1; then
        local found
        found="$(command -v pg_dump)"
        if [ -x "$found.exe" ]; then found="$found.exe"; fi
        printf '%s' "$found"; return 0
    fi
    return 1
}

PG_DUMP="$(find_pg_dump || true)"
[ -n "$PG_DUMP" ] || {
    echo "db-backup: pg_dump was not found. Install PostgreSQL client tools or set DCMS_PG_BIN." >&2
    exit 1
}

DB_URL="${DCMS_DATABASE_URL:-}"
if [ -z "$DB_URL" ]; then
    DB_HOST="${DCMS_DB_HOST:-127.0.0.1}"
    DB_PORT="${DCMS_DB_PORT:-55432}"
    DB_NAME="${DCMS_DB_NAME:-dcms}"
    DB_USER="${DCMS_DB_USER:-dcms}"
    DB_PASSWORD="${DCMS_DB_PASSWORD:-}"
    [ -n "$DB_PASSWORD" ] || {
        echo "db-backup: DCMS_DATABASE_URL or DCMS_DB_PASSWORD is required." >&2
        exit 1
    }
    DB_URL="postgresql://${DB_USER}:${DB_PASSWORD}@${DB_HOST}:${DB_PORT}/${DB_NAME}"
fi

# Never pass the password as an argv entry; it is visible in the process list.
case "$DB_URL" in
    *://*:*@*)
        PGPASSWORD="$(printf '%s' "$DB_URL" | sed -E 's#^[a-z]+://[^/@:]+:([^/@]*)@.*#\1#')"
        export PGPASSWORD
        DB_URL="$(printf '%s' "$DB_URL" | sed -E 's#^([a-z]+://[^/@:]+):[^/@]*@#\1@#')"
        ;;
esac

OUT_DIR="${1:-${DCMS_BACKUP_DIR:-$ROOT/backups}}"
case "$OUT_DIR" in
    /*) : ;;
    *) OUT_DIR="$ROOT/$OUT_DIR" ;;
esac
umask 077
mkdir -p "$OUT_DIR"
chmod 700 "$OUT_DIR" 2>/dev/null || true

STAMP="$(date -u +%Y%m%dT%H%M%SZ)"
OUT_FILE="$OUT_DIR/dcms-${STAMP}-$$.dump"

echo "db-backup: writing $OUT_FILE"
if ! "$PG_DUMP" --format=custom --no-owner --no-privileges --no-password \
    --file "$OUT_FILE" --dbname "$DB_URL"; then
    rm -f "$OUT_FILE"
    echo "db-backup: pg_dump failed; no backup was kept." >&2
    exit 1
fi

if [ ! -s "$OUT_FILE" ]; then
    rm -f "$OUT_FILE"
    echo "db-backup: pg_dump produced an empty file; no backup was kept." >&2
    exit 1
fi

echo "db-backup: wrote $(wc -c < "$OUT_FILE") bytes to $OUT_FILE"
