# DCMS Simulation Summary (seed 2026)

> Synthetic model output. It is not a price oracle, not investment advice, and not evidence of real market value. Results are conditional on the scenario assumptions.

This table compares scenario parameter sets, including monetary policy variants. It is a synthetic comparison, not a policy recommendation.

| Scenario | Policy | Rewards | Final members | Final supply DC | Issuance DC | Retired DC | Final DCPI | DCPI change | Fisher | Gini | HHI | Avg velocity | Trades | Stale days | Final confidence |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `excessive_issuance` | EXPANSION | EQUAL | 40 | 132000 | 72000 | 0 | 0.9248 | -7.99% | 1.1259 | 0.0773 | 254.6 | 0.0065 | 2216 | 1 | MEDIUM |
| `asset_scarcity` | CONTRACTION | EQUAL | 40 | 65824.62 | 5943.51 | 118.89 | 0.4461 | -54.44% | 2.4537 | 0.0584 | 253.7 | 0.0040 | 849 | 40 | STALE |
| `inventory_expansion` | FIXED_ENVELOPE | EQUAL | 40 | 69000 | 9000 | 0 | 1.6072 | 59.92% | 0.6389 | 0.1250 | 338.5 | 0.0053 | 1660 | 2 | MEDIUM |
| `member_growth` | EXPANSION | EQUAL | 60 | 91500 | 31500 | 0 | 0.9268 | -7.94% | 1.0830 | 0.3168 | 226.3 | 0.0049 | 1411 | 9 | MEDIUM |
| `low_participation` | FIXED_ENVELOPE | EQUAL | 40 | 65400 | 5400 | 0 | 0.9920 | -0.64% | 0.9984 | 0.0597 | 253.9 | 0.0022 | 153 | 174 | STALE |
| `concentrated_holdings` | FIXED_ENVELOPE | CONCENTRATED | 40 | 69000 | 9000 | 0 | 0.9685 | -2.95% | 1.0744 | 0.5626 | 1026.8 | 0.0037 | 912 | 35 | LOW |
| `artificial_volume` | FIXED_ENVELOPE | EQUAL | 40 | 109000 | 9000 | 0 | 0.9646 | -3.62% | 1.0976 | 0.0162 | 250.2 | 0.0082 | 2456 | 0 | MEDIUM |
| `unequal_rewards` | FIXED_ENVELOPE | CONCENTRATED | 40 | 81600 | 21600 | 0 | 0.9329 | -6.11% | 1.0732 | 0.3078 | 409.3 | 0.0051 | 1370 | 12 | MEDIUM |
| `demand_shock` | FIXED_ENVELOPE | EQUAL | 40 | 69000 | 9000 | 0 | 0.6237 | -37.73% | 1.6320 | 0.0325 | 250.9 | 0.0058 | 1167 | 27 | STALE |
| `supply_shock` | FIXED_ENVELOPE | EQUAL | 40 | 69000 | 9000 | 0 | 0.6760 | -31.89% | 1.5014 | 0.0275 | 250.7 | 0.0064 | 1340 | 13 | MEDIUM |

## Scenario notes

- **`excessive_issuance`** - High expansion issuance adds cash faster than the commodity base grows.
- **`asset_scarcity`** - Commodity stock is reduced, demand pressure is elevated and issuance contracts with retirement.
- **`inventory_expansion`** - Commodity stock expands steadily while issuance stays fixed.
- **`member_growth`** - New members join periodically and expansion issuance scales with member count.
- **`low_participation`** - Only a small share of members are active, so observations are often stale.
- **`concentrated_holdings`** - Initial balances, commodity holdings and rewards are skewed toward a small group.
- **`artificial_volume`** - High order frequency and order size produce a large trade count at tight quotes without a corresponding change in the real economy.
- **`unequal_rewards`** - The same daily envelope is concentrated on the top reward recipients.
- **`demand_shock`** - A temporary demand spike raises buy pressure and distorts the price observations.
- **`supply_shock`** - A temporary supply shortage makes sellers withhold units and raises the reference price.

---

Synthetic model output. It is not a price oracle, not investment advice, and not evidence of real market value. Results are conditional on the scenario assumptions.
