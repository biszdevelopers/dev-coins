#!/usr/bin/env node
// Verifies the generated public and admin guides. No npm dependencies. Node 24.
import { spawnSync } from "node:child_process";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const GUIDE_DIR = path.join(ROOT, "guide");
const PUBLIC_OUT = path.join(ROOT, "frontend", "public", "guide");
const ADMIN_OUT = path.join(ROOT, "frontend", "guide-admin");
const ASSET_MANIFEST = path.join(GUIDE_DIR, "asset-manifest.json");
const APP_TS = path.join(ROOT, "frontend", "src", "app.ts");

const STAFF_ROLES = [
  "ADMIN",
  "EVALUATOR",
  "AUDITOR",
  "DMC_MEMBER",
  "MARKET_ADMIN",
  "BOUNTY_REVIEWER",
  "ARCHIVE_ADMIN",
  "TREASURY_ADMIN",
  "APPEAL_REVIEWER",
  "MODERATOR",
];

const ADMIN_PAGE_ROLES = {
  index: STAFF_ROLES,
  members: ["ADMIN"],
  roles: ["ADMIN"],
  reviews: [
    "ADMIN",
    "EVALUATOR",
    "AUDITOR",
    "BOUNTY_REVIEWER",
    "MODERATOR",
    "APPEAL_REVIEWER",
  ],
  money: ["ADMIN", "AUDITOR", "TREASURY_ADMIN"],
  records: ["ADMIN", "AUDITOR"],
  system: ["ADMIN", "AUDITOR"],
};

const PUBLIC_SECTION_IDS = [
  "dashboard",
  "profile",
  "bounties",
  "wallet",
  "archive",
  "build-lab",
  "atlas",
  "evidence",
  "ai-subsidy",
  "markets",
  "treasury",
  "printing",
  "services",
  "governance",
  "assets",
  "analytics",
  "notifications",
  "security",
];

const REQUIRED_PUBLIC = [
  ...PUBLIC_SECTION_IDS,
  "index",
  "getting-started",
  "sign-in",
  "glossary",
  "statuses",
  "troubleshooting",
];

const REQUIRED_ADMIN = Object.keys(ADMIN_PAGE_ROLES);

const ADMIN_ONLY_PAGES = REQUIRED_ADMIN.filter((id) => id !== "index");

const SECTION_PAGE_ALIASES = { settings: "security" };

const failures = [];
const notes = [];
let checks = 0;

function fail(message) {
  failures.push(message);
}

function ok(condition, message) {
  checks += 1;
  if (!condition) fail(message);
  return condition;
}

function readText(file) {
  return fs.readFileSync(file, "utf8");
}

function decodeEntities(value) {
  return String(value)
    .replace(/&amp;/g, "&")
    .replace(/&quot;/g, '"')
    .replace(/&#39;/g, "'")
    .replace(/&lt;/g, "<")
    .replace(/&gt;/g, ">");
}

function parseTagAttributes(text) {
  const attrs = {};
  const re = /([a-zA-Z_:][-a-zA-Z0-9_:.]*)="([^"]*)"/g;
  let match;
  while ((match = re.exec(text))) {
    attrs[match[1]] = decodeEntities(match[2]);
  }
  return attrs;
}

function listHtml(dir) {
  if (!fs.existsSync(dir)) return [];
  return fs
    .readdirSync(dir)
    .filter((name) => name.endsWith(".html"))
    .sort();
}

function idsInHtml(html) {
  const ids = new Set();
  const re = /\bid="([^"]+)"/g;
  let match;
  while ((match = re.exec(html))) ids.add(decodeEntities(match[1]));
  return ids;
}

function normalizePosix(value) {
  return value.replace(/\\/g, "/");
}

function relativeFromRoot(file) {
  return normalizePosix(path.relative(ROOT, file));
}

