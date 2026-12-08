# Archive and XP economy

The Archive is the collectible and educational record of the club. It uses two
independent resource ledgers plus a credential ledger:

| Resource | Purpose | Pull-eligible |
|---|---|---|
| Earned XP | Contributions, education, gameplay, genesis | Yes |
| Deterministic-use XP | DC conversion, card sales, collection milestones | No |
| Verified experience | Credentials, mastery, levels | Never spent |
| Archive Fragments | Deterministic crafting | Not a currency |

Earned and deterministic-use XP share one denomination but different
provenance. The server spends deterministic-use XP first for direct purchases,
crafting, customization, and market purchases. Randomized pulls require earned
XP only, so a member cannot convert DC to XP, buy a card, sell it, and use the
proceeds for another randomized pull.

Every balance is a projection of an append-only event stream. XP and fragment
events are immutable, and the projections are updated by the same database
transaction that records the event.

## Pulls

| Batch | Cost |
|---|---|
| Single | 100 earned XP |
| Five | 500 earned XP |
| Ten | 1,000 earned XP |

Each pull produces exactly one card. The server selects the outcome before any
response is returned, using the operating system's cryptographic random source.
Closing the browser, refreshing, or disconnecting cannot reroll a committed
pull. A repeated request with the same `Idempotency-Key` returns the original
pull and its outcomes.

Rarity weights are applied before guarantees:

| Rarity | Weight |
|---|---|
| Common | 55% |
| Uncommon | 27% |
| Rare | 13% |
| Epic | 4% |
| Legendary | 1% |

Pity counters are stored per member and persist across collections and
semesters:

| Guarantee | Maximum interval |
|---|---|
| Rare or higher | 8 consecutive qualifying pulls |
| Epic or higher | 25 consecutive qualifying pulls |
| Legendary | 60 consecutive qualifying pulls |

When several guarantees are due, the highest applicable rarity is selected. A
Rare result satisfies the Rare guarantee; an Epic satisfies Rare and Epic; a
Legendary satisfies all three.

Featured cards use a separate 50% initial chance at the selected rarity. A
non-featured result activates the same-rarity featured guarantee, and the next
featured-eligible result of that rarity is featured. A pending guarantee is not
consumed when no featured card exists at that rarity.

Every forty completed ordinary pulls issues one nontransferable selection
voucher. A voucher selects one eligible ordinary card of any rarity with no
additional XP.

## Deterministic acquisition

| Rarity | Direct price | Fragment yield | Craft fragments | Craft XP |
|---|---|---|---|---|
| Common | 100 XP | 1 | 3 | 30 |
| Uncommon | 180 XP | 2 | 6 | 60 |
| Rare | 350 XP | 5 | 15 | 120 |
| Epic | 750 XP | 15 | 40 | 250 |
| Legendary | 1,500 XP | 40 | 100 | 500 |

Direct purchases and crafting identify the exact card before confirmation.
Dismantling consumes the selected instance, yields its fragment value, and
leaves an ownership-history event. A listed or reserved card cannot be
dismantled.

Customization treatments cost 30 XP (inscription), 60 (frame), 100 (refined),
150 (foil), 250 (engraved), 500 (masterwork), or 1,000 (illuminated). A card can
be customized once. Achievement cards remain account-bound and cannot be sold
or dismantled regardless of treatment.

Collection milestones count distinct owned ordinary definitions, not duplicate
instances:

| Completion | Reward |
|---|---|
| 25% | 50 deterministic-use XP |
| 50% | 100 deterministic-use XP |
| 75% | 150 deterministic-use XP and a decoration |
| 100% | 300 deterministic-use XP and a commemorative edition |

Milestones are durable. Selling cards later does not remove a previously
earned milestone, and reacquiring cards does not award it twice.

## Card market

All ordinary digital card sales settle in XP, never DC or cash. A successful
sale charges `ceil(0.05 * price)`; the fee is not credited to anyone and is
therefore removed from the XP economy. The seller receives deterministic-use
XP equal to the price minus the fee.

Supported workflows:

- fixed-price listings and direct purchase;
- buyer offers, seller acceptance or rejection, and seller counteroffers;
- one-for-one direct swaps that transfer both agreed instances or neither;
- automatic rejection of pending offers when a card is listed or sold;
- personal sale and listing history.

Achievement cards, creator editions, and restricted credentials cannot be
traded. A card in an active listing is reserved and cannot be dismantled,
customized, offered, or swapped.

## Scratch cards

An accepted contribution grants at most one scratch-card entitlement per
defined week. Entitlements cannot be bought, sold, or transferred. The server
commits the outcome before the reveal, and reopening the entitlement returns the
recorded result.

| Outcome | Probability |
|---|---|
| 50 earned XP | 35% |
| 100 earned XP | 25% |
| 2 Archive Fragments | 20% |
| 5 Archive Fragments | 10% |
| Standard foil | 6% |
| Collection decoration | 3% |
| Commemorative collectible | 1% |

## Achievements and progression

Achievements are either automatic (first contribution, first pull, first sale,
100 pulls, verified level 5 or 10, collection milestones) or evidence-based and
granted by an `ARCHIVE_ADMIN` or `ADMIN`. An awarded achievement that references
a card grants exactly one account-bound instance.

Verified experience uses the threshold `V(n) = 25(n-1)(n+2)`. Spending XP never
reduces verified experience, and purchasing XP never increases it.

## Administrative operations

The supported administrative routes are documented in
[API.md](API.md). In summary:

- `ARCHIVE_ADMIN`/`ADMIN` may grant a manual achievement with an evidence
  reference.
- `DMC_MEMBER`/`ADMIN` with a verified MFA session may recalculate the managed
  DC-to-XP rate. The prior rate, inputs, resulting rate, and approver are
  recorded in `xp_rate_history`.
- No route permits editing a balance or an ownership record directly. Every
  correction is a new event with a recorded reason and reference.

## Content

Migration `011_archive_content.sql` loads seven collections, sixty-three
ordinary cards distributed across all five rarities, seven commemorative
editions, and twenty-five achievement cards. Each card has a distinct
educational entry. Browser artwork is generated procedurally from the card's
`art_style`, `accent_color`, and stable code, so ordinary collection views do
not download print-resolution images or embedded Base64 assets.

## Remaining work

The Archive is independent of Build Lab gameplay. Build Lab now has functional
cards, twenty scenarios, sessions, and replay, but scenario authoring,
checkpoints, and independent competitive scoring remain. Atlas campaigns and
physical print fulfillment are still missing; see
[Known Limitations](development/KNOWN_LIMITATIONS.md).
