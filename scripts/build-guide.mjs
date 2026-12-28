#!/usr/bin/env node
// Builds the public and staff Markdown guides into static, CSP-safe HTML.
// No npm dependencies. Node 24.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const GUIDE_DIR = path.join(ROOT, "guide");
const PUBLIC_SRC = path.join(GUIDE_DIR, "public");
const ADMIN_SRC = path.join(GUIDE_DIR, "admin");
const PUBLIC_OUT = path.join(ROOT, "frontend", "public", "guide");
const ADMIN_OUT = path.join(ROOT, "frontend", "guide-admin");
const ASSET_MANIFEST = path.join(GUIDE_DIR, "asset-manifest.json");
const CSS_SOURCE = path.join(GUIDE_DIR, "assets", "guide.css");
const JS_SOURCE = path.join(GUIDE_DIR, "assets", "guide.js");
const THEME_SOURCE = path.join(ROOT, "frontend", "public", "assets", "theme.js");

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

const CSP =
  "default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:; media-src 'self'; connect-src 'self'; form-action 'self'; base-uri 'none'; object-src 'none'";

function usage() {
  return `Usage: node scripts/build-guide.mjs [options]

Compiles guide/public/*.md -> frontend/public/guide/ and guide/admin/*.md ->
frontend/guide-admin/, writes search-index.json, manifest.json, guide.css,
guide.js, theme.js, and guide/asset-manifest.json.

Options:
  --base <path>             Public base path used for navigation, search URLs,
                            and manifest links. Default: /guide/
  --admin-base <path>       Absolute URL base used for admin search-index URLs.
                            Default: /guide/admin/
  --app-url <url>           URL for "Back to DCMS" and logo links. Default: /
  --allow-missing-media     Do not fail when referenced screenshot/video files
                            are absent from the output directories. Required
                            media is still recorded in guide/asset-manifest.json.
  --help                    Show this help and exit.

Without --allow-missing-media every referenced screenshot (light and dark),
video poster, video, captions, and transcript file must exist in the output.
`;
}

function parseArgs(argv) {
  const options = {
    base: "/guide/",
    adminBase: "/guide/admin/",
    appUrl: "/",
    allowMissingMedia: false,
    help: false,
  };
  for (let index = 0; index < argv.length; index += 1) {
    const arg = argv[index];
    let name = arg;
    let value;
    const eq = arg.indexOf("=");
    if (arg.startsWith("--") && eq > 0) {
      name = arg.slice(0, eq);
      value = arg.slice(eq + 1);
    }
    const next = () => {
      if (value !== undefined) return value;
      index += 1;
      if (index >= argv.length) {
        throw new Error(`Missing value for ${name}`);
      }
      return argv[index];
    };
    if (name === "--help" || name === "-h") options.help = true;
    else if (name === "--base") options.base = next();
    else if (name === "--admin-base") options.adminBase = next();
    else if (name === "--app-url") options.appUrl = next();
    else if (name === "--allow-missing-media") options.allowMissingMedia = true;
    else throw new Error(`Unknown option: ${arg}`);
  }
  return options;
}

function normalizeBase(value, label) {
  const trimmed = String(value).trim();
  if (!trimmed) throw new Error(`${label} must not be empty`);
  let base = trimmed;
  if (!base.startsWith("/")) base = `/${base}`;
  if (!base.endsWith("/")) base = `${base}/`;
  if (base.includes("//") || base.includes("..")) {
    throw new Error(`${label} must be a clean absolute path: ${value}`);
  }
  return base;
}

function normalizeAppUrl(value) {
  const trimmed = String(value).trim();
  if (!trimmed) return "/";
  return trimmed.endsWith("/") ? trimmed : `${trimmed}/`;
}

function escapeHtml(value) {
  return String(value)
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}

function escapeAttr(value) {
  return escapeHtml(value);
}

function slugify(text) {
  return String(text)
    .toLowerCase()
    .replace(/[^a-z0-9_-]+/g, "-")
    .replace(/-+/g, "-")
    .replace(/^-+|-+$/g, "") || "section";
}

function parseFrontMatter(source, file) {
  const lines = source.replace(/\r\n?/g, "\n").split("\n");
  if (lines[0] === undefined || lines[0].trim() !== "---") {
    throw new Error(`${file}: missing front matter (first line must be ---)`);
  }
  const data = {};
  const seen = new Set();
  let end = -1;
  for (let index = 1; index < lines.length; index += 1) {
    const line = lines[index];
    if (line.trim() === "---") {
      end = index;
      break;
    }
    if (!line.trim()) continue;
    const colon = line.indexOf(":");
    if (colon <= 0) {
      throw new Error(`${file}:${index + 1}: front matter line must be "key: value"`);
    }
    const key = line.slice(0, colon).trim();
    let value = line.slice(colon + 1).trim();
    if (seen.has(key)) {
      throw new Error(`${file}: duplicate front matter key "${key}"`);
    }
    seen.add(key);
    if (
      (value.startsWith('"') && value.endsWith('"')) ||
      (value.startsWith("'") && value.endsWith("'"))
    ) {
      value = value.slice(1, -1);
    }
    data[key] = value;
  }
  if (end < 0) {
    throw new Error(`${file}: front matter is not closed with ---`);
  }
  return { data, body: lines.slice(end + 1).join("\n"), lineOffset: end + 1 };
}

