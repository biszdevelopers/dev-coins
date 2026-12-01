# Economic Model

This document defines the intended monetary and measurement rules of DCMS. It
is a design and policy document. It does not claim that the calculations are
implemented or tested.

Related documents:

- [Monetary constitution](MONETARY_CONSTITUTION.md)
- [Governance](../governance/GOVERNANCE.md)
- [Architecture](../architecture/ARCHITECTURE.md)
- [Threat model](../security/THREAT_MODEL.md)

## 1. Scope

The model covers:

- issuance and retirement of DevCoin (DC);
- issuance envelopes;
- the procurement budget and its relationship to supply;
- valuation of club-owned assets and formula-based issuance;
- the DevCoin Purchasing Power Index (DCPI);
- the chained Fisher Ideal DC Consumer Price Index (DC-CPI);
- marketplace and distribution analytics;
- the limits of these indicators.

It does not define prices, promise convertibility, or create a right to redeem
DC for cash, goods, or services.

## 2. Units, precision, and rounding

| Quantity | Representation | Example |
|---|---|---|
| DC amount | Integer minor units, `int64` | 8640 minor units = 86.40 DC |
| DC unit | 100 minor units | 1 DC = 100 minor units |
| USD amount | Integer cents, `int64` | 12000 cents = USD 120.00 |
| Market price | Integer DC minor units per goods unit | 3200 = 32.00 DC per unit |
| Basis points | Integer, 10000 bps = 100% | 1000 bps = 10% |
| Index level | Basis points or decimal, base 10000 | 10464 = 104.64 |

Rules:

1. Settlement amounts are integers. Binary floating point is never used for
   money or ledger arithmetic.
2. Parsing accepts `12`, `12.5`, and `12.50`; it rejects more than two decimal
   places. The present `parseDc` helper follows this rule.
3. Formatting shows the minor units as a decimal with up to two places.
4. Formula results that create DC are rounded down to a whole minor unit.
   Rounding down prevents issuing more than the formula allows.
5. Ratios used in indexes may be held at higher precision for display, but the
   published value records its precision and rounding rule.
6. Negative zero is not a valid stored amount.
7. A ledger entry amount is never zero.

The current index helpers use `double` for ratios and index levels. That is
analytics, not settlement. A value derived from an index must not be posted to
the ledger without an explicit integer conversion and a documented rounding
rule.

Examples:

| Input | Minor units | Formatted |
|---|---|---|
| `12` | 1200 | `12` |
| `12.5` | 1250 | `12.50` |
| `12.50` | 1250 | `12.50` |
| `0.01` | 1 | `0.01` |
| `-3.25` | -325 | `-3.25` |
| `12.345` | rejected | rejected |

## 3. Supply and control accounts

DC exists only as a ledger balance. There is no external token.

Wallet kinds:

- `MEMBER`: a participant's wallet.
- `TREASURY`: club operating funds.
- `ESCROW`: funds held for a trade, auction, or dispute.
- `ISSUANCE_CONTROL`: contra account for issuance.
- `RETIREMENT_CONTROL`: contra account for retirement.

Total supply:

```
S = sum(balance of MEMBER wallets)
  + sum(balance of TREASURY wallets)
  + sum(balance of ESCROW wallets)
```

Control accounts are excluded from supply. They record the other side of
issuance and retirement.

Every ledger transaction sums to zero:

```
sum(entries of transaction) = 0
```

Issuance of X:

```
ISSUANCE_CONTROL   -X
destination wallet +X
```

Retirement of X:

```
source wallet          -X
RETIREMENT_CONTROL     +X
```

Transfer of X:

```
source wallet      -X
destination wallet +X
```

Consequences:

- A transfer never changes supply.
- An escrow hold never changes supply.
- Issuance increases supply by X.
- Retirement decreases supply by X.
- A member balance is never negative.
- Control accounts may be negative (issuance) or positive (retirement) by
  design.

## 4. Issuance

