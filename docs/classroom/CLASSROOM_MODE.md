# Classroom Mode

Classroom mode lets a teacher run a DCMS economy as a simulation for teaching
economics, governance, record-keeping, and software behavior. It is designed to
be an isolated `GAME_SIMULATION` organization, not a live economy.

The classroom CLI and seeded classroom workflow are implemented. The recorded
automated suites cover organization isolation at the API level, but they do not
run a full classroom exercise. Validate the flow on your instance before class
and record the result.

Related documents:

- [Architecture](../architecture/ARCHITECTURE.md)
- [Economic model](../economics/ECONOMIC_MODEL.md)
- [Governance](../governance/GOVERNANCE.md)
- [Data protection](../privacy/DATA_PROTECTION.md)
- [Privacy notice](../../PRIVACY.md)

## 1. What classroom mode is

- A separate organization with `deployment_profile = 'GAME_SIMULATION'`.
- Simulated DC, assets, auctions, transfers, and records.
- A sandbox for governance, bounties, valuation, and market behavior.
- A teaching tool for double-entry accounting and monetary policy.
- Clearly labeled as simulated in the interface and in exports.

## 2. What classroom mode is not

- It is not real money, a security, a deposit, or a redeemable claim.
- It is not a place for real financial or commodity transactions.
- It is not a way to disguise a real transaction as gameplay.
- It is not a gradebook, learning management system, or official student
  record system.
- It is not a compliance wrapper. COPPA, FERPA, state law, and school policy
  still apply to any real student data.

## 3. Isolation rules

1. Each class or club gets its own organization.
2. A simulation organization never shares a ledger, wallet, market, index, or
   audit chain with a live organization.
3. Simulated records carry `simulated = true` where the schema has the flag.
4. Simulated ledger transactions are excluded from live index calculations and
   live disclosures.
5. A simulation cannot be converted into a live organization by changing a
   flag. Moving to live requires a new organization and a new ledger.
6. The interface must show a persistent simulation banner.
7. Exports must state "SIMULATION" in the file name and header.
8. A live administrator must not use simulation records to satisfy a real
   obligation.
9. Cross-organization queries are denied even when both organizations belong to
   the same teacher.

## 4. Teacher setup

1. **Deploy or access a DCMS instance.** Confirm the operator, privacy contact,
   and retention policy. A production deployment requires the reviews in
   [SECURITY_STATUS.md](../../SECURITY_STATUS.md); do not use a loopback
   development server for real student data.
2. **Create the classroom organization.** Run the server command from the
   build output:

   ```bash
   ./dcms-server --create-classroom classroom-one "Classroom One"
   ```

   On Windows:

   ```powershell
   .\.build\dev\dcms-server.exe --create-classroom classroom-one "Classroom One"
   ```

   The slug must be 3 to 40 characters of lowercase letters, digits, and
   hyphens. The name must be 1 to 120 characters. The command creates a
   `GAME_SIMULATION` organization and records a `CLASSROOM_CREATED` audit
   event.
3. **Store the generated credentials.** The command prints a one-time teacher
   password and student password. The teacher account is `teacher` with
   `MEMBER`, `ADMIN`, `DMC_MEMBER`, `EVALUATOR`, `MARKET_ADMIN`,
   `BOUNTY_REVIEWER`, and `AUDITOR` roles. The demo student is `student1` with
   `MEMBER`. Change both passwords before class.
4. **Sign in to the classroom.** Enter the classroom slug in the optional
   Organization field on the login page. When a username exists in more than
   one organization, login requires `organization_slug`; otherwise the API
   returns 409 `ORGANIZATION_REQUIRED`.
5. **Review the seeded economy.** The command creates simulated genesis
   balances (500 DC for the teacher and 100 DC for the student), a fictional
   stationery market with a treasury sell order, and a simulation disclosure.
   It also sets a simulation-only opening reference and index minimums. Review
   settings and envelopes before the lesson.
6. **Adopt a simulation policy.** State that DC is simulated, has no value, and
   cannot be redeemed.
7. **Create accounts.** Prefer pseudonymous usernames. An administrator can
   create additional members through the admin API. Do not require real names,
   photos, or contact details unless the school requires them.
8. **Assign roles.** Teacher as `ADMIN` and `DMC_MEMBER`; students as `MEMBER`;
   appoint evaluators for governance exercises. A person may hold more than one
   role, but one person counts once for quorum.
9. **Record a governance exercise.** The CLI seeds balances directly and does
   not create a genesis proposal. If the lesson requires the process, create a
   proposal and vote in class and show the audit record.
