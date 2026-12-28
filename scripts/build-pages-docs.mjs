import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";

const root = process.cwd();
const repoName = process.env.DOCS_REPOSITORY_NAME || (process.env.GITHUB_REPOSITORY || "biszdevelopers/dev-coins").split("/")[1] || "dev-coins";
const base = process.env.DOCS_BASE || `/${repoName}/`;
const appUrl = process.env.DCMS_APP_URL || "https://dcms.biszweb.club/";
const pnpm = process.platform === "win32" ? "pnpm.cmd" : "pnpm";

function run(command, args, options = {}) {
  const result = spawnSync(command, args, {
    cwd: root,
    stdio: "inherit",
    env: { ...process.env, ...(options.env || {}) },
    shell: options.shell === true,
  });
  if (result.error) {
    throw result.error;
  }
  if (result.status !== 0) {
    process.exit(result.status || 1);
  }
}

run(process.execPath, [
  "scripts/build-guide.mjs",
  "--base",
  `${base}guide/`,
  "--app-url",
  appUrl,
]);
run(pnpm, ["--dir", "docs", "build"], { env: { DOCS_BASE: base }, shell: process.platform === "win32" });

const dist = path.join(root, "docs", ".vitepress", "dist");
const guideSource = path.join(root, "frontend", "public", "guide");
const guideTarget = path.join(dist, "guide");
if (!fs.existsSync(path.join(guideSource, "index.html"))) {
  console.error("Public guide build is missing frontend/public/guide/index.html");
  process.exit(1);
}
fs.rmSync(guideTarget, { recursive: true, force: true });
fs.cpSync(guideSource, guideTarget, { recursive: true });
if (fs.existsSync(path.join(dist, "guide", "admin")) || fs.existsSync(path.join(dist, "admin-guide"))) {
  console.error("Admin guide must not be present in the public docs artifact");
  process.exit(1);
}
console.log(`Pages artifact ready at ${dist} (base ${base})`);