Only the DMC may authorize issuance. Every issuance is a recorded proposal with
a category, rationale, amount, recipient, effective date, votes, and resulting
ledger transaction. There is no silent mint.

Authorized categories:

| Category | Purpose | Typical threshold |
|---|---|---|
| `GENESIS` | One-time initial distribution at organization creation | Constitutional process |
| `EDUCATIONAL_REWARD` | Bounties and learning rewards | Within an approved envelope, delegated execution |
| `PROJECT_CONTRIBUTION` | Approved project work | Ordinary issuance majority |
| `ASSET_ACQUISITION` | Formula-based issuance for a club-owned asset | Ordinary majority when within budget and formula |
| `MONETARY_POLICY` | Explicit supply or distribution adjustment | Extraordinary, two-thirds |
| `EXTRAORDINARY` | Exceptional event with written rationale | Extraordinary, two-thirds |

`RETIREMENT` is a proposal kind and ledger transaction kind, not an issuance
category.

Issuance constraints:

1. Amount is a positive integer number of minor units.
2. Recipient is a wallet in the same organization.
3. The recipient is not a control account.
4. The proposal is approved under the applicable quorum and threshold.
5. Any envelope limit is respected and consumption is recorded.
6. The effective date has been reached.
7. The ledger transaction, proposal execution link, and audit event commit
   together.
8. The same proposal cannot execute twice.

Issuance does not create a claim on assets, a redemption right, or a promise of
value.

## 5. Retirement

Retirement permanently reduces supply.

Rules:

1. Only the DMC may authorize retirement, at a two-thirds threshold.
2. The proposal states the source wallet, amount, rationale, supply change,
   purchasing-power impact, and effective date.
3. The source is the treasury, or a member wallet with the member's documented
   consent.
4. The system provides no confiscation mechanism. A member balance is not
   reduced by an administrative action outside a recorded proposal or a valid
   legal process.
5. Retirement is recorded as a ledger transaction and an audit event.
6. Re-issuance after retirement requires a new proposal. Retirement is not
   reversed by editing history.

Retirement may be used to correct excess issuance, reduce a surplus, or
implement a policy decision. It is not a punishment tool.

## 6. Envelopes

An issuance envelope authorizes up to a maximum amount of issuance in a
category over a period.

Fields:

- category;
- period start and end;
- maximum amount in minor units;
- consumed amount;
- status;
- approving proposal and votes.

Rules:

1. An envelope does not itself issue DC.
2. Issuance charged to an envelope cannot exceed the remaining amount.
3. Consumption is recorded at execution, not at approval.
4. Unused capacity expires at the end of the period.
5. Envelope adoption or change requires the extraordinary threshold, because it
   delegates future issuance capacity.
6. A bounty reward grant must reference an approved envelope and remain within
   it.
7. No negative envelope balance.

Delegated execution within an envelope is limited to the published rubric and
reward range. It is not discretionary minting.

## 7. Procurement budget and supply

The first deployment sets a procurement budget of USD 500.00, stored as 50000
cents.

This budget:

- is an expense ceiling for acquiring club assets;
- is not a supply cap;
- is not a reserve, collateral pool, or redemption fund;
- does not determine how much DC is issued;
- does not promise that DC is backed by USD or by the assets bought.

Example:

| Item | Amount |
|---|---|
| Initial procurement budget | USD 500.00 (50000 cents) |
| Asset purchase price | USD 400.00 (40000 cents) |
| Remaining budget | USD 100.00 (10000 cents) |
| Asset fair market value | USD 120.00 (12000 cents) |
| Haircut | 10% (1000 bps) |
| Reference DC price | USD 1.25 per DC (125 cents) |
| DC issued | 86.40 DC (8640 minor units) |

The DC issued is computed from the asset value and reference price, not from
the USD 500 budget. Spending USD 400 does not create 400 DC. Spending less does
not cap issuance at the unspent amount.

## 8. Asset acquisition and valuation

Only club-owned assets count as inventory. A member-owned asset is not club
inventory until ownership transfers and the transfer is recorded.

