# Sanctions

Sanctions are recorded disciplinary actions. They require a reason and optional
evidence, an independent approval, and an appeal window. They are not an
unrestricted administrative status dropdown.

## Kinds

| Kind | Effect |
|---|---|
| WARNING | Recorded warning; no automatic account restriction |
| RESTRICTION | Recorded restriction; the specific operational restriction is handled outside this record |
| SUSPENSION | Member status becomes `SUSPENDED` and all sessions are revoked |

## Lifecycle

```
PROPOSED -> ACTIVE -> EXPIRED
     |          |
     |          +--> APPEALED -> ACTIVE (upheld) or OVERTURNED
     |
     +--> REJECTED
```

- An `ADMIN` or `EVALUATOR` proposes a sanction with a reason of at least 20
  characters and an optional evidence note.
- An `ADMIN` with a session MFA proof activates it. The duration is 1-525600
  minutes; the default is seven days.
- A suspension is applied to the member row and sessions are deleted. Its
  appeal deadline is seven days after the suspension ends, so the member can
  sign in after reactivation and still appeal.
- The subject may appeal while the sanction is `ACTIVE` and the appeal deadline
  has not passed.
- An administrator or evaluator who is not the subject or proposer decides the
  appeal. Overturning a suspension reactivates the member when no other active
  suspension remains.
- A worker expires sanctions at `ends_at` and reactivates suspended members when
  clear.

## Proportionality and records

The record stores the proposed reason, evidence, proposer, approver, decision
note, start and end times, appeal reason, evidence, and outcome. Monetary
deductions are not part of this version; existing monetary corrections remain
separate audited operations. A restriction that requires blocking a specific
feature must be enforced by the feature's authorization policy, not by this
record alone.

## Penalties

Approval accepts an optional `penalty_minor`. The ordinary schedule caps it by
the member's prior established violation count: 0 for the first two, 30 for the
third, 60 for the fourth, and 100 from the fifth onward. A sixth violation
triggers review, not an automatic reset.

A penalty is a `ADJUSTMENT` ledger transaction from the member wallet to the
treasury. Insufficient available DC rejects the approval; the system never
creates a negative balance or indefinite debt. If the appeal is overturned, the
same amount is refunded from treasury to the member exactly once and both
ledger transactions remain in the audit trail.

## API

| Method | Path | Purpose |
|---|---|---|
| GET | `/sanctions` | Own sanctions, or all for reviewers |
| POST | `/sanctions` | Propose a sanction |
| POST | `/sanctions/{id}/approve` | Activate (`ADMIN` + MFA) |
| POST | `/sanctions/{id}/reject` | Reject with a note |
| POST | `/sanctions/{id}/appeal` | Appeal an active sanction |
| POST | `/sanctions/{id}/appeal-decide` | Independent appeal decision |

## Limits

The current implementation records warnings and restrictions but does not
automatically enforce every feature-level restriction. Appeals do not create a
separate hearing workflow. Monetary penalties require a separate authorized
correction and are not applied by the sanction record.
