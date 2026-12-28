import crypto from "node:crypto";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawn, spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { chromium } from "@playwright/test";

export const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
export const PASSWORDS = {
  admin: "ChangeMe!Admin1",
  alice: "ChangeMe!Alice1",
  bob: "ChangeMe!Bob1",
  evaluator1: "ChangeMe!Eval1",
  evaluator2: "ChangeMe!Eval2",
};

const overlayDir = path.join(ROOT, "tests", "demos", "overlay");
const overlayCss = fs.readFileSync(path.join(overlayDir, "demo-overlay.css"), "utf8");
const overlayJs = fs.readFileSync(path.join(overlayDir, "demo-overlay.js"), "utf8");
const secretsFile = path.join(ROOT, ".local", "smoke-secrets.json");

function sleep(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

function base32Decode(text) {
  const alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
  let buffer = 0;
  let bits = 0;
  const output = [];
  for (const character of text.trim().replace(/=+$/, "").toUpperCase()) {
    const index = alphabet.indexOf(character);
    if (index < 0) throw new Error("invalid base32 secret");
    buffer = (buffer << 5) | index;
    bits += 5;
    if (bits >= 8) {
      output.push((buffer >> (bits - 8)) & 0xff);
      bits -= 8;
    }
  }
  return Buffer.from(output);
}

export function totp(secret) {
  const counter = Math.floor(Date.now() / 30000) + 1;
  const message = Buffer.alloc(8);
  message.writeBigUInt64BE(BigInt(counter));
  const digest = crypto.createHmac("sha256", base32Decode(secret)).update(message).digest();
  const offset = digest[digest.length - 1] & 0x0f;
  const value =
    (((digest[offset] & 0x7f) << 24) |
      (digest[offset + 1] << 16) |
      (digest[offset + 2] << 8) |
      digest[offset + 3]) >>>
    0;
  return String(value % 1000000).padStart(6, "0");
}

const knownSecrets = {};

export function rememberSecret(username, secret) {
  knownSecrets[username] = secret;
}

export function storedSecret(username) {
  if (knownSecrets[username]) {
    return knownSecrets[username];
  }
  try {
    const secrets = JSON.parse(fs.readFileSync(secretsFile, "utf8"));
    return secrets[username] || "";
  } catch {
    return "";
  }
}

export function serverBinary() {
  if (process.env.DCMS_SERVER_BIN) return process.env.DCMS_SERVER_BIN;
  return path.join(
    ROOT,
    "build",
    "dev",
    process.platform === "win32" ? "dcms-server.exe" : "dcms-server",
  );
}

export async function startDemoServer(port) {
  const binary = serverBinary();
  if (!fs.existsSync(binary)) {
    throw new Error(`DCMS server binary not found at ${binary}; build first`);
  }
  const tempDir = path.join(os.tmpdir(), "dcms-demo-" + port);
  fs.rmSync(tempDir, { recursive: true, force: true });
  fs.mkdirSync(tempDir, { recursive: true });
  const env = {
    ...process.env,
    DCMS_ENV: "test",
    DCMS_DATABASE_PATH: path.join(tempDir, "dcms.db"),
    DCMS_DATABASE_URL: "",
    DCMS_MFA_KEY: "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
    DCMS_LISTEN_ADDRESS: "127.0.0.1",
    DCMS_LISTEN_PORT: String(port),
    DCMS_PUBLIC_ORG_SLUG: "developers-club",
    DCMS_DISABLE_RATE_LIMIT: "1",
    DCMS_MIGRATIONS_DIR: path.join(ROOT, "database", "migrations-sqlite"),
    DCMS_STATIC_DIR: path.join(ROOT, "frontend", "public"),
    DCMS_EVIDENCE_ROOT: path.join(tempDir, "runtime-data"),
    DCMS_COOKIE_SECURE: "false",
    DCMS_DATABASE_POOL_SIZE: "4",
  };
  for (const args of [["--migrate"], ["--seed-dev"]]) {
    const result = spawnSync(binary, args, { cwd: ROOT, env, encoding: "utf8" });
    if (result.status !== 0) {
      throw new Error(`${args[0]} failed: ${result.stderr || result.stdout}`);
    }
  }
  const child = spawn(binary, [], { cwd: ROOT, env, stdio: "pipe" });
  let logs = "";
  child.stdout.on("data", (chunk) => {
    logs += String(chunk);
  });
  child.stderr.on("data", (chunk) => {
    logs += String(chunk);
  });
  const baseURL = `http://127.0.0.1:${port}`;
  const deadline = Date.now() + 30000;
  while (Date.now() < deadline) {
    if (child.exitCode !== null) {
      throw new Error(`server exited early: ${logs}`);
    }
    try {
      const response = await fetch(baseURL + "/api/v1/health");
      if (response.ok) {
        return {
          baseURL,
          tempDir,
          stop: async () => {
            if (child.exitCode === null) {
              child.kill();
              await new Promise((resolve) => {
                const timer = setTimeout(() => {
                  try {
                    child.kill("SIGKILL");
                  } catch {
                    // ignore
                  }
                  resolve();
                }, 3000);
                child.once("exit", () => {
                  clearTimeout(timer);
                  resolve();
                });
              });
            }
            try {
              fs.rmSync(tempDir, { recursive: true, force: true });
            } catch {
              // best effort
            }
          },
        };
      }
    } catch {
      // not ready yet
    }
    await sleep(150);
  }
  child.kill();
  throw new Error(`server did not become healthy: ${logs}`);
}

export class ApiClient {
  constructor(baseURL) {
    this.baseURL = baseURL;
    this.cookie = "";
    this.csrf = "";
    this.roles = [];
    this.member = null;
  }

  async rawLogin(username, password, code = "") {
    const body = { username, password };
    if (code) body.code = code;
    const response = await fetch(this.baseURL + "/api/v1/auth/login", {
      method: "POST",
      headers: { "Content-Type": "application/json", Accept: "application/json" },
      body: JSON.stringify(body),
    });
    const cookies = response.headers.getSetCookie ? response.headers.getSetCookie() : [];
    if (cookies.length) {
      this.cookie = cookies.map((value) => value.split(";")[0]).join("; ");
    }
    const payload = await response.json().catch(() => null);
    return { status: response.status, payload };
  }

  async login(username, password = PASSWORDS[username]) {
    let result = await this.rawLogin(username, password);
    if (result.status === 401 && result.payload?.error?.code === "MFA_REQUIRED") {
      const secret = storedSecret(username);
      if (!secret) throw new Error(`missing TOTP secret for ${username}`);
      result = await this.rawLogin(username, password, totp(secret));
    }
    if (result.status !== 200) {
      throw new Error(`API login failed for ${username}: ${result.status} ${JSON.stringify(result.payload)}`);
    }
    this.csrf = result.payload.csrf_token || "";
    this.roles = result.payload.roles || [];
    this.member = result.payload.member || null;
    return result.payload;
  }

  async call(method, path, body = null, expected = [200, 201, 204]) {
    const headers = { Accept: "application/json", Cookie: this.cookie };
    if (this.csrf && method !== "GET" && method !== "HEAD") {
      headers["X-CSRF-Token"] = this.csrf;
      headers["X-CSRFToken"] = this.csrf;
    }
    let payloadBody;
    if (body !== null && body !== undefined) {
      headers["Content-Type"] = "application/json";
      payloadBody = JSON.stringify(body);
    }
    const response = await fetch(this.baseURL + "/api/v1" + path, {
      method,
      headers,
      body: payloadBody,
    });
    const text = await response.text();
    let parsed = null;
    if (text) {
      try {
        parsed = JSON.parse(text);
      } catch {
        parsed = text;
      }
    }
    if (Array.isArray(expected) && !expected.includes(response.status)) {
      throw new Error(`${method} ${path} returned ${response.status}: ${text}`);
    }
    return { status: response.status, payload: parsed };
  }

  async get(path, expected) {
    return this.call("GET", path, null, expected);
  }

  async post(path, body = null, expected) {
    return this.call("POST", path, body, expected);
  }

  async put(path, body = null, expected) {
    return this.call("PUT", path, body, expected);
  }
}

export async function apiLogin(baseURL, username, password = PASSWORDS[username]) {
  const client = new ApiClient(baseURL);
  await client.login(username, password);
  return client;
}

export async function ensureVerifiedMfa(baseURL, username, password = PASSWORDS[username]) {
  const client = new ApiClient(baseURL);
  const payload = await client.login(username, password);
  if (!payload.member || payload.member.mfa_enabled !== true) {
    const enrolled = await client.post("/auth/mfa/enroll", { current_password: password });
    const secret = enrolled.payload.secret;
    rememberSecret(username, secret);
    await client.post("/auth/mfa/confirm", { code: totp(secret) });
  }
  return client;
}

const INJECT_CSS = `<link rel="stylesheet" href="/css/demo-overlay.css">`;
const INJECT_JS = `<script src="/assets/demo-overlay.js"></script>`;

export async function installOverlay(context) {
  await context.route("**/css/demo-overlay.css", (route) =>
    route.fulfill({ status: 200, contentType: "text/css", body: overlayCss }),
  );
  await context.route("**/assets/demo-overlay.js", (route) =>
    route.fulfill({ status: 200, contentType: "application/javascript", body: overlayJs }),
  );
  await context.route(/\/[^/?#]+\.html(?:[?#].*)?$/, async (route) => {
    const url = route.request().url();
    if (!/\/(index|login)\.html(?:[?#]|$)/.test(url)) {
      await route.continue();
      return;
    }
    const response = await route.fetch();
    let body = await response.text();
    body = body.replace("</head>", `${INJECT_CSS}</head>`);
    body = body.replace("</body>", `${INJECT_JS}</body>`);
    await route.fulfill({ response, body });
  });
}

export class DemoContext {
  constructor(options) {
    this.page = options.page;
    this.context = options.context;
    this.baseURL = options.baseURL;
    this.group = options.group || "public";
    this.mediaRoot = options.mediaRoot || null;
    if (this.mediaRoot) {
      this.screenshotsDir = path.join(this.mediaRoot, this.group, "screenshots");
      this.mediaDir = path.join(this.mediaRoot, this.group, "media");
    } else if (this.group === "admin") {
      this.screenshotsDir = path.join(ROOT, "frontend", "guide-admin", "screenshots");
      this.mediaDir = path.join(ROOT, "frontend", "guide-admin", "media");
    } else {
      this.screenshotsDir = path.join(ROOT, "frontend", "public", "guide", "screenshots");
      this.mediaDir = path.join(ROOT, "frontend", "public", "guide", "media");
    }
    this.events = [];
    this.titleInfo = null;
    this.endInfo = null;
    this.startedAt = null;
    this.posterSaved = false;
  }

  async wait(ms) {
    await sleep(ms);
  }

  async overlayReady() {
    await this.page.waitForFunction(() => !!window.DCMSDemo, null, { timeout: 15000 });
  }

  async title(title, subtitle, lines = []) {
    await this.overlayReady();
    this.titleInfo = { title, subtitle, lines };
    this.startedAt = Date.now();
    await this.page.evaluate(
      ([t, s, l]) => window.DCMSDemo.title(t, s, l),
      [title, subtitle, lines],
    );
    await sleep(2600);
    await this.page.evaluate(() => window.DCMSDemo.hideCard());
    await sleep(400);
  }

  async step(label, text) {
    await this.overlayReady();
    await this.page.evaluate(([l, t]) => window.DCMSDemo.step(l, t), [label || "", text || ""]);
    if (text) {
      this.events.push({ at: Date.now(), text });
    }
  }

  async caption(text) {
    await this.overlayReady();
    await this.page.evaluate((t) => window.DCMSDemo.caption(t), text || "");
    if (text) {
      this.events.push({ at: Date.now(), text });
    }
  }

  async hideStep() {
    await this.overlayReady();
    await this.page.evaluate(() => window.DCMSDemo.hideStep());
  }

  async focus(selector) {
    await this.page.evaluate((s) => window.DCMSDemo.focus(s), selector);
  }

  async clearFocus() {
    await this.page.evaluate(() => window.DCMSDemo.clearFocus());
  }

  async end(title, lines = []) {
    await this.overlayReady();
    this.endInfo = { title, lines };
    await this.page.evaluate(([t, l]) => window.DCMSDemo.end(t, l), [title, lines]);
    await sleep(3200);
  }

  async goto(urlPath) {
    await this.page.goto(this.baseURL + urlPath, { waitUntil: "domcontentloaded" });
    await this.overlayReady();
  }

  async loginQuietly(username, password = PASSWORDS[username]) {
    const client = await apiLogin(this.baseURL, username, password);
    const parts = client.cookie.split("; ");
    let sessionValue = "";
    for (const part of parts) {
      if (part.startsWith("dcms_session=")) {
        sessionValue = part.slice("dcms_session=".length);
      }
    }
    if (!sessionValue) {
      throw new Error("no session cookie returned for " + username);
    }
    await this.context.addCookies([
      { name: "dcms_session", value: sessionValue, url: this.baseURL },
    ]);
    return client;
  }

  async login(username, password) {
    await this.goto("/login.html");
    const form = this.page.locator("#login-form");
    await form.getByLabel("Username").fill(username);
    await form.getByLabel("Password").fill(password);
    await form.getByRole("button", { name: "Sign in" }).click();
    const mfaRow = this.page.locator("#mfa-row");
    await Promise.race([
      this.page.waitForURL(/index\.html/, { timeout: 8000 }).catch(() => null),
      mfaRow.waitFor({ state: "visible", timeout: 8000 }).catch(() => null),
    ]);
    if (await mfaRow.isVisible().catch(() => false)) {
      const secret = storedSecret(username);
      if (!secret) throw new Error(`missing TOTP secret for ${username}`);
      await this.page.getByLabel("Authenticator code").fill(totp(secret));
      await this.page.getByRole("button", { name: "Sign in" }).click();
    }
    await this.page.waitForURL(/index\.html/, { timeout: 15000 });
    await this.overlayReady();
  }

  async openSection(label) {
    const link = this.page.locator("#nav-links").getByRole("link", { name: label, exact: true });
    if (!(await link.isVisible().catch(() => false))) {
      const more = this.page.locator("#nav-links details summary");
      if (await more.count()) {
        await more.first().click();
      }
    }
    await link.click();
    await this.settle();
  }

  async openTab(label) {
    const tab = this.page.locator(".tab-bar").getByRole("tab", { name: label, exact: true });
    await tab.click();
    await this.settle();
  }

  async settle(timeout = 6000) {
    await this.page
      .waitForFunction(
        () => {
          const view = document.getElementById("app-view");
          if (!view) return true;
          const busy = Array.from(
            view.querySelectorAll("p.muted, button"),
          ).some((node) => /^(Loading|Getting|Pulling|Saving|Submitting)/i.test((node.textContent || "").trim()));
          return !busy;
        },
        null,
        { timeout },
      )
      .catch(() => null);
    await sleep(450);
  }

  screenshotPath(id, theme) {
    return path.join(this.screenshotsDir, `${id}-${theme}.png`);
  }

  async capture(id, options = {}) {
    fs.mkdirSync(this.screenshotsDir, { recursive: true });
    const fullPage = options.fullPage !== false;
    const previous = await this.page.evaluate(() => ({
      theme: window.DCMSTheme ? window.DCMSTheme.resolvedTheme() : "light",
      step: document.getElementById("dcms-demo-step")?.textContent || "",
      caption: document.getElementById("dcms-demo-caption")?.textContent || "",
    }));
    await this.page.evaluate(() => window.DCMSDemo.clean());
    await this.page.evaluate(() => {
      if (window.DCMSTheme) window.DCMSTheme.setTheme("light");
    });
    await sleep(120);
    await this.page.screenshot({
      path: this.screenshotPath(id, "light"),
      fullPage,
    });
    await this.page.evaluate(() => {
      if (window.DCMSTheme) window.DCMSTheme.setTheme("dark");
    });
    await sleep(160);
    await this.page.screenshot({
      path: this.screenshotPath(id, "dark"),
      fullPage,
    });
    await this.page.evaluate((state) => {
      if (window.DCMSTheme) window.DCMSTheme.setTheme(state.theme);
      if (window.DCMSDemo) {
        window.DCMSDemo.setCursorVisible(true);
        if (state.caption) window.DCMSDemo.step(state.step, state.caption);
      }
    }, previous);
    await sleep(120);
  }

  async poster() {
    if (!this.mediaDir) return;
    fs.mkdirSync(this.mediaDir, { recursive: true });
    this.posterSaved = true;
    await this.page.screenshot({
      path: path.join(this.mediaDir, this.slug + ".jpg"),
      type: "jpeg",
      quality: 82,
      fullPage: false,
    });
  }
}

export function buildVtt(startedAt, events, endAt) {
  function format(ms) {
    const total = Math.max(0, Math.floor(ms));
    const hours = String(Math.floor(total / 3600000)).padStart(2, "0");
    const minutes = String(Math.floor((total % 3600000) / 60000)).padStart(2, "0");
    const seconds = String(Math.floor((total % 60000) / 1000)).padStart(2, "0");
    const millis = String(total % 1000).padStart(3, "0");
    return `${hours}:${minutes}:${seconds}.${millis}`;
  }
  const cues = [];
  const base = startedAt || (events[0] ? events[0].at : Date.now());
  const offset = 2400;
  for (let index = 0; index < events.length; index += 1) {
    const current = events[index];
    const next = events[index + 1];
    const start = current.at - base + offset;
    const end = next ? Math.max(start + 500, next.at - base + offset) : Math.max(start + 1500, (endAt || current.at) - base + offset);
    cues.push(`${index + 1}`);
    cues.push(`${format(start)} --> ${format(end)}`);
    cues.push(current.text.replace(/\r?\n/g, " "));
    cues.push("");
  }
  return "WEBVTT\n\n" + cues.join("\n");
}

function runFfmpeg(args) {
  const result = spawnSync("ffmpeg", ["-hide_banner", "-loglevel", "error", "-y", ...args], {
    encoding: "utf8",
  });
  if (result.status !== 0) {
    throw new Error(`ffmpeg failed: ${result.stderr}`);
  }
}

export async function runScenario(scenario, options = {}) {
  const port = options.port || Number(process.env.DCMS_DEMO_PORT || 8123);
  const mediaRoot = options.mediaRoot || null;
  const server = options.server || (await startDemoServer(port));
  const rawDir = fs.mkdtempSync(path.join(os.tmpdir(), "dcms-demo-raw-"));
  const browser = await chromium.launch({ headless: true });
  const context = await browser.newContext({
    viewport: { width: 1280, height: 720 },
    colorScheme: "light",
    locale: "en-US",
    recordVideo: { dir: rawDir, size: { width: 1280, height: 720 } },
  });
  await installOverlay(context);
  const page = await context.newPage();
  const pageErrors = [];
  page.on("pageerror", (error) => pageErrors.push(String(error)));
  const ctx = new DemoContext({
    page,
    context,
    baseURL: server.baseURL,
    group: scenario.group || "public",
    mediaRoot,
  });
  ctx.slug = scenario.slug;
  const video = page.video();
  fs.mkdirSync(ctx.screenshotsDir, { recursive: true });
  fs.mkdirSync(ctx.mediaDir, { recursive: true });
  let failed = null;
  try {
    await scenario.run(ctx);
    if (!ctx.endInfo) {
      await ctx.end("Done", ["The action completed successfully in the demo workspace."]);
    }
  } catch (error) {
    failed = error;
  }
  const endAt = Date.now();
  await context.close();
  await browser.close();
  if (!options.keepServer) {
    await server.stop();
  }
  const rawVideo = await video.path();
  const slug = scenario.slug;
  if (!scenario.screensOnly) {
    if (!options.noEncode) {
      const outMp4 = path.join(ctx.mediaDir, `${slug}.mp4`);
      runFfmpeg([
        "-i",
        rawVideo,
        "-vf",
        "scale=1280:-2,fps=18",
        "-c:v",
        "libx264",
        "-preset",
        "medium",
        "-crf",
        "28",
        "-pix_fmt",
        "yuv420p",
        "-movflags",
        "+faststart",
        "-an",
        outMp4,
      ]);
      if (!ctx.posterSaved) {
        runFfmpeg(["-ss", "00:00:08", "-i", outMp4, "-frames:v", "1", "-q:v", "3", path.join(ctx.mediaDir, `${slug}.jpg`)]);
      }
    }
    const started = ctx.startedAt || ctx.events[0]?.at || endAt;
    fs.writeFileSync(
      path.join(ctx.mediaDir, `${slug}.vtt`),
      buildVtt(started, ctx.events, endAt),
      "utf8",
    );
    const transcript = [];
    if (ctx.titleInfo) {
      transcript.push(ctx.titleInfo.title);
      transcript.push(ctx.titleInfo.subtitle);
      transcript.push(...(ctx.titleInfo.lines || []));
      transcript.push("");
    }
    for (const event of ctx.events) {
      transcript.push("- " + event.text);
    }
    if (ctx.endInfo) {
      transcript.push("");
      transcript.push("Result: " + ctx.endInfo.title);
      transcript.push(...ctx.endInfo.lines.map((line) => "- " + line));
    }
    fs.writeFileSync(path.join(ctx.mediaDir, `${slug}.txt`), transcript.join("\n") + "\n", "utf8");
  }
  try {
    fs.rmSync(rawDir, { recursive: true, force: true });
  } catch {
    // ignore
  }
  if (failed) {
    throw failed;
  }
  if (pageErrors.length) {
    throw new Error(`${slug}: page errors: ${pageErrors.join("; ")}`);
  }
  return { slug, group: ctx.group, events: ctx.events.length };
}

export async function withServer(port, callback) {
  const server = await startDemoServer(port);
  try {
    return await callback(server);
  } finally {
    await server.stop();
  }
}
