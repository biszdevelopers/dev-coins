# DCMS browser frontend

Plain TypeScript browser application. No framework, no runtime dependencies, no
build-time CSS processing. The final bundles target ES5 syntax and are emitted as
IIFEs with Rollup.

## Build

```sh
pnpm install
pnpm build
pnpm lint
```

`pnpm build` runs, in order:

1. `tsc --noEmit` type check.
2. `tsc` emit of ES2015 modules into `frontend/build/` (ignored by git).
3. Rollup bundling of `app` and `login` into `frontend/public/assets/app.js` and
   `frontend/public/assets/login.js` with `generatedCode: 'es5'`.
4. `scripts/check-es5.mjs`, which parses both final bundles with acorn at
   ECMAScript 5 and scans for forbidden runtime APIs.

## Serving

Serve `frontend/public/` as the document root and `frontend/css/` as `/css/`.
Reverse proxy `/api/v1/` to the backend. The pages expect cookies on same-origin
requests and load CSS/JS only from their own origin (CSP meta tags are included).

- `/login.html`
- `/index.html`
- `/css/app.css`
- `/assets/app.js`
- `/assets/login.js`

## Notes

- Session and CSRF handling use XMLHttpRequest with callbacks. There are no
  Promises, `fetch`, dynamic imports, `Map`/`Set`, or modern collection helpers in
  the source or bundles.
- CSRF is sent as `X-CSRF-Token` (plus the `X-CSRFToken` alias). Login MFA uses the
  canonical `code` field; `MFA_REQUIRED` responses reveal the code field and keep
  the username/password for resubmission.
- Multi-organisation login accepts an optional `organization_slug`. An
  `ORGANIZATION_REQUIRED` response focuses the Organization field with a clear
  message.
- Auth roles and organization are read from the top-level response fields, with a
  fallback to `member.roles` / `member.organization`.
- Idempotency keys are sent for transfers, order placement, bounty claiming and
  submissions/reviews, governance proposals and votes, and auction bids.
- The Security section (`#settings`) covers MFA enrollment/confirmation/disable,
  password change, JSON data export, and deletion requests. Export download uses a
  same-origin link; preview loads the JSON over XHR.
- Complaint lists are visible to ADMIN, EVALUATOR, and AUDITOR. The backend allows
  only administrators to resolve complaints, so the resolve form is admin-only.
- Not implemented in the browser UI: index history/basket/snapshot management,
  audit verification, auction dispute resolution, and password-reset/MFA-recovery
  flows. The backend has no browser-facing password-reset flow.
- Auction creation uses single-quantity `CLUB` assets in `IN_INVENTORY`; market
  allocation is limited to MARKET_ADMIN and DMC members. Auction bids send an
  `Idempotency-Key`.
- Market order books and trades refresh every 10 seconds with polling. No
  WebSocket client is implemented.
- Money is displayed as DC with two decimals from integer minor units.
- Timestamps are displayed in UTC.
- The `GAME_SIMULATION` deployment profile shows a site-wide banner.

## Compatibility

The TypeScript target is ES5 and `pnpm build` verifies ES5 parsing, but this
frontend has **not been tested in IE11** or on a physical mobile device. It was
exercised in headless Chrome against a temporary mock API, covering login, MFA,
session expiry, all navigation sections, role variants, nested auth fallback, and
the main mutation forms; no IE11 or real-backend browser test was run.
