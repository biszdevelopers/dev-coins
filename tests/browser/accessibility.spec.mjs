import { expect, test } from "@playwright/test";
import AxeBuilder from "@axe-core/playwright";

const PASSWORD = process.env.DCMS_SMOKE_PASSWORD || "ChangeMe!Alice1";

async function login(page) {
  await page.goto("/login.html");
  const form = page.locator("#login-form");
  await form.getByLabel("Username").fill("alice");
  await form.getByLabel("Password").fill(PASSWORD);
  await form.getByRole("button", { name: "Sign in" }).click();
  await expect(page.getByRole("heading", { name: "Dashboard" })).toBeVisible();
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
    await page.getByRole("link", { name: label }).click();
    await page.waitForTimeout(500);
    await scan(page, label);
  }
});

test("dark mode meets WCAG A and AA checks", async ({ page }) => {
  await page.emulateMedia({ colorScheme: "dark" });
  await login(page);
  for (const label of ["Profile", "Bounties", "Assets", "Governance"]) {
    await page.getByRole("link", { name: label }).click();
    await page.waitForTimeout(500);
    await scan(page, label + " dark");
  }
});
