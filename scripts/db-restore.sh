#!/usr/bin/env bash
# Restore a custom-format DCMS backup into the configured database.
# Destructive: requires --yes. Usage: scripts/db-restore.sh <backup> --yes
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

if [ "${1:-}" = "--help" ] || [ "${1:-}" = "-h" ]; then
    echo "Usage: scripts/db-restore.sh <backup-file> --yes"
    echo "Reads DCMS_DATABASE_URL / DCMS_DB_* from .env or the environment."
    exit 0
fi

CONFIRMED=0
BACKUP=""
for arg in "$@"; do
    case "$arg" in
        --yes|--force|-y) CONFIRMED=1 ;;
        -*) echo "db-restore: unknown option $arg" >&2; exit 2 ;;
        *) if [ -z "$BACKUP" ]; then BACKUP="$arg"; else echo "db-restore: unexpected argument $arg" >&2; exit 2; fi ;;
    esac
done

[ "$CONFIRMED" -eq 1 ] || {
    echo "db-restore: destructive restore. Rerun with --yes after verifying the backup file." >&2
    exit 1
}
[ -n "$BACKUP" ] || {
    echo "db-restore: missing backup file. Usage: scripts/db-restore.sh <backup> --yes" >&2
    exit 2
}
[ -f "$BACKUP" ] || {
    echo "db-restore: backup file not found: $BACKUP" >&2
    exit 1
}

if [ -f .env ]; then
    set -a
    # shellcheck disable=SC1091
    . ./.env
    set +a
fi

find_pg_restore() {
    if [ -n "${DCMS_PG_BIN:-}" ]; then
        if [ -x "$DCMS_PG_BIN/pg_restore.exe" ]; then
            printf '%s' "$DCMS_PG_BIN/pg_restore.exe"; return 0
        fi
        if [ -x "$DCMS_PG_BIN/pg_restore" ]; then
            printf '%s' "$DCMS_PG_BIN/pg_restore"; return 0
        fi
    fi
    if command -v pg_restore >/dev/null 2>&1; then
        local found
        found="$(command -v pg_restore)"
        if [ -x "$found.exe" ]; then found="$found.exe"; fi
        printf '%s' "$found"; return 0
    fi
    return 1
}

PG_RESTORE="$(find_pg_restore || true)"
[ -n "$PG_RESTORE" ] || {
    echo "db-restore: pg_restore was not found. Install PostgreSQL client tools or set DCMS_PG_BIN." >&2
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
        echo "db-restore: DCMS_DATABASE_URL or DCMS_DB_PASSWORD is required." >&2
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

echo "db-restore: dropping and restoring objects from $BACKUP"
if ! "$PG_RESTORE" --clean --if-exists --no-owner --no-privileges --no-password \
    --dbname "$DB_URL" "$BACKUP"; then
    echo "db-restore: pg_restore failed. The database may be partially restored." >&2
    exit 1
fi
echo "db-restore: restore completed."