Intended sequence:

1. The DMC approves the acquisition proposal, including budget, seller,
   valuation method, and intended use.
2. The club acquires the asset and records the acquisition cost.
3. An evaluator records fair market value with comparables, condition grade,
   and evidence.
4. A haircut is applied.
5. Physical transfer and custody are recorded.
6. The asset is recorded as `CLUB` owned and `IN_INVENTORY`.
7. DC is issued to the seller using the formula below, linked to the asset,
   valuation, and approval.
8. Inventory movement and audit event are recorded.

Formula:

```
V = fair market value in USD cents
H = haircut in basis points, 0 <= H <= 10000
P = reference price in USD cents per 1 DC

DC_minor = floor(V * (10000 - H) * 100 / (10000 * P))
```

There is no intermediate rounding. The division is performed once at the end,
then rounded down to a whole DC minor unit. This matches the current
`calculateAcquisitionOffer` helper and avoids a one-unit difference from
rounding the collateral value first.

The reference price defaults to DCPI. If DCPI is stale, the acquisition cannot
use the formula silently. The DMC must either defer DC issuance or approve a
documented fallback reference price under the extraordinary threshold and
record why the fallback was used.

Worked example:

```
V = 12000 cents                  (USD 120.00)
H = 1000 bps                     (10%)
P = 125 cents per DC             (USD 1.25 per DC)

DC_minor = floor(12000 * 9000 * 100 / (10000 * 125))
         = floor(10800000000 / 1250000)
         = floor(8640)
         = 8640 minor units      (86.40 DC)
```

Sensitivity:

| Haircut | Haircut-adjusted value | DC at USD 1.25 | DC at USD 1.50 |
|---|---|---|---|
| 0% | USD 120.00 | 96.00 DC | 80.00 DC |
| 10% | USD 108.00 | 86.40 DC | 72.00 DC |
| 20% | USD 96.00 | 76.80 DC | 64.00 DC |

Controls against over-issuance:

- Comparable sales or listings, not an owner's assertion alone.
- Condition grade and evidence recorded.
- Haircut set by policy, default 10%.
- Evaluator review.
- DMC approval.
- Asset must actually transfer before issuance.
- Revaluation does not automatically issue or retire DC; it requires a new
  proposal.
- Audit and inventory counts can detect discrepancies.

Limits:

- Comparables may be sparse or manipulated.
- A USD reference value is an estimate, not a sale.
- The formula can over-issue if the reference DC price is stale or wrong.
- The asset may be illiquid; its recorded value is not a redemption promise.

## 9. DCPI: DevCoin Purchasing Power Index

DCPI estimates how many USD cents one DC represents, based on observed
marketplace trades. It is an indicative index, not a conversion promise and not
a price at which anyone is obliged to trade.

### 9.1 Observation

For each eligible trade i:

```
U_i = USD reference value per goods unit, in cents
p_i = DC price per goods unit, in minor units
Q_i = traded quantity of goods units

r_i = U_i * 100 / p_i
```

`r_i` is USD cents per 1 DC. The factor 100 converts DC minor units to DC.
If an observation stores the total USD value of the trade instead of the
per-unit value, divide by `Q_i` before computing `r_i`. Mixing total value with
a per-unit DC price would overstate the ratio.

Unit check:

```
U_i = 4000 cents, p_i = 3200 minor units
r_i = 4000 * 100 / 3200 = 125.00 cents per DC = USD 1.25 per DC
```

### 9.2 Eligibility

A trade is included when:

1. The organization is `LIVE` and the trade is not simulated, or the index is
   explicitly a simulation index.
2. The market is active in the current basket version.
3. The trade occurred within the rolling window, default 30 days.
4. The USD reference value is positive and recorded.
5. The DC price is positive.
6. The trade is not a self-trade. The matching engine prevents self-trades,
   and the index also rejects them.
7. The trade is not excluded by a recorded, auditable rule.

