# Contributing to DCMS

DCMS is an Apache-2.0 project. Contributions are welcome under the rules below.
The repository is under active implementation; some documents describe planned
behavior. Read [DEVELOPMENT.md](docs/development/DEVELOPMENT.md) before
starting.

## 1. Before you start

- Open or reference an issue for non-trivial work.
- For a security issue, do not open a public issue. Follow
  [SECURITY.md](SECURITY.md).
- For a monetary policy or governance change, discuss it with the DMC or the
  maintainers first. Code alone does not change policy.
- Keep changes small and focused. A pull request that mixes formatting,
  refactoring, and behavior is hard to review.

### Clone the repository

Read-only clone:

```bash
git clone https://github.com/biszdevelopers/dev-coins.git
cd dev-coins
```

For a contribution, fork the repository on GitHub (or `gh repo fork
biszdevelopers/dev-coins --clone`), create a short-lived branch, and push the
branch to your fork. Do not push directly to the upstream `main` branch.

```bash
git switch -c fix-session-expiry
```

Build, test, and run instructions for a source checkout are in
[Source checkout](docs/development/SOURCE_CHECKOUT.md).

## 2. Developer Certificate of Origin

Every commit must be signed off with the Developer Certificate of Origin,
version 1.1:

```
Developer Certificate of Origin
Version 1.1

Copyright (C) 2004, 2006 The Linux Foundation and its contributors.

Everyone is permitted to copy and distribute verbatim copies of this
license document, but changing it is not allowed.

Developer's Certificate of Origin 1.1

By making a contribution to this project, I certify that:

(a) The contribution was created in whole or in part by me and I
    have the right to submit it under the open source license
    indicated in the file; or

(b) The contribution is based upon previous work that, to the best
    of my knowledge, is covered under an appropriate open source
    license and I have the right under that license to submit that
    work with modifications, whether created in whole or in part
    by me, under the same open source license (unless I am
    permitted to submit under a different license), as indicated
    in the file; or

(c) The contribution was provided directly to me by some other
    person who certified (a), (b) or (c) and I have not modified
    it.

(d) I understand and agree that this project and the contribution
    are public and that a record of the contribution (including all
    personal information I submit with it, including my sign-off) is
    maintained indefinitely and may be redistributed consistent with
    this project or the open source license(s) involved.
```

Sign off with:

```powershell
git commit -s -m "Add ledger posting validation"
```

The sign-off is a line in the commit message:

```
Signed-off-by: Your Name <your.email@example.com>
```

Use your real name and a reachable address. Do not sign off on someone else's
behalf.

## 3. Coding standards

### C++

- C++17, no compiler extensions.
- Four spaces, braces on their own lines, `namespace dcms`.
- RAII and clear ownership. Avoid raw owning pointers.
- No floating point for money. Use integer minor units.
- No string-concatenated SQL. Parameterized queries only.
- Validate at trust boundaries. Trust internal invariants.
- Do not swallow errors. Fail closed.
- No `using namespace` in headers.
- Include what you use.
- Comments explain why, not what. Keep them short.
- Do not log secrets or full personal data.

### Database

- Snake case for tables and columns.
- `timestamptz` for timestamps.
- `organization_id` on every organization-owned table.
- Constraints for invariants that must never be violated.
- Append-only tables reject updates and deletes.
- Index known query paths.
- No cascading deletion of financial or audit records.

### TypeScript and browser

- Compile to ES5 for the current baseline.
- No framework. Small modules and explicit DOM updates.
- Use `XMLHttpRequest` unless a reviewed wrapper is added.
- Use `textContent` for untrusted text. Never assign untrusted strings to
  `innerHTML`.
- No `eval`, `new Function`, or string timers.
- No third-party scripts without a CSP and privacy review.
- Keep forms accessible: labels, focus states, keyboard operation, error text.
- Do not hide authorization logic in the client.

### Documentation

