import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { chromium } from "@playwright/test";

const baseURL = process.env.DCMS_BASE_URL || "http://127.0.0.1:8080";
const output = path.resolve("docs/screenshots");
const secretFile = path.resolve(".local/smoke-secrets.json");
fs.mkdirSync(output, { recursive: true });

function base32Decode(text) {
  const alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
  let buffer = 0;
  let bits = 0;
  const outputBytes = [];
  for (const character of text.trim().replace(/=+$/, "").toUpperCase()) {
    const index = alphabet.indexOf(character);
    if (index < 0) throw new Error("invalid base32 secret");
    buffer = (buffer << 5) | index;
    bits += 5;
    if (bits >= 8) {
      outputBytes.push((buffer >> (bits - 8)) & 0xff);
      bits -= 8;
    }
  }
  return Buffer.from(outputBytes);
}

function totp(secret) {
  const counter = Math.floor(Date.now() / 30000) + 1;
  const message = Buffer.alloc(8);
  message.writeBigUInt64BE(BigInt(counter));
  const digest = crypto
    .createHmac("sha256", base32Decode(secret))
    .update(message)
    .digest();
  const offset = digest[digest.length - 1] & 0x0f;
  const value =
    (((digest[offset] & 0x7f) << 24) |
      (digest[offset + 1] << 16) |
      (digest[offset + 2] << 8) |
      digest[offset + 3]) >>>
    0;
  return String(value % 1000000).padStart(6, "0");
}

function secrets() {
  try {
    return JSON.parse(fs.readFileSync(secretFile, "utf8"));
  } catch {
    return {};
  }
}

async function login(page, username, password) {
  await page.goto(baseURL + "/login.html");
  const form = page.locator("#login-form");
  await form.getByLabel("Username").fill(username);
  await form.getByLabel("Password").fill(password);
  await form.getByRole("button", { name: "Sign in" }).click();
  const mfa = page.locator("#mfa-row");
  await Promise.race([
    page.waitForURL(/index\.html/, { timeout: 8000 }).catch(() => null),
    mfa.waitFor({ state: "visible", timeout: 8000 }).catch(() => null),
  ]);
  if (await mfa.isVisible().catch(() => false)) {
    const secret = secrets()[username];
    if (!secret) throw new Error("missing TOTP secret for " + username);
    await page.getByLabel("Authenticator code").fill(totp(secret));
    await page.getByRole("button", { name: "Sign in" }).click();
  }
  await page.waitForURL(/index\.html/, { timeout: 15000 });
  await page.waitForTimeout(600);
}

async function shot(page, name) {
  await page.screenshot({
    path: path.join(output, name + ".png"),
    fullPage: true,
  });
  console.log("captured", name);
}

const browser = await chromium.launch({ headless: true });
try {
  const page = await browser.newPage({ viewport: { width: 1440, height: 1000 } });
  await page.goto(baseURL + "/login.html");
  await shot(page, "login");

  await login(page, "alice", process.env.DCMS_SMOKE_PASSWORD || "ChangeMe!Alice1");
  await shot(page, "dashboard");
  for (const [label, name] of [
    ["Profile", "profile"],
    ["Wallet", "wallet"],
    ["Archive", "archive"],
    ["Build Lab", "buildlab"],
    ["Atlas", "atlas"],
    ["Evidence", "evidence"],
    ["AI subsidy", "subsidy"],
    ["Markets", "markets"],
    ["Treasury", "treasury"],
    ["Printing", "printing"],
    ["Services", "services"],
    ["Bounties", "bounties"],
    ["Governance", "governance"],
    ["Assets", "assets"],
    ["Analytics", "analytics"],
    ["Notifications", "notifications"],
    ["Security", "security"],
  ]) {
    await page.getByRole("link", { name: label }).click();
    await page.waitForTimeout(700);
    await shot(page, name);
  }

  await page.getByRole("link", { name: "Build Lab" }).click();
  await page.getByRole("button", { name: "Solo" }).first().click();
  await page.waitForTimeout(800);
  await shot(page, "buildlab-session");

  const administrator = await browser.newPage({
    viewport: { width: 1440, height: 1000 },
  });
  await login(
    administrator,
    "admin",
    process.env.DCMS_ADMIN_PASSWORD || "ChangeMe!Admin1",
  );
  await administrator.getByRole("link", { name: "Admin" }).click();
  await administrator.waitForTimeout(700);
  await shot(administrator, "admin");
} finally {
  await browser.close();
}
