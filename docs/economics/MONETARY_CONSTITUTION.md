# Monetary Constitution

This document states the canonical monetary policy for the first DCMS
deployment at the Developers' Club. It is a governance document, not a
statute, contract, security, or legal instrument. It does not create rights
enforceable against any person, and it does not make DevCoin legal tender or a
regulated financial product.

The constitution is implemented only to the extent the software and operating
procedures actually enforce it. See
[ARCHITECTURE.md](../architecture/ARCHITECTURE.md) and
[KNOWN_LIMITATIONS.md](../development/KNOWN_LIMITATIONS.md). Where this text
and the software differ, the difference is a defect to be resolved, not a
license to ignore the policy.

## Article 1. Nature of DevCoin

1.1 DevCoin (DC) is an internal accounting unit used to record contributions,
rewards, purchases, and transfers inside one organization.

1.2 DC has a floating value. No par value, fixed price, exchange rate, or
redemption value is promised.

1.3 DC is not legal tender, a security, a deposit, electronic money, a
commodity, an investment contract, or a claim on any reserve, account, or
asset. Holding DC does not confer ownership of club assets.

1.4 There are no cash deposits into DC and no cash redemptions from DC. There
is no interest, dividend, profit share, or yield.

1.5 No person guarantees the value, liquidity, convertibility, or continued
operation of DC. A decision not to accept DC is permitted unless a separate
club policy says otherwise.

1.6 The initial procurement budget of USD 500.00 is an expense ceiling for
buying club assets. It is not a supply cap, a reserve, a collateral pool, or a
promise that DC is backed by USD or by assets.

1.7 Public materials must not describe DC as money, cash, an investment, a
store of value, a guaranteed asset, or a claim on USD. They may describe it as
an internal educational unit with a floating value.

## Article 2. Scope

2.1 This constitution applies to every organization that adopts it. A
`GAME_SIMULATION` organization must adopt a simulation policy that is clearly
separate from live policy and clearly labeled as simulated.

2.2 The constitution governs issuance, retirement, envelopes, DMC authority,
records, disclosures, and amendment. It does not govern employment, grades,
membership discipline, or the club's external legal obligations, which are
governed by separate policies and law.

2.3 A member's acceptance of DC does not waive any right under applicable law.

## Article 3. Supply, ledger, and control accounts

3.1 DC exists only as a ledger balance recorded by the system.

3.2 Every ledger transaction is double-entry and sums to zero. Every entry is
recorded with an amount, wallet, transaction, and timestamp.

3.3 Member, treasury, and escrow wallets may not have negative balances.
Issuance and retirement control accounts are contra accounts and may be
negative or positive by design.

3.4 Supply is the sum of member, treasury, and escrow wallet balances. Control
accounts are excluded from supply and record the other side of issuance and
retirement.

3.5 Ledger entries and audit events are append-only. Corrections are made by a
new, recorded transaction, not by editing history.

3.6 A transfer between wallets never changes supply. An escrow hold never
changes supply.

## Article 4. Issuance

4.1 Only the DevCoin Monetary Council (DMC) may authorize issuance.

4.2 Every issuance requires a recorded proposal stating:

- category;
- amount in minor units;
- recipient;
- rationale;
- financial impact;
- expected supply change;
- expected purchasing-power impact;
- effective date;
- votes, abstentions, and recusals.

4.3 Authorized categories are `GENESIS`, `EDUCATIONAL_REWARD`,
`PROJECT_CONTRIBUTION`, `ASSET_ACQUISITION`, `MONETARY_POLICY`, and
`EXTRAORDINARY`. No other category may issue DC.

4.4 Genesis issuance is a one-time initial distribution at organization
creation. It requires the constitutional process.

4.5 Ordinary issuance requires a quorum and a majority of votes cast for and
against, as defined in [GOVERNANCE.md](../governance/GOVERNANCE.md).

4.6 Extraordinary issuance requires a quorum and at least two-thirds of votes
cast for and against.

4.7 Issuance charged to an envelope may not exceed the remaining envelope
amount. Consumption is recorded at execution.

4.8 No issuance may be made to an issuance control, retirement control, or
escrow wallet as a destination for member benefit. Escrow receives funds only
through a hold.