function checkInlineSafety(kind, file, html) {
  const name = relativeFromRoot(file);
  ok(!/<script(?![^>]*\bsrc\s*=)/i.test(html), `${name}: inline <script> without src`);
  ok(!/<style\b/i.test(html), `${name}: inline <style> block`);
  ok(!/\sstyle\s*=/i.test(html), `${name}: inline style attribute`);
  ok(!/\son[a-z]+\s*=/i.test(html), `${name}: inline event handler attribute`);
  ok(!/javascript:/i.test(html), `${name}: javascript: URL`);
  ok(
    /http-equiv="Content-Security-Policy"/.test(html),
    `${name}: missing CSP meta tag`,
  );
  ok(/src="theme\.js"/.test(html), `${name}: missing external theme.js`);
  ok(/href="guide\.css"/.test(html), `${name}: missing external guide.css`);
  ok(/src="guide\.js"/.test(html), `${name}: missing external guide.js`);
  ok(!/app\.css/.test(html), `${name}: must not load app.css`);
  ok(/data-theme-toggle/.test(html), `${name}: missing theme toggle button`);
  ok(/data-guide-search/.test(html), `${name}: missing search form`);
  ok(/data-guide-nav-toggle/.test(html), `${name}: missing mobile nav toggle`);
  ok(/aria-expanded="false"/.test(html), `${name}: mobile nav toggle lacks aria-expanded`);
  if (kind === "admin") {
    ok(/class="guide-badge">Admin guide</.test(html), `${name}: missing Admin guide badge`);
    ok(/Back to DCMS/.test(html), `${name}: missing Back to DCMS link`);
  } else {
    ok(!/guide-badge/.test(html), `${name}: public page must not show Admin guide badge`);
    ok(/Back to DCMS/.test(html), `${name}: missing Back to DCMS link`);
  }
}

function checkLinks(kind, file, html, context) {
  const name = relativeFromRoot(file);
  const outDir = kind === "admin" ? context.adminOut : context.publicOut;
  const base = kind === "admin" ? context.adminBase : context.publicBase;
  const otherBase = kind === "admin" ? context.publicBase : context.adminBase;
  const pageDir = path.dirname(file);
  const ownIds = idsInHtml(html);
  const tagRe = /<([a-zA-Z][a-zA-Z0-9-]*)\b([^>]*)>/g;
  let tag;
  while ((tag = tagRe.exec(html))) {
    const tagName = tag[1].toLowerCase();
    if (!["a", "link", "script", "img", "source", "track", "video", "form"].includes(tagName)) {
      continue;
    }
    const attrs = parseTagAttributes(tag[2]);
    if (attrs["data-app-link"]) continue;
    const candidates = [];
    if (attrs.href !== undefined) candidates.push(["href", attrs.href]);
    if (attrs.src !== undefined) candidates.push(["src", attrs.src]);
    if (attrs.poster !== undefined) candidates.push(["poster", attrs.poster]);
    if (attrs.action !== undefined) candidates.push(["action", attrs.action]);
    if (attrs["data-light"] !== undefined) candidates.push(["data-light", attrs["data-light"]]);
    if (attrs["data-dark"] !== undefined) candidates.push(["data-dark", attrs["data-dark"]]);
    for (const [attr, rawValue] of candidates) {
      const value = rawValue.trim();
      if (!value) continue;
      if (/^(https?:|mailto:|tel:|data:|\/\/)/i.test(value)) continue;
      if (/^javascript:/i.test(value)) {
        fail(`${name}: javascript: URL in ${attr}`);
        continue;
      }
      const where = `${name}: ${tagName}[${attr}="${value}"]`;
      if (value.startsWith("#")) {
        const anchor = decodeURIComponent(value.slice(1));
        if (anchor && !ownIds.has(anchor)) fail(`${where}: missing anchor #${anchor}`);
        continue;
      }
      const [beforeHash, hashPart] = value.split("#");
      const [pathPart] = beforeHash.split("?");
      if (!pathPart) continue;
      const isMedia =
        pathPart.startsWith("screenshots/") || pathPart.startsWith("media/");
      if (isMedia) {
        const pageId = path.basename(file, ".html");
        const pageInfo = context.asset[kind].pages[pageId];
        if (!pageInfo || !pageInfo.requiredFiles.includes(pathPart)) {
          fail(`${where}: media file is not recorded in guide/asset-manifest.json`);
        }
        continue;
      }
      if (/^[a-zA-Z][a-zA-Z0-9+.-]*:/.test(pathPart)) continue;
      let target;
      if (pathPart.startsWith("/")) {
        if (pathPart.startsWith(`${otherBase.replace(/\/$/, "")}/`)) {
          fail(`${where}: cross-links between public and admin guides are not allowed`);
          continue;
        }
        if (!pathPart.startsWith(base)) {
          fail(`${where}: absolute path does not use the configured base ${base}`);
          continue;
        }
        target = path.join(outDir, pathPart.slice(base.length));
      } else {
        target = path.resolve(pageDir, pathPart);
      }
      const rel = path.relative(outDir, target);
      if (rel.startsWith("..") || path.isAbsolute(rel)) {
        fail(`${where}: link escapes the ${kind} guide output`);
        continue;
      }
      if (pathPart.endsWith(".html") || pathPart.endsWith("/") || !path.extname(pathPart)) {
        if (pathPart.endsWith("/")) target = path.join(target, "index.html");
        if (!fs.existsSync(target) || !fs.statSync(target).isFile()) {
          fail(`${where}: missing target ${normalizePosix(rel)}`);
          continue;
        }
        if (hashPart && target.endsWith(".html")) {
          const targetIds = idsInHtml(readText(target));
          const anchor = decodeURIComponent(hashPart);
          if (anchor && !targetIds.has(anchor)) {
            fail(`${where}: missing anchor #${anchor} in ${normalizePosix(rel)}`);
          }
        }
      } else if (!fs.existsSync(target)) {
        fail(`${where}: missing file ${normalizePosix(rel)}`);
      } else if (hashPart && target.endsWith(".html")) {
        const targetIds = idsInHtml(readText(target));
        const anchor = decodeURIComponent(hashPart);
        if (anchor && !targetIds.has(anchor)) {
          fail(`${where}: missing anchor #${anchor} in ${normalizePosix(rel)}`);
        }
      }
      if (kind === "public") {
        const lower = pathPart.toLowerCase();
        if (
          /(^|\/)admin(\/|\.html|$)/.test(lower) ||
          /^(members|roles|reviews|money|records|system)\.html$/.test(lower)
        ) {
          fail(`${where}: public guide links to admin content`);
        }
      }
    }
  }
}

