import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

import { expect, test } from "@playwright/test";
import AxeBuilder from "@axe-core/playwright";

const here = path.dirname(fileURLToPath(import.meta.url));
const secretFile = path.resolve(here, "..", "..", ".local", "smoke-secrets.json");
const PASSWORD = process.env.DCMS_SMOKE_PASSWORD || "ChangeMe!Alice1";
const ADMIN_PASSWORD = process.env.DCMS_ADMIN_PASSWORD || "ChangeMe!Admin1";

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
  const digest = crypto.createHmac("sha256", base32Decode(secret)).update(message).digest();
  const offset = digest[digest.length - 1] & 0x0f;
  const value =
    (((digest[offset] & 0x7f) << 24) |
      ((digest[offset + 1] & 0xff) << 16) |
      ((digest[offset + 2] & 0xff) << 8) |
      (digest[offset + 3] & 0xff)) >>>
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
    if (!secret) throw new Error("missing TOTP secret for " + username);
    await page.getByLabel("Authenticator code").fill(totp(secret));
    await page.getByRole("button", { name: "Sign in" }).click();
  }
  await page.waitForURL(/index\.html/, { timeout: 15000 });
  await expect(page.getByRole("heading", { name: "Dashboard" })).toBeVisible();
}

test.describe("approachable experience layer", () => {
  test("theme toggle is remembered without relying on OS preference", async ({ page }) => {
    await page.emulateMedia({ colorScheme: "light" });
    await page.goto("/login.html");
    await expect(page.locator("html")).toHaveAttribute("data-theme", "light");
    await page.locator("[data-theme-toggle]").first().click();
    await expect(page.locator("html")).toHaveAttribute("data-theme", "dark");
    await page.reload();
    await expect(page.locator("html")).toHaveAttribute("data-theme", "dark");
    await expect(page.locator("[data-theme-toggle]").first()).toContainText(/light/i);
  });

  test("sign-in keeps the requested page and opens invitation options on demand", async ({ page }) => {
    await page.goto("/login.html?next=%2Findex.html%23wallet");
    await expect(page.locator("#register-form")).toBeHidden();
    const form = page.locator("#login-form");
    await form.getByLabel("Username").fill("alice");
    await form.getByLabel("Password").fill(PASSWORD);
    await form.getByRole("button", { name: "Sign in" }).click();
    await page.waitForURL(/index\.html#wallet/);
    await expect(page.getByRole("heading", { name: "Wallet" })).toBeVisible();

    await expect(page.locator("#app-help-bar")).toContainText("Need help with Wallet?");
    const guideHref = await page.getByRole("link", { name: "Open the guide" }).getAttribute("href");
    expect(guideHref).toBe("/guide/wallet.html");
  });

  test("simple mode keeps input and all sections reachable", async ({ page }) => {
    await login(page);
    const amount = page.locator('#app-view input[name="amount"]').first();
    await amount.fill("12.50");
    await page.locator("[data-simple-toggle]").first().click();
    await expect(page.locator("html")).toHaveAttribute("data-simple", "on");
    await expect(amount).toHaveValue("12.50");
    await expect(page.locator("#nav-links .nav-group-primary")).toBeVisible();
    await page.locator("#nav-links details.nav-all > summary").click();
    await expect(
      page.locator("#nav-links").getByRole("link", { name: "Profile", exact: true }),
    ).toBeVisible();
    await page.locator("#nav-links").getByRole("link", { name: "Profile", exact: true }).click();
    await expect(page.getByRole("heading", { name: "Profile", exact: true })).toBeVisible();
    await page.locator("[data-simple-toggle]").first().click();
    await expect(page.locator("html")).toHaveAttribute("data-simple", "off");
  });

  test("Find locates app sections and guide pages", async ({ page }) => {
    await login(page);
    await page.locator("#find-toggle").click();
    await expect(page.locator("#find-panel")).toBeVisible();
    await page.locator("#find-input").fill("wallet");
    await expect(page.locator("#find-results").getByRole("link", { name: "Wallet", exact: true })).toBeVisible();
    await page.locator("#find-input").fill("send");
    await page.locator("#find-results .find-guide-link").first().waitFor({ timeout: 5000 });
    await expect(page.locator("#find-results")).toContainText(/send|wallet/i);
    await page.keyboard.press("Escape");
    await expect(page.locator("#find-panel")).toBeHidden();
  });

  test("mobile menu exposes grouped navigation", async ({ page }) => {
    await page.setViewportSize({ width: 320, height: 700 });
    await page.goto("/login.html");
    const loginOverflow = await page.evaluate(
      () => document.documentElement.scrollWidth - window.innerWidth,
    );
    expect(loginOverflow).toBeLessThanOrEqual(2);
    await login(page);
    const overflow = await page.evaluate(
      () => document.documentElement.scrollWidth - window.innerWidth,
    );
    expect(overflow).toBeLessThanOrEqual(2);
    await expect(page.locator("#nav-links")).toBeHidden();
    await page.locator("#menu-toggle").click();
    await expect(page.locator("#nav-links")).toBeVisible();
    await expect(page.locator("#menu-toggle")).toHaveAttribute("aria-expanded", "true");
    await page.locator("#nav-links").getByRole("link", { name: "Wallet", exact: true }).click();
    await expect(page.getByRole("heading", { name: "Wallet", exact: true })).toBeVisible();
    await expect(page.locator("#nav-links")).toBeHidden();
  });

  test("public guide pages are served, self-contained, and accessible without sign-in", async ({
    page,
    request,
  }) => {
    for (const url of [
      "/guide/index.html",
      "/guide/dashboard.html",
      "/guide/wallet.html",
      "/guide/admin/index.html",
    ]) {
      if (url.includes("/admin/")) continue;
      const response = await request.get(url);
      expect(response.ok(), url).toBe(true);
      const html = await response.text();
      expect(html).not.toMatch(/<script(?![^>]*\bsrc=)[^>]*>/i);
      expect(html).not.toMatch(/\sstyle="/i);
      expect(html).toContain("guide.css");
    }
    const guide = await request.get("/guide/search-index.json");
    expect(guide.ok()).toBe(true);
    const payload = await guide.json();
    expect(Array.isArray(payload.entries)).toBe(true);
    expect(payload.entries.length).toBeGreaterThan(5);
    expect(JSON.stringify(payload)).not.toContain("/guide/admin/");
  });

  test("guide pages meet WCAG A and AA checks in both themes", async ({ page }) => {
    async function scan(label) {
      const results = await new AxeBuilder({ page })
        .withTags(["wcag2a", "wcag2aa", "wcag21a", "wcag21aa"])
        .analyze();
      const summary = results.violations.map((violation) => ({
        id: violation.id,
        impact: violation.impact,
        nodes: violation.nodes.map((node) => node.target),
      }));
      expect(summary, label + " accessibility violations").toEqual([]);
    }
    await page.emulateMedia({ colorScheme: "light" });
    await page.goto("/guide/wallet.html");
    await scan("public guide light");
    await page.locator("[data-theme-toggle]").first().click();
    await scan("public guide dark");
    await page.context().clearCookies();
    await login(page, "admin", ADMIN_PASSWORD);
    await page.goto("/guide/admin/index.html");
    await expect(page.getByRole("heading", { name: /Admin guide/ }).first()).toBeVisible();
    await scan("admin guide");
  });

  test("bundled reference docs load with local assets", async ({ page }) => {
    const errors = [];
    page.on("pageerror", (error) => errors.push(String(error)));
    await page.goto("/docs/index.html");
    await expect(page.locator("h1").first()).toContainText("DCMS");
    await expect(page.locator('a[href*="guide"]').first()).toBeVisible();
    await expect(page.locator(".VPSwitchAppearance").first()).toBeVisible();
    expect(errors).toEqual([]);
  });

  test("admin guide requires staff access and returns after sign-in", async ({ page }) => {
    const anonymous = await page.request.get("/guide/admin/index.html", { maxRedirects: 0 });
    expect(anonymous.status()).toBe(302);
    expect(anonymous.headers()["location"]).toContain("/login.html");
    expect(anonymous.headers()["location"]).toContain("next=");

    await page.goto("/guide/admin/index.html");
    await page.waitForURL(/login\.html\?expired=1&next=/);
    const form = page.locator("#login-form");
    await form.getByLabel("Username").fill("admin");
    await form.getByLabel("Password").fill(ADMIN_PASSWORD);
    await form.getByRole("button", { name: "Sign in" }).click();
    await page.waitForURL(/\/guide\/admin\/index\.html$/);
    await expect(page.getByRole("heading", { name: /Admin guide/ }).first()).toBeVisible();
    const adminGuide = await page.request.get("/guide/admin/index.html");
    expect(adminGuide.status()).toBe(200);
    const adminIndex = await page.request.get("/guide/admin/search-index.json");
    expect(adminIndex.status()).toBe(200);
    const filtered = await adminIndex.json();
    expect(JSON.stringify(filtered)).toContain("/guide/admin/");
    const membersPage = await page.request.get("/guide/admin/members.html");
    expect(membersPage.status()).toBe(200);

    await page.context().clearCookies();
    await login(page, "alice", PASSWORD);
    const memberGuide = await page.request.get("/guide/admin/index.html");
    expect(memberGuide.status()).toBe(404);
    const memberIndex = await page.request.get("/guide/admin/search-index.json");
    expect([401, 403, 404]).toContain(memberIndex.status());
    const memberVideo = await page.request.get("/guide/admin/media/admin-tour.mp4");
    expect([401, 403, 404]).toContain(memberVideo.status());
  });
  test("admin temporary-password reset forces the member to choose a new password", async ({ page }) => {
    const api = page.request;
    const login = await api.post("/api/v1/auth/login", {
      data: { username: "admin", password: ADMIN_PASSWORD },
    });
    expect(login.ok()).toBe(true);
    const adminSession = await login.json();
    let csrf = adminSession.csrf_token;
    expect(csrf).toBeTruthy();
    const headers = { "X-CSRF-Token": csrf, "X-CSRFToken": csrf };
    const members = await (await api.get("/api/v1/members?limit=100")).json();
    const bob = (members.items || []).find((item) => item.username === "bob");
    expect(bob, "seeded bob account").toBeTruthy();

    if (adminSession.member.mfa_enabled !== true) {
      const enrolled = await api.post("/api/v1/auth/mfa/enroll", {
        headers,
        data: { current_password: ADMIN_PASSWORD },
      });
      expect(enrolled.ok()).toBe(true);
      const enrollment = await enrolled.json();
      const confirmed = await api.post("/api/v1/auth/mfa/confirm", {
        headers,
        data: { code: totp(enrollment.secret) },
      });
      expect(confirmed.ok()).toBe(true);
    }
    const reset = await api.post(`/api/v1/members/${bob.id}/password-reset`, {
      headers,
      data: { reset_mfa: true },
    });
    expect(reset.status()).toBe(201);
    const issued = await reset.json();
    expect(issued.must_change_password).toBe(true);
    const temporaryPassword = issued.temporary_password;
    expect(temporaryPassword.length).toBeGreaterThanOrEqual(16);

    await page.context().clearCookies();
    await page.goto("/login.html");
    const form = page.locator("#login-form");
    await form.getByLabel("Username").fill("bob");
    await form.getByLabel("Password").fill(temporaryPassword);
    await form.getByRole("button", { name: "Sign in" }).click();
    await page.waitForURL(/index\.html/);
    await expect(page.getByRole("heading", { name: "Choose a new password" })).toBeVisible();
    const forced = page.locator("#app-view form");
    await forced.getByLabel("Temporary password").fill(temporaryPassword);
    await forced.getByLabel("New password", { exact: true }).fill("NewPass!Bob2026");
    await forced.getByLabel("Confirm new password").fill("NewPass!Bob2026");
    await forced.getByRole("button", { name: "Save new password" }).click();
    await expect(page.getByRole("heading", { name: "Dashboard" })).toBeVisible({ timeout: 15000 });
    await expect(page.getByRole("link", { name: "Admin", exact: true })).toHaveCount(0);
    expect(await page.locator("#app-view").innerText()).not.toContain(temporaryPassword);
  });

});
