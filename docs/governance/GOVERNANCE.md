# Governance

This document defines how DCMS organizations make monetary decisions. It
supplements the [Monetary Constitution](../economics/MONETARY_CONSTITUTION.md).
It describes intended procedure. The current repository contains proposal and
vote tables, not a working workflow.

## 1. Roles

Roles are granted per organization. A member may hold more than one role. A
role grant does not merge seats: one person counts once for quorum.

| Role | Purpose |
|---|---|
| `MEMBER` | Ordinary participant: view own records, trade, submit bounties, complain |
| `DMC_MEMBER` | Club leadership with a vote on monetary proposals |
| `EVALUATOR` | Appointed independent evaluator with a vote and review duties |
| `ADMIN` | Operational administration, membership, configuration, incident response |
| `MARKET_ADMIN` | Marketplace moderation and listing administration |
| `BOUNTY_REVIEWER` | Review educational submissions and recommend rewards |
| `AUDITOR` | Read-only access to complete financial and governance history |

`ADMIN` is an operational role. It does not carry a DMC vote. A club leader who
should vote must also hold `DMC_MEMBER`. An evaluator who also holds
`DMC_MEMBER` occupies one seat, not two.

## 2. Capability matrix

Legend: Yes = permitted; No = denied; Scoped = permitted only for the member's
own records or an assigned case; Read = view only.

| Capability | MEMBER | DMC_MEMBER | EVALUATOR | ADMIN | MARKET_ADMIN | BOUNTY_REVIEWER | AUDITOR |
|---|---|---|---|---|---|---|---|
| View own balances and history | Yes | Yes | Yes | Yes | Yes | Yes | Yes |
| View aggregate supply and disclosures | Yes | Yes | Yes | Yes | Yes | Yes | Yes |
| View all member balances | No | Yes | Yes | Scoped | No | No | Yes |
| Propose monetary action | No | Yes | Yes | No | No | No | No |
| Vote on monetary action | No | Yes | Yes | No | No | No | No |
| Execute approved monetary action | No | Yes | Yes | Scoped | No | No | No |
| Adopt or change envelopes | No | Yes | Yes | No | No | No | No |
| Configure organization settings | No | Scoped | No | Yes | No | No | No |
| Manage members and roles | No | No | No | Yes | No | No | No |
| Moderate markets and listings | No | No | No | Scoped | Yes | No | No |
| Review bounty submissions | No | No | Scoped | No | No | Yes | No |
| Grant bounty reward within envelope | No | No | No | Scoped | No | Scoped | No |
| Read audit events and verify chain | No | Yes | Yes | Scoped | No | No | Yes |
| Export financial records | Scoped | Yes | Yes | Scoped | No | No | Yes |
| View password hashes or session tokens | No | No | No | No | No | No | No |

"Scoped" means the implementation must enforce a specific scope, not that the
role is trusted to behave. For example, `ADMIN` may execute a bounty reward
only when an approved envelope and rubric authorize it, and the action is
recorded.

An `EVALUATOR` votes only when the appointment also grants `DMC_MEMBER`. The
`EVALUATOR` role by itself carries review duties, not a voting seat.

## 3. DMC composition and seats

- The DMC consists of club leadership (`DMC_MEMBER`) and two appointed
  evaluators. An evaluator votes only when the appointment grants both
  `DMC_MEMBER` and `EVALUATOR`; the current vote evaluator counts only members
  flagged as DMC members.
- A seat is a distinct member holding `DMC_MEMBER`. Holding both roles does not
  create a second seat.
- The evaluator seats are two. If an evaluator resigns or is removed, the seat
  is vacant until appointed.
- Vacant seats are excluded from the eligible-seat count for quorum.
- A member who is suspended or inactive is excluded from the eligible-seat
  count.
- A recused member is excluded for that proposal only.

The implementation must record role grants with the granting member and time.
Self-granting a DMC role is prohibited.

## 4. Quorum

Let:

- `E` = eligible seats for the proposal, after removing vacant, inactive, and
  recused seats.
- `P` = participating votes = `APPROVE + REJECT + ABSTAIN`.
- `A` = approve votes.
- `R` = reject votes.
- `EV` = evaluators among the participating votes.

Quorum requires:

```
P * 2 > E
EV >= 1
```

That is: strictly more than half of eligible seats participate, and at least one
evaluator participates.

Recusals are excluded from `E`, not counted as abstentions. A recused member
does not help or hurt quorum. This prevents a conflicted member from blocking a
decision by refusing to participate, while keeping the conflict visible.

If `E` is zero, there is no quorum. If both evaluators are recused, there is no
quorum, because the evaluator requirement cannot be met. If one evaluator is
recused, the other can satisfy the requirement.

Abstentions count toward quorum but not toward approval thresholds.

## 5. Thresholds

Approval is computed over votes cast for and against, excluding abstentions and
recusals.