function checkManifest(kind, context) {
  const outDir = kind === "admin" ? context.adminOut : context.publicOut;
  const manifestPath = path.join(outDir, "manifest.json");
  if (!ok(fs.existsSync(manifestPath), `${kind}: missing manifest.json`)) return;
  let manifest;
  try {
    manifest = JSON.parse(readText(manifestPath));
  } catch (error) {
    fail(`${kind}: manifest.json is not valid JSON: ${error.message}`);
    return;
  }
  ok(manifest && typeof manifest === "object", `${kind}: manifest must be an object`);
  ok(Array.isArray(manifest.staffRoles), `${kind}: manifest.staffRoles must be an array`);
  ok(
    JSON.stringify(manifest.staffRoles) === JSON.stringify(STAFF_ROLES),
    `${kind}: manifest.staffRoles does not match the required staff role list`,
  );
  ok(manifest.pages && typeof manifest.pages === "object", `${kind}: manifest.pages missing`);
  if (!manifest.pages) return;
  const pageKeys = Object.keys(manifest.pages).sort();
  if (kind === "public") {
    for (const id of REQUIRED_PUBLIC) {
      const key = `${id}.html`;
      ok(pageKeys.includes(key), `public manifest: missing page ${key}`);
      ok(
        JSON.stringify(manifest.pages[key]) === JSON.stringify({ roles: ["PUBLIC"] }),
        `public manifest: ${key} must have roles ["PUBLIC"]`,
      );
    }
    for (const key of pageKeys) {
      const id = key.replace(/\.html$/, "");
      ok(
        !ADMIN_ONLY_PAGES.includes(id),
        `public manifest: admin page ${key} must not be listed`,
      );
      ok(
        JSON.stringify(manifest.pages[key]) === JSON.stringify({ roles: ["PUBLIC"] }),
        `public manifest: ${key} must only grant PUBLIC`,
      );
    }
  } else {
    const expectedKeys = REQUIRED_ADMIN.map((id) => `${id}.html`).sort();
    ok(
      JSON.stringify(pageKeys) === JSON.stringify(expectedKeys),
      `admin manifest: pages must be exactly ${expectedKeys.join(", ")} (found ${pageKeys.join(", ")})`,
    );
    for (const id of REQUIRED_ADMIN) {
      const key = `${id}.html`;
      const roles = manifest.pages[key] && manifest.pages[key].roles;
      ok(Array.isArray(roles), `admin manifest: ${key} roles must be an array`);
      if (Array.isArray(roles)) {
        ok(
          JSON.stringify([...roles].sort()) === JSON.stringify([...ADMIN_PAGE_ROLES[id]].sort()),
          `admin manifest: ${key} roles must be ${JSON.stringify(ADMIN_PAGE_ROLES[id])} (found ${JSON.stringify(roles)})`,
        );
      }
    }
  }
  for (const key of pageKeys) {
    ok(
      fs.existsSync(path.join(outDir, key)),
      `${kind}: manifest lists ${key} but the page file is missing`,
    );
    ok(
      fs.existsSync(path.join(GUIDE_DIR, kind, `${key.replace(/\.html$/, "")}.md`)),
      `${kind}: manifest page ${key} has no Markdown source`,
    );
  }
}

