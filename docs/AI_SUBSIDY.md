# AI subsidy

The AI subsidy recognizes part of the extra cost of a more expensive model when
that cost is documented and the work is strong enough to justify it. It is not a
bonus for using AI, and a higher price never improves an assessment.

## Pricing registry

Every price is stored in micro-USD. One million micro-USD is one US dollar.
Prices are entered per million tokens for input, output, and cached input, plus
per-unit reasoning and tool charges. The registry also stores discounts,
credits, the official reference, and an effective timestamp.

No prices are seeded. An administrator adds the official prices that apply to a
model. A price that cannot be referenced should not be entered.

## Claim

A claim must refer to an accepted submission with a recorded reward grant. It
records:

- the provider, model, and version;
- the usage period;
- input, output, and cached tokens;
- reasoning and tool usage;
- directly attributable tool cost and discounts;
- the lower-cost comparator model;
- redacted evidence and an explanation;
- functionality, quality, and understanding scores.

A usage period can be claimed only once per submission, model, and period.
Rejected or cancelled claims do not block a corrected replacement.

## Calculation

Core quality uses the three primary rubric criteria:

```
Q = 100 (F + C + U) / 85
```

The quality ceiling is:

```
s(Q) = 0                           when Q < 70
s(Q) = 0.03 + 0.17 (Q - 70) / 30   when 70 <= Q <= 100
```

Actual cost is the sum of token, reasoning, and tool charges, less the
registered discount and credits, floored at zero. The lower-cost comparator is
costed with the same quantities and no tool or credit adjustments. Additional
recognized cost is:

```
dC = max(0, actual - comparator)
```

For individual base entitlement `B` and reference purchasing power `P` in
micro-USD per DC:

```
A = floor(min(B s(Q), 0.25 dC / P))
```

The result is stored in DC minor units. The reviewer sees the actual cost,
comparator cost, recognized cost, quality ceiling, and final subsidy.

## Eligibility

A claim requires:

- an accepted submission;
- normalized core quality of at least 70;
- demonstrated understanding of at least 15 of 25;
- a positive recognized additional cost;
- an approved funding envelope with room remaining;
- a combined team subsidy within 20% of the original bounty reward.

The reviewer cannot approve their own claim. The claimant can cancel a claim
while it is still pending.

## Settlement

Approval creates one balanced issuance transaction from the issuance control
account to the member wallet, consumes the selected envelope, and records three
earned XP per whole DC. The claim stores the ledger transaction and XP event so
it can be reconciled. A claim cannot settle twice.

## Evidence limits

This version stores claim evidence as restricted text metadata. File uploads and
document previews are not implemented yet, so a claim that depends on a private
invoice must attach the relevant redacted reference in the evidence field. Do
not store passwords, API keys, authentication tokens, or unrelated personal
billing data.

## API

See [API.md](API.md) for the implemented model, eligibility, claim, review, and
cancel routes.
