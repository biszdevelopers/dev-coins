# DCMS Economic Simulation (`dcms-sim`)

Standalone, in-memory scenario engine for exploring DCMS monetary and market
assumptions. It uses synthetic agents and synthetic commodities. It does not
connect to PostgreSQL, read live balances, call HTTP services, or modify any
database.

## Build and run

`dcms-sim` is built by the existing CMake project from all `simulations/**/*.cpp`
files and links `dcms_core` for the pure domain helpers.

```sh
cmake --build .build/dev --target dcms-sim
./.build/dev/dcms-sim --scenario all --seed 2026
```

On Windows PowerShell the executable is `.\.build\dev\dcms-sim.exe`.

Defaults: scenario `all`, seed `2026`, 180 days, 40 agents, output directory
`simulations/reports`.

```text
dcms-sim [--scenario NAME|all] [--seed N] [--days N] [--agents N]
         [--no-write] [--out DIR] [--self-test]
```

- `--scenario NAME` runs one scenario; `all` runs every scenario and writes a
  comparison summary.
- `--seed`, `--days`, and `--agents` override the scenario defaults. The
  shock scenarios use a fixed window that starts on day 75; a shorter
  `--days` run may not include the shock.
- `--no-write` prints summaries without creating files.
- `--out DIR` changes the report directory. Directories are created as needed.
- `--self-test` runs invariant and deterministic-replay checks and exits
  non-zero on failure. It does not write reports.

Invalid or missing arguments exit non-zero with a message.

## Scenarios

| Name | What it changes |
|---|---|
| `excessive_issuance` | Expansion issuance grows faster than the commodity base. |
| `asset_scarcity` | Commodity stock is reduced, demand pressure is elevated, and issuance contracts with retirement. |
| `inventory_expansion` | Commodity stock expands steadily under fixed issuance. |
| `member_growth` | New members join periodically; expansion issuance scales with members. |
| `low_participation` | Only a small share of members trade, so observations are often stale. |
| `concentrated_holdings` | Initial balances, holdings, and rewards are skewed. |
| `artificial_volume` | High order frequency and order size produce many trades at tight quotes. |
| `unequal_rewards` | The daily envelope is concentrated on fewer recipients. |
| `demand_shock` | A temporary demand spike distorts prices and observations. |
| `supply_shock` | A temporary supply shortage makes sellers withhold units. |

Issuance policies are `FIXED_ENVELOPE` (fixed daily cap), `EXPANSION`
(issuance includes a per-member component), and `CONTRACTION` (daily taper
with optional retirement of gross issuance). Demand and supply shocks are
scenario parameters, not separate issuance policies.

## Model summary

- Agents have balance, savings/spending propensity, earning frequency, trade
  frequency, risk tolerance, commodity holdings, and a participation flag.
- Commodities have an id, name, category, USD reference value, stock, and
  condition (condition scales the effective reference value).
- Each day: member growth, inventory growth, reference-price movement,
  policy issuance, order generation, price-time matching, settlement, and
  metrics. Unfilled orders are canceled at the end of the day.
- Orders are limit orders around a moving reference price. Buy and sell books
  are matched separately with `matchIncomingOrder`; the resting order's price
  is the execution price. Self-trades are skipped. Orders are funded or
  reserved before they enter the book, so balances and holdings cannot go
  negative. A partially fundable order is reduced; an unfundable order is
  skipped.
- Money is stored as integer minor units (1 DC = 100). Floating point is used
  only for analytics and price/quantity selection, never as the accounting
  ledger.

## Determinism

The PRNG is a local SplitMix64 initialized from the CLI seed and scenario name.
There is no `random_device`, no time-based seed, and no iteration over
unordered containers. The same seed and configuration produce the same
synthetic path on the same build and platform. Compiler or math-library
differences can change the last digits of floating-point analytics.

## Reports

For each scenario the tool writes:

- `simulations/reports/<scenario>-seed-<seed>.md`
- `simulations/reports/<scenario>-seed-<seed>.json`

With `--scenario all` it also writes:

- `simulations/reports/summary-seed-<seed>.md`
- `simulations/reports/summary-seed-<seed>.json`

The Markdown report contains configuration, assumptions, daily supply/activity
metrics, daily price/concentration metrics, aggregate metrics, and commodity
state. The JSON has the same data plus per-agent final state.

Report fields include outstanding and circulating supply, issuance,
retirements, VWAP, DCPI (quantity-weighted median USD per DC), Fisher index
against the day-0 basket, velocity, Gini, HHI, trading participation, trade
count, median price, stale flag, and confidence (`HIGH`, `MEDIUM`, `LOW`, or
`STALE`). Gini and HHI use agent wealth valued at the moving reference price.
Velocity is daily DC notional divided by circulating DC (participating agents'
balances). Days below the observation minimums are marked `STALE`; when there
are no trades at all, DCPI is carried forward from the last observation or the
day-0 anchor.

## Synthetic-data warning

This is a model, not a price oracle. It does not estimate real DC value,
investment merit, or future market prices. Every number is conditional on the
scenario parameters, the simplified matching model, and the synthetic agents.
The USD reference anchor (1 DC = 1 USD at day 0) is only a modeling convention.

## Known limitations

- One price per commodity per fill; no fees, taxes, borrowing, short selling,
  leverage, or external liquidity.
- Resting orders are canceled daily; there is no multi-day order book.
- Rewards are distributed by a simple eligibility draw and equal/concentrated
  weights, not by a calibrated behavioral model.
- DCPI is a trade-based observation, carried forward when a day has no
  trades; it is not an independent valuation.
- The Fisher index uses representative daily prices and stock quantities, not
  a survey basket. Pooled VWAP and median price depend on the daily commodity
  mix; use the commodity table for per-commodity prices.
- Confidence labels are sample-size heuristics, not statistical guarantees.
- New members join with zero balance and no holdings.

## Verification

The repository's syntax checker can validate the files without a full build:

```sh
python scripts/cpp-syntax-check.py \
  simulations/main.cpp \
  simulations/model/Economy.cpp \
  simulations/scenarios/Scenarios.cpp \
  simulations/reports/ReportWriter.cpp
```

`--self-test` additionally checks ledger conservation, trade balance, absence
of self-trades, non-negative balances/holdings, finite positive index values,
and identical signatures for repeated same-seed runs.
