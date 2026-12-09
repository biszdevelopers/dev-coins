# Privacy Notice

This notice describes how a DCMS deployment is designed to handle personal
data. It is a template and a design summary, not a legal contract. The
organization that runs the deployment is responsible for the final notice and
for complying with applicable law.

This document does not claim compliance with the GDPR, COPPA, FERPA, PIPL, or
any other law. See [DATA_PROTECTION.md](docs/privacy/DATA_PROTECTION.md) and
[LEGAL_SAFEGUARDS.md](docs/compliance/LEGAL_SAFEGUARDS.md).

## Who operates the service

The deploying club, school, or organization operates the service. The DCMS
maintainers publish software; they do not receive deployment data unless the
operator configures an external service.

Operator contact:

```
[ORGANIZATION NAME]
[PRIVACY CONTACT - CONFIGURE BEFORE DEPLOYMENT]
```

## What we collect

| Data | Why |
|---|---|
| Username and display name | Identify the account |
| Password hash | Authenticate without storing the password |
| MFA secret, if enabled | Protect the account |
| Roles | Determine what the member may do |
| Session data: token hash, CSRF token, IP address, user agent, timestamps | Keep the session secure and detect abuse |
| Wallet balances and ledger entries | Operate the internal economy and keep records |
| Orders, trades, escrows, auctions, holdings | Operate the marketplace |
| Bounty submissions, reviews, and rewards | Run educational activities |
| Optional profile biography, picture evidence, favorite card, and selected mastery tracks | Let the member publish a consent-controlled profile |
| Mastery awards and evidence notes | Record verified credentials |
| Proposals, votes, abstentions, recusals | Record governance decisions |
| Asset records and custody | Track club-owned property |
| Complaints and disputes | Resolve problems |
| Audit events | Detect tampering and support review |
| Technical logs | Operate and secure the service |

We do not intentionally collect government identity numbers, payment card
numbers, bank account numbers, biometric data, precise location, health data,
or advertising profiles.

## Why we collect it

We use the data to:

- create and secure accounts;
- operate the ledger, marketplace, and asset records;
- run governance and record decisions;
- review bounties and issue educational rewards;
- audit activity and resolve disputes;
- protect the service and its members;
- meet legal obligations that apply to the operator.

We do not sell personal data. We do not use it for behavioral advertising. We
do not build advertising profiles.

## Who can see it

- **You** can see your own account, balances, transactions, submissions, and
  votes.
- **DMC members and evaluators** can see financial and governance records
  needed for decisions.
- **Administrators** can see account and operational data needed to run the
  service.
- **Auditors** have read-only access to financial and governance records,
  excluding passwords, MFA secrets, and session tokens.
- **Other members** do not see your balance by default. Public or aggregate
  reporting is limited so that it does not identify you in a small group.
- **Service providers** may process data on the operator's instructions, under
  a contract and only for the stated purpose.

Access is logged. Role-based access is described in
[GOVERNANCE.md](docs/governance/GOVERNANCE.md).

## How long we keep it

Proposed defaults, subject to the operator's legal obligations:

| Data | Retention |
|---|---|
| Active account | While active |
| Closed account identity | 30 days, then pseudonymized |
| Ledger and audit records | Life of the organization; identity may be decoupled |
| Sessions | Expiry plus 30 days |
| Orders and trades | Life of the organization |
| Bounty submissions | End of term plus 1 year, configurable |
| Complaints and disputes | Resolution plus the organization's retention period |
| Technical logs | 30 to 90 days |
| Backups | 30 to 90 days rolling |

Ledger and audit records may be retained after account closure because deleting
them would break balances, audit history, or legal obligations. In that case,
the identity is pseudonymized where the law allows.

## Your choices and rights

Depending on where you live and how the deployment is operated, you may have
the right to:

- know what data is held about you;
- correct inaccurate data;
- export your data;
- request deletion;
- object to or restrict certain processing;
- withdraw consent where consent is the basis;
- complain to a supervisor or data protection authority.

To make a request, contact the operator at the address above. The operator may
need to verify your identity. Some data may be retained for legal, tax, audit,
or security reasons; the operator will explain any refusal.

## Export

A data export can include your account, roles, balances, ledger entries,
orders, trades, submissions, votes, and complaints. It will not include another
member's personal data or secrets such as password hashes and session tokens.

## Deletion

Deletion removes or pseudonymizes profile data, mastery records, sessions,
optional content, and contact details. Ledger and audit entries are retained
with a pseudonymous identifier. The operator records the request and any legal basis for retaining
data.

## Children and school data

If the deployment is used by students, the school or club must review COPPA,
FERPA, state student privacy laws, and local policy before entering real
student data.

Design safeguards:

- separate organization per class or club;
- pseudonymous accounts where possible;
- no public profiles or public balances by default; a profile stays private
  until the member publishes it to the organization, and balances are never
  included;
- no advertising, profiling, or sale;
- minimum collection;
- teacher-controlled retention;
- parent and student access process.

A parent or guardian may contact the operator to review, correct, or request
deletion of a child's data, subject to the school's records obligations.

Do not use the service for emergency, medical, or crisis communications.

## Classroom simulation

`GAME_SIMULATION` organizations are separate from live economies. Simulated
balances, assets, auctions, and transfers are marked simulated. They are not
real financial records and must not be presented as real transactions.

## Security

The design uses TLS in production, Argon2id password hashing, hashed session
tokens, CSRF protection, role-based access, organization isolation, audit
logging, and backups. No system is perfectly secure. See
[SECURITY.md](SECURITY.md) and
[docs/security/THREAT_MODEL.md](docs/security/THREAT_MODEL.md).

If you believe your data was exposed, contact the operator immediately. Do not
post personal data in a public issue.

## Mainland China

A deployment that processes data of people in mainland China requires a
separate review under PIPL and related law, including rules for minors,
sensitive data, localization, and cross-border transfer. Do not assume this
notice is sufficient.

## Changes

The operator must publish a new version when this notice changes materially.
The effective date and a summary of changes should be recorded. Continued use
after a material change may require new consent where the law requires it.

## Contact

```
[PRIVACY CONTACT - CONFIGURE BEFORE DEPLOYMENT]
[RESPONSE ADDRESS]
[ESCALATION CONTACT]
```

Replace these placeholders before accepting real personal data.

## Related documents

- [Data protection design](docs/privacy/DATA_PROTECTION.md)
- [Legal safeguards](docs/compliance/LEGAL_SAFEGUARDS.md)
- [Governance](docs/governance/GOVERNANCE.md)
- [Security policy](SECURITY.md)
- [Classroom mode](docs/classroom/CLASSROOM_MODE.md)