An exclusion is stored with a reason. There is no silent exclusion.

### 9.3 Weights

Each basket category has a weight in basis points. The category weight is split
equally among included observations in that category:

```
w_i = category_weight_bps / count(included observations in category)
```

The sum of weights over included observations is 10000 bps when every category
is represented. This prevents a category from gaining influence merely by
having more trades.

### 9.4 Weighted median

Sort observations by `r_i` ascending. Let `W` be the sum of weights. Find the
first observation k where the cumulative weight is at least `W / 2`. Its ratio
is the weighted median. This is the lower weighted median: if the cumulative
weight equals exactly `W / 2`, the lower observation is used. The current
`weightedMedian` helper implements that convention. No interpolation is
performed.

The median is chosen because it is resistant to a single extreme trade. It is
not resistant to coordinated manipulation or to a persistently stale reference
value.

### 9.5 Worked example

Basket weights: Electronics 5000 bps, Books 3000 bps, Tools 2000 bps.

| Trade | Category | USD value/unit U | DC price p | r (cents/DC) | Normalized weight |
|---|---|---|---|---|---|
| E1 | Electronics | 4000 | 3200 | 125.00 | 2500 |
| E2 | Electronics | 2500 | 2000 | 125.00 | 2500 |
| B1 | Books | 1500 | 1500 | 100.00 | 3000 |
| T1 | Tools | 3000 | 2000 | 150.00 | 1000 |
| T2 | Tools | 1800 | 1600 | 112.50 | 1000 |

Total weight: 10000. Half: 5000.

Sorted:

| r | Weight | Cumulative |
|---|---|---|
| 100.00 | 3000 | 3000 |
| 112.50 | 1000 | 4000 |
| 125.00 | 5000 | 9000 |
| 150.00 | 1000 | 10000 |

The first cumulative weight at or above 5000 is 9000, at r = 125.00. DCPI is
125.00 cents per DC, or USD 1.25 per DC.

Observation counts: 5 trades, 3 categories, 3 members. This meets the default
minimums of 5 trades, 3 categories, and 3 members.

### 9.6 Minimums and stale handling

Default minimums:

| Minimum | Default |
|---|---|
| Included trades | 5 |
| Represented categories | 3 |
| Distinct members | 3 |
| Window | 30 days |

All are configurable per organization within validated ranges.

If any minimum is not met:

1. No new DCPI value is published.
2. The last value is marked stale.
3. The snapshot records observation count, category count, member count, window
   start, and age.
4. The interface displays the stale marker and counts next to the value.
5. The asset issuance formula does not use the stale value silently.

A stale index is not the same as a zero index, and it is not interpolated.

### 9.7 Interpretation limits

- DCPI is a weighted median of observed trades, not an exchange rate.
- It can be stale in a thin market.
- It can move because the basket changed, not because the value of DC changed.
- It does not create a right to convert DC at that rate.
- It is not used to settle trades.
- It is not a promise of purchasing power.

## 10. DC-CPI: chained Fisher Ideal index

DCPI measures USD cents per DC from trade observations. DC-CPI is a separate
index that measures the change in DC prices of a defined basket over time.

### 10.1 Period formulas

For period t relative to t-1:

```
Laspeyres L_t = sum(p_t * q_0) / sum(p_0 * q_0)
Paasche   P_t = sum(p_t * q_t) / sum(p_0 * q_t)
Fisher    F_t = sqrt(L_t * P_t)
```

`p` is the DC price per unit. `q` is quantity in the basket. The Fisher index
is the geometric mean of the Laspeyres and Paasche indexes.

### 10.2 Chaining

```
I_0 = 10000 bps
I_t = I_{t-1} * F_t
```

The index is chained, so each period's change is applied to the previous
published level. Rounding is applied only at publication, not to the stored
chain factor.

### 10.3 Worked example

Two goods, base period 0 and period 1.

| Good | p0 (minor) | q0 | p1 (minor) | q1 |
|---|---|---|---|---|
| A | 1000 | 10 | 1100 | 9 |
| B | 2000 | 5 | 2000 | 6 |