| Decision | Threshold | Integer test | Default stored bps |
|---|---|---|---|
| Ordinary issuance | More than one half | `A > R` | 5001 |
| Extraordinary issuance | At least two thirds | `A * 3 >= 2 * (A + R)` | 6667 |
| Retirement | At least two thirds | `A * 3 >= 2 * (A + R)` | 6667 |
| Envelope adoption or change | At least two thirds | `A * 3 >= 2 * (A + R)` | 6667 |
| Asset acquisition within budget and formula | More than one half | `A > R` | 5001 |
| Asset acquisition outside budget, outside formula, or with fallback price | At least two thirds | `A * 3 >= 2 * (A + R)` | 6667 |
| Constitutional amendment | At least two thirds and both evaluators approve | `A * 3 >= 2 * (A + R)` and both evaluator seats vote `APPROVE` | 6667 |
| Emergency monetary action | Not permitted | n/a | n/a |

Notes:

1. The schema stores thresholds as basis points. The default `6667` is a
   conservative approximation of two thirds. The policy test is the exact
   fraction above. Two of three votes is exactly two thirds and should pass.
2. The current `evaluateVotes` helper computes `approvals * 10000 / decided`
   with integer truncation and compares the result to `approvalBps`. With
   `approvalBps = 6667`, a 2-of-3 vote produces 6666 and fails. That is an
   implementation defect relative to this policy, not a policy choice. Either
   use the exact integer test above or store `6666` if the organization
   knowingly adopts truncation. Do not describe the current behavior as
   two-thirds until this is resolved.
3. The helper counts an evaluator only when the voter is also a DMC member. It
   checks that all existing evaluator seats approve a constitutional change,
   but it does not require that two evaluator seats exist. A constitutional
   proposal must be blocked when either seat is vacant.
4. A tie fails. The status quo prevails.
5. There is no chair casting vote.
6. There are no proxies. Each member votes personally.
7. A vote may be changed before the decision is recorded. After the decision,
   the record is final and a new proposal is required to change the outcome.
8. Voting closes at the published deadline or when every eligible non-recused
   member has voted. At close, a proposal that has not met quorum or the
   threshold is rejected. The current `evaluateVotes` helper marks a proposal
   rejected only when every eligible non-recused member has participated; it
   does not model a deadline. The workflow must add deadline handling.

## 6. Worked quorum and threshold examples

The examples assume voting has closed with the votes shown. They test the
arithmetic, not the closure mechanism.

Assume 7 seats: 5 club leaders and 2 evaluators. One member has a conflict and
recuses. `E = 6`.

Quorum: `P * 2 > 6`, so `P >= 4`, with at least one evaluator participating.

### Example A: ordinary issuance

Votes: 2 approve, 1 reject, 1 abstain. One evaluator participates.

```
P = 4, P*2 = 8 > 6, quorum met
EV = 1, evaluator requirement met
A = 2, R = 1, A > R, ordinary threshold met
Result: approved
```

### Example B: extraordinary issuance

Same votes: 2 approve, 1 reject, 1 abstain.

```
A * 3 = 6
2 * (A + R) = 2 * 3 = 6
6 >= 6, two-thirds threshold met
Result: approved
```

This is the case where the current stored-bps comparison fails: 2 of 3
truncates to 6666 bps, below the default 6667. The exact integer test passes.
That divergence must be fixed before the governance workflow is relied on.

### Example C: tie

Votes: 2 approve, 2 reject, 1 abstain. `E = 6`, `P = 5`, quorum met.

```
A > R is false
A * 3 = 6, 2 * (A + R) = 8, 6 >= 8 is false
Result: rejected
```

### Example D: constitutional amendment

Votes: 4 approve, 1 reject, both evaluators approve. `E = 6`, `P = 5`.

```
A * 3 = 12
2 * (A + R) = 10
12 >= 10, two-thirds met
Both evaluators approve, evaluator requirement met
Result: adopted
```

### Example E: missing evaluator approval

Votes: 5 approve, 0 reject, one evaluator approves, one evaluator abstains.

```
Two-thirds met
Only one evaluator approves
Result: constitutional amendment not adopted
```

## 7. Proposal lifecycle

```
DRAFT
  |
  v
OPEN  (published, notice period, discussion)
  |
  +--> REJECTED
  |
  +--> APPROVED
          |
          +--> EXECUTED
          |
          +--> CANCELLED
```

Rules:

1. **DRAFT** is visible to the proposer and DMC. It may be edited.
2. **OPEN** is published with the full text, rationale, and financial impact.
   Votes are recorded. A notice period applies; constitutional amendments
   require at least 7 days.
3. **APPROVED** means the threshold and quorum were met at the close of
   voting. The proposal is not yet effective if its effective date is in the
   future. A proposal is not closed merely because an early count crosses the
   threshold; the published voting period must end.
4. **EXECUTED** means the ledger transaction or configuration change was
   applied and linked. It cannot execute twice.
5. **REJECTED** means the threshold or quorum was not met, or the proposal was
   withdrawn before approval. The reason is recorded.
6. **CANCELLED** means an approved proposal was withdrawn before execution by a
   vote at the same threshold. The cancellation and reason are recorded.

