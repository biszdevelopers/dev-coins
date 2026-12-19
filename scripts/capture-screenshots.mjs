import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { chromium } from "@playwright/test";

function baseUrlArgument(argv) {
  for (let index = 0; index < argv.length; index += 1) {
    const value = argv[index];
    if (value === "--base-url" && argv[index + 1]) {
      return argv[index + 1];
    }
    if (value.startsWith("--base-url=")) {
      return value.slice("--base-url=".length);
    }
  }
  return process.env.DCMS_BASE_URL || "http://127.0.0.1:8080";
}

const baseURL = baseUrlArgument(process.argv.slice(2)).replace(/\/+$/, "");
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
  await page.waitForTimeout(500);
}

async function settle(page) {
  await page
    .waitForFunction(
      () => {
        if (!document.getElementById("app-view")) {
          return true;
        }
        const loading = Array.from(
          document.querySelectorAll("#app-view p.muted, #app-view button"),
        ).some((element) =>
          /^(Loading|Getting a quote|Pulling)/i.test(
            (element.textContent || "").trim(),
          ),
        );
        return !loading;
      },
      { timeout: 12000 },
    )
    .catch(() => null);
  await page.waitForTimeout(350);
}

async function shot(page, name) {
  await page.screenshot({
    path: path.join(output, name + ".png"),
    fullPage: true,
  });
  console.log("captured", name);
}

async function openPage(page, label) {
  await page.getByRole("link", { name: label, exact: true }).click();
  await settle(page);
}

async function clickTab(page, label) {
  await page
    .locator(".tab-bar")
    .getByRole("tab", { name: label, exact: true })
    .click();
  await settle(page);
}

async function captureLoginPages(browser) {
  const page = await browser.newPage({
    viewport: { width: 1440, height: 1000 },
    colorScheme: "light",
  });
  try {
    await page.goto(baseURL + "/login.html?expired=1");
    await settle(page);
    await shot(page, "login-expired");
    await page.goto(baseURL + "/login.html");
    await settle(page);
    await shot(page, "login");

    await page.emulateMedia({ colorScheme: "dark" });
    await page.goto(baseURL + "/login.html?expired=1");
    await settle(page);
    await shot(page, "dark-login-expired");
    await page.goto(baseURL + "/login.html");
    await settle(page);
    await shot(page, "dark-login");
  } finally {
    await page.close();
  }
}

async function captureMemberPages(page, scheme) {
  const prefix = scheme === "dark" ? "dark-" : "";
  await settle(page);
  await shot(page, prefix + "dashboard");

  await openPage(page, "Profile");
  await shot(page, prefix + "profile");

  await openPage(page, "Wallet");
  await shot(page, prefix + "wallet");

  await openPage(page, "Archive");
  await shot(page, prefix + "archive");
  for (const [tab, name] of [
    ["Binder", "archive-binder"],
    ["Catalog", "archive-catalog"],
    ["Card market", "archive-market"],
    ["Scratch cards", "archive-scratch"],
    ["Achievements", "archive-achievements"],
  ]) {
    await clickTab(page, tab);
    await shot(page, prefix + name);
  }

  await openPage(page, "Build Lab");
  await shot(page, prefix + "buildlab");
  for (const [tab, name] of [
    ["My sessions", "buildlab-sessions"],
    ["Deck builder", "buildlab-deck"],
  ]) {
    await clickTab(page, tab);
    await shot(page, prefix + name);
  }

  await openPage(page, "Atlas");
  await shot(page, prefix + "atlas");

  await openPage(page, "Evidence");
  await shot(page, prefix + "evidence");

  await openPage(page, "AI subsidy");
  await shot(page, prefix + "subsidy");

  await openPage(page, "Markets");
  await shot(page, prefix + "markets");

  await openPage(page, "Treasury");
  await shot(page, prefix + "treasury");
  for (const [tab, name] of [
    ["My orders", "treasury-orders"],
    ["Requests", "treasury-requests"],
  ]) {
    await clickTab(page, tab);
    await shot(page, prefix + name);
  }

  await openPage(page, "Printing");
  await shot(page, prefix + "printing");
  await clickTab(page, "My print orders");
  await shot(page, prefix + "printing-orders");

  await openPage(page, "Services");
  await shot(page, prefix + "services");

  await openPage(page, "Bounties");
  await shot(page, prefix + "bounties");

  await openPage(page, "Governance");
  await shot(page, prefix + "governance");

  await openPage(page, "Assets");
  await shot(page, prefix + "assets");

  await openPage(page, "Analytics");
  await shot(page, prefix + "analytics");

  await openPage(page, "Notifications");
  await shot(page, prefix + "notifications");

  await openPage(page, "Security");
  await shot(page, prefix + "security");

  await openPage(page, "Build Lab");
  await page.getByRole("button", { name: "Solo" }).first().click();
  await settle(page);
  await shot(page, prefix + "buildlab-session");
}

async function captureMember(browser) {
  const page = await browser.newPage({
    viewport: { width: 1440, height: 1000 },
    colorScheme: "light",
  });
  try {
    await login(
      page,
      "alice",
      process.env.DCMS_SMOKE_PASSWORD || "ChangeMe!Alice1",
    );
    await captureMemberPages(page, "light");

    await page.emulateMedia({ colorScheme: "dark" });
    await page.goto(baseURL + "/index.html");
    await captureMemberPages(page, "dark");
  } finally {
    await page.close();
  }
}

async function captureAdminPages(page, scheme) {
  const prefix = scheme === "dark" ? "dark-" : "";
  await settle(page);

  await openPage(page, "Build Lab");
  await clickTab(page, "Author");
  await shot(page, prefix + "buildlab-author");

  await openPage(page, "Treasury");
  for (const [tab, name] of [
    ["Budget", "treasury-budget"],
    ["Procurement", "treasury-procurement"],
    ["Manage shop", "treasury-manage"],
  ]) {
    await clickTab(page, tab);
    await shot(page, prefix + name);
  }

  await openPage(page, "Printing");
  await clickTab(page, "Manage");
  await shot(page, prefix + "printing-manage");

  await openPage(page, "Admin");
  await page
    .getByRole("heading", { name: "Deployment" })
    .waitFor({ state: "visible", timeout: 10000 })
    .catch(() => null);
  await settle(page);
  await shot(page, prefix + "admin");
  for (const [tab, name] of [
    ["Features", "admin-features"],
    ["Members", "admin-members"],
    ["Settings", "admin-settings"],
    ["Audit", "admin-audit"],
  ]) {
    await clickTab(page, tab);
    await shot(page, prefix + name);
  }
}

async function captureAdmin(browser) {
  const page = await browser.newPage({
    viewport: { width: 1440, height: 1000 },
    colorScheme: "light",
  });
  try {
    await login(
      page,
      "admin",
      process.env.DCMS_ADMIN_PASSWORD || "ChangeMe!Admin1",
    );
    await captureAdminPages(page, "light");

    await page.emulateMedia({ colorScheme: "dark" });
    await page.goto(baseURL + "/index.html");
    await captureAdminPages(page, "dark");
  } finally {
    await page.close();
  }
}

const browser = await chromium.launch({ headless: true });
try {
  await captureLoginPages(browser);
  await captureMember(browser);
  await captureAdmin(browser);
} finally {
  await browser.close();
}