function checkSearchIndex(kind, context) {
  const outDir = kind === "admin" ? context.adminOut : context.publicOut;
  const indexPath = path.join(outDir, "search-index.json");
  if (!ok(fs.existsSync(indexPath), `${kind}: missing search-index.json`)) return;
  let parsed;
  try {
    parsed = JSON.parse(readText(indexPath));
  } catch (error) {
    fail(`${kind}: search-index.json is not valid JSON: ${error.message}`);
    return;
  }
  ok(parsed && Array.isArray(parsed.entries), `${kind}: search-index.json must have {entries: []}`);
  if (!parsed || !Array.isArray(parsed.entries)) return;
  const base = kind === "admin" ? context.adminBase : context.publicBase;
  const otherBase = kind === "admin" ? context.publicBase : context.adminBase;
  const pageUrls = new Set();
  for (let index = 0; index < parsed.entries.length; index += 1) {
    const entry = parsed.entries[index];
    const label = `${kind}: search entry ${index}`;
    if (!entry || typeof entry !== "object") {
      fail(`${label} must be an object`);
      continue;
    }
    ok(typeof entry.title === "string" && entry.title.trim().length > 0, `${label}: title missing`);
    ok(typeof entry.url === "string" && entry.url.startsWith(base), `${label}: url must start with ${base}`);
    ok(typeof entry.summary === "string" && entry.summary.trim().length > 0, `${label}: summary missing`);
    ok(typeof entry.section === "string" && entry.section.trim().length > 0, `${label}: section missing`);
    if (typeof entry.url === "string") {
      ok(entry.url.startsWith("/"), `${label}: url must be absolute (${entry.url})`);
      ok(
        !entry.url.startsWith(otherBase) && !entry.url.includes("/guide/admin/") || kind === "admin",
        `${label}: public search index must not reference the admin guide`,
      );
      if (kind === "public") {
        ok(!/\/admin\//.test(entry.url), `${label}: public search url points at admin guide`);
      }
      const withoutAnchor = entry.url.split("#")[0];
      pageUrls.add(withoutAnchor);
      const pageId = withoutAnchor.startsWith(base)
        ? withoutAnchor.slice(base.length).replace(/\.html$/, "")
        : "";
      ok(
        fs.existsSync(path.join(outDir, `${pageId}.html`)),
        `${label}: url ${entry.url} has no matching page`,
      );
      if (entry.url.includes("#")) {
        const anchor = decodeURIComponent(entry.url.split("#")[1]);
        const target = path.join(outDir, `${pageId}.html`);
        if (fs.existsSync(target)) {
          ok(idsInHtml(readText(target)).has(anchor), `${label}: anchor #${anchor} missing in ${pageId}.html`);
        }
      }
    }
    if (entry.headings !== undefined) {
      ok(Array.isArray(entry.headings), `${label}: headings must be an array when present`);
    }
  }
  const required = kind === "admin" ? REQUIRED_ADMIN : REQUIRED_PUBLIC;
  for (const id of required) {
    const url = `${base}${id}.html`;
    ok(pageUrls.has(url), `${kind}: search-index.json has no page entry for ${url}`);
  }
}

function checkAssetManifest(context) {
  const asset = context.asset;
  ok(asset && typeof asset === "object", "guide/asset-manifest.json missing or invalid");
  if (!asset) return;
  ok(asset.base === context.publicBase, `asset-manifest base ${asset.base} != ${context.publicBase}`);
  ok(
    asset.adminBase === context.adminBase,
    `asset-manifest adminBase ${asset.adminBase} != ${context.adminBase}`,
  );
  for (const kind of ["public", "admin"]) {
    const section = asset[kind];
    if (!ok(section && typeof section === "object", `asset-manifest.${kind} missing`)) continue;
    const outDir = kind === "admin" ? context.adminOut : context.publicOut;
    const expectedPages = kind === "admin" ? REQUIRED_ADMIN : REQUIRED_PUBLIC;
    for (const id of expectedPages) {
      const page = section.pages && section.pages[id];
      if (!ok(page, `asset-manifest.${kind}: page ${id} missing`)) continue;
      ok(fs.existsSync(path.join(outDir, `${id}.html`)), `asset-manifest.${kind}: ${id}.html missing`);
      ok(Array.isArray(page.screenshots), `asset-manifest.${kind}.${id}: screenshots missing`);
      ok(Array.isArray(page.videos), `asset-manifest.${kind}.${id}: videos missing`);
      ok(Array.isArray(page.requiredFiles), `asset-manifest.${kind}.${id}: requiredFiles missing`);
      for (const shot of page.screenshots || []) {
        const info = section.screenshots && section.screenshots[shot];
        ok(info, `asset-manifest.${kind}: screenshot ${shot} not listed`);
        if (info) {
          ok(info.pages.includes(id), `asset-manifest.${kind}: screenshot ${shot} does not list page ${id}`);
          ok(
            info.files.includes(`screenshots/${shot}-light.png`) &&
              info.files.includes(`screenshots/${shot}-dark.png`),
            `asset-manifest.${kind}: screenshot ${shot} needs light and dark files`,
          );
        }
        ok(
          page.requiredFiles.includes(`screenshots/${shot}-light.png`) &&
            page.requiredFiles.includes(`screenshots/${shot}-dark.png`),
          `asset-manifest.${kind}.${id}: screenshot ${shot} files missing from page requiredFiles`,
        );
      }
      for (const slug of page.videos || []) {
        const info = section.videos && section.videos[slug];
        ok(info, `asset-manifest.${kind}: video ${slug} not listed`);
        if (info) {
          ok(info.pages.includes(id), `asset-manifest.${kind}: video ${slug} does not list page ${id}`);
          for (const ext of ["jpg", "mp4", "vtt", "txt"]) {
            ok(
              info.files.includes(`media/${slug}.${ext}`),
              `asset-manifest.${kind}: video ${slug} missing media/${slug}.${ext}`,
            );
            ok(
              page.requiredFiles.includes(`media/${slug}.${ext}`),
              `asset-manifest.${kind}.${id}: video ${slug} file media/${slug}.${ext} missing from requiredFiles`,
            );
          }
        }
      }
      for (const file of page.requiredFiles || []) {
        ok(
          section.requiredFiles.includes(file),
          `asset-manifest.${kind}: ${file} required by ${id} missing from section requiredFiles`,
        );
      }
    }
    for (const [id, shot] of Object.entries(section.screenshots || {})) {
      ok(/^[a-z0-9][a-z0-9-]*$/.test(id), `asset-manifest.${kind}: invalid screenshot id ${id}`);
      ok(Array.isArray(shot.pages) && shot.pages.length > 0, `asset-manifest.${kind}: screenshot ${id} has no pages`);
      for (const pageId of shot.pages) {
        ok(
          section.pages[pageId] && section.pages[pageId].screenshots.includes(id),
          `asset-manifest.${kind}: screenshot ${id} lists ${pageId} but the page does not list it`,
        );
      }
    }
    for (const [slug, video] of Object.entries(section.videos || {})) {
      ok(/^[a-z0-9][a-z0-9-]*$/.test(slug), `asset-manifest.${kind}: invalid video slug ${slug}`);
      ok(Array.isArray(video.pages) && video.pages.length > 0, `asset-manifest.${kind}: video ${slug} has no pages`);
      for (const pageId of video.pages) {
        ok(
          section.pages[pageId] && section.pages[pageId].videos.includes(slug),
          `asset-manifest.${kind}: video ${slug} lists ${pageId} but the page does not list it`,
        );
      }
    }
    const missingNow = (section.requiredFiles || []).filter(
      (file) => !fs.existsSync(path.join(outDir, file)),
    );
    notes.push(
      `${kind}: ${Object.keys(section.screenshots || {}).length} screenshot ids, ` +
        `${Object.keys(section.videos || {}).length} video slugs, ` +
        `${missingNow.length} media files not yet captured`,
    );
    if (context.strictMedia) {
      for (const file of missingNow) {
        fail(`strict media: missing ${relativeFromRoot(path.join(outDir, file))}`);
      }
    }
  }
}

function checkCoverage(context) {
  let appText = "";
  try {
    appText = readText(APP_TS);
  } catch (error) {
    notes.push(`could not read frontend/src/app.ts for coverage: ${error.message}`);
  }
  const discovered = [];
  if (appText) {
    const sectionRe = /registerSection\(\{([\s\S]*?)\}\);/g;
    let match;
    while ((match = sectionRe.exec(appText))) {
      const body = match[1];
      const idMatch = /id:\s*"([^"]+)"/.exec(body);
      const guideMatch = /guide:\s*"([^"]+)"/.exec(body);
      if (idMatch) discovered.push({ id: idMatch[1], guide: guideMatch ? guideMatch[1] : "" });
    }
  }
  ok(discovered.length > 0, "could not find registerSection entries in frontend/src/app.ts");
  const discoveredIds = new Set(discovered.map((entry) => entry.id));
  ok(discoveredIds.has("admin"), "frontend/src/app.ts is missing the admin section");
  const coveredPageIds = new Set();
  for (const entry of discovered) {
    if (entry.id === "admin") {
      ok(
        entry.guide === "/guide/admin/index.html",
        `app.ts section admin should point at /guide/admin/index.html (found ${entry.guide || "none"})`,
      );
      ok(
        fs.existsSync(path.join(context.adminOut, "index.html")),
        "admin section has no admin guide index page",
      );
      ok(
        Boolean(context.asset.admin.pages.index),
        "admin section is missing from admin asset-manifest pages",
      );
      continue;
    }
    const pageId = SECTION_PAGE_ALIASES[entry.id] || entry.id;
    coveredPageIds.add(pageId);
    const expected = `/guide/${pageId}.html`;
    ok(
      entry.guide === expected,
      `app.ts section ${entry.id} should point at ${expected} (found ${entry.guide || "none"})`,
    );
    ok(
      PUBLIC_SECTION_IDS.includes(pageId),
      `app.ts section ${entry.id} maps to ${pageId}.html which has no required guide page`,
    );
    ok(
      fs.existsSync(path.join(context.publicOut, `${pageId}.html`)),
      `coverage: no public guide page for section ${entry.id} (${pageId}.html)`,
    );
    ok(
      Boolean(context.asset.public.pages[pageId]),
      `coverage: section ${entry.id} (${pageId}.html) missing from asset-manifest`,
    );
  }
  for (const id of PUBLIC_SECTION_IDS) {
    ok(coveredPageIds.has(id), `coverage: required section page ${id}.html not found in app.ts`);
  }
}

