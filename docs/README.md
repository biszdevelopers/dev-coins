# DCMS documentation

This directory is both the documentation source and the VitePress site. All
documents are plain Markdown that can be read directly in an editor or on
GitHub, and the same files build the documentation site published at
<https://biszdevelopers.github.io/dev-coins/>.

- Markdown pages: `docs/` and its topic subdirectories (`architecture/`,
  `economics/`, `governance/`, `security/`, `development/`, and others)
- Home page: `docs/index.md`
- Screenshots: `docs/screenshots/` (41 views in light and dark modes)
- OpenAPI document: `docs/api/openapi.yaml`
- Site configuration and theme: `docs/.vitepress/`
- Site package metadata and lockfile: `docs/package.json`,
  `docs/pnpm-lock.yaml`, `docs/pnpm-workspace.yaml`
- Build output: `docs/.vitepress/dist/`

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
truth.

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
`docs/.vitepress/dist/` to GitHub Pages. For a manual branch-based deployment,
copy the contents of `docs/.vitepress/dist/` to the publishing branch and
include a `.nojekyll` file so GitHub Pages does not run Jekyll.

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

The root status and policy links are remapped at render time to the closest
published page, so the built site has no dead links. The root files remain the
canonical copies in the repository.

## Notes

- The site uses the system font stack `Arial, Helvetica, sans-serif`, matching
  `frontend/css/app.css`. VitePress's `theme-without-fonts` entry is used so the
  build does not load or bundle the default Inter webfont.
- Dark mode is disabled for the documentation site itself. The screenshot
  gallery can toggle between light-mode and dark-mode application captures.
- The site targets current evergreen browsers. IE11 is not supported.
- There is no analytics, tracking, external font, or CDN dependency in the
  build.
- Screenshots come from `docs/screenshots/` and show synthetic test data.
