import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

import { expect, test } from "@playwright/test";
import AxeBuilder from "@axe-core/playwright";

const PASSWORD = process.env.DCMS_SMOKE_PASSWORD || "ChangeMe!Alice1";
const ADMIN_PASSWORD = process.env.DCMS_ADMIN_PASSWORD || "ChangeMe!Admin1";
const secretFile = path.resolve(
  path.dirname(fileURLToPath(import.meta.url)),
  "..",
  "..",
  ".local",
  "smoke-secrets.json",
);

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

function storedSecret(username) {
  try {
    const secrets = JSON.parse(fs.readFileSync(secretFile, "utf8"));
    return secrets[username] || "";
  } catch {
    return "";
  }
}

async function login(page, username = "alice", password = PASSWORD) {
  await page.goto("/login.html");
  const form = page.locator("#login-form");
  await form.getByLabel("Username").fill(username);
  await form.getByLabel("Password").fill(password);
  await form.getByRole("button", { name: "Sign in" }).click();
  const mfaRow = page.locator("#mfa-row");
  await Promise.race([
    page.waitForURL(/index\.html/, { timeout: 8000 }).catch(() => null),
    mfaRow.waitFor({ state: "visible", timeout: 8000 }).catch(() => null),
  ]);
  if (await mfaRow.isVisible().catch(() => false)) {
    const secret = storedSecret(username);
    if (!secret) {
      throw new Error(
        `MFA is enabled for ${username} but no secret is stored in ${secretFile}`,
      );
    }
    await page.getByLabel("Authenticator code").fill(totp(secret));
    await page.getByRole("button", { name: "Sign in" }).click();
  }
  await expect(page.getByRole("heading", { name: "Dashboard" })).toBeVisible();
}

async function expectDarkBackground(page, selector, label) {
  const color = await page
    .locator(selector)
    .evaluate((element) => window.getComputedStyle(element).backgroundColor);
  const channels = color.match(/\d+(?:\.\d+)?/g);
  expect(channels, `${label} background color ${color}`).not.toBeNull();
  const [red, green, blue] = channels.slice(0, 3).map(Number);
  const luminance = 0.2126 * red + 0.7152 * green + 0.0722 * blue;
  expect(luminance, `${label} background color ${color}`).toBeLessThan(80);
}

async function expectNoLightSurfaces(page, label) {
  const offenders = await page.evaluate(() => {
    const excluded = new Set([
      "INPUT",
      "SELECT",
      "OPTION",
      "PROGRESS",
      "IMG",
      "SCRIPT",
      "STYLE",
    ]);
    const found = [];
    for (const element of document.querySelectorAll("body *")) {
      if (excluded.has(element.tagName) || element.closest("svg")) {
        continue;
      }
      const style = window.getComputedStyle(element);
      if (
        style.display === "none" ||
        style.visibility === "hidden" ||
        Number(style.opacity) === 0
      ) {
        continue;
      }
      const rect = element.getBoundingClientRect();
      if (rect.width === 0 || rect.height === 0) {
        continue;
      }
      const channels = style.backgroundColor.match(/\d+(?:\.\d+)?/g);
      if (!channels || channels.length < 3) {
        continue;
      }
      if (channels.length > 3 && Number(channels[3]) < 0.5) {
        continue;
      }
      const [red, green, blue] = channels.slice(0, 3).map(Number);
      const luminance = 0.2126 * red + 0.7152 * green + 0.0722 * blue;
      if (luminance > 170) {
        const tag = element.tagName.toLowerCase();
        const className =
          typeof element.className === "string" ? "." + element.className : "";
        found.push(`${tag}${className} ${style.backgroundColor}`);
      }
    }
    return [...new Set(found)].slice(0, 10);
  });
  expect(offenders, `${label} light surfaces in dark mode`).toEqual([]);
}

async function waitForReady(page) {
  await expect(page.locator("#app-view")).not.toBeEmpty();
  await expect(
    page.locator("#app-view p.muted").filter({ hasText: /^Loading/ }),
  ).toHaveCount(0);
}

async function openSection(page, label) {
  await page.getByRole("link", { name: label, exact: true }).click();
  await expect(page.locator("#nav-links a.active")).toHaveText(label);
  await expect(page.locator("#app-view h1")).toBeVisible();
  await waitForReady(page);
}

