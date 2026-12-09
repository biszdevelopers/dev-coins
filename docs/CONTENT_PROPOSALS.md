# Content proposals

Members can propose original content instead of waiting for an administrator to
create a bounty. A proposal records the kind, title, description, license, and
attribution, and enters a reviewer queue.

## Lifecycle

```
PROPOSED -> ACCEPTED   creates an open MEMBER_CONTENT bounty
     |
     +--> REJECTED     no bounty
```

- Any active member may submit a proposal.
- A bounty reviewer or administrator decides it; the proposer cannot review
  their own proposal.
- Acceptance requires a reward range and creates a bounty in the marketplace
  linked to the proposal. The bounty remains open for claims and submissions.
- Rejection requires a note of at least 10 characters and creates no bounty.

Kinds are card art, artwork, educational entries, campaign chapters, game
scenarios, mechanics, cosmetics, challenges, and balance changes.

## Records

The proposal stores the original author, license, attribution, reviewer, note,
and timestamps. The created bounty stores `source_proposal_id`, so authorship
and the marketplace listing stay linked. Accepted work is still paid through the
normal bounty review and reward settlement, not through a separate payment path.

## API

| Method | Path | Purpose |
|---|---|---|
| GET | `/content/proposals` | Own proposals or the reviewer queue |
| POST | `/content/proposals` | Submit a proposal |
| POST | `/content/proposals/{id}/review` | Accept or reject |

## Limits

A proposal is a brief, not the finished deliverable. The acceptance creates the
bounty; it does not automatically pay the proposer. Creator Editions and other
recognition remain separate awards granted under the existing Archive and
mastery rules.