function checkSectionContent(context) {
  for (const id of PUBLIC_SECTION_IDS) {
    const file = path.join(context.publicOut, `${id}.html`);
    if (!fs.existsSync(file)) continue;
    const html = readText(file);
    const shot = `screenshots/${id}-overview-light.png`;
    ok(
      html.includes(`data-light="${shot}"`) && html.includes(`data-dark="screenshots/${id}-overview-dark.png"`),
      `${id}.html: missing [[shot:${id}-overview|...]] overview screenshot`,
    );
    ok(/class="guide-video"/.test(html), `${id}.html: missing at least one video directive`);
    ok(/<h1\b/.test(html), `${id}.html: missing h1`);
  }
  for (const id of REQUIRED_ADMIN) {
    const file = path.join(context.adminOut, `${id}.html`);
    if (!fs.existsSync(file)) continue;
    const html = readText(file);
    ok(/class="guide-shot"/.test(html), `admin/${id}.html: missing at least one screenshot`);
    ok(/class="guide-video"/.test(html), `admin/${id}.html: missing at least one video directive`);
    ok(/<h1\b/.test(html), `admin/${id}.html: missing h1`);
  }
  const adminIndex = path.join(context.adminOut, "index.html");
  if (fs.existsSync(adminIndex)) {
    const html = readText(adminIndex);
    ok(/staff roles only/i.test(html), "admin/index.html must clearly state it is for staff roles only");
  }
  const publicIndex = path.join(context.publicOut, "index.html");
  if (fs.existsSync(publicIndex)) {
    const html = readText(publicIndex);
    ok(
      /Admin(?:<\/strong>)? page/.test(html),
      "public index should mention staff open the Admin guide from the Admin page",
    );
    ok(!/guide-badge|guide\/admin/i.test(html), "public index must not link or badge the admin guide");
  }
}

