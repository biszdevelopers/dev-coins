# Classroom Mode

Classroom mode lets a teacher run a DCMS economy as a simulation for teaching
economics, governance, record-keeping, and software behavior. It is designed to
be an isolated `GAME_SIMULATION` organization, not a live economy.

This document describes intended use. The current repository has the
organization profile and simulated flags in the schema, not a complete
classroom workflow.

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

## 4. Intended teacher setup

These steps describe the intended workflow. They are not a claim that the
current software provides the screens or commands.

1. **Deploy or access a DCMS instance.** Confirm the operator, privacy contact,
   and retention policy.
2. **Create an organization.** Choose `GAME_SIMULATION`. Use a name that makes
   the simulation obvious.
3. **Adopt a simulation policy.** State that DC is simulated, has no value, and
   cannot be redeemed.
4. **Configure limits.** Use small genesis amounts and envelopes. Disable or
   restrict features that are not part of the lesson.
5. **Create accounts.** Prefer pseudonymous usernames. Do not require real
   names, photos, or contact details unless the school requires them.
6. **Assign roles.** Teacher as `ADMIN` and `DMC_MEMBER`; students as `MEMBER`;
   appoint evaluators for governance exercises.
7. **Seed the economy.** Record a genesis proposal and vote, even in
   simulation, so students see the process.
8. **Publish the rules.** Share the constitution, thresholds, rubric, and
   assessment criteria.
9. **Run the activity.** Use bounties, markets, auctions, and proposals.
10. **Close the term.** Export results, review records, and apply the retention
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
- [ ] Simulation banner is visible.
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

- No gradebook integration is claimed.
- No learning management system integration is claimed.
- No file upload is available in the first version.
- IE11 support constrains the interface.
- The classroom workflow is not implemented end to end yet.
- The teacher must provide the educational context; the software does not teach
  by itself.
- Legal and privacy review is the school's responsibility.

## Related documents

- [Data protection](../privacy/DATA_PROTECTION.md)
- [Governance](../governance/GOVERNANCE.md)
- [Economic model](../economics/ECONOMIC_MODEL.md)
- [Legal safeguards](../compliance/LEGAL_SAFEGUARDS.md)
- [Known limitations](../development/KNOWN_LIMITATIONS.md)
