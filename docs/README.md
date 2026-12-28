# DCMS documentation

This directory is both the documentation source and the VitePress site. All
documents are plain Markdown that can be read directly in an editor or on
GitHub, and the same files build the documentation site published at
<https://biszdevelopers.github.io/dev-coins/>.

- Markdown pages: `docs/` and its topic subdirectories (`architecture/`,
  `economics/`, `governance/`, `security/`, `development/`, and others)
- Home page: `docs/index.md`
- Member guide source: `guide/public/` and `guide/admin/` (built separately
  into `frontend/public/guide/` and `frontend/guide-admin/`)
- Screenshots: `docs/screenshots/` (41 views in light and dark modes)
- OpenAPI document: `docs/api/openapi.yaml`
- Site configuration and theme: `docs/.vitepress/`
- Site package metadata and lockfile: `docs/package.json`,
  `docs/pnpm-lock.yaml`, `docs/pnpm-workspace.yaml`
- Build output: `docs/.vitepress/dist/`

## Entry points

The landing page leads with three entry points:

- **Using DCMS** opens the member guide (built from `guide/public/` with
  `node scripts/build-guide.mjs`).
- **Administering DCMS** signs staff in to the DCMS app. The staff Admin guide
  is never linked or built into this docs site; staff open it from the Admin
  page inside the signed-in app.
- **Running DCMS** leads to [FIRST_RUN](FIRST_RUN.md) and
  [DEPLOYMENT](DEPLOYMENT.md).

## Member guide link

The docs landing page links to the guide as a sibling path: `../guide/` when
no repository base is set, or `<base>guide/` when `DOCS_BASE` is set (for
example `/dev-coins/guide/` for `DOCS_BASE=/dev-coins/`). Override it with
`DOCS_GUIDE_BASE` when the guide is hosted elsewhere. `DOCS_APP_URL` sets the
base used for the app sign-in link (default `/`).

Build the member guide before publishing so `guide/` exists beside `docs/`:

```bash
node scripts/build-guide.mjs --base /dev-coins/guide/ --admin-base /dev-coins/guide/admin/
```

## Local development

```powershell
cd docs
pnpm install
pnpm dev
```

The development server listens on `http://127.0.0.1:5173/`.

## Build and preview

```powershell
cd docs
pnpm install
pnpm build
pnpm preview
```

`pnpm build` writes the static site to `docs/.vitepress/dist/`.
`pnpm preview` serves the built site on `http://127.0.0.1:4173/`.

The build does not start the DCMS server, connect to PostgreSQL, or read the
application environment. The documents under `docs/` remain the source of
truth. Dead links fail the build (with repository-root status files mapped to
their published pages). Inline scripts are stripped from the output HTML by
`transformHtml` and VitePress metadata is emitted as an external module chunk
(`metaChunk: true`), so the site works under a strict `script-src 'self'` CSP;
inline styles remain allowed for the docs path only.

## GitHub Pages

For a project site served from `https://<owner>.github.io/<repository>/`, set
the base path at build time. It must start and end with a slash and match the
repository name.

PowerShell:

```powershell
$env:DOCS_BASE = "/<repository>/"
pnpm build
```

POSIX shell:

```bash
DOCS_BASE=/<repository>/ pnpm build
```

Without `DOCS_BASE`, the site is built for the domain root (`/`), which is
correct for a user/organization site or a custom domain.

The GitHub Actions Documentation workflow builds `docs/` and publishes
`docs/.vitepress/dist/` to GitHub Pages. With `DOCS_BASE=/<repository>/`, the
member guide is expected beside the docs at `/<repository>/guide/` (built from
`guide/public/`). For a manual branch-based deployment, copy the contents of
`docs/.vitepress/dist/` to the publishing branch and include a `.nojekyll` file
so GitHub Pages does not run Jekyll. The admin guide output
(`frontend/guide-admin/`) is for the DCMS server's role-protected
`/guide/admin/` path and must not be copied into the public Pages output.

Links use `.html` files (VitePress `cleanUrls` is off), so page URLs work on
GitHub Pages without rewrite rules.

## Package separation

The application and the documentation site have separate dependency trees:

- Repository root: DCMS application frontend, TypeScript, Rollup, and Playwright.
- `docs/`: VitePress and Vue only.

Installing or building `docs/` does not modify the root `package.json` or the
application frontend.

## Source files outside `docs/`

The source documents link to a few repository-root files that are outside the
VitePress source directory:

- `SECURITY.md`
- `PRIVACY.md`
- `CONTRIBUTING.md`
- `IMPLEMENTATION_STATUS.md`
- `SECURITY_STATUS.md`
- `TEST_RESULTS.md`

A Markdown link rule in `docs/.vitepress/config.mts` rewrites these links to
the closest published page before VitePress validates links, so the site has no
dead links while default dead-link checking remains enabled. The root files
remain the canonical copies in the repository.

## Notes

- The site uses the system font stack `Arial, Helvetica, sans-serif`, matching
  `frontend/css/app.css`. VitePress's `theme-without-fonts` entry is used so the
  build does not load or bundle the default Inter webfont.
- Light and dark appearance is enabled (`appearance: true`) and aligned with
  the DCMS app palette through CSS custom properties in
  `docs/.vitepress/theme/custom.css`: light uses the `#d4d0c8`/white/blue
  workspace palette, dark uses `#1e1e1e` background, `#262626` panels,
  `#152238` header, `#a8c7fa` headings, and `#8ab4f8` links. The screenshot
  gallery also toggles light-mode and dark-mode application captures.
- The site targets current evergreen browsers. IE11 is not supported.
- There is no analytics, tracking, external font, or CDN dependency in the
  build.
- Screenshots come from `docs/screenshots/` and show synthetic test data.
- The member guide (`frontend/public/guide/`) and staff guide
  (`frontend/guide-admin/`) are generated from Markdown by
  `scripts/build-guide.mjs` and checked by `scripts/check-guide.mjs`; they are
  self-contained, match the app design, and have no runtime dependencies.
