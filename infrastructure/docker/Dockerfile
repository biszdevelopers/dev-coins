# syntax=docker/dockerfile:1
# Multi-stage image for the DCMS server and static frontend.
# Build: docker build -f infrastructure/docker/Dockerfile -t dcms:local .
# Not tested in this repository's development environment; see infrastructure/README.md.

FROM node:24-bookworm-slim AS frontend
ARG PNPM_VERSION=12.14.0
WORKDIR /src
RUN npm install --global "pnpm@${PNPM_VERSION}"
COPY . .
RUN if [ -f package.json ]; then \
        if [ -f pnpm-lock.yaml ]; then pnpm install --frozen-lockfile; else pnpm install --no-frozen-lockfile; fi \
        && pnpm run build; \
    elif [ -f frontend/package.json ]; then \
        cd frontend \
        && if [ -f pnpm-lock.yaml ]; then pnpm install --frozen-lockfile; else pnpm install --no-frozen-lockfile; fi \
        && pnpm run build; \
    else \
        echo "No package.json found for the frontend build" >&2; exit 1; \
    fi \
    && pnpm --dir docs install --frozen-lockfile \
    && pnpm run build:docs

FROM ubuntu:24.04 AS build
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        ninja-build \
        git \
        pkg-config \
        ca-certificates \
        libpq-dev \
        libsqlite3-dev \
        libsodium-dev \
        libssl-dev \
        libjsoncpp-dev \
        uuid-dev \
        zlib1g-dev \
        libbrotli-dev \
        libc-ares-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY . .
RUN cmake -S . -B build/release -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DDCMS_BUILD_TESTS=OFF \
        -DDCMS_FETCH_DROGON=ON \
    && cmake --build build/release --target dcms-server --parallel

FROM ubuntu:24.04 AS runtime
ENV DEBIAN_FRONTEND=noninteractive
# `postgresql-client` supplies psql (v16 on Ubuntu 24.04) for the entrypoint
# readiness checks. Its pg_dump/pg_restore are v16 and cannot back up
# PostgreSQL 18: use the db container or host postgresql-client-18 for dumps.
# `sqlite3` provides the documented online SQLite VACUUM INTO backup.
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates \
        curl \
        postgresql-client \
        sqlite3 \
        libstdc++6 \
        libpq5 \
        libsqlite3-0 \
        libsodium23 \
        libssl3t64 \
        libjsoncpp25 \
        libuuid1 \
        zlib1g \
        libbrotli1 \
        libc-ares2 \
    && rm -rf /var/lib/apt/lists/*

RUN useradd --system --uid 10001 --create-home --home-dir /var/lib/dcms dcms \
    && mkdir -p /app /backups /var/lib/dcms/runtime-data \
    && chown -R dcms:dcms /app /backups /var/lib/dcms

WORKDIR /app
COPY --from=build /src/build/release/dcms-server /usr/local/bin/dcms-server
COPY --from=build /src/database/migrations-postgres /app/database/migrations-postgres
COPY --from=build /src/database/migrations-sqlite /app/database/migrations-sqlite
COPY --from=build /src/content /app/content
COPY --from=frontend /src/frontend/public /app/frontend/public
COPY --from=frontend /src/frontend/guide-admin /app/frontend/guide-admin
COPY infrastructure/docker/entrypoint.sh /usr/local/bin/dcms-entrypoint
RUN chmod 0755 /usr/local/bin/dcms-entrypoint /usr/local/bin/dcms-server \
    && chown -R dcms:dcms /app

USER dcms
ENV DCMS_ENV=production \
    DCMS_LISTEN_ADDRESS=0.0.0.0 \
    DCMS_LISTEN_PORT=8080 \
    DCMS_RUN_MIGRATIONS=0 \
    DCMS_EVIDENCE_ROOT=/var/lib/dcms/runtime-data
EXPOSE 8080
VOLUME ["/backups", "/var/lib/dcms"]
HEALTHCHECK --interval=30s --timeout=5s --start-period=20s --retries=3 \
    CMD curl -fsS "http://127.0.0.1:${DCMS_LISTEN_PORT}/api/v1/health" || exit 1
ENTRYPOINT ["/usr/local/bin/dcms-entrypoint"]

