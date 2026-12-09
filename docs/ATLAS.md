# Atlas

The Atlas is the club's persistent educational campaign. It connects Build Lab
scenarios, reviewed challenges, and short readings into regions and chapters.
Progress is per member and per organization. A chapter pays its XP exactly once,
even if the member replays the scenario or resubmits a challenge.

## Campaign structure

```
region
  chapter (prerequisite chapter, optional scenario or challenge)
    knowledge entry
    first-completion XP
    progress record
```

The seeded campaign has three regions:

| Region | Focus |
|---|---|
| Foundations | Read the map and complete the first incident |
| Practice | Turn an incident into a written note and a regression test |
| Systems | Handle a second incident and a difficult release |

A chapter is `LOCKED` until its prerequisite is complete, `AVAILABLE` when the
member may work on it, and `COMPLETED` after the verified result is recorded.

## Chapter completion

A chapter can require:

- nothing beyond the prerequisite, for a reading chapter;
- a completed, non-sandbox Build Lab session for the linked scenario;
- an accepted Atlas challenge submission for the linked challenge.

The server checks the requirement in the same transaction that inserts the
progress row. A member cannot complete a chapter by sending a score or a victory
claim. Completing the same chapter again returns the existing record and does
not pay XP twice.

## Challenges

Challenges are educational tasks that can be reviewed rather than executed.
Each challenge records:

- code, title, prompt, kind, difficulty, and first-completion XP;
- the required evidence description;
- a weighted rubric with named criteria.

A member submits plain-text evidence. A reviewer with `ADMIN`, `EVALUATOR`, or
`BOUNTY_REVIEWER` records `ACCEPTED`, `REVISION_REQUESTED`, or `REJECTED`, a
0-100 score, and feedback. Members cannot review their own work. Only one
submission per member and challenge can be accepted.

Accepting a challenge pays the challenge XP once. If a chapter is linked to the
challenge and its prerequisite is already complete, the same transaction also
completes the chapter and pays the chapter XP. The two rewards are separate.

## API

| Method | Path | Purpose |
|---|---|---|
| GET | `/atlas` | Regions, chapters, prerequisites, progress |
| POST | `/atlas/chapters/{code}/complete` | Record a verified chapter completion |
| GET | `/atlas/challenges` | Challenge definitions and the member's latest submission |
| POST | `/atlas/challenges/{code}/submissions` | Submit evidence |
| GET | `/atlas/submissions?mine=1` | Own submissions, or the reviewer queue |
| POST | `/atlas/submissions/{id}/review` | Record a review decision |

## Reward integrity

- Chapter progress is keyed by organization, member, and chapter.
- Challenge acceptance is protected by a partial unique index.
- XP events use the `EDUCATIONAL` kind and reference the member or submission.
- Sandbox sessions never satisfy a scenario chapter.
- Reviewer decisions are audited and notify the submitting member.

## Content status

Campaign definitions are seeded declaratively in migration `017_atlas.sql`. A
native authoring and publication workspace for Atlas content is not yet
implemented; see [KNOWN_LIMITATIONS.md](development/KNOWN_LIMITATIONS.md).
