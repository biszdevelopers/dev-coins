import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

import { expect, test } from "@playwright/test";

const here = path.dirname(fileURLToPath(import.meta.url));
const secretFile = path.resolve(here, "..", "..", ".local", "smoke-secrets.json");
const PACKAGE_VERSION = JSON.parse(
  fs.readFileSync(path.resolve(here, "..", "..", "package.json"), "utf8"),
).version;

const PASSWORD = process.env.DCMS_SMOKE_PASSWORD || "ChangeMe!Alice1";
const EVALUATOR_PASSWORD =
  process.env.DCMS_EVALUATOR_PASSWORD || "ChangeMe!Eval1";

function base32Decode(text) {
  const alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
  let buffer = 0;
  let bits = 0;
  const output = [];
  for (const character of text.trim().replace(/=+$/, "").toUpperCase()) {
    const index = alphabet.indexOf(character);
    if (index < 0) {
      throw new Error("invalid base32 secret");
    }
    buffer = (buffer << 5) | index;
    bits += 5;
    if (bits >= 8) {
      output.push((buffer >> (bits - 8)) & 0xff);
      bits -= 8;
    }
  }
  return Buffer.from(output);
}

function totp(secret, offsetSteps = 0) {
  const counter = Math.floor(Date.now() / 30000) + offsetSteps;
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

async function login(page, username, password, organization = "") {
  await page.goto("/login.html");
  const form = page.locator("#login-form");
  await form.getByLabel("Username").fill(username);
  await form.getByLabel("Password").fill(password);
  if (organization) {
    await page.locator("#organization-details > summary").click();
    await page.locator("#organization-details").getByLabel("Organization or classroom slug").fill(organization);
  }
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
    await page.getByLabel("Authenticator code").fill(totp(secret, 1));
    await page.getByRole("button", { name: "Sign in" }).click();
  }

  const alert = page.locator("#login-alert");
  if (await alert.isVisible().catch(() => false)) {
    throw new Error(`login failed: ${await alert.textContent()}`);
  }
  await page.waitForURL(/index\.html/, { timeout: 15000 });
}

async function expectNoHorizontalOverflow(page, label) {
  const overflow = await page.evaluate(
    () => document.documentElement.scrollWidth - window.innerWidth,
  );
  expect(overflow, `${label} horizontal overflow`).toBeLessThanOrEqual(2);
}

async function visitSection(page, label) {
  const menu = page.locator("#menu-toggle");
  if (await menu.isVisible().catch(() => false)) {
    const expanded = await menu.getAttribute("aria-expanded");
    if (expanded !== "true") {
      await menu.click();
    }
  }
  await page.locator("#nav-links").getByRole("link", { name: label, exact: true }).click();
  await page.waitForTimeout(300);
  await expect(page.locator("#app-view")).not.toBeEmpty();
}

async function visitTab(page, label) {
  await page
    .locator(".tab-bar")
    .getByRole("tab", { name: label, exact: true })
    .click();
  await page.waitForTimeout(300);
  await expect(page.locator("#app-view")).not.toBeEmpty();
}