function plainInline(text) {
  return String(text)
    .replace(/`([^`]+)`/g, "$1")
    .replace(/!\[([^\]]*)\]\([^)]*\)/g, "$1")
    .replace(/\[([^\]]+)\]\([^)]*\)/g, "$1")
    .replace(/\*\*([^*]+)\*\*/g, "$1")
    .replace(/\*([^*]+)\*/g, "$1")
    .replace(/\\([\\`*_{}[\]()#+\-.!|>])/g, "$1")
    .replace(/\s+/g, " ")
    .trim();
}

function normalizeLinkUrl(raw) {
  let url = raw.trim();
  if (!url) return "#";
  if (/^javascript:/i.test(url) || /^data:/i.test(url)) return "#";
  if (/^(https?:|mailto:|tel:)/i.test(url) || url.startsWith("#") || url.startsWith("//")) {
    return url;
  }
  const hashIndex = url.indexOf("#");
  const hash = hashIndex >= 0 ? url.slice(hashIndex) : "";
  let pathPart = hashIndex >= 0 ? url.slice(0, hashIndex) : url;
  const queryIndex = pathPart.indexOf("?");
  const query = queryIndex >= 0 ? pathPart.slice(queryIndex) : "";
  if (queryIndex >= 0) pathPart = pathPart.slice(0, queryIndex);
  if (pathPart.toLowerCase().endsWith(".md")) {
    pathPart = `${pathPart.slice(0, -3)}.html`;
  }
  return `${pathPart}${query}${hash}`;
}