Execution rules:

- Execution is one database transaction.
- The proposal row is locked and checked for `APPROVED` status.
- The effective date must be reached.
- The ledger transaction is balanced and linked through
  `executed_transaction_id`.
- An idempotency key prevents a duplicate execution on retry.
- An audit event records the executor, time, and result.
- If execution fails, the proposal remains `APPROVED`; no partial ledger state
  is kept.

Editing a proposal after voting starts is prohibited. A change requires a new
proposal that references the old one.

## 8. Record fields

Every monetary proposal records at least:

| Field | Meaning |
|---|---|
| `id` | Unique proposal identifier |
| `organization_id` | Organization scope |
| `kind` | `ISSUANCE`, `ISSUANCE_ENVELOPE`, `RETIREMENT`, or `ASSET_ACQUISITION` |
| `category` | Monetary category |
| `status` | Lifecycle state |
| `title` | Short description |
| `rationale` | Why the action is proposed |
| `financial_impact` | Effect on the organization and members |
| `supply_change` | Expected change in DC supply |
| `purchasing_power_impact` | Expected effect on DCPI or purchasing power, with uncertainty |
| `amount` | DC amount in minor units, when applicable |
| `envelope_consumed` | Amount charged to an envelope |
| `recipient_wallet_id` | Destination wallet, when applicable |
| `proposer_member_id` | Proposer |
| `effective_date` | Date the decision takes effect |
| `decided_at` | Decision timestamp |
| `executed_transaction_id` | Linked ledger transaction |
| `created_at` | Creation time |

Each vote records:

| Field | Meaning |
|---|---|
| `proposal_id` | Proposal |
| `voter_id` | Member |
| `vote` | `APPROVE`, `REJECT`, `ABSTAIN`, or `RECUSE` |
| `reason` | Required for recusal and recommended for other votes |
| `conflict_disclosed` | Whether a conflict was disclosed |
| `created_at` | Vote time |

The proposal record must be sufficient for an auditor to reconstruct why the
action was taken, who approved it, and what changed.

## 9. Recusal and conflicts

A member must recuse when the proposal would directly and personally benefit
them or a close associate in a way that differs from the general member
benefit. Examples:

- a reward paid to the member;
- an asset purchased from the member;
- a contract with a business the member controls;
- a rule change that affects only the member's role or compensation.

Procedure:

1. Disclose the conflict before deliberation.
2. Record `RECUSE` with a reason.
3. Do not vote, advocate, or count toward quorum.
4. Another member presents the proposal if the proposer is recused.

An undisclosed conflict invalidates the affected vote. If the invalid vote was
necessary for approval, the decision is reopened.

## 10. Emergency powers

Emergency powers are operational, not monetary.

Permitted:

- suspend an account;
- pause trading in a market;
- disable a compromised integration;
- rotate credentials;
- restore a backup;
- preserve logs and evidence.

Prohibited:

- issue or retire DC;
- change a balance;
- change thresholds, quorum, or envelopes;
- appoint or remove DMC members;
- seize assets;
- delete audit records.

Time limits:

- An emergency action expires after 72 hours unless ratified.
- The DMC must ratify or lift it within 7 days.
- The action and outcome are audited and summarized in the next disclosure.

## 11. Audit access

- `AUDITOR` has read-only access to wallets, ledger entries, proposals, votes,
  orders, trades, escrows, assets, valuations, disclosures, complaints, and
  audit events.
- `AUDITOR` does not see password hashes, MFA secrets, session tokens, or CSRF
  tokens.
- Audit access is itself audited.
- The auditor may run a chain verification and export a report.
- The DMC may not delete or edit audit records to obstruct an audit.
- A member may view their own financial and governance records.
- Aggregate reporting is available to roles that need it; member balances are
  not public by default.

## 12. Complaints and disputes

- A member may file a complaint about a decision, a balance, a trade, or
  conduct. Complaints have a status and a recorded resolution.
- A trade or auction dispute is recorded as a dispute case linked to the
  escrow. An evaluator or another independent reviewer decides.
- The resolver may not have a conflict. Recusal rules apply.
- Resolution either releases escrow to the seller or refunds the buyer. The
  choice and reason are recorded.
- Retaliation against a complainant or auditor is prohibited.

## 13. Governance limits

- Governance cannot make DC legal tender, redeemable, or guaranteed.
- Governance cannot authorize confiscation.
- Governance cannot bypass the ledger, audit chain, or database constraints.
- Governance cannot amend the constitution without the Article 12 process.
- Governance cannot use an emergency to avoid a vote.
- A decision that violates these limits is invalid, even if it passes a vote.

## Related documents

- [Monetary constitution](../economics/MONETARY_CONSTITUTION.md)
- [Economic model](../economics/ECONOMIC_MODEL.md)
- [Architecture](../architecture/ARCHITECTURE.md)
- [Data protection](../privacy/DATA_PROTECTION.md)
- [Threat model](../security/THREAT_MODEL.md)
