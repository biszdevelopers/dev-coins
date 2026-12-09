# Data Protection

This document describes the intended data protection design of DCMS. It is not
legal advice, does not determine a lawful basis for any deployment, and does
not claim compliance with the GDPR, COPPA, FERPA, PIPL, or any other law.

The deployer is responsible for deciding whether it is a controller, joint
controller, or processor; for providing notices; for obtaining consent where
required; and for obtaining independent legal review. See
[LEGAL_SAFEGUARDS.md](../compliance/LEGAL_SAFEGUARDS.md) and the plain-language
[PRIVACY.md](../../PRIVACY.md).

## 1. Roles

| Role | Responsibility |
|---|---|
| Deploying organization | Determines purposes and means; usually the controller |
| Club or school administrator | Operates the organization, manages accounts, handles requests |
| DMC and evaluators | Make monetary decisions; access financial records |
| Auditor | Read-only access for review |
| Hosting provider | Processes data on the deployer's instructions |
| DCMS maintainers | Publish software; do not operate a deployment by default |

A self-hosted deployment does not send data to the DCMS maintainers unless the
deployer configures an external service. That must be documented before use.

## 2. Data inventory at design level

| Category | Examples | Source | Required? |
|---|---|---|---|
| Account identity | Username, display name, password hash, status | Member or administrator | Yes |
| Authentication security | MFA secret, session token hash, CSRF token, IP address, user agent, timestamps | System | Yes for operation |
| Roles and grants | Role codes, granting member, grant time | Administrator or DMC | Yes |
| Financial records | Wallets, ledger entries, balances, escrow, rewards | System and members | Yes |
| Market records | Orders, trades, holdings, auctions, bids | Members | Yes when used |
| Governance records | Proposals, rationale, votes, abstentions, recusals, conflicts | DMC and evaluators | Yes |
| Asset records | Inventory, valuation, custody, acquisition, seller | Administrators and evaluators | Yes when used |
| User content | Bounty submissions, review comments, complaints, dispute statements | Members and reviewers | When used |
| Profile content | Biography, authorized picture evidence, favorite card, selected mastery tracks, consent flags | Member and reviewers | Optional |
| Audit records | Actor, event type, references, payload, chain hash | System | Yes |
| Simulation records | The same categories, marked simulated | System | When used |
| Technical logs | Access logs, errors, rate-limit events | System and proxy | Yes, minimized |
| Backups | Encrypted copies of the above | System | Yes |

Not collected by design:

- government identity numbers;
- payment card numbers or bank account numbers;
- biometric data;
- precise geolocation;
- health data;
- advertising or behavioral profiles;
- data purchased from brokers;
- data sold to third parties.

If a deployment needs any of these, it requires a new review and a documented
change, not a configuration toggle.

## 3. Purposes

| Purpose | Data used | Notes |
|---|---|---|
| Create and authenticate accounts | Identity, session data | Minimum identity; pseudonymous display names preferred |
| Operate the ledger and marketplace | Financial, market, asset records | Necessary to perform the service |
| Run governance | Proposals, votes, recusals | Necessary for accountability |
| Review bounties and issue rewards | Submissions, reviews, reward records | Educational purpose |
| Audit and investigate disputes | Audit, financial, complaint data | Legitimate interest or legal obligation, determined by deployer |
| Secure the service | Logs, session data, rate limits | Detect abuse and protect members |
| Meet legal obligations | Records required by tax, education, or other law | Deployer determines scope |
| Classroom simulation | Simulated accounts and records | Separate organization; clearly marked |

Secondary use for marketing, profiling, or sale is not part of the design.

## 4. Lawful basis and notices

The deployer must determine and document a lawful basis where required. Options
may include:

- performance of a contract or service;
- legitimate interests, balanced against member rights;
- consent, especially for children or optional features;
- legal obligation for retention;
- vital interests in an emergency.

For schools, consent may be obtained through the school or parent depending on
the law and the student's age. Consent must be specific, informed, and
revocable where required. A blanket acceptance of all terms is not a substitute
for required parental consent.

The notice must state:

- who operates the deployment and how to contact them;
- what data is collected and why;
- who can see it;
- how long it is kept;
- how to request access, correction, export, or deletion;
- that DC is not money and has no guaranteed value;
- that the service is not an emergency or crisis channel.

## 5. Minimization and access

- Collect only what the purpose requires.
- Use pseudonymous usernames and display names where club policy allows.
- Do not require a real name, photo, phone number, or address for ordinary
  participation unless a school or legal rule requires it.
- Do not display member balances publicly by default.
- Aggregate statistics must not re-identify a member in a small group.
- Role-based access follows [GOVERNANCE.md](../governance/GOVERNANCE.md).
- Administrators may see identity and operational data, not password hashes or
  session tokens.
- Auditors see financial and governance records, not secrets.
- Access to sensitive records is logged.

## 6. Retention (proposed defaults)

These are design defaults, not legal advice. The deployer must confirm them
against tax, education, employment, and record-retention law.

| Data | Proposed retention | Notes |
|---|---|---|
| Active account | While the account is active | Review annually |
| Closed account identity | 30 days, then pseudonymize | Allows dispute and recovery |
| Ledger entries | Life of the organization | Append-only; identity may be decoupled |
| Audit events | Life of the organization | Integrity record; do not delete to satisfy an erasure request without review |
| Sessions | Expiry plus 30 days | Cleanup job required |
| Orders and trades | Life of the organization | Financial history |
| Bounty submissions | End of term plus 1 year, configurable | May be an education record |
| Reviews and comments | With the submission | Remove personal data where required |
| Complaints and disputes | Resolution plus the organization's retention period | Needed to show handling |
| Technical logs | 30 to 90 days | Minimize IP and user agent where possible |
| Backups | 30 to 90 days rolling | Deletion must propagate on restore |

