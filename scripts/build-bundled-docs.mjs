import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";

const root = process.cwd();
const outDir = path.resolve(root, process.env.DCMS_BUNDLED_DOCS_DIR || "frontend/public/docs");
const base = process.env.DOCS_BASE || "/docs/";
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

fs.rmSync(outDir, { recursive: true, force: true });
run(pnpm, ["--dir", "docs", "build"], { env: { DOCS_BASE: base }, shell: process.platform === "win32" });

const dist = path.join(root, "docs", ".vitepress", "dist");
if (!fs.existsSync(path.join(dist, "index.html"))) {
  console.error("Documentation build did not produce index.html");
  process.exit(1);
}
fs.mkdirSync(path.dirname(outDir), { recursive: true });
fs.cpSync(dist, outDir, { recursive: true });
if (!fs.existsSync(path.join(outDir, "index.html"))) {
  console.error("Bundled docs index.html was not copied");
  process.exit(1);
}
console.log(`bundled documentation at ${outDir} with base ${base}`);
