# DCMS task runner. CMake owns the build; make exposes the workflow.
# GNU Make 4+ on Linux, macOS, and MSYS2/Git Bash on Windows.

SHELL := /bin/sh
.DEFAULT_GOAL := help

PRESET ?= dev
BUILD_DIR := build/$(PRESET)
PREFIX ?= dist
DB_DIR ?= .local/pgdata
DB_LOG ?= .local/postgres.log
# Resolve PostgreSQL server binaries: DCMS_PG_BIN, pg_config, PATH, then common
# Windows install locations. Kept on one line so recipes can embed it.
PG_BIN_SH = pgbin="$${DCMS_PG_BIN:-}"; if [ -z "$$pgbin" ] || { [ ! -x "$$pgbin/initdb" ] && [ ! -x "$$pgbin/initdb.exe" ]; }; then candidate=$$(pg_config --bindir 2>/dev/null || true); if [ -n "$$candidate" ] && { [ -x "$$candidate/initdb" ] || [ -x "$$candidate/initdb.exe" ]; }; then pgbin="$$candidate"; fi; fi; if [ -z "$$pgbin" ] || { [ ! -x "$$pgbin/initdb" ] && [ ! -x "$$pgbin/initdb.exe" ]; }; then candidate=$$(command -v initdb 2>/dev/null || true); if [ -n "$$candidate" ]; then pgbin=$$(dirname "$$candidate"); fi; fi; if [ -z "$$pgbin" ] || { [ ! -x "$$pgbin/initdb" ] && [ ! -x "$$pgbin/initdb.exe" ]; }; then for candidate in "/c/Program Files/PostgreSQL"/*/bin; do if [ -x "$$candidate/initdb.exe" ]; then pgbin="$$candidate"; break; fi; done; fi; suffix=""; if [ -n "$$pgbin" ] && [ -x "$$pgbin/initdb.exe" ]; then suffix=".exe"; fi;
EXE := $(if $(filter Windows_NT,$(OS)),.exe,)
SERVER := $(BUILD_DIR)/dcms-server$(EXE)
SIM := $(BUILD_DIR)/dcms-sim$(EXE)

CMAKE_FLAGS :=
ifneq ($(strip $(CMAKE_PREFIX_PATH)),)
CMAKE_FLAGS += -DCMAKE_PREFIX_PATH=$(CMAKE_PREFIX_PATH)
endif
ifeq ($(OS),Windows_NT)
  ifeq ($(strip $(CMAKE_PREFIX_PATH)),)
    ifneq ($(wildcard C:/msys64/ucrt64/include/sodium.h),)
      CMAKE_FLAGS += -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64
    endif
  endif
endif

.PHONY: help all build compile assets test check run dev migrate seed bootstrap \
	db-init db-start db-stop db-status db-reset db-up db-down db-logs docs \
	sqlite-migrate sqlite-seed dev-sqlite \
	docs-dev docs-preview e2e smoke extended archive buildlab buildlab-authoring \
	aisubsidy lifecycle atlas atlas-authoring evidence governance treasury printing \
	sanctions community profiles abuse content-proposals evidence-retention db-integrity services asset-lifecycle penalties suspensions defence verification load restore-drill screenshots lint format doctor content install package release clean \
	distclean security db-tui

help:
	@printf '%s\n' \
	  'DCMS tasks:' \
	  '  make              Build the server, tests, and browser assets' \
	  '  make build        Same as make' \
	  '  make dev          One command: setup, database, migrate, seed, build, run' \
	  '  make compile      Build C++ binaries only' \
	  '  make assets       Build the TypeScript/ES5 browser assets' \
	  '  make test         Build and run CTest' \
	  '  make run          Start the server on DCMS_LISTEN_PORT' \
	  '  make bootstrap    Setup, initialize PostgreSQL, migrate, seed, build' \
	  '  make migrate      Apply database migrations with the built server' \
	  '  make seed         Load development seed data (refuses production)' \
	  '  make db-tui       Interactive member, admin and role database TUI' \
	  '  make db-init      Create and start the project-local PostgreSQL cluster' \
	  '  make db-start     Start an existing local cluster' \
	  '  make db-stop      Stop the local cluster' \
	  '  make db-status    Show local cluster readiness' \
	  '  make db-reset     Drop and recreate the database (FORCE=1 required)' \
	  '  make db-up        Start the Compose PostgreSQL service (Docker)' \
	  '  make docs         Build the VitePress documentation site' \
	  '  make e2e          Run the Playwright browser suite' \
	  '  make archive      Run XP, Archive, and card-market checks' \
	  '  make buildlab     Run Build Lab engine and API checks' \
	  '  make buildlab-authoring Run Build Lab authoring and preview checks' \
	  '  make aisubsidy    Run AI subsidy pricing and settlement checks' \
	  '  make lifecycle    Run invitation, registration, and recovery checks' \
	  '  make atlas        Run Atlas campaign and challenge checks' \
	  '  make atlas-authoring Run Atlas authoring and publication checks' \
	  '  make evidence     Run evidence upload and review checks' \
	  '  make governance   Run governance deadline and effective-date checks' \
	  '  make treasury     Run procurement, budget, and shop checks' \
	  '  make printing     Run print edition and fulfillment checks' \
	  '  make sanctions    Run sanction proposal, appeal, and expiry checks' \
	  '  make community    Run community objective progress and settlement checks' \
	  '  make profiles     Run profile privacy and mastery checks' \
	  '  make abuse        Run abuse signal detection and review checks' \
	  '  make content-proposals  Run member content proposal and bounty checks' \
	  '  make evidence-retention  Run scanner adapter and retention collection checks' \
	  '  make services     Run service listing, escrow, and dispute checks' \
	  '  make asset-lifecycle  Run asset custody and disposal checks' \
	  '  make penalties    Run sanction penalty and refund checks' \
	  '  make suspensions  Run deadline suspension checks' \
	  '  make defence      Run demonstration and defence checks' \
	  '  make verification Run software verification record checks' \
	  '  make load         Measure an authenticated read load' \
	  '  make restore-drill  Restore a dump and start a second server' \
	  '  make content      Load Build Lab scenarios from content/' \
	  '  make smoke        Run the API smoke and security suite' \
	  '  make lint         Lint frontend sources' \
	  '  make format       Format C++ and frontend sources' \
	  '  make doctor       Print toolchain, database, and configuration status' \
	  '  make package      Build, install into dist/, and create a tarball' \
	  '  make clean        Remove build output'

all: build

build: compile assets

compile:
	cmake --preset $(PRESET) $(CMAKE_FLAGS)
	cmake --build --preset $(PRESET) --parallel

assets:
	@test -d node_modules || pnpm install --frozen-lockfile
	pnpm build

test: compile
	ctest --test-dir $(BUILD_DIR) --output-on-failure

check: test

run: build
	$(SERVER)

dev: setup db-init
	$(MAKE) compile
	$(MAKE) assets
	$(MAKE) migrate
	$(MAKE) seed
	@printf '\nStarting DCMS on the configured listener...\n'
	$(SERVER)

migrate: compile
	$(SERVER) --migrate

seed: compile
	$(SERVER) --seed-dev

db-tui: compile
	pnpm db:tui

SQLITE_DB ?= runtime-data/dcms.db

sqlite-migrate: compile
	DCMS_DATABASE_PATH="$(SQLITE_DB)" $(SERVER) --migrate

sqlite-seed: compile
	DCMS_DATABASE_PATH="$(SQLITE_DB)" $(SERVER) --seed-dev

dev-sqlite: compile
	DCMS_DATABASE_PATH="$(SQLITE_DB)" $(SERVER)

bootstrap: setup db-init
	$(MAKE) compile
	$(MAKE) assets
	$(MAKE) migrate
	$(MAKE) seed
	@printf '\nReady. Start the server with: make run\n'

db-init:
	@test -f .env || { printf 'Missing .env. Run: make setup\n' >&2; exit 1; }
	@set -e; \
	umask 077; \
	port_override="$${DCMS_DB_PORT:-}"; . ./.env; if [ -n "$$port_override" ]; then DCMS_DB_PORT="$$port_override"; fi; \
	[ "$${DCMS_ENV:-development}" != "production" ] || { printf 'Refusing to create a local cluster in production.\n' >&2; exit 1; }; \
	$(PG_BIN_SH) \
	if [ -z "$$pgbin" ] || { [ ! -x "$$pgbin/initdb" ] && [ ! -x "$$pgbin/initdb.exe" ]; }; then \
	  printf 'PostgreSQL initdb was not found.\n' >&2; \
	  printf 'Install PostgreSQL, add its bin directory to PATH, or set DCMS_PG_BIN in .env.\n' >&2; \
	  exit 1; \
	fi; \
	port="$${DCMS_DB_PORT:-55432}"; \
	user="$${DCMS_DB_USER:-dcms}"; \
	db="$${DCMS_DB_NAME:-dcms}"; \
	export PGPASSWORD="$$DCMS_DB_PASSWORD"; \
	if "$$pgbin/pg_isready$$suffix" -h 127.0.0.1 -p "$$port" >/dev/null 2>&1; then \
	  if ! "$$pgbin/psql$$suffix" -h 127.0.0.1 -p "$$port" -U "$$user" -d postgres -tAc "SELECT 1" >/dev/null 2>&1; then \
	    printf 'PostgreSQL is already running on 127.0.0.1:%s, but role "%s" cannot sign in.\n' "$$port" "$$user" >&2; \
	    printf 'Point DCMS_DATABASE_URL at a usable database, or create the role and database on that server.\n' >&2; \
	    exit 1; \
	  fi; \
	  if ! "$$pgbin/psql$$suffix" -h 127.0.0.1 -p "$$port" -U "$$user" -d postgres -tAc \
	    "SELECT 1 FROM pg_database WHERE datname = '$$db'" | grep -q 1; then \
	    "$$pgbin/createdb$$suffix" -h 127.0.0.1 -p "$$port" -U "$$user" "$$db"; \
	  fi; \
	  printf 'PostgreSQL ready: postgresql://%s@127.0.0.1:%s/%s (existing server)\n' "$$user" "$$port" "$$db"; \
	  exit 0; \
	fi; \
	mkdir -p .local; \
	if [ ! -f "$(DB_DIR)/PG_VERSION" ]; then \
	  printf 'Initializing PostgreSQL cluster in $(DB_DIR)...\n'; \
	  trap 'rm -f .local/.pgpass-init' EXIT; \
	  printf '%s\n' "$$DCMS_DB_PASSWORD" > .local/.pgpass-init; \
	  "$$pgbin/initdb$$suffix" -D "$(DB_DIR)" -U "$$user" --auth=scram-sha-256 \
	    --pwfile=.local/.pgpass-init --encoding=UTF8 --locale=C >/dev/null; \
	  rm -f .local/.pgpass-init; \
	fi; \
	if ! "$$pgbin/pg_ctl$$suffix" -D "$(DB_DIR)" status >/dev/null 2>&1; then \
	  printf 'Starting PostgreSQL on 127.0.0.1:%s...\n' "$$port"; \
	  "$$pgbin/pg_ctl$$suffix" -D "$(DB_DIR)" -l "$(DB_LOG)" \
	    -o "-p $$port -h 127.0.0.1" start >/dev/null 2>&1; \
	fi; \
	export PGPASSWORD="$$DCMS_DB_PASSWORD"; \
	for i in $$(seq 1 30); do \
	  "$$pgbin/pg_isready$$suffix" -h 127.0.0.1 -p "$$port" -U "$$user" >/dev/null 2>&1 && break; \
	  sleep 1; \
	done; \
	if ! "$$pgbin/psql$$suffix" -h 127.0.0.1 -p "$$port" -U "$$user" -d postgres -tAc "SELECT 1" >/dev/null 2>&1; then \
	  printf 'The local cluster is running but role "%s" cannot sign in.\n' "$$user" >&2; \
	  printf 'This usually means .local/pgdata was initialized with a different superuser.\n' >&2; \
	  printf 'Repair it by creating the role as an existing superuser, then rerun make db-init.\n' >&2; \
	  exit 1; \
	fi; \
	if ! "$$pgbin/psql$$suffix" -h 127.0.0.1 -p "$$port" -U "$$user" -d postgres -tAc \
	  "SELECT 1 FROM pg_database WHERE datname = '$$db'" | grep -q 1; then \
	  "$$pgbin/createdb$$suffix" -h 127.0.0.1 -p "$$port" -U "$$user" "$$db"; \
	fi; \
	printf 'PostgreSQL ready: postgresql://%s@127.0.0.1:%s/%s\n' "$$user" "$$port" "$$db"

db-start: db-init

db-stop:
	@set -e; \
	if [ -f .env ]; then . ./.env; fi; \
	$(PG_BIN_SH) \
	if [ -f "$(DB_DIR)/PG_VERSION" ] && [ -n "$$pgbin" ] && [ -x "$$pgbin/pg_ctl$$suffix" ]; then \
	  "$$pgbin/pg_ctl$$suffix" -D "$(DB_DIR)" stop -m fast >/dev/null 2>&1 && printf 'PostgreSQL stopped.\n'; \
	else \
	  printf 'No local cluster at $(DB_DIR).\n'; \
	fi

db-status:
	@set -e; \
	port_override="$${DCMS_DB_PORT:-}"; if [ -f .env ]; then . ./.env; fi; if [ -n "$$port_override" ]; then DCMS_DB_PORT="$$port_override"; fi; \
	$(PG_BIN_SH) \
	port="$${DCMS_DB_PORT:-55432}"; \
	if [ -n "$$pgbin" ] && [ -x "$$pgbin/pg_isready$$suffix" ] && \
	  "$$pgbin/pg_isready$$suffix" -h 127.0.0.1 -p "$$port" >/dev/null 2>&1; then \
	  printf 'PostgreSQL is accepting connections on 127.0.0.1:%s.\n' "$$port"; \
	else \
	  printf 'PostgreSQL is not accepting connections on 127.0.0.1:%s.\n' "$$port"; \
	  exit 1; \
	fi

db-reset:
	@test "$(FORCE)" = "1" || { printf 'db-reset deletes the database. Rerun: make db-reset FORCE=1\n' >&2; exit 1; }
	@set -e; \
	. ./.env; \
	$(PG_BIN_SH) \
	[ -n "$$pgbin" ] || { printf 'PostgreSQL client tools were not found. Set DCMS_PG_BIN.\n' >&2; exit 1; }; \
	port="$${DCMS_DB_PORT:-55432}"; \
	user="$${DCMS_DB_USER:-dcms}"; \
	db="$${DCMS_DB_NAME:-dcms}"; \
	export PGPASSWORD="$$DCMS_DB_PASSWORD"; \
	"$$pgbin/dropdb$$suffix" -h 127.0.0.1 -p "$$port" -U "$$user" --if-exists "$$db"; \
	"$$pgbin/createdb$$suffix" -h 127.0.0.1 -p "$$port" -U "$$user" "$$db"; \
	printf 'Database recreated. Run: make migrate seed\n'

db-up:
	@test -f .env || { printf 'Missing .env. Run: make setup\n' >&2; exit 1; }
	docker compose up -d --wait db

db-down:
	docker compose stop db

db-logs:
	docker compose logs -f db

docs:
	cd docs && pnpm install --frozen-lockfile && pnpm build

docs-dev:
	cd docs && pnpm install --frozen-lockfile && pnpm dev

docs-preview: docs
	cd docs && pnpm preview

e2e:
	pnpm exec playwright test

smoke:
	python scripts/smoke-test.py

extended:
	python scripts/extended-test.py

archive:
	python scripts/archive-test.py

buildlab:
	python scripts/buildlab-test.py

buildlab-authoring:
	python scripts/buildlab-authoring-test.py

aisubsidy:
	python scripts/ai-subsidy-test.py

lifecycle:
	python scripts/member-lifecycle-test.py

atlas:
	python scripts/atlas-test.py

atlas-authoring:
	python scripts/atlas-authoring-test.py

evidence:
	python scripts/evidence-test.py

governance:
	python scripts/governance-timers-test.py

treasury:
	python scripts/treasury-test.py

printing:
	python scripts/printing-test.py

sanctions:
	python scripts/sanctions-test.py

community:
	python scripts/community-objectives-test.py

profiles:
	python scripts/profiles-test.py

abuse:
	python scripts/abuse-flags-test.py

content-proposals:
	python scripts/content-proposals-test.py

evidence-retention:
	python scripts/evidence-retention-test.py

db-integrity:
	python tests/integration/db_integrity_test.py

services:
	python scripts/services-test.py

asset-lifecycle:
	python scripts/asset-lifecycle-test.py

penalties:
	python scripts/penalties-test.py

suspensions:
	python scripts/deadline-suspensions-test.py

defence:
	python scripts/defence-test.py

verification:
	python scripts/verification-test.py

load:
	python scripts/load-test.py

restore-drill:
	python scripts/restore-drill.py

content: compile
	$(SERVER) --load-content

screenshots:
	node scripts/capture-screenshots.mjs

lint:
	@test -d node_modules || pnpm install --frozen-lockfile
	pnpm lint

format:
	@if command -v clang-format >/dev/null 2>&1; then \
	  git ls-files '*.cpp' '*.h' | xargs clang-format -i; \
	else \
	  printf 'clang-format not found; C++ formatting skipped\n'; \
	fi
	pnpm format

doctor:
	@printf 'cmake:    '; cmake --version | head -n 1
	@printf 'ninja:    '; ninja --version
	@printf 'c++:      '; c++ --version | head -n 1
	@printf 'pg_config:'; pg_config --version 2>/dev/null || printf ' missing\n'
	@printf 'node:     '; node --version 2>/dev/null || printf 'missing\n'
	@printf 'pnpm:     '; pnpm --version 2>/dev/null || printf 'missing\n'
	@printf 'docker:   '; docker --version 2>/dev/null || printf 'missing (optional)\n'
	@test -f .env && printf '.env:     present\n' || printf '.env:     missing (run make setup)\n'
	@if [ -f .env ]; then \
	  . ./.env; \
	  dburl=$$(printf '%s' "$${DCMS_DATABASE_URL}" | tr -d '\r'); \
	  pgbin=$$(pg_config --bindir 2>/dev/null || true); \
	  psqlbin="$$pgbin/psql"; \
	  if [ -x "$$psqlbin.exe" ]; then psqlbin="$$psqlbin.exe"; fi; \
	  if [ -z "$$pgbin" ] || [ ! -x "$$psqlbin" ]; then \
	    printf 'database: psql not found (install PostgreSQL or set DCMS_PG_BIN)\n'; \
	  elif "$$psqlbin" "$$dburl" -tAc 'SELECT 1' >/dev/null 2>&1; then \
	    printf 'database: reachable\n'; \
	    "$$psqlbin" "$$dburl" -tAc "SELECT 'schema:   ' || version FROM schema_migrations ORDER BY applied_at DESC LIMIT 1" 2>/dev/null || true; \
	  else \
	    printf 'database: unreachable (run make db-init, or check DCMS_DATABASE_URL)\n'; \
	  fi; \
	fi

install: build
	cmake --install $(BUILD_DIR) --prefix $(PREFIX) --component dcms

package:
	$(MAKE) build PRESET=release
	rm -rf $(PREFIX)
	cmake --install build/release --prefix $(PREFIX) --component dcms
	cd build/release && cpack --config CPackConfig.cmake

release:
	$(MAKE) build PRESET=release

security:
	bash scripts/secret-scan.sh

clean:
	rm -rf build dist

distclean: clean
	rm -rf frontend/build frontend/public/assets/app.js frontend/public/assets/login.js
	rm -rf frontend/public/css/app.css node_modules docs/node_modules docs/.vitepress/cache docs/.vitepress/dist

setup:
	@umask 077; if [ ! -f .env ]; then cp .env.example .env; printf 'Created .env from .env.example\n'; fi; chmod 600 .env 2>/dev/null || true
	@tr -d '\r' < .env > .env.tmp && mv .env.tmp .env && chmod 600 .env 2>/dev/null || true
	@if grep -q '^DCMS_DB_PASSWORD=replace-' .env; then \
	  pw=$$(openssl rand -hex 16 2>/dev/null || python3 -c 'import secrets;print(secrets.token_hex(16))' 2>/dev/null || python -c 'import secrets;print(secrets.token_hex(16))'); \
	  [ -n "$$pw" ] || { printf 'Install openssl or python to generate a database password\n' >&2; exit 1; }; \
	  awk -v pw="$$pw" '/^DCMS_DB_PASSWORD=/{print "DCMS_DB_PASSWORD=" pw; next} /^DCMS_DATABASE_URL=/{sub(/replace-with-local-db-password/, pw)} {print}' .env > .env.tmp && mv .env.tmp .env; \
	  printf 'Generated DCMS_DB_PASSWORD\n'; \
	fi
	@if grep -q '^DCMS_MFA_KEY=replace-' .env; then \
	  key=$$(openssl rand -hex 32 2>/dev/null || python3 -c 'import secrets;print(secrets.token_hex(32))' 2>/dev/null || python -c 'import secrets;print(secrets.token_hex(32))'); \
	  [ -n "$$key" ] || { printf 'Install openssl or python to generate DCMS_MFA_KEY\n' >&2; exit 1; }; \
	  awk -v key="$$key" '/^DCMS_MFA_KEY=/{print "DCMS_MFA_KEY=" key; next} {print}' .env > .env.tmp && mv .env.tmp .env; \
	  printf 'Generated DCMS_MFA_KEY\n'; \
	fi
	@test -d node_modules || pnpm install --frozen-lockfile
	@printf '\nNext: make db-init (local PostgreSQL) or make db-up (Docker), then make migrate seed run\n'
