# Profiles and mastery

A profile is a consent-controlled view of a member's verified work. It is
private by default and is never a route to balances, grades, AI expenditure,
sanctions, or restricted evidence.

## Visibility

| Setting | Effect |
|---|---|
| `PRIVATE` | Only the member and administrators see the profile body |
| `MEMBERS` | Same-organization members see the published sections |
| `show_contributions` | Include accepted contribution totals, recent projects, and mastery |
| `show_collection` | Include the owned-card count and favorite card |
| `show_achievements` | Include account-bound achievements |

The public view always includes the display name and, when published, the
verified level and verified XP total. It never includes spendable balances.
Leaving `PRIVATE` removes the profile from the leaderboard.

A profile picture must be an evidence item uploaded by the member, marked
`VERIFIED`, visible to the organization, and of an image content type. The
member selects it; an administrator approves the evidence through the normal
evidence review. Images are served inline only after the same authorization
check as the original evidence.

## Mastery

The mastery catalogue has eleven tracks: programming, algorithms, systems, web
development, mathematics, research, art, design, security, education, and open
source. Every track uses five stages: Explorer, Practitioner, Specialist,
Expert, and Fellow.

An administrator with an MFA proof records a stage with a written evidence note
of at least 20 characters. The award is audited, replaces any earlier stage for
that track, and notifies the member. Mastery is a verified credential; it cannot
be bought with XP or DC, and a cosmetic treatment does not change it.

Members select which tracks appear on their profile. Selected tracks with no
award show an empty stage.

## Leaderboard

The leaderboard lists at most ten members who chose `MEMBERS` visibility, ranked
by verified experience. It shows level, verified XP, and the number of mastery
stages. It deliberately does not rank wallets or wealth.

## API

| Method | Path | Purpose |
|---|---|---|
| GET | `/profiles/me` | Editable profile, privacy settings, mastery, and selected sections |
| PUT | `/profiles/me` | Update profile fields; absent fields keep their current value |
| GET | `/profiles/member/{username}` | Published profile or a private marker |
| GET | `/profiles/leaderboard` | Opted-in verified-contribution leaderboard |
| POST | `/profiles/mastery` | Award a stage (`ADMIN` + MFA) |

## Limits

Profiles do not create a public internet directory; all views remain inside the
organization. Project history is derived from accepted reward grants rather than
a separate portfolio editor. Profile pictures depend on the evidence review
process and have no separate image-moderation pipeline.