function checkAssets(context) {
  for (const [kind, outDir] of [
    ["public", context.publicOut],
    ["admin", context.adminOut],
  ]) {
    const cssFile = path.join(outDir, "guide.css");
    const jsFile = path.join(outDir, "guide.js");
    const themeFile = path.join(outDir, "theme.js");
    if (!ok(fs.existsSync(cssFile), `${kind}: guide.css missing`)) continue;
    if (!ok(fs.existsSync(jsFile), `${kind}: guide.js missing`)) continue;
    if (!ok(fs.existsSync(themeFile), `${kind}: theme.js missing`)) continue;
    const css = readText(cssFile);
    let depth = 0;
    let minDepth = 0;
    for (const ch of css) {
      if (ch === "{") depth += 1;
      if (ch === "}") depth -= 1;
      if (depth < minDepth) minDepth = depth;
    }
    ok(depth === 0 && minDepth === 0, `${kind}: guide.css braces are unbalanced`);
    ok(css.includes("html[data-theme=\"dark\"]"), `${kind}: guide.css has no dark theme`);
    for (const palette of ["#d4d0c8", "#1e1e1e", "#262626", "#152238", "#a8c7fa", "#8ab4f8"]) {
      ok(css.includes(palette), `${kind}: guide.css missing palette color ${palette}`);
    }
    ok(!/border-radius\s*:\s*[1-9]/i.test(css.replace(/border-radius\s*:\s*0\s*!important/gi, "")), `${kind}: guide.css has rounded corners`);
    ok(!/box-shadow\s*:(?!\s*none\b)/i.test(css), `${kind}: guide.css has shadows`);
    const js = readText(jsFile);
    ok(js.includes("dcms:themechange"), `${kind}: guide.js does not listen for dcms:themechange`);
    ok(js.includes("data-light") && js.includes("data-dark"), `${kind}: guide.js does not swap theme images`);
    ok(js.includes("search-index.json"), `${kind}: guide.js does not load search-index.json`);
    ok(js.includes("data-guide-nav-toggle"), `${kind}: guide.js does not implement the mobile nav toggle`);
    for (const script of [jsFile, themeFile]) {
      const result = spawnSync(process.execPath, ["--check", script], { encoding: "utf8" });
      ok(
        result.status === 0,
        `${kind}: ${path.basename(script)} failed node --check: ${(result.stderr || "").trim()}`,
      );
    }
    const theme = readText(themeFile);
    ok(theme.includes("dcms.theme.v1"), `${kind}: theme.js does not use dcms.theme.v1`);
    ok(theme.includes("dcms:themechange"), `${kind}: theme.js does not dispatch dcms:themechange`);
  }
}