Base expenditure:

```
sum(p0 * q0) = 1000*10 + 2000*5 = 20000 minor units
```

Period 1 expenditure:

```
sum(p1 * q1) = 1100*9 + 2000*6 = 21900 minor units
```

Laspeyres:

```
L = (1100*10 + 2000*5) / 20000
  = (11000 + 10000) / 20000
  = 21000 / 20000
  = 1.050000
```

Paasche:

```
P = 21900 / (1000*9 + 2000*6)
  = 21900 / (9000 + 12000)
  = 21900 / 21000
  = 1.042857
```

Fisher:

```
F = sqrt(1.050000 * 1.042857)
  = sqrt(1.095000)
  = 1.046422
```

Chained level:

```
I_1 = 10000 * 1.046422 = 10464.22 bps
```

Published as 10464 bps at integer precision, or 104.64 at two decimals,
depending on the configured display precision.

### 10.4 Basket changes

When the basket changes:

1. Create a new basket version with an effective date.
2. Keep the old observations and snapshots.
3. Compute an overlap or splice factor if both baskets are observed in the same
   period.
4. Publish the splice and the new series label.
5. Do not silently rebase the old series.

If no overlap exists, start a new series and mark the break. Comparisons across
the break are not presented as a continuous index.

## 11. Analytics indicators

These indicators describe activity and distribution. They are not policy
targets and do not prove welfare, fairness, or value.

### 11.1 VWAP

Volume-weighted average price:

```
VWAP = sum(P_i * Q_i) / sum(Q_i)
```

Example: 5 units at 10.00 DC and 5 units at 12.00 DC:

```
VWAP = (10*5 + 12*5) / 10 = 110 / 10 = 11.00 DC
```

### 11.2 TWAP

Time-weighted average price:

```
TWAP = sum(P_i * duration_i) / sum(duration_i)
```

Example: 10.00 DC for 2 hours, 12.00 DC for 1 hour:

```
TWAP = (10*2 + 12*1) / 3 = 32 / 3 = 10.67 DC
```

TWAP depends on how duration is sampled. The sampling rule must be published.

### 11.3 Spread

```
absolute_spread = best_ask - best_bid
midpoint        = (best_ask + best_bid) / 2
relative_spread = absolute_spread / midpoint
```

Example: best bid 1020 minor, best ask 1050 minor:

```
absolute_spread = 30 minor units = 0.30 DC
midpoint        = 1035 minor units = 10.35 DC
relative_spread = 30 / 1035 = 0.02899 = 2.90%
```

A wide spread indicates illiquidity or uncertainty. It is not a valuation.

### 11.4 Depth

Depth is the quantity available within a stated distance from the midpoint:

```
depth_bid(band) = sum(quantity of bids with price >= midpoint * (1 - band))
depth_ask(band) = sum(quantity of asks with price <= midpoint * (1 + band))
```

Example: midpoint 1035, band 2%, bids at 1020 for 100 units and 1000 for 200
units. The lower bound is 1014.30, so only the 1020 bid counts. Bid depth is
100 units.

The band and unit must be displayed with the number.

### 11.5 Velocity

```
velocity = DC payment volume in window / average DC supply in window
```

Example: 1200 DC traded over 30 days, average supply 5000 DC:

```
velocity = 1200 / 5000 = 0.24 per 30 days
```

Do not annualize without labeling the extrapolation. A 30-day window in a club
with term breaks is not comparable to a calendar year.

### 11.6 Gini coefficient of balances

For n balances sorted ascending x_1 <= ... <= x_n:

```
G = (2 * sum(i * x_i) - (n + 1) * sum(x_i)) / (n * sum(x_i))
```

Example: balances 100, 200, 300, 400.

```
sum(x) = 1000
sum(i*x) = 1*100 + 2*200 + 3*300 + 4*400 = 3000
G = (2*3000 - 5*1000) / (4*1000)
  = (6000 - 5000) / 4000
  = 0.25
```

