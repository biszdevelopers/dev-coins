import fs from "node:fs";
import path from "node:path";
import { pathToFileURL } from "node:url";
import { ROOT, runScenario } from "../tests/demos/harness.mjs";

const scenarioDir = path.join(ROOT, "tests", "demos", "scenarios");
const scenarios = [];
for (const file of fs.readdirSync(scenarioDir).filter((name) => name.endsWith(".mjs") && name !== "index.mjs" && !name.startsWith("_")).sort()) {
  const module = await import(pathToFileURL(path.join(scenarioDir, file)).href);
  for (const exported of Object.values(module)) {
    if (Array.isArray(exported)) {
      for (const item of exported) {
        if (item && typeof item.slug === "string" && typeof item.run === "function") {
          scenarios.push(item);
        }
      }
    }
  }
}
const seenSlugs = new Set();
for (const scenario of scenarios) {
  if (seenSlugs.has(scenario.slug)) {
    console.error(`Duplicate demo scenario slug: ${scenario.slug}`);
    process.exit(1);
  }
  seenSlugs.add(scenario.slug);
}

const args = process.argv.slice(2);
function valueOf(flag, fallback = "") {
  const index = args.indexOf(flag);
  if (index >= 0 && args[index + 1]) {
    return args[index + 1];
  }
  const prefixed = args.find((item) => item.startsWith(flag + "="));
  return prefixed ? prefixed.slice(flag.length + 1) : fallback;
}
const has = (flag) => args.includes(flag);

if (has("--list")) {
  for (const scenario of scenarios) {
    console.log(`${scenario.group || "public"}\t${scenario.slug}\t${scenario.title || ""}`);
  }
  process.exit(0);
}

const slugFilter = valueOf("--slug");
const groupFilter = valueOf("--group");
const noEncode = has("--no-encode");
const basePort = Number(valueOf("--port", process.env.DCMS_DEMO_PORT || "8123"));
const explicitMediaRoot = valueOf("--media-root");
const mediaRoot = explicitMediaRoot ? path.resolve(ROOT, explicitMediaRoot) : null;
const selected = scenarios.filter((scenario) => {
  if (slugFilter && scenario.slug !== slugFilter) return false;
  if (groupFilter && (scenario.group || "public") !== groupFilter) return false;
  return true;
});
if (selected.length === 0) {
  console.error("No demo scenarios matched.");
  process.exit(1);
}
let failed = 0;
let index = 0;
for (const scenario of selected) {
  const started = Date.now();
  process.stdout.write(`[demo] ${scenario.slug} ... `);
  try {
    await runScenario(scenario, {
      port: basePort + index,
      mediaRoot: mediaRoot || undefined,
      noEncode,
    });
    console.log(`ok (${((Date.now() - started) / 1000).toFixed(1)}s)`);
  } catch (error) {
    failed += 1;
    console.log("FAILED");
    console.error(error && error.stack ? error.stack : String(error));
  }
  index += 1;
}
if (failed > 0) {
  console.error(`${failed} demo scenario(s) failed.`);
  process.exit(1);
}
console.log(`Recorded ${selected.length} demo scenario(s)${mediaRoot ? " into " + mediaRoot : ""}.`);