function createInlineRenderer(pageContext) {
  function inline(text) {
    let out = "";
    let index = 0;
    const length = text.length;
    while (index < length) {
      const ch = text[index];
      if (ch === "\\" && index + 1 < length) {
        out += escapeHtml(text[index + 1]);
        index += 2;
        continue;
      }
      if (ch === "`") {
        const close = text.indexOf("`", index + 1);
        if (close > index + 1) {
          out += `<code>${escapeHtml(text.slice(index + 1, close))}</code>`;
          index = close + 1;
          continue;
        }
      }
      if (ch === "!" && text[index + 1] === "[") {
        const altEnd = text.indexOf("](", index + 2);
        if (altEnd > index) {
          const close = text.indexOf(")", altEnd + 2);
          if (close > altEnd) {
            const alt = text.slice(index + 2, altEnd);
            const src = text.slice(altEnd + 2, close).trim();
            const safeSrc = /^javascript:/i.test(src) ? "#" : src;
            if (!/^(https?:|data:|\/\/|\/)/i.test(safeSrc)) {
              pageContext.images.push(safeSrc.replace(/^\.\//, ""));
            }
            out += `<img src="${escapeAttr(safeSrc)}" alt="${escapeAttr(plainInline(alt))}" loading="lazy">`;
            index = close + 1;
            continue;
          }
        }
      }
      if (ch === "[") {
        const textEnd = text.indexOf("](", index + 1);
        if (textEnd > index) {
          const close = text.indexOf(")", textEnd + 2);
          if (close > textEnd) {
            const label = text.slice(index + 1, textEnd);
            const href = normalizeLinkUrl(text.slice(textEnd + 2, close));
            out += `<a href="${escapeAttr(href)}">${inline(label)}</a>`;
            index = close + 1;
            continue;
          }
        }
      }
      if (ch === "*" && text[index + 1] === "*") {
        const close = text.indexOf("**", index + 2);
        if (close > index + 2) {
          out += `<strong>${inline(text.slice(index + 2, close))}</strong>`;
          index = close + 2;
          continue;
        }
      }
      if (ch === "*" && text[index + 1] !== "*" && text[index + 1] !== " ") {
        const close = text.indexOf("*", index + 1);
        if (close > index + 1) {
          out += `<em>${inline(text.slice(index + 1, close))}</em>`;
          index = close + 1;
          continue;
        }
      }
      out += escapeHtml(ch);
      index += 1;
    }
    return out;
  }
  return inline;
}

function parseShotDirective(inner, file, lineNumber) {
  const parts = inner.split("|").map((part) => part.trim());
  if (parts.length < 2 || parts.length > 3) {
    throw new Error(`${file}:${lineNumber}: shot directive needs [[shot:id|alt|caption]]`);
  }
  const [id, alt, caption = ""] = parts;
  if (!/^[a-z0-9][a-z0-9-]*$/.test(id)) {
    throw new Error(`${file}:${lineNumber}: invalid screenshot id "${id}"`);
  }
  if (!alt) {
    throw new Error(`${file}:${lineNumber}: screenshot "${id}" needs alt text`);
  }
  return { id, alt, caption };
}

function parseVideoDirective(inner, file, lineNumber) {
  const parts = inner.split("|").map((part) => part.trim());
  if (parts.length !== 2) {
    throw new Error(`${file}:${lineNumber}: video directive needs [[video:slug|title]]`);
  }
  const [slug, title] = parts;
  if (!/^[a-z0-9][a-z0-9-]*$/.test(slug)) {
    throw new Error(`${file}:${lineNumber}: invalid video slug "${slug}"`);
  }
  if (!title) {
    throw new Error(`${file}:${lineNumber}: video "${slug}" needs a title`);
  }
  return { slug, title };
}

function isTableStart(lines, index) {
  if (index + 1 >= lines.length) return false;
  const header = lines[index];
  const separator = lines[index + 1];
  if (!header.includes("|")) return false;
  return /^\s*\|?\s*:?-{3,}:?\s*(\|\s*:?-{3,}:?\s*)+\|?\s*$/.test(separator);
}

function splitTableRow(line) {
  let row = line.trim();
  if (row.startsWith("|")) row = row.slice(1);
  if (row.endsWith("|")) row = row.slice(0, -1);
  return row.split("|").map((cell) => cell.trim());
}

function isBlockStart(lines, index) {
  const line = lines[index];
  if (line === undefined) return true;
  const trimmed = line.trim();
  if (!trimmed) return true;
  if (/^#{1,4}\s+/.test(trimmed)) return true;
  if (/^```/.test(trimmed)) return true;
  if (/^(-{3,}|\*{3,}|_{3,})$/.test(trimmed)) return true;
  if (/^>\s?/.test(trimmed)) return true;
  if (/^(\s*)([-*+]|\d+\.)\s+/.test(line)) return true;
  if (/^\[\[(shot|video):/.test(trimmed)) return true;
  if (isTableStart(lines, index)) return true;
  return false;
}

function renderMarkdown(body, file, pageContext) {
  const lines = body.replace(/\r\n?/g, "\n").split("\n");
  const inline = createInlineRenderer(pageContext);
  const headingIds = new Map();
  const headings = [];
  const media = [];

  function uniqueHeadingId(text) {
    const base = slugify(text);
    const count = headingIds.get(base) || 0;
    headingIds.set(base, count + 1);
    return count === 0 ? base : `${base}-${count + 1}`;
  }

  function renderList(startIndex) {
    const stack = [];
    const out = [];
    let index = startIndex;
    let lastItemIndex = -1;
    while (index < lines.length) {
      const line = lines[index];
      if (!line.trim()) break;
      const match = /^(\s*)([-*+]|\d+\.)\s+(.*)$/.exec(line);
      if (!match) {
        if (/^\s{2,}\S/.test(line) && lastItemIndex >= 0) {
          out[lastItemIndex] += ` ${inline(line.trim())}`;
          index += 1;
          continue;
        }
        break;
      }
      const indent = match[1].replace(/\t/g, "    ").length;
      const marker = match[2];
      const tag = /\d+\./.test(marker) ? "ol" : "ul";
      const content = inline(match[3]);
      while (stack.length && indent < stack[stack.length - 1].indent) {
        const top = stack.pop();
        out.push(`</li></${top.tag}>`);
      }
      if (stack.length && indent === stack[stack.length - 1].indent) {
        const top = stack[stack.length - 1];
        if (top.tag !== tag) {
          out.push(`</li></${top.tag}>`);
          stack.pop();
          out.push(`<${tag}>`);
          stack.push({ indent, tag });
        } else {
          out.push("</li>");
        }
      } else {
        out.push(`<${tag}>`);
        stack.push({ indent, tag });
      }
      out.push(`<li>${content}`);
      lastItemIndex = out.length - 1;
      index += 1;
    }
    while (stack.length) {
      const top = stack.pop();
      out.push(`</li></${top.tag}>`);
    }
    return { html: out.join(""), next: index };
  }

  function renderQuote(startIndex) {
    const inner = [];
    let index = startIndex;
    while (index < lines.length) {
      const match = /^\s*>\s?(.*)$/.exec(lines[index]);
      if (!match) break;
      inner.push(match[1]);
      index += 1;
    }
    return {
      html: `<blockquote>${renderMarkdown(inner.join("\n"), file, pageContext).html}</blockquote>`,
      next: index,
    };
  }

  function renderTable(startIndex) {
    const header = splitTableRow(lines[startIndex]);
    const separator = splitTableRow(lines[startIndex + 1]);
    const aligns = separator.map((cell) => {
      const left = cell.startsWith(":");
      const right = cell.endsWith(":");
      if (left && right) return "center";
      if (right) return "right";
      if (left) return "left";
      return "";
    });
    let index = startIndex + 2;
    const rows = [];
    while (index < lines.length && lines[index].trim() && lines[index].includes("|")) {
      rows.push(splitTableRow(lines[index]));
      index += 1;
    }
    const cellHtml = (tag, content, column) => {
      const align = aligns[column];
      const attr = align ? ` class="guide-align-${align}"` : "";
      return `<${tag}${attr}>${inline(content || "")}</${tag}>`;
    };
    let html = '<div class="guide-table-wrap"><table><thead><tr>';
    header.forEach((cell, column) => {
      html += cellHtml("th", cell, column);
    });
    html += "</tr></thead><tbody>";
    rows.forEach((row) => {
      html += "<tr>";
      header.forEach((_, column) => {
        html += cellHtml("td", row[column] || "", column);
      });
      html += "</tr>";
    });
    html += "</tbody></table></div>";
    return { html, next: index };
  }

  function renderDirective(trimmed, lineNumber) {
    const match = /^\[\[(shot|video):(.+)\]\]$/.exec(trimmed);
    if (!match) {
      throw new Error(`${file}:${lineNumber}: malformed directive: ${trimmed}`);
    }
    if (match[1] === "shot") {
      const shot = parseShotDirective(match[2], file, lineNumber);
      pageContext.screenshotIds.add(shot.id);
      const light = `screenshots/${shot.id}-light.png`;
      const dark = `screenshots/${shot.id}-dark.png`;
      media.push(light, dark);
      const caption = shot.caption
        ? `<figcaption>${inline(shot.caption)}</figcaption>`
        : `<figcaption>${escapeHtml(shot.alt)}</figcaption>`;
      return `<figure class="guide-shot"><img data-light="${escapeAttr(light)}" data-dark="${escapeAttr(dark)}" src="${escapeAttr(light)}" alt="${escapeAttr(shot.alt)}" loading="lazy" decoding="async">${caption}</figure>`;
    }
    const video = parseVideoDirective(match[2], file, lineNumber);
    pageContext.videoSlugs.add(video.slug);
    const poster = `media/${video.slug}.jpg`;
    const source = `media/${video.slug}.mp4`;
    const captions = `media/${video.slug}.vtt`;
    const transcript = `media/${video.slug}.txt`;
    media.push(poster, source, captions, transcript);
    return (
      `<figure class="guide-video" data-video="${escapeAttr(video.slug)}">` +
      `<video controls preload="none" poster="${escapeAttr(poster)}" aria-label="${escapeAttr(video.title)}">` +
      `<source src="${escapeAttr(source)}" type="video/mp4">` +
      `<track kind="captions" src="${escapeAttr(captions)}" srclang="en" label="English captions">` +
      `<p>Your browser cannot play this video. <a href="${escapeAttr(source)}">Download the video</a>.</p>` +
      `</video><figcaption><span class="guide-video-title">Watch demo: ${escapeHtml(video.title)}</span> ` +
      `<span class="guide-video-links"><a href="${escapeAttr(transcript)}">Read transcript</a> ` +
      `<a href="${escapeAttr(captions)}">Captions</a> <a href="${escapeAttr(source)}">Download video</a></span>` +
      `</figcaption></figure>`
    );
  }

  const html = [];
  let index = 0;
  while (index < lines.length) {
    const line = lines[index];
    const lineNumber = index + 1;
    const trimmed = line.trim();
    if (!trimmed) {
      index += 1;
      continue;
    }
    if (/^```/.test(trimmed)) {
      const language = trimmed.slice(3).trim();
      const code = [];
      index += 1;
      while (index < lines.length && !/^```/.test(lines[index].trim())) {
        code.push(lines[index]);
        index += 1;
      }
      if (index >= lines.length) {
        throw new Error(`${file}:${lineNumber}: unclosed code fence`);
      }
      index += 1;
      const cls = language ? ` class="language-${escapeAttr(language)}"` : "";
      html.push(`<pre><code${cls}>${escapeHtml(code.join("\n"))}</code></pre>`);
      continue;
    }
    if (/^\[\[(shot|video):/.test(trimmed)) {
      html.push(renderDirective(trimmed, lineNumber));
      index += 1;
      continue;
    }
    const headingMatch = /^(#{1,4})\s+(.*)$/.exec(trimmed);
    if (headingMatch) {
      const level = headingMatch[1].length;
      const content = headingMatch[2].trim();
      const plain = plainInline(content);
      const id = uniqueHeadingId(plain);
      if (level >= 2 && level <= 3) {
        headings.push({ level, id, text: plain });
      }
      html.push(`<h${level} id="${escapeAttr(id)}">${inline(content)}</h${level}>`);
      index += 1;
      continue;
    }
    if (/^(-{3,}|\*{3,}|_{3,})$/.test(trimmed)) {
      html.push("<hr>");
      index += 1;
      continue;
    }
    if (/^>\s?/.test(trimmed)) {
      const quote = renderQuote(index);
      html.push(quote.html);
      index = quote.next;
      continue;
    }
    if (isTableStart(lines, index)) {
      const table = renderTable(index);
      html.push(table.html);
      index = table.next;
      continue;
    }
    if (/^(\s*)([-*+]|\d+\.)\s+/.test(line)) {
      const list = renderList(index);
      html.push(list.html);
      index = list.next;
      continue;
    }
    const paragraph = [trimmed];
    index += 1;
    while (index < lines.length && !isBlockStart(lines, index)) {
      paragraph.push(lines[index].trim());
      index += 1;
    }
    html.push(`<p>${inline(paragraph.join(" "))}</p>`);
  }

  return { html: html.join("\n"), headings, media };
}

function readGuideSet(kind) {
  const sourceDir = kind === "public" ? PUBLIC_SRC : ADMIN_SRC;
  const required = kind === "public" ? REQUIRED_PUBLIC : REQUIRED_ADMIN;
  if (!fs.existsSync(sourceDir)) {
    throw new Error(`Missing guide source directory: ${path.relative(ROOT, sourceDir)}`);
  }
  const files = fs
    .readdirSync(sourceDir)
    .filter((name) => name.endsWith(".md"))
    .sort();
  const seen = new Map();
  const pages = [];
  for (const filename of files) {
    const id = filename.slice(0, -3);
    const lower = id.toLowerCase();
    if (seen.has(lower)) {
      throw new Error(
        `Duplicate ${kind} guide page id "${id}" conflicts with "${seen.get(lower)}"`,
      );
    }
    seen.set(lower, id);
    const fullPath = path.join(sourceDir, filename);
    const source = fs.readFileSync(fullPath, "utf8");
    const { data, body } = parseFrontMatter(source, path.relative(ROOT, fullPath));
    const title = data.title || "";
    const description = data.description || data.summary || "";
    const section = data.section || "Guide";
    const order = Number.parseInt(data.order || "", 10);
    if (!title) throw new Error(`${filename}: front matter needs "title"`);
    if (!description) throw new Error(`${filename}: front matter needs "description"`);
    if (!Number.isFinite(order)) {
      throw new Error(`${filename}: front matter needs a numeric "order"`);
    }
    pages.push({
      kind,
      id,
      filename,
      title,
      description,
      section,
      order,
      sourcePath: fullPath,
      body,
    });
  }
  const missing = required.filter((id) => !pages.some((page) => page.id === id));
  if (missing.length > 0) {
    throw new Error(
      `Missing required ${kind} guide page(s): ${missing.join(", ")}`,
    );
  }
  const duplicateRequired = required.filter((id, i) => required.indexOf(id) !== i);
  if (duplicateRequired.length > 0) {
    throw new Error(`Duplicate required page id(s): ${[...new Set(duplicateRequired)].join(", ")}`);
  }
  pages.sort((a, b) => a.order - b.order || a.id.localeCompare(b.id));
  return pages;
}

function renderSidebar(pages, currentId, hrefFor) {
  const groups = [];
  for (const page of pages) {
    let group = groups.find((entry) => entry.section === page.section);
    if (!group) {
      group = { section: page.section, pages: [] };
      groups.push(group);
    }
    group.pages.push(page);
  }
  let html = '<nav class="guide-nav" aria-label="Guide contents">';
  for (const group of groups) {
    html += '<div class="guide-nav-group">';
    html += `<h2 class="guide-nav-title">${escapeHtml(group.section)}</h2><ul class="guide-nav-list">`;
    for (const page of group.pages) {
      const current = page.id === currentId;
      const href = hrefFor(`${page.id}.html`);
      html += `<li><a href="${escapeAttr(href)}"${current ? ' class="active" aria-current="page"' : ""}>${escapeHtml(page.title)}</a></li>`;
    }
    html += "</ul></div>";
  }
  html += "</nav>";
  return html;
}

function renderPageHtml({ kind, page, html, pages, options }) {
  const isAdmin = kind === "admin";
  const base = isAdmin ? options.adminBase : options.base;
  const pageHref = isAdmin
    ? (filename) => filename
    : (filename) => `${options.base}${filename}`;
  const homeHref = pageHref("index.html");
  const appUrl = options.appUrl;
  const pageIndex = pages.findIndex((entry) => entry.id === page.id);
  const previous = pageIndex > 0 ? pages[pageIndex - 1] : null;
  const next = pageIndex >= 0 && pageIndex < pages.length - 1 ? pages[pageIndex + 1] : null;
  const brandLabel = isAdmin ? "Admin guide" : "DCMS Guide";
  const badge = isAdmin ? '<span class="guide-badge">Admin guide</span>' : "";
  const headerLink = "Back to DCMS";
  const sidebar = renderSidebar(pages, page.id, pageHref);
  const titleSuffix = isAdmin ? "DCMS Admin Guide" : "DCMS Guide";

  let pager = '<nav class="guide-pager" aria-label="Previous and next pages">';
  if (previous) {
    pager += `<a class="guide-pager-prev" href="${escapeAttr(pageHref(`${previous.id}.html`))}"><span class="guide-pager-label">Previous</span> ${escapeHtml(previous.title)}</a>`;
  } else {
    pager += '<span class="guide-pager-spacer"></span>';
  }
  if (next) {
    pager += `<a class="guide-pager-next" href="${escapeAttr(pageHref(`${next.id}.html`))}"><span class="guide-pager-label">Next</span> ${escapeHtml(next.title)}</a>`;
  }
  pager += "</nav>";

  const footerHome = escapeAttr(homeHref);
  let footerLinks;
  if (isAdmin) {
    footerLinks =
      `<a href="${footerHome}">Admin guide home</a> <a href="${escapeAttr(pageHref("index.html"))}">All admin pages</a> ` +
      `<a href="${escapeAttr(appUrl)}" data-app-link="back">Back to DCMS</a>`;
  } else {
    footerLinks =
      `<a href="${footerHome}">Guide home</a> <a href="${escapeAttr(pageHref("glossary.html"))}">Glossary</a> ` +
      `<a href="${escapeAttr(pageHref("sign-in.html"))}">Sign-in help</a> <a href="${escapeAttr(appUrl)}" data-app-link="back">Back to DCMS</a>`;
  }
  const footerNote = isAdmin
    ? "DCMS staff guide. Do not share member secrets, recovery codes, or personal data."
    : "DCMS member guide. Screenshots and demos use synthetic data.";
  const searchAction = escapeAttr(homeHref);
  const placeholder = isAdmin
    ? "Try members, password reset, sanctions, or audit"
    : "Try wallet, bounty, password, or glossary";

  return `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="${CSP}">
<meta name="color-scheme" content="light dark">
<meta name="theme-color" content="#d4d0c8" media="(prefers-color-scheme: light)">
<meta name="theme-color" content="#152238" media="(prefers-color-scheme: dark)">
<meta name="description" content="${escapeAttr(page.description)}">
<title>${escapeHtml(page.title)} - ${titleSuffix}</title>
<link rel="icon" href="data:,">
<script src="theme.js"></script>
<link rel="stylesheet" href="guide.css">
<script src="guide.js" defer></script>
</head>
<body class="guide-body" data-guide-kind="${kind}">
<a class="guide-skip-link" href="#guide-main">Skip to content</a>
<header class="guide-header">
<div class="guide-wrap guide-header-inner">
<div class="guide-brand-wrap">
<a class="guide-logo" href="${escapeAttr(appUrl)}" data-app-link="back">DCMS</a>
<span class="guide-brand-sep" aria-hidden="true">/</span>
<a class="guide-brand" href="${escapeAttr(homeHref)}">${brandLabel}</a>
${badge}
</div>
<div class="guide-header-actions">
<a class="guide-header-link" href="${escapeAttr(appUrl)}" data-app-link="back">${headerLink}</a>
<button type="button" class="guide-theme-toggle" data-theme-toggle>Dark mode</button>
</div>
</div>
</header>
<section class="guide-searchbar" aria-label="Guide search">
<div class="guide-wrap">
<form class="guide-search" role="search" data-guide-search action="${searchAction}" method="get">
<label class="guide-search-label" for="guide-search-input">Search this guide</label>
<input id="guide-search-input" name="q" type="search" autocomplete="off" placeholder="${escapeAttr(placeholder)}">
<button type="submit" class="guide-button guide-search-button">Search</button>
</form>
<div class="guide-search-results" data-guide-results role="region" aria-live="polite" aria-label="Search results" hidden></div>
</div>
</section>
<div class="guide-wrap guide-layout">
<button type="button" class="guide-nav-toggle" data-guide-nav-toggle aria-expanded="false" aria-controls="guide-sidebar">Contents</button>
<aside class="guide-sidebar" id="guide-sidebar" data-guide-sidebar>
${sidebar}
</aside>
<main class="guide-main" id="guide-main">
<nav class="guide-breadcrumbs" aria-label="Breadcrumb">
<ol>
<li><a href="${escapeAttr(homeHref)}">${isAdmin ? "Admin guide" : "Guide"} home</a></li>
<li><span>${escapeHtml(page.section)}</span></li>
<li aria-current="page">${escapeHtml(page.title)}</li>
</ol>
</nav>
<article class="guide-article">
${html}
</article>
${pager}
</main>
</div>
<footer class="guide-footer">
<div class="guide-wrap">
<p>${footerNote}</p>
<p class="guide-footer-links">${footerLinks}</p>
</div>
</footer>
</body>
</html>
`;
}

function writeFileEnsured(filePath, content) {
  fs.mkdirSync(path.dirname(filePath), { recursive: true });
  fs.writeFileSync(filePath, content, "utf8");
}

function buildSet(kind, options, assets) {
  const isAdmin = kind === "admin";
  const pages = readGuideSet(kind);
  const outDir = isAdmin ? ADMIN_OUT : PUBLIC_OUT;
  const base = isAdmin ? options.adminBase : options.base;
  const screenshotUsage = new Map();
  const videoUsage = new Map();
  const manifestPages = {};
  const assetPages = {};
  const searchEntries = [];
  const htmlFiles = new Set();

  fs.mkdirSync(outDir, { recursive: true });

  for (const page of pages) {
    if (isAdmin && !ADMIN_PAGE_ROLES[page.id]) {
      throw new Error(`Admin page "${page.id}" has no role mapping in build-guide.mjs`);
    }
    const pageContext = {
      screenshotIds: new Set(),
      videoSlugs: new Set(),
      images: [],
    };
    const rendered = renderMarkdown(page.body, path.relative(ROOT, page.sourcePath), pageContext);
    const screenshotIds = [...pageContext.screenshotIds];
    const videoSlugs = [...pageContext.videoSlugs];
    for (const id of screenshotIds) {
      if (!screenshotUsage.has(id)) screenshotUsage.set(id, new Set());
      screenshotUsage.get(id).add(page.id);
    }
    for (const slug of videoSlugs) {
      if (!videoUsage.has(slug)) videoUsage.set(slug, new Set());
      videoUsage.get(slug).add(page.id);
    }
    const requiredFiles = [...new Set(rendered.media)].sort();
    const html = renderPageHtml({
      kind,
      page,
      html: rendered.html,
      headings: rendered.headings,
      pages,
      options,
    });
    const filename = `${page.id}.html`;
    htmlFiles.add(filename);
    writeFileEnsured(path.join(outDir, filename), html);
    manifestPages[filename] = {
      roles: isAdmin ? ADMIN_PAGE_ROLES[page.id] : ["PUBLIC"],
    };
    assetPages[page.id] = {
      title: page.title,
      section: page.section,
      source: path.relative(ROOT, page.sourcePath).replace(/\\/g, "/"),
      output: path.relative(ROOT, path.join(outDir, filename)).replace(/\\/g, "/"),
      html: filename,
      screenshots: screenshotIds,
      videos: videoSlugs,
      requiredFiles,
    };
    const entryBase = `${base}${filename}`;
    searchEntries.push({
      title: page.title,
      url: entryBase,
      summary: page.description,
      section: page.section,
      headings: rendered.headings.map((heading) => heading.text),
    });
    for (const heading of rendered.headings) {
      searchEntries.push({
        title: heading.text,
        url: `${entryBase}#${heading.id}`,
        summary: page.title,
        section: page.section,
        headings: [],
      });
    }
  }

  for (const name of fs.readdirSync(outDir)) {
    if (name.endsWith(".html") && !htmlFiles.has(name)) {
      fs.unlinkSync(path.join(outDir, name));
    }
  }

  const manifest = {
    pages: manifestPages,
    staffRoles: STAFF_ROLES,
  };
  writeFileEnsured(path.join(outDir, "manifest.json"), `${JSON.stringify(manifest, null, 2)}\n`);
  writeFileEnsured(
    path.join(outDir, "search-index.json"),
    `${JSON.stringify({ entries: searchEntries }, null, 2)}\n`,
  );
  writeFileEnsured(path.join(outDir, "guide.css"), assets.css);
  writeFileEnsured(path.join(outDir, "guide.js"), assets.js);
  writeFileEnsured(path.join(outDir, "theme.js"), assets.theme);

  const screenshots = {};
  for (const id of [...screenshotUsage.keys()].sort()) {
    screenshots[id] = {
      pages: [...screenshotUsage.get(id)].sort(),
      files: [`screenshots/${id}-light.png`, `screenshots/${id}-dark.png`],
    };
  }
  const videos = {};
  for (const slug of [...videoUsage.keys()].sort()) {
    videos[slug] = {
      pages: [...videoUsage.get(slug)].sort(),
      files: [
        `media/${slug}.jpg`,
        `media/${slug}.mp4`,
        `media/${slug}.vtt`,
        `media/${slug}.txt`,
      ],
    };
  }
  const requiredFiles = new Set();
  for (const info of Object.values(screenshots)) info.files.forEach((file) => requiredFiles.add(file));
  for (const info of Object.values(videos)) info.files.forEach((file) => requiredFiles.add(file));
  for (const page of Object.values(assetPages)) {
    page.requiredFiles.forEach((file) => requiredFiles.add(file));
  }
  const missingFiles = [...requiredFiles].filter(
    (file) => !fs.existsSync(path.join(outDir, file)),
  );

  return {
    outDir,
    pages,
    searchEntries,
    manifest,
    assetSection: {
      base,
      outputDir: path.relative(ROOT, outDir).replace(/\\/g, "/"),
      pages: assetPages,
      screenshots,
      videos,
      requiredFiles: [...requiredFiles].sort(),
      missingFiles: missingFiles.sort(),
    },
  };
}

function main() {
  let options;
  try {
    options = parseArgs(process.argv.slice(2));
  } catch (error) {
    console.error(`build-guide: ${error.message}`);
    console.error(usage());
    process.exit(1);
  }
  if (options.help) {
    process.stdout.write(usage());
    return;
  }
  options.base = normalizeBase(options.base, "--base");
  options.adminBase = normalizeBase(options.adminBase, "--admin-base");
  options.appUrl = normalizeAppUrl(options.appUrl);

  for (const [label, file] of [
    ["guide stylesheet", CSS_SOURCE],
    ["guide script", JS_SOURCE],
    ["theme script", THEME_SOURCE],
  ]) {
    if (!fs.existsSync(file)) {
      throw new Error(`Missing ${label}: ${path.relative(ROOT, file)}`);
    }
  }
  const assets = {
    css: fs.readFileSync(CSS_SOURCE, "utf8"),
    js: fs.readFileSync(JS_SOURCE, "utf8"),
    theme: fs.readFileSync(THEME_SOURCE, "utf8"),
  };

  for (const dir of [PUBLIC_OUT, ADMIN_OUT]) {
    fs.mkdirSync(path.join(dir, "screenshots"), { recursive: true });
    fs.mkdirSync(path.join(dir, "media"), { recursive: true });
  }

  const publicResult = buildSet("public", options, assets);
  const adminResult = buildSet("admin", options, assets);

  const assetManifest = {
    base: options.base,
    adminBase: options.adminBase,
    appUrl: options.appUrl,
    public: publicResult.assetSection,
    admin: adminResult.assetSection,
    totals: {
      publicPages: publicResult.pages.length,
      adminPages: adminResult.pages.length,
      screenshots: new Set([
        ...Object.keys(publicResult.assetSection.screenshots),
        ...Object.keys(adminResult.assetSection.screenshots),
      ]).size,
      videos: new Set([
        ...Object.keys(publicResult.assetSection.videos),
        ...Object.keys(adminResult.assetSection.videos),
      ]).size,
      publicMissingMediaFiles: publicResult.assetSection.missingFiles.length,
      adminMissingMediaFiles: adminResult.assetSection.missingFiles.length,
    },
  };
  writeFileEnsured(ASSET_MANIFEST, `${JSON.stringify(assetManifest, null, 2)}\n`);

  console.log(
    `Built ${publicResult.pages.length} public pages -> ${path.relative(ROOT, PUBLIC_OUT)}`,
  );
  console.log(
    `Built ${adminResult.pages.length} admin pages -> ${path.relative(ROOT, ADMIN_OUT)}`,
  );
  console.log(
    `Media: ${assetManifest.totals.screenshots} screenshot ids, ${assetManifest.totals.videos} video slugs; ` +
      `missing files: public ${assetManifest.totals.publicMissingMediaFiles}, admin ${assetManifest.totals.adminMissingMediaFiles}`,
  );
  console.log(`Wrote ${path.relative(ROOT, ASSET_MANIFEST)}`);

  if (!options.allowMissingMedia) {
    const missing = [
      ...publicResult.assetSection.missingFiles.map(
        (file) => `${path.relative(ROOT, PUBLIC_OUT).replace(/\\/g, "/")}/${file}`,
      ),
      ...adminResult.assetSection.missingFiles.map(
        (file) => `${path.relative(ROOT, ADMIN_OUT).replace(/\\/g, "/")}/${file}`,
      ),
    ];
    if (missing.length > 0) {
      console.error(`\nbuild-guide: ${missing.length} required media file(s) are missing:`);
      for (const file of missing) console.error(`  ${file}`);
      console.error(
        "Run the media capture pipeline, or pass --allow-missing-media to build without media.",
      );
      process.exit(1);
    }
  }
}

try {
  main();
} catch (error) {
  console.error(`build-guide: ${error.message}`);
  process.exit(1);
}