Retention exceptions:

- legal holds;
- tax and accounting requirements;
- active investigations;
- safety incidents;
- a member's valid request that can be met without destroying ledger or audit
  integrity.

## 7. Export

A member may request an export of their personal data.

Intended contents:

- account identity and roles;
- wallet balances and ledger entries;
- orders, trades, and escrows;
- bounty submissions, reviews, and rewards;
- proposals and votes they cast;
- complaints and disputes they filed;
- audit events in which they are the actor, where appropriate.

The export must not include:

- another member's personal data;
- password hashes, MFA secrets, session tokens, or CSRF tokens;
- internal security details that would create a risk.

Format: JSON or CSV, with a human-readable summary. The export is generated
through an authorized, audited process. Large exports may be delivered out of
band through an encrypted channel.

## 8. Deletion and pseudonymization

A member may request deletion of their personal data, subject to legal
retention and the integrity of financial records.

Intended process:

1. Verify the requester's identity.
2. Identify data that can be deleted, data that must be retained, and data that
   can be pseudonymized.
3. Delete or anonymize profile fields, mastery records, session data, optional
   content, and contact details.
4. Replace the display name and username with a tombstone or pseudonym.
5. Keep ledger and audit entries, linked to a pseudonymous member identifier,
   because deleting them would break balances, audit history, or legal
   obligations.
6. Record the request, decision, and legal basis for any retained data.
7. Propagate the change to backups on the next restore or expiration cycle.
8. Inform the requester of the outcome and any refusal, with reasons.

Deletion is not a license to rewrite history. A ledger or audit entry is not
edited to remove a name. Identity is decoupled instead.

## 9. Children and school data

Before processing real data about students, the deployer must review:

- **COPPA** (United States, under 13): verifiable parental consent, limited
  collection, no behavioral advertising, no sale, parental access and deletion,
  and reasonable security. School consent may be possible in limited
  circumstances but does not automatically replace parental consent.
- **FERPA** (United States, education records): whether DCMS records are
  education records; school official status; legitimate educational interest;
  parent and eligible student rights; annual notice.
- **State student privacy laws**: for example, California's student privacy
  laws and similar statutes in other states. Requirements vary.
- **Local school policy**: acceptable use, parental notice, data classification,
  and incident reporting.

Design safeguards:

- separate organization per class or club;
- pseudonymous accounts;
- no public profiles or public balances by default; profiles are private until
  the member publishes them to the organization, and balances are never part of
  a profile;
- no advertising, profiling, or sale;
- minimum collection;
- teacher-controlled retention;
- export and deletion process;
- no real financial transactions in classroom mode.

No claim of COPPA or FERPA compliance is made. A deployment with real student
data requires written approval from the school or district and independent
legal review.

## 10. Mainland China and PIPL

A deployment that processes personal information of people in mainland China
requires a separate review under the Personal Information Protection Law
(PIPL), the Cybersecurity Law, and the Data Security Law, as applicable.

Issues to review:

- lawful basis and separate consent for sensitive personal information;
- parental consent for minors under 14, and treatment of minors' data as
  sensitive;
- data localization and cross-border transfer restrictions;
- security assessment or certification where required;
- domestic hosting and vendor arrangements;
- incident notification;
- appointment of a local representative or data protection officer where
  required;
- content and market rules that may apply to the simulated economy.

Do not deploy a mainland-China profile by copying a US or EU configuration.
Obtain local counsel.

## 11. Security of processing

Intended safeguards:

- TLS in production;
- encryption at rest through the hosting layer or database configuration;
- Argon2id password hashing;
- hashed session tokens;
- CSRF protection;
- role-based access and organization isolation;
- audit logging;
- backups with access control;
- no secrets in logs or source control;
- dependency and vulnerability scanning;
- incident response and breach assessment.

See [THREAT_MODEL.md](../security/THREAT_MODEL.md) and
[SECURITY.md](../../SECURITY.md).

## 12. Processors and transfers

Before using a hosting provider, email service, error tracker, or analytics
service:

1. Document the processor, purpose, data categories, and location.
2. Confirm a written data processing agreement where required.
3. Confirm that the processor does not use the data for its own purposes.
4. Confirm cross-border transfer safeguards.
5. Add the processor to the public notice.
6. Provide a way to disable non-essential processors.

No analytics or advertising SDK is part of the first version. The frontend
source is present and does not include a third-party analytics bundle by
design; verify network requests before adding any script or service.

## 13. Breach response

Intended process:

1. Detect and contain the incident.
2. Preserve evidence and logs.
3. Assess the data, people, and organizations affected.
4. Assess risk of harm.
5. Notify the deployer's decision-maker and counsel.
6. Notify affected people and authorities where required by law.
7. Remediate the root cause.
8. Record the incident, decisions, and notifications.
9. Update the threat model and tests.

Do not delete logs during an incident. Do not notify in a way that exposes
other members' data.

## 14. Requests and contact

Requests should go to the deploying organization, not to the software
maintainers, unless the maintainers operate the deployment.

Placeholder contact for the deployment:

```
[PRIVACY CONTACT - CONFIGURE BEFORE DEPLOYMENT]
```

The deployer must replace this placeholder with a monitored address, a
request procedure, and an escalation path. A deployment should not accept real
personal data until that contact and procedure exist.

## Related documents

- [Privacy notice](../../PRIVACY.md)
- [Legal safeguards](../compliance/LEGAL_SAFEGUARDS.md)
- [Governance](../governance/GOVERNANCE.md)
- [Threat model](../security/THREAT_MODEL.md)
- [Classroom mode](../classroom/CLASSROOM_MODE.md)
