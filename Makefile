# DCMS task runner. CMake owns the build; make exposes the workflow.
# GNU Make 4+ on Linux, macOS, and MSYS2/Git Bash on Windows.

SHELL := /bin/sh
.DEFAULT_GOAL := help

PRESET ?= dev
BUILD_DIR := build/$(PRESET)
PREFIX ?= dist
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
	db-up db-down db-logs docs docs-dev docs-preview e2e smoke extended screenshots \
	lint format doctor install package release clean distclean security

help:
	@printf '%s\n' \
	  'DCMS tasks:' \
	  '  make              Build the server, tests, and browser assets' \
	  '  make build        Same as make' \
	  '  make compile      Build C++ binaries only' \
	  '  make assets       Build the TypeScript/ES5 browser assets' \
	  '  make test         Build and run CTest' \
	  '  make run          Build and start the server on DCMS_LISTEN_PORT' \
	  '  make bootstrap    Setup, start Docker PostgreSQL, migrate, seed, build' \
	  '  make migrate      Apply database migrations with the built server' \
	  '  make seed         Load development seed data (refuses production)' \
	  '  make db-up        Start the Compose PostgreSQL service' \
	  '  make docs         Build the VitePress documentation site' \
	  '  make e2e          Run the Playwright browser suite' \
	  '  make lint         Lint frontend sources' \
	  '  make format       Format C++ and frontend sources' \
	  '  make doctor       Print toolchain and configuration status' \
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

dev: run

migrate: compile
	$(SERVER) --migrate

seed: compile
	$(SERVER) --seed-dev

bootstrap: setup
	$(MAKE) db-up
	$(MAKE) migrate
	$(MAKE) seed
	@printf '\nReady. Start the server with: make run\n'

db-up:
	@test -f .env || { printf 'Missing .env. Run: make setup\n' >&2; exit 1; }
	docker compose up -d --wait db

db-down:
	docker compose stop db

db-logs:
	docker compose logs -f db

docs:
	cd docs-site && pnpm install --frozen-lockfile && pnpm build

docs-dev:
	cd docs-site && pnpm install --frozen-lockfile && pnpm dev

docs-preview: docs
	cd docs-site && pnpm preview

e2e:
	pnpm exec playwright test

smoke:
	python scripts/smoke-test.py

extended:
	python scripts/extended-test.py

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
	rm -rf frontend/public/css/app.css node_modules docs-site/node_modules

setup:
	@if [ ! -f .env ]; then cp .env.example .env; printf 'Created .env from .env.example\n'; fi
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
	@printf '\nNext: make db-up (Docker) or create the database in .env, then make migrate seed run\n'