test.describe("DCMS member browser flow", () => {
  test("member signs in and traverses every member section", async ({ page }) => {
    const pageErrors = [];
    page.on("pageerror", (error) => pageErrors.push(String(error)));
    await login(page, "alice", PASSWORD);

    await expect(page.getByRole("heading", { name: "Dashboard" })).toBeVisible();
    await expect(page.locator("#org-name")).toContainText("Developers");
    await expect(page.locator("#member-name")).toContainText("alice");
    await expect(page.getByRole("heading", { name: "Send DC" })).toBeVisible();

    const sections = [
      ["Profile", /profile|mastery|biography/i],
      ["Bounties", /bount/i],
      ["Wallet", /wallet|xp/i],
      ["Archive", /archive|pull/i],
      ["Build Lab", /build lab|scenario|session/i],
      ["Atlas", /atlas|campaign|chapter/i],
      ["Evidence", /evidence|upload|quarantin/i],
      ["AI subsidy", /ai subsidy|claim|model/i],
      ["Markets", /market/i],
      ["Treasury", /treasury|shop|procurement/i],
      ["Printing", /print|edition|production/i],
      ["Services", /service|escrow|deliver/i],
      ["Governance", /proposal/i],
      ["Assets", /asset|inventory/i],
      ["Analytics", /index|analytic/i],
      ["Notifications", /notification/i],
      ["Security", /security/i],
    ];
    for (const [label, text] of sections) {
      await page.getByRole("link", { name: label }).click();
      await expect(page.locator("#app-view")).toContainText(text, {
        timeout: 10000,
      });
    }

    await expect(page.getByRole("link", { name: "Admin" })).toHaveCount(0);
    expect(pageErrors).toEqual([]);
  });

  test("member screens remain usable at a narrow viewport", async ({ page }) => {
    test.setTimeout(60000);
    await page.setViewportSize({ width: 375, height: 740 });

    for (const scheme of ["light", "dark"]) {
      await page.emulateMedia({ colorScheme: scheme });
      await page.goto("/login.html?expired=1");
      await expect(page.locator("#login-notice")).toBeVisible();
      await expect(page.locator("#login-form")).toBeVisible();
      await expect(page.locator("#register-form")).toBeHidden();
      await expect(page.locator("#recover-form")).toBeHidden();
      await expect(
        page.locator("#login-form").getByRole("button", { name: "Sign in" }),
      ).toBeVisible();
      await page.locator("#invite-details > summary").click();
      await expect(
        page
          .locator("#register-form")
          .getByRole("button", { name: "Create account" }),
      ).toBeVisible();
      await page.locator("#recover-details > summary").click();
      await expect(
        page
          .locator("#recover-form")
          .getByRole("button", { name: "Reset password" }),
      ).toBeVisible();
      await expectNoHorizontalOverflow(page, `login ${scheme}`);
    }

    await page.emulateMedia({ colorScheme: "light" });
    await login(page, "alice", PASSWORD);
    await expect(page.getByRole("heading", { name: "Dashboard" })).toBeVisible();
    const overflow = await page.evaluate(
      () => document.documentElement.scrollWidth - window.innerWidth,
    );
    expect(overflow).toBeLessThanOrEqual(2);

    for (const label of [
      "Dashboard",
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
      await visitSection(page, label);
      await expectNoHorizontalOverflow(page, label);
    }

    for (const [label, tabs] of [
      ["Archive", ["Binder", "Catalog", "Card market", "Scratch cards", "Achievements"]],
      ["Build Lab", ["My sessions", "Deck builder"]],
      ["Treasury", ["My orders", "Requests"]],
      ["Printing", ["My print orders"]],
    ]) {
      await visitSection(page, label);
      for (const tab of tabs) {
        await visitTab(page, tab);
        await expectNoHorizontalOverflow(page, label + " / " + tab);
      }
    }

    await visitSection(page, "Markets");
    await expect(page.locator("#app-view")).toContainText(/market/i);
    await visitSection(page, "Archive");
    await expect(page.locator("#app-view")).toContainText(/archive|pull/i);
    const archiveOverflow = await page.evaluate(
      () => document.documentElement.scrollWidth - window.innerWidth,
    );
    expect(archiveOverflow).toBeLessThanOrEqual(2);
  });

  test("unauthenticated member area redirects to expired login notice", async ({
    page,
  }) => {
    const pageErrors = [];
    page.on("pageerror", (error) => pageErrors.push(String(error)));
    await page.goto("/index.html");
    await page.waitForURL(/\/login\.html\?expired=1/);
    const notice = page.locator("#login-notice");
    await expect(notice).toBeVisible();
    await expect(notice).toContainText("Your session expired or you need to sign in. Sign in again to continue.");
    await expect(page.locator("#login-form")).toBeVisible();
    expect(pageErrors).toEqual([]);
  });

  test("CSP allows analytics without hashes and responses forbid edge script injection", async ({
    request,
  }) => {
    for (const path of ["/login.html", "/index.html"]) {
      const response = await request.get(path);
      expect(response.ok()).toBe(true);
      const html = await response.text();
      const meta = html.match(
        /http-equiv="Content-Security-Policy"\s+content="([^"]+)"/i,
      );
      expect(meta, `${path} CSP meta tag`).not.toBeNull();
      const policy = meta[1];
      expect(policy).toContain("https://static.cloudflareinsights.com");
      expect(policy).not.toContain("'unsafe-inline'");
      expect(policy).not.toContain("'sha256-");
      const header = response.headers()["content-security-policy"] || "";
      expect(header).toContain("https://static.cloudflareinsights.com");
      expect(header).not.toContain("'unsafe-inline'");
      expect(header).not.toContain("'sha256-");
      const cacheControl = response.headers()["cache-control"] || "";
      expect(cacheControl).toContain("no-cache");
      expect(cacheControl).toContain("no-transform");
      expect(html).toContain(`/css/app.css?v=${PACKAGE_VERSION}`);
      expect(html).toContain(
        path === "/login.html"
          ? `/assets/login.js?v=${PACKAGE_VERSION}`
          : `/assets/app.js?v=${PACKAGE_VERSION}`,
      );
    }
  });

  test("frontend stylesheet loads dark mode without stale caching", async ({
    request,
  }) => {
    const response = await request.get("/css/app.css");
    expect(response.ok()).toBe(true);
    expect(response.headers()["cache-control"] || "").toContain("no-cache");
    expect(response.headers()["cache-control"] || "").toContain("no-transform");
    const css = await response.text();
    expect(css).toContain('html[data-theme="dark"]');
    expect(css).toContain("color-scheme: dark");
  });

  test("logout clears the browser session", async ({ page }) => {
    await login(page, "alice", PASSWORD);
    await page.getByRole("button", { name: "Log out" }).click();
    await page.waitForURL(/login\.html/);
    await page.goto("/index.html");
    await page.waitForURL(/login\.html/);
  });

  test("login page offers invitation and recovery forms", async ({ page }) => {
    await page.goto("/login.html");
    await expect(
      page.getByRole("group", { name: "Redeem an invitation" }),
    ).toBeHidden();
    await page.locator("#invite-details > summary").click();
    await expect(
      page.getByRole("group", { name: "Redeem an invitation" }),
    ).toBeVisible();
    await page.getByLabel("Invitation code").fill("not-a-code");
    await page.getByRole("button", { name: "Create account" }).click();
    await expect(page.locator("#register-alert")).toContainText("64-character");

    await page.locator("#recover-details > summary").click();
    await expect(
      page.getByRole("group", { name: "Recover an account" }),
    ).toBeVisible();
    await page.getByLabel("Recovery code").fill("not-a-code");
    await page.getByRole("button", { name: "Reset password" }).click();
    await expect(page.locator("#recover-alert")).toContainText("64-character");
  });
});

test.describe("DCMS reviewer browser flow", () => {
  test("evaluator can open the review workspace", async ({ page }) => {
    await login(page, "evaluator1", EVALUATOR_PASSWORD);
    await expect(page.getByRole("link", { name: "Admin" })).toBeVisible();
    await page.getByRole("link", { name: "Admin" }).click();
    await expect(page.locator("#app-view")).toContainText(/complaint|member/i);
  });
});
