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
   `frontend/public/assets/login.js` with `generatedCode: 'es5'` and Terser
   minification.
4. Copying `frontend/css/app.css` to `frontend/public/css/app.css`.
5. `scripts/check-es5.mjs`, which parses both final bundles with acorn at
   ECMAScript 5 and scans for forbidden runtime APIs.

## Serving

Serve `frontend/public/` as the document root. The build copies the stylesheet
into `public/css/app.css`, so no separate `/css/` mapping is required. Reverse
proxy `/api/v1/` to the backend. The pages expect cookies on same-origin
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
  submissions/reviews, governance proposals and votes, auction creation and bids,
  asset acquisitions, treasury orders, and market allocations.
- The Security section (`#settings`) covers password-re-authenticated MFA
  enrollment/confirmation/disable, password change, JSON data export, and
  deletion requests. Export download uses a same-origin link; preview loads the
  JSON over XHR.
- Complaint lists are visible to ADMIN, EVALUATOR, and AUDITOR. The backend allows
  only administrators to resolve complaints, so the resolve form is admin-only.
- Not implemented in the browser UI: index history/basket/snapshot management,
  audit verification, auction dispute resolution, and password-reset/MFA-recovery
  flows. The backend has no browser-facing password-reset flow.
- Auction creation uses single-quantity `CLUB` assets in `IN_INVENTORY` and is
  restricted to DMC members with session-verified MFA. Market allocations and
  treasury orders are DMC-only; allocating to oneself is forbidden.
- Market order books and trades refresh every 10 seconds with polling. No
  WebSocket client is implemented.
- Money is displayed as DC with two decimals from integer minor units.
- Timestamps are displayed in UTC.
- The `GAME_SIMULATION` deployment profile shows a site-wide banner.

## Compatibility

The TypeScript target is ES5 and `pnpm build` verifies ES5 parsing, but this
frontend has **not been tested in IE11** or on a physical mobile device. It is
exercised by the 13-test Playwright suite in headless Chromium against the real
backend, covering login and recovery forms, every page and tab in light and dark
themes, CSP and cache headers, role variants, logout, and 375px/320px viewports.
The stylesheet avoids CSS custom properties, CSS Grid, flex `gap`, and modern
selectors so the IE11 baseline remains structurally supported. The ES5 parser
check is not an IE11 runtime guarantee.