function main() {
  const args = new Set(process.argv.slice(2));
  if (args.has("--help") || args.has("-h")) {
    console.log(`Usage: node scripts/check-guide.mjs [--strict-media]

Verifies the generated guide output in frontend/public/guide and
frontend/guide-admin: required pages, manifests, search indexes, CSP-safe HTML
(no inline scripts, styles, or event handlers), internal links and anchors,
public/admin separation, section coverage against frontend/src/app.ts, and
screenshot/video coverage from guide/asset-manifest.json.

--strict-media  Also fail when required screenshot/video files are missing.
                Without it, missing media is reported as a note only.`);
    return;
  }
  const strictMedia = args.has("--strict-media");
  for (const arg of args) {
    if (arg !== "--strict-media") {
      console.error(`check-guide: unknown option ${arg}`);
      process.exit(1);
    }
  }
  const asset = fs.existsSync(ASSET_MANIFEST)
    ? JSON.parse(readText(ASSET_MANIFEST))
    : null;
  if (!asset) {
    console.error("check-guide: guide/asset-manifest.json is missing. Run node scripts/build-guide.mjs --allow-missing-media first.");
    process.exit(1);
  }
  const context = {
    publicOut: PUBLIC_OUT,
    adminOut: ADMIN_OUT,
    publicBase: asset.base || "/guide/",
    adminBase: asset.adminBase || "/guide/admin/",
    appUrl: asset.appUrl || "/",
    asset,
    strictMedia,
  };

  for (const id of REQUIRED_PUBLIC) {
    ok(fs.existsSync(path.join(PUBLIC_OUT, `${id}.html`)), `public: required page ${id}.html missing`);
    ok(fs.existsSync(path.join(GUIDE_DIR, "public", `${id}.md`)), `public: required source guide/public/${id}.md missing`);
  }
  for (const id of REQUIRED_ADMIN) {
    ok(fs.existsSync(path.join(ADMIN_OUT, `${id}.html`)), `admin: required page ${id}.html missing`);
    ok(fs.existsSync(path.join(GUIDE_DIR, "admin", `${id}.md`)), `admin: required source guide/admin/${id}.md missing`);
  }
  const publicHtml = listHtml(PUBLIC_OUT);
  const adminHtml = listHtml(ADMIN_OUT);
  for (const key of ADMIN_ONLY_PAGES) {
    ok(!publicHtml.includes(`${key}.html`), `public output contains admin page ${key}.html`);
  }
  for (const file of publicHtml) {
    const html = readText(path.join(PUBLIC_OUT, file));
    checkInlineSafety("public", path.join(PUBLIC_OUT, file), html);
    checkLinks("public", path.join(PUBLIC_OUT, file), html, context);
    ok(!/\/guide\/admin\//.test(html), `${file}: public page references /guide/admin/`);
  }
  for (const file of adminHtml) {
    const html = readText(path.join(ADMIN_OUT, file));
    checkInlineSafety("admin", path.join(ADMIN_OUT, file), html);
    checkLinks("admin", path.join(ADMIN_OUT, file), html, context);
  }

  checkManifest("public", context);
  checkManifest("admin", context);
  checkSearchIndex("public", context);
  checkSearchIndex("admin", context);
  checkAssetManifest(context);
  checkCoverage(context);
  checkSectionContent(context);
  checkAssets(context);

  if (notes.length > 0) {
    for (const note of notes) console.log(`note: ${note}`);
  }
  if (failures.length > 0) {
    console.error(`\ncheck-guide: ${failures.length} check(s) failed:`);
    for (const failure of failures) console.error(`  - ${failure}`);
    process.exit(1);
  }
  console.log(`check-guide: all checks passed (${checks} assertions).`);
  console.log(
    `  public pages: ${publicHtml.length}, admin pages: ${adminHtml.length}, ` +
      `screenshot ids: ${Object.keys(asset.public.screenshots).length} public + ${Object.keys(asset.admin.screenshots).length} admin, ` +
      `video slugs: ${Object.keys(asset.public.videos).length} public + ${Object.keys(asset.admin.videos).length} admin`,
  );
}

try {
  main();
} catch (error) {
  console.error(`check-guide: ${error.stack || error.message}`);
  process.exit(1);
}