Gini is sensitive to small samples and to zero balances. Report n with the
value. Do not use it as a disciplinary or ranking tool.

### 11.7 Herfindahl-Hirschman Index (HHI)

For market shares s_i expressed in percent:

```
HHI = sum(s_i^2)
```

Example: four equal members, 25% each:

```
HHI = 25^2 * 4 = 2500
```

Example: balances 100, 200, 300, 400 of 1000 total, shares 10%, 20%, 30%, 40%:

```
HHI = 100 + 400 + 900 + 1600 = 3000
```

Higher values indicate more concentration. HHI on wallet balances measures
distribution, not market power in a goods market. If used for a market, define
the share base explicitly.

### 11.8 Turnover

Turnover is market-specific:

```
turnover = traded goods units in window / average goods units available for sale
```

Example: 40 units traded, average 200 units listed: 0.20.

Velocity measures DC circulation; turnover measures goods market activity. They
are not interchangeable.

### 11.9 Coverage

Index coverage:

```
coverage = included basket weight / total active basket weight
```

Also report the counts that drive the stale decision: trades, categories,
members. A coverage of 100% with 5 trades is still thin.

## 12. MV = PY as a diagnostic only

The exchange equation:

```
M * V = P * Y
```

can be used as a consistency check:

- M = effective DC supply;
- V = DC velocity over the window;
- P = DC-CPI level divided by 100;
- Y = a real activity proxy in base-period units.

Example:

```
M = 986.40 DC
V = 0.24 per 30 days
P = 1.0464 (index 104.64 / 100)
Y = M * V / P
  = 986.40 * 0.24 / 1.0464
  = 226.24 base-period units
```

This is an identity under the chosen definitions, not evidence of causation.
It does not say that increasing M will raise P, that V is stable, or that Y is
measured correctly. It is not a policy target and must not be presented as a
forecast.

## 13. Supply walk-through

Initial state: 20 members receive 50.00 DC each.

```
Genesis issuance: 1000.00 DC = 100000 minor units
```

Then:

```
Asset acquisition issuance: 86.40 DC = 8640 minor units
Retirement from treasury:   100.00 DC = 10000 minor units
```

Supply:

```
S = 1000.00 + 86.40 - 100.00
  = 986.40 DC
  = 98640 minor units
```

Ledger view:

| Event | Wallet | Entry (minor) |
|---|---|---|
| Genesis | ISSUANCE_CONTROL | -100000 |
| Genesis | 20 member wallets | +5000 each |
| Acquisition | ISSUANCE_CONTROL | -8640 |
| Acquisition | seller wallet | +8640 |
| Retirement | TREASURY | -10000 |
| Retirement | RETIREMENT_CONTROL | +10000 |

Totals:

```
Issuance control: -108640
Retirement control: +10000
Sum of control accounts: -98640
Supply: 98640
```

The control accounts are the mirror of supply.

## 14. Model limitations

1. Thin markets make every index noisy and easier to influence.
2. USD reference values are estimates. They can be stale, subjective, or
   manipulated.
3. DCPI is a median of observed trades, not a conversion rate.
4. The asset formula depends on a reference price that may be stale.
5. A haircut reduces but does not eliminate valuation error.
6. Gini and HHI are descriptive and can mislead on small samples.
7. Velocity and turnover depend on window choice and term structure.
8. There is no arbitrage mechanism tying DC to USD, because there is no
   redemption and no DC/USD market.
9. Simulation data must be excluded from live indicators.
10. No indicator in this document is a promise of value, liquidity, or return.

## Related documents

- [Monetary constitution](MONETARY_CONSTITUTION.md)
- [Governance](../governance/GOVERNANCE.md)
- [Architecture](../architecture/ARCHITECTURE.md)
- [Legal safeguards](../compliance/LEGAL_SAFEGUARDS.md)
- [Known limitations](../development/KNOWN_LIMITATIONS.md)
