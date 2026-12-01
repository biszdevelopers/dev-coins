# Legal Safeguards

This document describes design safeguards intended to reduce legal and
regulatory risk. It is not legal advice, not a legal opinion, and not evidence
of compliance. It does not claim approval, endorsement, or certification by the
Federal Trade Commission, any other regulator, any school, or any auditor.

The deploying organization must obtain independent counsel before operating
with real student data, real assets, public claims, or real money.

Related documents:

- [Monetary constitution](../economics/MONETARY_CONSTITUTION.md)
- [Data protection](../privacy/DATA_PROTECTION.md)
- [Privacy notice](../../PRIVACY.md)
- [Security policy](../../SECURITY.md)

## 1. Why this document exists

DevCoin is unusual: it is an internal unit with a floating value, a marketplace,
governance, and educational rewards. That combination can attract scrutiny even
when no cash redemption exists. The main risks are:

- misleading claims about value, backing, or returns;
- unclear disclosures about supply and governance;
- tax treatment of barter, prizes, and awards;
- student privacy and education records;
- money transmission, securities, commodities, or gambling characterization;
- complaints and disputes that are not handled consistently;
- records that cannot support the organization's statements.

The safeguards below are preventive. They do not replace counsel.

## 2. FTC-oriented principles

The design follows principles similar to the FTC Act's prohibition on unfair or
deceptive practices:

1. **Substantiate claims.** Every material claim about DC, the index, assets,
   rewards, or governance must have evidence before it is published.
2. **Be clear and conspicuous.** Material terms and risks must be easy to find,
   not buried in a long document or revealed after a transaction.
3. **Do not omit material facts.** A statement that is literally true but
   misleading because of what it leaves out is a problem.
4. **Do not promise outcomes.** No guaranteed value, appreciation, liquidity,
   return, or approval.
5. **Match the audience.** Explanations for students and club members must be
   understandable. Technical disclaimers do not cure a misleading headline.
6. **Keep the claim and the reality aligned.** If the software changes, update
   the claim or stop making it.

These are design principles, not a legal conclusion that any particular
statement is lawful.

## 3. Claims that must not be made

Do not state or imply that:

- DC is legal tender, cash, money, or accepted as payment outside the
  organization;
- DC is redeemable for USD, cash, goods, or any asset at a fixed rate;
- DC is backed by USD, gold, club assets, the procurement budget, or a reserve;
- DC will appreciate, hold value, or produce a return;
- holding DC is an investment, savings account, deposit, or security;
- the organization is a bank, custodian, money transmitter, or payment
  processor;
- the FTC, a school, a regulator, or an auditor approved or certified the
  system;
- the system is "compliant" with GDPR, COPPA, FERPA, PIPL, ASVS, or any other
  standard without a specific, documented assessment;
- a hash chain makes records absolutely immutable;
- the DCPI is an exchange rate or a promise to convert;
- participation is required for a grade, employment, or membership unless that
  is separately and lawfully true;
- rewards are wages, salary, or employment compensation;
- data is "anonymous" if it can reasonably be re-identified.

## 4. Required disclosures

Before a member participates, publish:

1. **Nature.** DC is an internal educational unit with a floating value. It is
   not legal tender, a security, a deposit, or a redemption claim.
2. **No cash conversion.** There are no cash deposits or redemptions through
   the system. No interest or dividends are paid.
3. **No guarantee.** No person guarantees value, liquidity, or continued
   operation.
4. **Procurement budget.** The USD 500 initial procurement ceiling is a spending
   limit, not a supply cap, reserve, or backing.
5. **Issuance and retirement.** Who can issue or retire, under what thresholds,
   and where the records are published.
6. **Index limits.** DCPI is a weighted median of observed trades. It can be
   stale, thin, or manipulated. It is not a conversion promise.
7. **Risk.** DC may lose purchasing power, become illiquid, or stop being
   accepted. The service may be discontinued.
8. **Governance.** DMC composition, quorum, thresholds, recusal, and amendment
   process.
9. **Data.** What is collected, who sees it, how long it is kept, and how to
   request access or deletion.
10. **Complaints.** How to complain, expected response, and dispute process.
11. **Simulation.** Classroom records are simulated and separate from live
   records.
12. **No legal approval.** The software and documents do not constitute legal,
   tax, or investment advice.

Disclosures must be available before the member's first transaction and
re-published when materially changed.

## 5. Claims register

Maintain a claims register for every material public statement about DC, its
value, backing, rewards, index, or governance.

Suggested fields:

| Field | Meaning |
|---|---|
| Claim ID | Stable identifier |
| Exact text | The claim as published, including headline and image text |
| Channel | Website, handout, slide, email, social post, verbal script |
| Owner | Person accountable for accuracy |
| Evidence | Source, calculation, or record that supports it |
| Date published | First publication |
| Review date | Next review |
| Reviewer | Person who checked it |
| Expiry | When it must be re-approved or removed |
| Status | Active, corrected, withdrawn |

Rules:

- No claim without an owner and evidence.
- A claim about a number (supply, budget, index) must state the date and source.
- A claim about the future must be framed as a possibility, not a promise.
- Corrected claims are retained in the register with the correction date.
- Marketing language does not bypass the register.

## 6. Asset and tax records

DCMS records club assets and DC issuance. It does not determine tax treatment.

Potential tax issues to review with a qualified tax adviser:

- **Barter.** A trade of goods for DC may be a barter transaction. Fair market
  value, timing, and reporting may apply.
- **Prizes and awards.** Bounty rewards may be prizes or awards. Whether they
  are income, and whether withholding or reporting applies, depends on facts
  and jurisdiction.