- ASCII punctuation only.
- State whether a component is present, partial, or planned.
- Distinguish policy from implementation.
- Link related documents.
- Do not invent endpoints, test results, certifications, or legal approvals.

## 4. Testing requirements

New non-trivial logic needs a test. Money, ledger, governance, matching, audit,
and authorization changes need tests that exercise edge cases, not only the
happy path.

Expected test areas:

- Money parse, format, overflow, negative values, and two-decimal limits.
- Ledger balance, supply invariants, non-negative member balances, reversal.
- Governance quorum, exact two-thirds, recusal, and evaluator requirements.
- Matching price-time priority, partial fills, self-trade prevention, escrow.
- Weighted median, stale detection, and Fisher chaining with known examples.
- Audit chain construction and tamper detection.
- Authorization matrix and cross-organization denial.
- Idempotency and duplicate execution.

Run the relevant build and tests before opening a pull request. Record what you
ran in the pull request. Do not claim the suite passes unless it ran on your
commit.

Current status: the test directories are not present yet. See
[KNOWN_LIMITATIONS.md](docs/development/KNOWN_LIMITATIONS.md). Add tests with
the first behavior you implement.

## 5. Migrations policy

1. Migrations are forward-only. Do not edit an applied migration.
2. Add a new ordered file using the existing naming pattern.
3. Wrap related statements in a transaction when PostgreSQL allows it.
4. Test on a copy of a realistic schema, not only an empty database.
5. Preserve organization scope and append-only rules.
6. Do not add cascading deletes to financial or audit records.
7. A destructive change needs a backup, a rollback plan, and a second reviewer.
8. A migration that changes money, thresholds, or audit behavior needs a
   reviewer with relevant experience.

## 6. No secrets, no real data

Do not commit:

- passwords, API keys, private keys, or session tokens;
- database connection strings with credentials;
- real student data, names, submissions, or complaints;
- production backups or logs;
- personal data from a live deployment.

Use environment variables or a secret store. Use synthetic fixtures for tests.
If you find a secret in the repository, report it privately and rotate it; do
not repeat it in a public issue.

## 7. Pull request checklist

- [ ] The change is focused and described.
- [ ] An issue is referenced for non-trivial work.
- [ ] Commits are signed off under the DCO.
- [ ] The build is warning-clean on the supported toolchain.
- [ ] Tests are added or updated, and the result is recorded.
- [ ] Money uses integer minor units.
- [ ] SQL is parameterized.
- [ ] Authorization is server-side and tested.
- [ ] Organization scope is enforced.
- [ ] Ledger invariants and audit events are preserved.
- [ ] A migration is included if the schema changes, and it is tested.
- [ ] No secrets or real personal data are included.
- [ ] Documentation is updated for behavior changes.
- [ ] The changelog is updated for user-visible changes.
- [ ] The threat model is updated for a new trust boundary or data flow.
- [ ] Security-sensitive changes have a reviewer who is not the author.
- [ ] UI changes include keyboard and target-browser checks.
- [ ] No claim of certification, test success, or legal approval is added
      without evidence.

## 8. Commit and review flow

1. Branch from the current main branch.
2. Keep commits focused and signed off.
3. Rebase or merge according to maintainer instruction.
4. Open a pull request with what changed, why, impact, and tests run.
5. Address review comments without force-pushing over active review unless
   asked.
6. A maintainer merges after approval. Do not merge your own security-sensitive
   change without a second reviewer.

## 9. Security disclosure

Do not report vulnerabilities in a public issue, pull request, or discussion.
Use the private contact process in [SECURITY.md](SECURITY.md). The current
contact is a placeholder that must be configured before deployment.

## 10. Code of conduct

Participation is governed by [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md).

## Related documents

- [Development](docs/development/DEVELOPMENT.md)
- [Architecture](docs/architecture/ARCHITECTURE.md)
- [Governance](docs/governance/GOVERNANCE.md)
- [Security policy](SECURITY.md)
- [Known limitations](docs/development/KNOWN_LIMITATIONS.md)
