#!/usr/bin/env bash
# Container entrypoint: optionally apply migrations, then start dcms-server.
set -euo pipefail

APP_DIR="${DCMS_APP_DIR:-/app}"
PSQL="${DCMS_PSQL:-psql}"
SERVER_BIN="${DCMS_SERVER_BIN:-dcms-server}"
if [ -z "${DCMS_MIGRATIONS_DIR:-}" ]; then
    if [ -n "${DCMS_DATABASE_PATH:-}" ]; then
        export DCMS_MIGRATIONS_DIR="$APP_DIR/database/migrations-sqlite"
    else
        export DCMS_MIGRATIONS_DIR="$APP_DIR/database/migrations-postgres"
    fi
fi

psql_url() {
    "$PSQL" -X -q -w -v ON_ERROR_STOP=1 --dbname "$DCMS_DATABASE_URL" "$@"
}

migration_applied() {
    local filename="$1"
    local base prefix list has_table has_version result
    base="$(basename "$filename" .sql)"
    prefix="${base%%_*}"
    list="'${filename}','${base}','${prefix}'"
    has_table="$(psql_url -tA -c "SELECT to_regclass('public.schema_migrations') IS NOT NULL;")"
    if [ "$has_table" != "t" ] && [ "$has_table" != "true" ]; then
        return 1
    fi
    has_version="$(psql_url -tA -c "SELECT EXISTS (SELECT 1 FROM information_schema.columns WHERE table_schema = 'public' AND table_name = 'schema_migrations' AND column_name = 'version');")"
    if [ "$has_version" != "t" ] && [ "$has_version" != "true" ]; then
        echo "schema_migrations exists but has no version column; refusing to guess applied migrations." >&2
        exit 1
    fi
    result="$(psql_url -tA -c "SELECT 1 FROM schema_migrations WHERE version IN (${list}) LIMIT 1;")"
    [ "$result" = "1" ]
}

run_migrations() {
    if [ -n "${DCMS_DATABASE_PATH:-}" ]; then
        echo "Applying SQLite migrations..."
        mkdir -p "$(dirname "$DCMS_DATABASE_PATH")"
        "$SERVER_BIN" --migrate
        return
    fi
    [ -n "${DCMS_DATABASE_URL:-}" ] || {
        echo "DCMS_DATABASE_URL or DCMS_DATABASE_PATH is required when DCMS_RUN_MIGRATIONS is enabled." >&2
        exit 1
    }
    echo "Waiting for the database..."
    local ready=0 i
    for i in $(seq 1 60); do
        if psql_url -tA -c 'SELECT 1;' >/dev/null 2>&1; then
            ready=1
            break
        fi
        sleep 1
    done
    if [ "$ready" -ne 1 ]; then
        echo "Database did not become reachable within 60 seconds." >&2
        exit 1
    fi

    # The server's migration runner records versions in the same transaction
    # and is the single source of truth for schema changes.
    "$SERVER_BIN" --migrate
}

case "${DCMS_RUN_MIGRATIONS:-0}" in
    1|true|TRUE|yes|YES) run_migrations ;;
esac

exec "$SERVER_BIN"