10. **Publish the rules.** Share the constitution, thresholds, rubric, and
    assessment criteria.
11. **Run the activity.** Use bounties, markets, auctions, and proposals.
    Close auctions explicitly; there is no automatic auction timer.
12. **Close the term.** Export results, review records, and apply the retention
    policy.

## 5. Suggested classroom activities

- **Ledger exercise:** record a transfer, an escrow hold, and a trade; verify
  that supply does not change.
- **Governance exercise:** propose a bounty envelope; calculate quorum and
  two-thirds; hold a vote with a recusal.
- **Valuation exercise:** value a donated item with comparables and a haircut;
  calculate DC issuance at a given reference price.
- **Market exercise:** post limit orders, observe price-time priority and
  partial fills.
- **Index exercise:** compute a weighted median from five trades and identify
  when the sample is stale.
- **Audit exercise:** verify a hash chain and detect a deliberately altered
  test record in a sandbox copy.

Do not use real assets or real money in these exercises.

## 6. Assessment and bounties

DCMS bounties are educational rewards.

Rules:

- Publish a rubric before accepting submissions.
- Use a revision cycle. A rejected submission may be revised.
- AI-assisted work is allowed only when the student can demonstrate
  understanding of the submitted work. The reviewer records how understanding
  was checked.
- Do not structure bounties as employment-like shifts, hourly wages, or
  compulsory labor.
- Do not tie DC directly to a grade unless the school has approved the
  assessment design and the grade is determined by the teacher, not the
  software.
- Do not promise that DC can be exchanged for cash or goods outside the
  simulation.
- Record the reviewer, score, decision, and comments.

The teacher remains responsible for grading and for any accommodation required
by school policy.

## 7. Privacy

Classroom mode may process data about minors. Before real student data:

- obtain school or district approval;
- provide parent notice and consent where required;
- review COPPA, FERPA, and state student privacy law;
- use pseudonymous accounts where possible;
- collect only what the lesson needs;
- keep balances and profiles private by default;
- avoid public leaderboards that expose individual balances;
- set a retention period for submissions and account data;
- provide export and deletion;
- train students not to post personal data in submissions or chat.

Do not use the system for medical, disciplinary, or crisis records.

## 8. Simulation integrity

- The simulation must be honest about being a simulation.
- A simulated asset must not be presented as owned by the club in a real
  inventory.
- A simulated trade must not be presented as a real sale.
- A simulated payout must not be presented as a real reward.
- If a lesson uses real data for realism, label it and obtain permission. Do
  not copy real student data into a sandbox without a lawful basis.
- Do not let students believe they have a claim on club funds or assets.

## 9. Operational checklist

Before class:

- [ ] Organization profile is `GAME_SIMULATION`.
- [ ] The interface shows the simulation banner.
- [ ] Generated teacher and student passwords have been changed.
- [ ] Privacy contact and retention policy are published.
- [ ] Accounts use pseudonyms where possible.
- [ ] Roles are assigned correctly.
- [ ] Genesis and envelopes are small and recorded.
- [ ] Real assets and real money are excluded.
- [ ] Export and deletion process is known.

After class:

- [ ] Export results.
- [ ] Review audit records for anomalies.
- [ ] Remove or pseudonymize data under the retention policy.
- [ ] Record lessons learned.
- [ ] Do not convert the simulation to live.

## 10. Limitations

- Classroom creation and the seeded workflow are implemented through the CLI.
  There is no dedicated teacher setup screen; use the CLI and the existing
  admin and member interfaces.
- Organization isolation is tested at the API level, but a full classroom
  exercise is not part of the recorded suites. Run a dry run before class.
- No gradebook integration is claimed.
- No learning management system integration is claimed.
- No file upload is available in the first version.
- Auctions close only on an explicit authorized request; there is no automatic
  timer.
- Live market and member views refresh by polling every 10 seconds.
- IE11 runtime was not tested. The ES5 bundle is parse verified, and IE11 is
  retired.
- Accessibility has not been audited.
- The teacher must provide the educational context; the software does not teach
  by itself.
- Legal and privacy review is the school's responsibility.

## Related documents

- [Data protection](../privacy/DATA_PROTECTION.md)
- [Governance](../governance/GOVERNANCE.md)
- [Economic model](../economics/ECONOMIC_MODEL.md)
- [Legal safeguards](../compliance/LEGAL_SAFEGUARDS.md)
- [Known limitations](../development/KNOWN_LIMITATIONS.md)
