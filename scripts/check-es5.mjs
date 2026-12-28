import { readFileSync } from "node:fs";
import { parse } from "acorn";

const files = ["frontend/public/assets/app.js", "frontend/public/assets/login.js"];
const parseOnlyFiles = [
  "frontend/public/assets/theme.js",
  "frontend/public/guide/guide.js",
  "frontend/guide-admin/guide.js",
];

const forbidden = [
  ["fetch", /\bfetch\s*\(/],
  ["Promise", /\bPromise\b/],
  ["Map", /\bnew\s+Map\b/],
  ["Set", /\bnew\s+Set\b/],
  ["Array.prototype.includes", /\.includes\s*\(/],
  ["Object.assign", /Object\.assign\s*\(/],
  ["Array.from", /Array\.from\s*\(/],
  ["URLSearchParams", /\bURLSearchParams\b/],
  ["dynamic import", /\bimport\s*\(/],
  ["innerHTML", /\.innerHTML\b/],
  ["outerHTML", /\.outerHTML\b/],
  ["insertAdjacentHTML", /\.insertAdjacentHTML\s*\(/],
  ["eval", /\beval\s*\(/],
  ["Function constructor", /\bnew\s+Function\s*\(/],
  ["document.write", /document\.write\s*\(/],
  ["srcdoc", /\.srcdoc\b/],
  ["localStorage", /\blocalStorage\b/],
];

let failed = false;

for (const file of files) {
  let source;
  try {
    source = readFileSync(file, "utf8");
  } catch (error) {
    console.error(file + ": cannot read bundle: " + error.message);
    failed = true;
    continue;
  }

  try {
    parse(source, { ecmaVersion: 5, sourceType: "script" });
    console.log(file + ": ES5 parse OK (" + source.length + " bytes)");
  } catch (error) {
    console.error(file + ": not ES5: " + error.message);
    failed = true;
  }

  for (const [label, pattern] of forbidden) {
    if (pattern.test(source)) {
      console.error(file + ": forbidden runtime feature found: " + label);
      failed = true;
    }
  }
}

for (const file of parseOnlyFiles) {
  let source;
  try {
    source = readFileSync(file, "utf8");
  } catch (error) {
    console.error(file + ": cannot read bundle: " + error.message);
    failed = true;
    continue;
  }
  try {
    parse(source, { ecmaVersion: 5, sourceType: "script" });
    console.log(file + ": ES5 parse OK (" + source.length + " bytes)");
  } catch (error) {
    console.error(file + ": not ES5: " + error.message);
    failed = true;
  }
}

if (failed) {
  process.exitCode = 1;
} else {
  console.log("All bundles are ES5 and free of forbidden runtime APIs.");
}