- **Income.** A member who receives DC for work or a reward may have taxable
  income even if no cash changes hands.
- **Sales tax.** Auctions or sales of goods may trigger sales tax or similar
  obligations.
- **Deductions and records.** Acquisition cost, fair market value, haircut, and
  disposition should be recorded.
- **Reporting thresholds.** Do not assume a threshold applies or does not
  apply. Confirm with counsel.

Records to keep:

- acquisition date, seller, price, and payment method;
- valuation method, comparables, condition, and evaluator;
- haircut and reference price;
- DC issued and ledger transaction;
- physical transfer and custody;
- inventory movement;
- disposition or auction result;
- approvals and votes.

Do not describe a reward as tax-free, non-taxable, or a gift unless counsel has
confirmed it for the specific facts.

## 7. Complaints and disputes

A complaint process is a consumer-protection safeguard, not a substitute for
legal rights.

Design:

1. A member can file a complaint in the system or through a published channel.
2. The complaint receives an ID, status, and owner.
3. The organization acknowledges it within a stated target time.
4. The organization investigates and records findings.
5. The resolution states what was done and why.
6. The member is told how to escalate internally.
7. A trade or auction dispute is linked to the escrow and decided by someone
   without a conflict.
8. Retaliation is prohibited.

Do not delete complaints to improve metrics. Do not promise a resolution
outcome in advance.

## 8. Education and children

Before real student data:

- determine whether records are education records under FERPA;
- determine whether COPPA applies and obtain verifiable parental consent where
  required;
- review state student privacy laws;
- sign a school-official or data-processing agreement where applicable;
- provide parent notice and access;
- limit collection to what the educational purpose requires;
- prohibit advertising, profiling, and sale;
- separate classroom simulation from live records;
- train teachers on data handling.

The classroom mode is described in
[CLASSROOM_MODE.md](../classroom/CLASSROOM_MODE.md). It is not a claim that the
mode is COPPA or FERPA compliant.

## 9. State privacy laws

US state privacy laws may grant rights to access, correct, delete, or opt out of
certain processing. Obligations depend on the organization's size, revenue,
data volume, and jurisdiction. Even where a law does not apply, the design
supports access, correction, export, and deletion as good practice.

Review:

- notices at collection;
- sensitive data restrictions;
- opt-out requirements;
- processor contracts;
- data protection assessments;
- retention limits;
- breach notification.

## 10. Mainland China

A mainland-China deployment requires a separate review under PIPL, the
Cybersecurity Law, and the Data Security Law. Key issues include:

- lawful basis and separate consent;
- sensitive personal information, including minors under 14;
- data localization and cross-border transfer;
- security assessment or certification;
- domestic hosting and vendor oversight;
- incident reporting;
- local representative or data protection officer;
- content and marketplace rules.

Do not reuse a US or EU notice. Obtain local counsel and a local hosting review.

## 11. Financial regulatory screening

Before live operation, counsel should assess whether the design or its
marketing implicates:

- money transmission or payment services;
- securities or investment contracts;
- commodities or derivatives;
- gambling, lottery, or prize competition rules;
- consumer credit or lending;
- unclaimed property;
- escheat;
- sanctions or anti-money-laundering obligations.

The absence of cash redemption reduces some risks but does not eliminate all of
them. A secondary market, auctions, prizes, or promises about value can change
the analysis. Do not rely on this document for that analysis.

## 12. Records and retention

Keep records sufficient to support:

- every material public claim;
- every issuance, retirement, and asset acquisition;
- every DMC decision and vote;
- every complaint and dispute;
- every privacy request and response;
- every security incident;
- every independent review.

Retention must satisfy tax, education, consumer-protection, and limitation
periods. Do not destroy records during an investigation or legal hold.

## 13. Independent review gates

The following gates are design requirements, not completed work:

| Gate | When | Evidence required |
|---|---|---|
| Security review | Before live operation | Threat model review, test results, remediation record |
| Privacy review | Before real personal data | Data inventory, notice, retention, DPIA where required |
| Legal review | Before live operation and public claims | Written opinion or memo from qualified counsel |
| Tax review | Before rewards, barter, or auctions | Written analysis for the jurisdiction |
| Education review | Before student data | School or district approval, COPPA/FERPA analysis |
| China review | Before mainland deployment | PIPL and local hosting analysis |
| Financial regulation review | Before public operation | Money transmission, securities, commodities, gambling analysis |

No gate is satisfied by this document. Each requires a named reviewer, date, and
written result.

## 14. No certification claim

DCMS targets OWASP ASVS 5.0 Level 2 as a design goal. That is not a
certification, attestation, or audit. The repository does not claim:

- SOC 2, ISO 27001, PCI DSS, or any other certification;
- FTC, regulatory, or government approval;
- legal or tax compliance;
- that a security test was completed;
- that an independent review was performed.

Any future claim must name the assessor, scope, date, and standard, and must be
supported by a report the organization can produce.

## 15. Contact

Deployment contact placeholder:

```
[LEGAL CONTACT - CONFIGURE BEFORE DEPLOYMENT]
```

The deployer must replace this with a monitored contact and a process for
legal, privacy, tax, and complaint matters. Do not operate with real student
data or public claims until this is configured.

## Related documents

- [Monetary constitution](../economics/MONETARY_CONSTITUTION.md)
- [Economic model](../economics/ECONOMIC_MODEL.md)
- [Data protection](../privacy/DATA_PROTECTION.md)
- [Privacy notice](../../PRIVACY.md)
- [Security policy](../../SECURITY.md)
- [Known limitations](../development/KNOWN_LIMITATIONS.md)
