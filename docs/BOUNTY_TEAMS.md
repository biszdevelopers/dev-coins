# Bounty Teams, Allocations, and Milestones

Bounties are individual by default (`max_team_size = 1`). A bounty may allow up
to eight seats and may define up to twenty milestones.

## Team formation

1. A member claims an `OPEN` bounty. The claimant becomes the leader, holds
   10000 basis points, and is recorded as allocation-accepted immediately.
2. Another member calls `POST /bounties/{id}/team/join` while the bounty is
   `CLAIMED` or `REVISION_REQUESTED`, before `registration_deadline`, and while
   a seat is free. The request is `PENDING`.
3. The leader (or an administrator) approves the request with
   `POST /bounties/{id}/team/approve` and a `member_id` body. Approval fills a
   seat up to `max_team_size`.
4. Rejection or withdrawal moves the row to `LEFT`. A leader may not leave once
   any work has been submitted; before that, leadership transfers to the
   earliest active member. A leader cannot leave without an active successor.

Each team row stores its organisation, member reference, leader flag, share in
basis points (0-10000), status (`PENDING`, `ACTIVE`, `LEFT`), and allocation
acceptance timestamp.

## Allocation rules

- Equal shares are the default when a team is formed. 10000 basis points are
  divided as evenly as possible; the remainder goes to the earliest joiners.
- Approving a member rebalances active shares. The newly approved member
  accepts by joining. When the first teammate forms the team, the leader's
  initial acceptance stands. Later share changes reset acceptance for every
  changed member.
- `POST /bounties/{id}/team/shares` sets exact shares. The body must cover every
  active member exactly once and total 10000 basis points.
- `POST /bounties/{id}/team/consent` records a member's acceptance of the
  current allocation.
- No team payment is made until every active member has accepted the current
  allocation (`409 ALLOCATION_NOT_ACCEPTED`). The sum of active shares must be
  exactly 10000 (`409 INVALID_ALLOCATION`).
- A bounty with no team rows falls back to the claimant receiving 10000 basis
  points, so single-member bounties keep working unchanged.
- Payments split each settlement with
  `floor(amount_minor * share_bps / 10000)` per member. Floor dust is not
  redistributed. A member with a zero share (or a zero floor amount) receives
  no grant.

## Milestones

Milestones are created with the bounty. Each has a unique ordinal (1-20), a
title, optional deliverables, acceptance criteria, and deadline, and a positive
`amount_minor`. The sum of milestone amounts may not exceed `reward_max`.
Published bounties lock their reward, so milestones are not edited later.

- A submission may include `milestone_id` while the milestone is `PENDING` or
  `SUBMITTED`. Creating the submission marks the milestone `SUBMITTED`.
- Accepting a milestone submission pays exactly the milestone amount to the
  active team by share, marks the milestone `ACCEPTED` with `settled_at`, and
  returns the bounty to `CLAIMED` for further work. The bounty is not finalized.
- Accepting a submission without a milestone is final: it pays the reviewed
  `reward_amount`, requires
  `accepted milestone amounts + reward_amount <= reward_max`
  (`422 REWARD_EXCEEDS_MAX` otherwise), and marks the bounty `ACCEPTED`.
- Envelope consumption, reward grants, XP (3 XP per awarded DC), verified
  experience, the `FIRST_CONTRIBUTION` achievement, and the weekly entitlement
  are calculated per member from that member's own share.
- At most one grant exists per submission and member. Replaying a payment
  returns `409 DUPLICATE_REWARD`; re-reviewing an accepted submission returns
  `409 SUBMISSION_NOT_REVIEWABLE`.
- Accepted milestones remain valid if the bounty is later cancelled.
- A revision request returns the milestone to `PENDING` so it can be
  resubmitted.

## Judging

Reviews continue to require `BOUNTY_REVIEWER` or `ADMIN`, assigned-reviewer
authorization, MFA for acceptance, and a non-self reviewer. A review body may
include `scores` as an object keyed by criterion name or as an array of
`{"name": ..., "score": ...}` entries. Scores are integers from 0 to 100 and
must cover every criterion in the bounty rubric; `total_score` is then computed
from the criterion weights and stored in `reviews.scores` together with the
criterion scores. Without `scores`, `total_score` is required as before.

## Endpoints

| Method | Path |
|---|---|
| GET | `/bounties/{id}/team` |
| POST | `/bounties/{id}/team/join` |
| POST | `/bounties/{id}/team/approve` | `{member_id}` |
| POST | `/bounties/{id}/team/reject` | `{member_id}` |
| POST | `/bounties/{id}/team/shares` |
| POST | `/bounties/{id}/team/consent` |
| POST | `/bounties/{id}/team/leave` |
