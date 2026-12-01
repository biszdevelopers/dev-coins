# Changelog

All notable changes to this project will be documented in this file.

The format is based on Keep a Changelog, and this project adheres to Semantic
Versioning when it begins publishing releases.

## [Unreleased]

### Added

- Initial documentation set: architecture, economic model, monetary
  constitution, governance, privacy and data protection, legal safeguards,
  threat model, classroom mode, development guide, decision records, known
  limitations, and next steps.
- C++17 CMake project with Drogon, PostgreSQL, OpenSSL, libsodium, and
  GoogleTest wiring.
- Server entry point with configuration loading, database initialization,
  static frontend serving, health route, migration command, and development
  seed.
- Domain and application source for money, ledger rules and posting, voting,
  valuation, matching, index math, audit chain writing and verification,
  authentication context, sessions, and Argon2id/TOTP helpers.
- PostgreSQL migrations 001 through 004, including the initial schema, role
  seed, bounty claim fields, and an opening-reference setting.
- TypeScript 5.9.3 frontend compiled to ES5 with Rollup, plus HTML and CSS.
- Operations scripts, Docker files, backup/restore helpers, and CI/security
  workflow definitions.
- `dcms.ps1` helper for setup, doctor, build, test, format, lint, dev, package,
  and database commands.

### Changed

- Nothing yet.

### Fixed

- Nothing yet.

### Security

- Nothing yet. No security review has been completed.