async function scan(page, label) {
  const results = await new AxeBuilder({ page })
    .withTags(["wcag2a", "wcag2aa", "wcag21a", "wcag21aa"])
    .analyze();
  const summary = results.violations.map((violation) => ({
    id: violation.id,
    impact: violation.impact,
    nodes: violation.nodes.map((node) => node.target),
  }));
  expect(summary, `${label} accessibility violations`).toEqual([]);
}

test("login page meets WCAG A and AA checks", async ({ page }) => {
  await page.goto("/login.html");
  await scan(page, "login");
});

test("member sections meet WCAG A and AA checks", async ({ page }) => {
  await login(page);
  for (const label of [
    "Profile",
    "Bounties",
    "Wallet",
    "Archive",
    "Build Lab",
    "Atlas",
    "Evidence",
    "Services",
    "Assets",
    "Governance",
    "Security",
  ]) {
    await openSection(page, label);
    await scan(page, label);
  }
});

test("dark mode login page meets WCAG A and AA checks", async ({ page }) => {
  await page.emulateMedia({ colorScheme: "dark" });
  await page.goto("/login.html?expired=1");
  const notice = page.locator("#login-notice");
  await expect(notice).toBeVisible();
  await expect(notice).toContainText("Your session expired or you need to sign in. Sign in again to continue.");
  await scan(page, "login dark");
  await expectDarkBackground(page, "body", "login dark");
  await expectDarkBackground(page, ".login-box", "login dark");
  await expectNoLightSurfaces(page, "login dark");
});

async function clickTab(page, label) {
  const tab = page
    .locator(".tab-bar")
    .getByRole("tab", { name: label, exact: true });
  await tab.click();
  await expect(tab).toHaveAttribute("aria-selected", "true");
  await waitForReady(page);
}

test("dark mode meets WCAG A and AA checks", async ({ page }) => {
  test.setTimeout(120000);
  await page.emulateMedia({ colorScheme: "dark" });
  await login(page);
  for (const label of [
    "Profile",
    "Bounties",
    "Wallet",
    "Archive",
    "Build Lab",
    "Atlas",
    "Evidence",
    "AI subsidy",
    "Markets",
    "Treasury",
    "Printing",
    "Services",
    "Governance",
    "Assets",
    "Analytics",
    "Notifications",
    "Security",
  ]) {
    await openSection(page, label);
    await scan(page, label + " dark");
    await expectNoLightSurfaces(page, label + " dark");
  }
  for (const [label, tabs] of [
    ["Archive", ["Binder", "Catalog", "Card market", "Scratch cards", "Achievements"]],
    ["Build Lab", ["My sessions", "Deck builder"]],
    ["Treasury", ["My orders", "Requests"]],
    ["Printing", ["My print orders"]],
  ]) {
    await openSection(page, label);
    for (const tab of tabs) {
      await clickTab(page, tab);
      const name = label + " / " + tab + " dark";
      await scan(page, name);
      await expectNoLightSurfaces(page, name);
    }
  }
});

test("dark mode admin page meets WCAG A and AA checks", async ({ page }) => {
  test.setTimeout(120000);
  await page.emulateMedia({ colorScheme: "dark" });
  await login(page, "admin", ADMIN_PASSWORD);
  await openSection(page, "Admin");
  await expect(page.getByRole("heading", { name: "Administration" })).toBeVisible();
  await expect(page.locator(".tab-bar")).toBeVisible();
  await scan(page, "Admin dark");
  await expectNoLightSurfaces(page, "Admin dark");
  for (const tab of ["Features", "Members", "Settings", "Audit", "Operations"]) {
    await clickTab(page, tab);
    const name = "Admin / " + tab + " dark";
    await scan(page, name);
    await expectNoLightSurfaces(page, name);
  }
  for (const [label, tabs] of [
    ["Build Lab", ["Author"]],
    ["Treasury", ["Budget", "Procurement", "Manage shop"]],
    ["Printing", ["Manage"]],
  ]) {
    await openSection(page, label);
    for (const tab of tabs) {
      await clickTab(page, tab);
      const name = label + " / " + tab + " dark";
      await scan(page, name);
      await expectNoLightSurfaces(page, name);
    }
  }
});