4.9 There is no silent mint. An issuance without a proposal, vote record, and
ledger transaction is invalid and must be reversed through the correction
process.

4.10 Issuance does not create a redemption right, a guarantee, or a claim on
club assets. It increases the number of DC in existence.

## Article 5. Envelopes

5.1 An envelope authorizes up to a maximum issuance in a category over a
defined period.

5.2 Envelope adoption or modification requires the extraordinary threshold,
because it delegates future issuance capacity.

5.3 Delegated execution within an envelope is permitted only for
`EDUCATIONAL_REWARD` grants that follow a published rubric and reward range,
or for another category explicitly named in the envelope.

5.4 An envelope does not itself create DC. Unused capacity expires at the end
of its period.

5.5 No envelope may have a negative remaining amount.

## Article 6. Retirement and no confiscation

6.1 Only the DMC may authorize retirement, at a two-thirds threshold.

6.2 Retirement permanently reduces supply. It is recorded as a proposal, a
ledger transaction, and an audit event.

6.3 Retirement may draw from the treasury or from a member wallet with the
member's documented consent.

6.4 The system provides no confiscation mechanism. No administrator, DMC
member, or software operator may reduce a member's balance by editing records,
by an unreported adjustment, or by an administrative action outside this
constitution and applicable law.

6.5 A valid legal process that compels action is handled externally with
counsel and recorded. It is not implemented as a hidden ledger edit. The
software must not be used to disguise a compulsory transfer as a normal
transaction.

6.6 Retirement is not punishment and must not be presented as a penalty.

6.7 Re-issuance after retirement requires a new proposal. Retirement is not
reversed by editing history.

## Article 7. The DevCoin Monetary Council

7.1 The DMC consists of the club leadership and two appointed evaluators. An
evaluator is appointed to the DMC and holds both `DMC_MEMBER` and `EVALUATOR`;
the `EVALUATOR` role alone carries review duties but not a vote.

7.2 Only DMC members vote on monetary proposals. Operational administrators do
not acquire a vote merely by holding the `ADMIN` role.

7.3 A quorum requires more than half of eligible seats, including at least one
evaluator. A recused seat is excluded from the eligible seats for that
proposal. Both evaluator seats must be filled for a constitutional amendment.

7.4 A member with a conflict of interest must disclose it and recuse. The
recusal and reason are recorded.

7.5 The DMC may:

- issue and retire DC under this constitution;
- adopt and modify envelopes;
- approve asset acquisitions within the procurement budget;
- set index parameters within validated ranges;
- appoint evaluators;
- publish and update disclosures;
- commission audits and reviews.

7.6 The DMC may not:

- confiscate balances;
- issue without a recorded proposal and vote;
- bypass the ledger, audit chain, or database constraints;
- promise a fixed value, redemption, interest, or return;
- amend this constitution without the amendment process;
- use emergency powers to mint, retire, or change thresholds;
- retaliate against an auditor or member for a good-faith report.

7.7 DMC members serve under the club's conflict-of-interest policy. A vote
cast without the required disclosure is invalid.

## Article 8. Procurement budget and assets

8.1 The initial procurement budget is USD 500.00. It is an expense ceiling,
not a supply cap and not a reserve.

8.2 Asset acquisition requires a DMC-approved proposal, a documented
acquisition, a fair-market valuation with comparables, a haircut, a physical
transfer record, an inventory record, and a linked issuance when DC is issued.

8.3 Only club-owned assets count as inventory. A member-owned asset does not
count until ownership transfers and is recorded.

8.4 The issuance formula is defined in
[ECONOMIC_MODEL.md](ECONOMIC_MODEL.md). It uses fair market value, haircut, and
a reference DC price. The reference price defaults to DCPI.

8.5 If DCPI is stale, the DMC must either defer DC issuance or approve a
documented fallback price under the extraordinary threshold. The fallback and
its rationale are recorded.

8.6 Revaluation does not automatically issue or retire DC. It requires a new
proposal.

8.7 The budget may be changed only through the constitutional amendment
process, because it limits the club's external financial exposure.

## Article 9. Disclosures

9.1 The organization must publish, in a location members can find:

- the nature of DC and its risks;
- the current supply and recent issuance and retirement;
- active envelopes and their consumption;
- DMC members and evaluators;
- proposal records, with privacy-safe vote detail;
- the DCPI method, current value or stale status, and observation counts;
- the DC-CPI method and any basket change;
- a summary of club-owned assets and the procurement budget spent;
- the complaints and dispute process;
- a statement that DC is not legal tender, not redeemable, and not guaranteed.

9.2 Disclosures must be accurate, clear, and not misleading. Material risks may
not be buried in unrelated text.

9.3 Member balances are not public by default. Aggregate or role-based
reporting is permitted and is not, by itself, omission of a material financial
fact. See [PRIVACY.md](../../PRIVACY.md) and
[DATA_PROTECTION.md](../privacy/DATA_PROTECTION.md).

9.4 No disclosure may claim government approval, certification, insurance,
guaranteed value, or backing that does not exist.

## Article 10. Records and audit

10.1 Every monetary proposal, vote, issuance, retirement, transfer, trade,
escrow movement, asset acquisition, and configuration change is recorded.

10.2 Audit events are append-only and chained per organization. The chain is
tamper-evident, not absolutely immutable. A database operator with sufficient
control can rewrite the chain.

10.3 Auditors have read-only access to complete financial and governance
history, excluding secrets such as password hashes and session tokens.

10.4 Audit access is logged. The DMC may not delete audit records to conceal an
action.

10.5 Records are retained under the organization's retention policy and
applicable law. Ledger and audit integrity takes precedence over routine
deletion; identity data may be pseudonymized where the law allows.

## Article 11. Emergency powers

11.1 An administrator may take time-bound operational action to contain an
incident: suspend an account, disable a market, pause trading, rotate secrets,
restore a backup, or preserve evidence.

11.2 Emergency action may not:

- issue or retire DC;
- change a balance;
- change a threshold, quorum, or envelope;
- appoint or remove a DMC member;
- seize or confiscate an asset or balance;
- erase audit records.

11.3 A trading pause is not a confiscation. Balances remain recorded and
visible to their owners.

11.4 An emergency action expires after 72 hours unless the DMC ratifies it.
Ratification must occur within 7 days. If it does not, the action is lifted and
the incident record states why.

11.5 Every emergency action is audited and summarized in the next disclosure.

## Article 12. Amendment

12.1 An amendment requires:

- a written proposal with the exact text;
- a notice period of at least 7 days;
- a quorum;
- at least two-thirds of votes cast for and against;
- approval by both evaluators;
- a recorded effective date.

12.2 Amendments apply prospectively unless they correct a clerical error.
They do not retroactively validate an invalid issuance, retirement, or
confiscation.

12.3 An amendment may not authorize confiscation, remove audit access, permit
false disclosures, or convert DC into a redeemable claim without a separate
legal and governance review. An amendment that does so is invalid under this
constitution.

12.4 The DMC must publish the amended text, the vote record, and a summary of
the change.

## Article 13. Interpretation and severability

13.1 This constitution is interpreted together with
[GOVERNANCE.md](../governance/GOVERNANCE.md) and
[ECONOMIC_MODEL.md](ECONOMIC_MODEL.md). If they conflict, this constitution
controls on matters of monetary policy; the governance document controls on
procedure.

13.2 If a provision is invalid or unenforceable, the remaining provisions
continue. The invalid provision is replaced by the closest lawful policy that
preserves its purpose.

13.3 Nothing in this constitution is legal, tax, or investment advice. The
organization must obtain independent review before operating with real student
data, real assets, or public claims. See
[LEGAL_SAFEGUARDS.md](../compliance/LEGAL_SAFEGUARDS.md).

## Adoption

This text is a draft for the first deployment. Adoption requires a recorded
constitutional vote under Article 12. Until that vote is recorded, the document
is a proposal, not an adopted constitution.

## Related documents

- [Economic model](ECONOMIC_MODEL.md)
- [Governance](../governance/GOVERNANCE.md)
- [Architecture](../architecture/ARCHITECTURE.md)
- [Legal safeguards](../compliance/LEGAL_SAFEGUARDS.md)
- [Privacy notice](../../PRIVACY.md)
