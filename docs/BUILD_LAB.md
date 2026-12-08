# Build Lab

Build Lab is a server-authoritative engineering simulation. Scenarios describe a
system under stress, a set of components, hidden defects, and objectives. Players
spend action points from a functional card hand to investigate, repair, and
verify the system.

## Session rules

| Rule | Default |
|---|---|
| Deck size | 12 cards |
| Starting hand | 4 cards |
| Action points per turn | 3 |
| Draw per turn | 1 card |
| Turn limit | Defined by the scenario |

The browser sends the intended card and target. The server loads the stored
state, validates the move, applies the effect, records the action, and returns
the new public state. The browser never submits a score or a victory
declaration.

## Functional cards

The free library contains fifteen abilities. All of them are implemented by the
engine.

| Card | Cost | Effect |
|---|---|---|
| Patch | 1 | Fix a discovered defect and raise stability |
| Debugger | 1 | Reveal a hidden defect |
| Regression Test | 1 | Verify a fixed defect and raise coverage |
| Code Review | 1 | Reveal a weakness and raise coverage |
| Refactor | 2 | Reduce technical debt |
| Cache | 2 | Trade memory for speed and stability |
| Rollback | 1 | Restore stability without fixing the cause |
| Load Balancer | 2 | Spread demand and recover stability |
| Profiler | 1 | Reveal a performance bottleneck |
| Documentation | 1 | Record knowledge and reduce debt |
| Backup | 1 | Keep a recovery point for the next failure |
| Pair Programming | 2 | Combine perspectives for insight and coverage |
| Optimization | 2 | Fix a discovered performance defect |
| Threat Model | 1 | Reveal a security weakness |
| Integration Test | 2 | Verify interactions and fixed defects |

Technical debt reduces stability at the end of each turn. This makes debt
management and backups part of the strategy rather than decoration.

## Modes

- Solo: one member, immediate start.
- Cooperative: up to four members in a shared system with alternating turns.
- Competitive: two members alternate on the same system; the score is shared.
- Sandbox: extended turn limit, no rewards, isolated from live records.

Cooperative and competitive sessions begin in a lobby. The host starts the
session after the other players join. Every participant must be a joined player
to read or act on the session.

## Objectives and scoring

Scenarios use objective types such as:

- stability at or above a threshold;
- test coverage at or above a threshold;
- technical debt at or below a threshold;
- every critical defect discovered;
- every critical defect verified;
- every component stable;
- finish within the turn limit.

Required objectives determine completion. Optional objectives add score. A
failed system or an exhausted turn limit ends the session without a completion
reward.

## Rewards

A successful first completion of a published scenario awards the scenario's XP,
subject to the weekly gameplay cap of 300 earned XP. Replaying a completed
scenario is allowed but does not award the first-completion XP again. Sandbox
scenarios never award XP.

Rewards are recorded in `game_rewards` and settle through the XP ledger with a
unique first-completion guard.

## Replay

Each session stores its scenario snapshot and ordered action log. The replay
endpoint returns the actions in sequence order. Historical sessions keep the
rules they started with; later content edits do not rewrite a finished replay.

## Scenario content

Scenario files live in `content/scenarios/`. The launch file contains twenty
scenarios across tutorial, incident, architecture, algorithm, research, systems,
release, cooperative, competitive, and sandbox modes.

Load or refresh content with:

```bash
make content
# or
dcms-server --load-content
```

`DCMS_CONTENT_DIR` selects a different content directory. The loader validates
modes, difficulties, component references, defect references, objectives, and a
twelve-card deck before writing a scenario.

## API

The implemented routes are listed in [API.md](API.md). The main resources are
`/build-lab/cards`, `/build-lab/scenarios`, `/build-lab/decks`,
`/build-lab/sessions`, session actions, end-turn, join, start, abandon, and
replay.

## Storage

Sessions store a compact JSON state and an ordered action log. The engine does
not store a complete duplicate state after every action. Checkpoints and
long-session snapshots are not implemented yet; see
[Known Limitations](development/KNOWN_LIMITATIONS.md).
