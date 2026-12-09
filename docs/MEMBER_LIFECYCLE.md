# Membership, invitations, and recovery

Membership is not open registration. A person joins after an administrator
verifies them and issues a single-use invitation code. The same rule applies to
accounts created by an administrator through the web interface, the TUI, or the
CLI: each verified member receives the opening position exactly once.

## Opening position

A verified member receives:

- 200 DC to the member wallet;
- 300 earned XP;
- the ordinary-member role and a member wallet.

`member_activations` is the uniqueness record. Activation, invitation
registration, account recovery, duplicate requests, and administrative retries
do not issue a second opening position. A genesis issuance proposal records the
DC side, and an XP event records the earned XP side.

Members may spend the opening allocation without completing a bounty first.

## Invitations

An `ADMIN` issues an invitation from the Administration page or
`POST /members/invitations`.

| Property | Behavior |
|---|---|
| Secret | 32 random bytes encoded as 64 lowercase hex characters |
| Storage | SHA-256 hash only; the plaintext is returned once |
| Lifetime | 1-720 hours; default 168 |
| Use | Exactly once, recorded with `used_at` and `used_member_id` |
| Roles | `MEMBER` by default; optionally `MARKET_ADMIN`, `BOUNTY_REVIEWER`, or `AUDITOR` |
| MFA | Required to issue any invitation that grants a non-member role |
| Revocation | An unused invitation can be revoked; a used invitation cannot |

Redemption is public at `POST /auth/register` and on the sign-in page. The
server locks the invitation row, creates the member, adds roles and the member
wallet, grants the opening position, and marks the invitation used in one
transaction. A failed attempt, such as a duplicate username, rolls back without
consuming the code.

Invitations do not grant `DMC_MEMBER` or `EVALUATOR`. Those seats remain on the
controlled bootstrap path because they carry monetary and evaluation authority.

## Recovery

Recovery is administrator-mediated because there is no email delivery. After
verifying the member's identity, an `ADMIN` with a verified MFA session issues a
recovery code from the Administration page or
`POST /members/{id}/recovery`.

| Property | Behavior |
|---|---|
| Secret | 32 random bytes encoded as 64 lowercase hex characters |
| Storage | SHA-256 hash only; the plaintext is returned once |
| Lifetime | 5-1440 minutes; default 60 |
| Use | Exactly once |
| Password | The member chooses a new password of 12-200 characters |
| Sessions | Every existing session is deleted |
| MFA | Cleared only when `reset_mfa` is true |
| Resources | None; recovery never grants DC or XP |
| Audit | `RECOVERY_CODE_ISSUED` and `ACCOUNT_RECOVERED` |

The member redeems the code at `POST /auth/recover` or on the sign-in page.
Clearing MFA is appropriate when the authenticator is lost; keeping it is
appropriate when only the password is forgotten. The member enrols a new
authenticator after a reset that cleared MFA.

## Delivery and verification

Codes are shown once to the administrator and must be handed to the member out
of band, such as in person or through an already verified channel. Do not paste
codes into public chat, commit them, or store them in plain text. Because a
recovery code can take over an account, protect administrator accounts, review
recovery audit events, and keep administrator duties separate where possible.

## Rate limits and failure behavior

Registration and recovery are limited to 10 attempts per client IP per 15
minutes. Invalid codes return a generic error. Used, revoked, or expired codes
return `410`. Token comparisons use the SHA-256 hash, so the database does not
contain a usable code.

## Out of scope

There is no automated email or SMS delivery, no self-service identity proofing,
and no external identity provider requirement. Institution-specific verification
procedures are an operational responsibility. See
[KNOWN_LIMITATIONS.md](development/KNOWN_LIMITATIONS.md).
