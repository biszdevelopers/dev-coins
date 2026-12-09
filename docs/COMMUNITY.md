# Community objectives

Community objectives are collective goals derived from records that already
exist in DCMS. Progress is counted automatically; nobody reconciles a
spreadsheet or awards progress by hand.

## Sources

| Source type | Qualifying record | Optional filter |
|---|---|---|
| `BOUNTY_ACCEPTED` | A reward grant for an accepted bounty submission | Bounty category |
| `ATLAS_CHALLENGE` | An accepted Atlas challenge submission | Challenge kind |
| `BUILD_LAB_COMPLETED` | A completed, non-sandbox Build Lab session | Session mode |

Each objective has a threshold, a start time, an optional end time, and a reward
of 100-400 XP per participant. Progress is counted only inside the objective
window. The same verified record cannot be counted twice.

## Lifecycle

```
ACTIVE -> COMPLETED   threshold reached and participants rewarded
   |
   +--> EXPIRED       window ended before completion
   +--> CANCELLED     administrator stopped the objective
```

- An administrator with an MFA proof creates the objective.
- Members see progress, the number of participants, and their own share.
- The scheduler checks active objectives every minute and settles a completed
  goal. An administrator can also run the settlement check immediately.
- Settlement rewards each distinct contributor once. The XP event records the
  objective as its reference, and a unique index prevents a second award.
- A goal that expires without reaching its threshold pays nothing.

## API

| Method | Path | Purpose |
|---|---|---|
| GET | `/community/objectives` | List goals with live progress |
| POST | `/community/objectives` | Create a goal (`ADMIN` + MFA) |
| POST | `/community/objectives/{id}/settle` | Check and settle a goal (`ADMIN` + MFA) |
| POST | `/community/objectives/{id}/cancel` | Cancel an active goal (`ADMIN` + MFA) |

## Limits

The source list is deliberately limited to records whose verification is
already established. A future source needs an explicit query and a test proving
that it cannot count fabricated or duplicate activity. Seasonal events can use
the objective window and the Atlas season windows together.
