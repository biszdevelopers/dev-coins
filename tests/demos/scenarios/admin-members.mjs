import crypto from "node:crypto";
import { PASSWORDS, apiLogin, rememberSecret, storedSecret, totp } from "../harness.mjs";

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

function totpAtStep(secret, stepOffset) {
  const alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
  let buffer = 0;
  let bits = 0;
  const output = [];
  for (const character of secret.trim().replace(/=+$/, "").toUpperCase()) {
    const index = alphabet.indexOf(character);
    if (index < 0) throw new Error("invalid base32 secret");
    buffer = (buffer << 5) | index;
    bits += 5;
    if (bits >= 8) {
      output.push((buffer >> (bits - 8)) & 0xff);
      bits -= 8;
    }
  }
  const counter = Math.floor(Date.now() / 30000) + stepOffset;
  const message = Buffer.alloc(8);
  message.writeBigUInt64BE(BigInt(counter));
  const digest = crypto.createHmac("sha256", Buffer.from(output)).update(message).digest();
  const offset = digest[digest.length - 1] & 0x0f;
  const value =
    (((digest[offset] & 0x7f) << 24) |
      (digest[offset + 1] << 16) |
      (digest[offset + 2] << 8) |
      digest[offset + 3]) >>>
    0;
  return String(value % 1000000).padStart(6, "0");
}

// Enrolls MFA with the previous TOTP step so the harness login (next step) still passes
// the server's replay check immediately afterwards. The current session becomes MFA-verified.
async function mfaClient(baseURL, username) {
  const password = PASSWORDS[username];
  const client = await apiLogin(baseURL, username, password);
  if (!client.member || client.member.mfa_enabled !== true) {
    const enrolled = await client.post("/auth/mfa/enroll", { current_password: password });
    const secret = enrolled.payload.secret;
    rememberSecret(username, secret);
    const remaining = 30000 - (Date.now() % 30000);
    if (remaining < 2500) await sleep(remaining + 250);
    await client.post("/auth/mfa/confirm", { code: totpAtStep(secret, -1) });
  }
  return client;
}

async function adminMfaClient(baseURL) {
  return mfaClient(baseURL, "admin");
}

async function openAdminFresh(ctx) {
  await ctx.loginQuietly("admin");
  await ctx.goto("/index.html#admin");
  await ctx.page.getByRole("heading", { name: "Administration", exact: true }).waitFor();
  await ctx.overlayReady();
  await ctx.settle();
  // Let realtime hints from login/setup finish before the demo starts interacting.
  await ctx.wait(1300);
  await ctx.page.getByRole("heading", { name: "Administration", exact: true }).waitFor();
  await ctx.settle();
}

async function loginAdminQuiet(ctx) {
  await adminMfaClient(ctx.baseURL);
  await openAdminFresh(ctx);
}

async function loginAdminViaUi(ctx) {
  await adminMfaClient(ctx.baseURL);
  await ctx.login("admin", PASSWORDS.admin);
}

// Marks a control dirty so the realtime refresh hint does not re-render the Admin tab mid-flow.
async function blockRefresh(ctx) {
  await ctx.page.evaluate(() => {
    const view = document.getElementById("app-view");
    if (!view) return;
    const target = view.querySelector("input, textarea, select");
    if (target) target.dispatchEvent(new Event("input", { bubbles: true }));
  });
}

function panelByHeading(ctx, heading) {
  return ctx.page
    .locator("#app-view .panel")
    .filter({ has: ctx.page.getByRole("heading", { name: heading, exact: true }) })
    .first();
}

function memberRow(ctx, username) {
  return ctx.page
    .locator("#app-view tbody tr")
    .filter({ has: ctx.page.getByRole("cell", { name: username, exact: true }) })
    .first();
}

async function scrollStart(locator) {
  await locator.evaluate((el) => el.scrollIntoView({ block: "start" }));
}

async function scrollCenter(locator) {
  await locator.evaluate((el) => el.scrollIntoView({ block: "center" }));
}

async function postWithIdempotency(baseURL, username, path, body) {
  const client = await apiLogin(baseURL, username);
  const response = await fetch(baseURL + "/api/v1" + path, {
    method: "POST",
    headers: {
      "Content-Type": "application/json",
      Accept: "application/json",
      Cookie: client.cookie,
      "X-CSRF-Token": client.csrf,
      "Idempotency-Key": crypto.randomUUID(),
    },
    body: JSON.stringify(body),
  });
  const text = await response.text();
  if (!response.ok) {
    throw new Error(`POST ${path} failed for ${username}: ${response.status} ${text}`);
  }
  return text ? JSON.parse(text) : null;
}

async function openAdminAfterLogin(ctx) {
  await openSectionAdmin(ctx);
  await ctx.page.getByRole("heading", { name: "Deployment", exact: true }).waitFor();
  await ctx.settle();
}

async function openSectionAdmin(ctx) {
  await ctx.openSection("Admin");
  await ctx.page.getByRole("heading", { name: "Administration", exact: true }).waitFor();
  await ctx.settle();
}

async function waitMembersLoaded(ctx) {
  await ctx.page.getByText(/\d+ member\(s\) matched\./).waitFor();
  await ctx.settle();
}

export const adminMembersScenarios = [
  {
    slug: "admin-tour",
    group: "admin",
    title: "Tour of the Admin page and staff tabs",
    async run(ctx) {
      await adminMfaClient(ctx.baseURL);
      await ctx.goto("/login.html");
      await ctx.title("Tour of the Admin page", "Sign in with MFA and walk through the staff tabs.", [
        "The demo signs in as the seeded administrator.",
        "Every tab loads live data from the demo server.",
      ]);
      await ctx.step("1", "Enter the administrator username and password.");
      const form = ctx.page.locator("#login-form");
      await form.getByLabel("Username").fill("admin");
      await form.getByLabel("Password").fill(PASSWORDS.admin);
      await ctx.focus("#login-submit");
      await ctx.wait(900);
      await ctx.clearFocus();
      await ctx.step("2", "Select Sign in, then enter the current authenticator code.");
      await form.getByRole("button", { name: "Sign in" }).click();
      const mfaRow = ctx.page.locator("#mfa-row");
      await mfaRow.waitFor({ state: "visible", timeout: 8000 });
      await ctx.page.getByLabel("Authenticator code").fill(totp(storedSecret("admin")));
      await ctx.wait(700);
      await ctx.page.getByRole("button", { name: "Sign in" }).click();
      await ctx.page.waitForURL(/index\.html/, { timeout: 15000 });
      await ctx.overlayReady();
      await ctx.settle();
      await ctx.step("3", "Open Admin from the Staff group.");
      await openAdminAfterLogin(ctx);
      await ctx.step("4", "Overview shows deployment statistics and recent activity.");
      await ctx.wait(1800);
      await ctx.settle();
      await ctx.page.getByRole("heading", { name: "Deployment", exact: true }).waitFor();
      await ctx.capture("admin-overview");
      await ctx.step("5", "Features lists every flag grouped by category.");
      await ctx.openTab("Features");
      await ctx.page.getByRole("heading", { name: "Economy", exact: true }).waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.wait(1100);
      await ctx.capture("admin-features");
      await ctx.step("6", "Members lists accounts with status, MFA, roles, and actions.");
      await ctx.openTab("Members");
      await blockRefresh(ctx);
      await waitMembersLoaded(ctx);
      await blockRefresh(ctx);
      await ctx.wait(1100);
      await ctx.capture("admin-members-overview");
      await ctx.step("7", "Settings holds organization thresholds, budget, and rates.");
      await ctx.openTab("Settings");
      await ctx.page.getByRole("heading", { name: "Organization settings", exact: true }).waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.wait(1100);
      await ctx.capture("admin-settings");
      await ctx.step("8", "Audit lists append-only events with actor and reference.");
      await ctx.openTab("Audit");
      await ctx.page.getByRole("heading", { name: "Audit trail", exact: true }).waitFor();
      await ctx.settle();
      await ctx.wait(1200);
      await ctx.step("9", "Operations gathers account tools, invitations, reviews, disclosures, and abuse review.");
      await ctx.openTab("Operations");
      await ctx.page.getByRole("heading", { name: "Member invitations", exact: true }).waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      const addHeading = ctx.page.getByRole("heading", { name: "Add a member", exact: true });
      await addHeading.locator("..").evaluate((el) => el.scrollIntoView({ block: "start" }));
      await addHeading.evaluate((el) => window.DCMSDemo.focus(el.parentElement));
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.capture("admin-members-add", { fullPage: false });
      await ctx.end("Admin tour complete", [
        "Overview, Features, Members, Settings, Audit, and Operations each loaded live data.",
        "The administrator signed in with a verified MFA session.",
      ]);
    },
  },
  {
    slug: "admin-invite-member",
    group: "admin",
    title: "Create and revoke a member invitation",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.openTab("Operations");
      await blockRefresh(ctx);
      const panel = panelByHeading(ctx, "Member invitations");
      await panel.waitFor();
      await ctx.settle();
      await ctx.title("Create a member invitation", "Issue a one-time invitation code, then revoke it.", [
        "Invitation roles default to MEMBER when none are selected.",
        "The code is shown once and works for a single sign-up.",
      ]);
      await ctx.step("1", "Choose roles and how long the invitation stays valid.");
      await panel.getByLabel("Roles").selectOption(["MEMBER", "AUDITOR"]);
      await panel.getByLabel("Valid for hours").fill("72");
      await panel.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1200);
      await ctx.clearFocus();
      await ctx.step("2", "Select Create invitation.");
      await panel.getByRole("button", { name: "Create invitation" }).click();
      await panel.getByText("Invitation created.").waitFor();
      const issued = panel.locator('input[name="invitation_token"]');
      await issued.waitFor({ state: "visible" });
      await ctx.settle();
      await blockRefresh(ctx);
      await scrollStart(panel);
      await issued.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.capture("admin-members-invite", { fullPage: false });
      await ctx.step("3", "Give this code to the new member. It is shown once.");
      await issued.click();
      await ctx.wait(1100);
      await ctx.step("4", "Select Revoke in the invitations table when the code is no longer needed.");
      await panel.getByRole("button", { name: "Revoke" }).first().click();
      await panel.getByText("Invitation revoked.").waitFor();
      await panel.locator("tbody tr").filter({ hasText: "Revoked" }).first().waitFor();
      await ctx.wait(1200);
      await ctx.end("Invitation created and revoked", [
        "The invitation was issued with MEMBER and AUDITOR roles for 72 hours.",
        "Revoking it cancelled the code before anyone could redeem it.",
      ]);
    },
  },
  {
    slug: "admin-recovery-code",
    group: "admin",
    title: "Issue a recovery code for a locked-out member",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.openTab("Operations");
      await blockRefresh(ctx);
      const panel = panelByHeading(ctx, "Issue a recovery code");
      await panel.waitFor();
      await ctx.page.locator("#app-view tbody tr").filter({ hasText: "bob" }).first().waitFor();
      await ctx.settle();
      await ctx.title("Issue a recovery code", "Let a locked-out member choose a new password.", [
        "A recovery code ends existing sessions and can clear the old authenticator.",
        "This is different from Reset password on the Members tab.",
      ]);
      await ctx.step("1", "Enter the member's username and keep Clear MFA ticked.");
      await panel.getByLabel("Username").fill("bob");
      await panel.getByLabel("Valid for minutes").fill("30");
      await panel.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1200);
      await ctx.clearFocus();
      await ctx.step("2", "Select Issue recovery code.");
      await panel.getByRole("button", { name: "Issue recovery code" }).click();
      await panel.getByText("Recovery code issued.").waitFor();
      const issued = panel.locator('input[name="recovery_token"]');
      await issued.waitFor({ state: "visible" });
      await ctx.settle();
      await blockRefresh(ctx);
      await scrollStart(panel);
      await issued.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.capture("admin-members-recovery", { fullPage: false });
      await ctx.step("3", "Give this code to the member. It is shown once.");
      await issued.click();
      await ctx.wait(1100);
      await ctx.end("Recovery code issued", [
        "Bob can use the code under Forgot your password? to choose a new password.",
        "Existing sessions ended and the recovery code is valid for 30 minutes.",
      ]);
    },
  },
  {
    slug: "admin-reset-password",
    group: "admin",
    title: "Reset a member password and copy the temporary password",
    async run(ctx) {
      await loginAdminViaUi(ctx);
      await ctx.wait(800);
      await ctx.goto("/index.html#admin");
      await ctx.page.getByRole("heading", { name: "Administration", exact: true }).waitFor();
      await ctx.settle();
      await ctx.wait(1200);
      await ctx.page.getByRole("heading", { name: "Administration", exact: true }).waitFor();
      await ctx.settle();
      await ctx.openTab("Members");
      await blockRefresh(ctx);
      await waitMembersLoaded(ctx);
      await blockRefresh(ctx);
      await ctx.title("Reset a member password", "Set a one-time temporary password and clear MFA.", [
        "The temporary password is shown once.",
        "Existing sessions end and MFA is cleared for the member.",
      ]);
      await ctx.step("1", "Find Bob in the Members tab and select Reset password.");
      const row = memberRow(ctx, "bob");
      await row.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1200);
      await ctx.clearFocus();
      await row.getByRole("button", { name: "Reset password" }).click();
      const dialog = ctx.page.getByRole("dialog");
      await dialog.waitFor();
      await ctx.wait(1200);
      await ctx.step("2", "Review the confirmation dialog and choose Reset password and MFA.");
      await dialog.getByRole("button", { name: "Reset password and MFA" }).click();
      const panel = panelByHeading(ctx, "Temporary password for bob");
      await panel.waitFor();
      await ctx.page.waitForFunction(() => {
        const field = document.querySelector('input[name="temporary_password"]');
        return !!(field && field.value && field.value.length >= 8);
      });
      await ctx.settle();
      await blockRefresh(ctx);
      await panel.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.page.evaluate(() => window.scrollTo(0, 0));
      await ctx.capture("admin-members-reset");
      await ctx.step("3", "Select Copy temporary password and send it privately.");
      await panel.getByRole("button", { name: "Copy temporary password" }).click();
      await panel.getByText(/Copied to clipboard|Password selected/).waitFor();
      await ctx.wait(1100);
      await ctx.step("4", "Select Close when you are done.");
      await panel.getByRole("button", { name: "Close" }).click();
      await ctx.page.getByRole("heading", { name: "Temporary password for bob" }).waitFor({ state: "detached" });
      await ctx.page.getByRole("heading", { name: "Members", exact: true }).waitFor();
      await ctx.wait(900);
      await ctx.end("Temporary password issued", [
        "Bob's old sessions ended and MFA was cleared.",
        "The temporary password was copied; Bob must choose a new password at next sign-in.",
      ]);
    },
  },
  {
    slug: "admin-suspend-member",
    group: "admin",
    title: "Suspend and reactivate a member account",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.openTab("Members");
      await blockRefresh(ctx);
      await waitMembersLoaded(ctx);
      await blockRefresh(ctx);
      await ctx.title("Suspend and reactivate a member", "Pause access for a member, then restore it.", [
        "Suspend pauses access; Reactivate restores it.",
        "Both actions are written to the audit trail.",
      ]);
      await ctx.step("1", "Find Bob in the Members tab and select Suspend.");
      let row = memberRow(ctx, "bob");
      await row.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1100);
      await ctx.clearFocus();
      await row.getByRole("button", { name: "Suspend" }).click();
      await ctx.page.getByText("Member updated.", { exact: true }).waitFor();
      row = memberRow(ctx, "bob");
      await row.getByText("Suspended", { exact: true }).waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.step("2", "The notice confirms the change and Bob's status is Suspended.");
      await ctx.wait(900);
      await ctx.capture("admin-members-suspend");
      await ctx.step("3", "Select Reactivate to restore access.");
      row = memberRow(ctx, "bob");
      await row.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(900);
      await ctx.clearFocus();
      await row.getByRole("button", { name: "Reactivate" }).click();
      await ctx.page.getByText("Member updated.", { exact: true }).waitFor();
      row = memberRow(ctx, "bob");
      await row.getByText("Active", { exact: true }).waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.wait(900);
      await row.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.end("Member suspended and reactivated", [
        "Bob's status changed to Suspended, then back to Active.",
        "Both changes were recorded in the audit trail.",
      ]);
    },
  },
  {
    slug: "admin-roles",
    group: "admin",
    title: "Edit a member's assignable roles",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.openTab("Members");
      await blockRefresh(ctx);
      await waitMembersLoaded(ctx);
      await blockRefresh(ctx);
      await ctx.title("Edit a member's roles", "Grant only the assignable roles a member needs.", [
        "AUDITOR reads operational records and checks audit information.",
        "Roles outside the assignable set are preserved read-only.",
      ]);
      await ctx.step("1", "Select Roles in Bob's row to open the role editor.");
      let row = memberRow(ctx, "bob");
      await row.getByRole("button", { name: "Roles" }).click();
      const editor = panelByHeading(ctx, "Roles for bob");
      await editor.waitFor();
      await editor.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.page.evaluate(() => window.scrollTo(0, 0));
      await ctx.capture("admin-roles-editor");
      await ctx.step("2", "Read the friendly descriptions and tick Auditor (AUDITOR).");
      await editor.locator('input[name="AUDITOR"]').check();
      await ctx.wait(1000);
      await ctx.step("3", "Select Save roles to apply the change.");
      await editor.getByRole("button", { name: "Save roles" }).click();
      await ctx.page.getByText("Roles updated.", { exact: true }).waitFor();
      await editor.waitFor({ state: "detached" });
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.step("4", "The Roles column now includes AUDITOR and the change is audited.");
      row = memberRow(ctx, "bob");
      await row.getByText(/AUDITOR/).waitFor();
      await row.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.capture("admin-roles-saved");
      await ctx.end("Roles updated", [
        "Bob now holds MEMBER and AUDITOR.",
        "Privileged roles stayed read-only and unchanged.",
      ]);
    },
  },
  {
    slug: "admin-complaints",
    group: "admin",
    title: "Read and resolve a member complaint",
    async run(ctx) {
      const bob = await apiLogin(ctx.baseURL, "bob");
      await bob.post("/complaints", {
        subject: "Shop order arrived damaged",
        body: "The keyboard I ordered arrived with a cracked case. I would like a replacement or a refund.",
      });
      await loginAdminQuiet(ctx);
      await ctx.openTab("Operations");
      await blockRefresh(ctx);
      const panel = panelByHeading(ctx, "Complaints");
      await panel.getByRole("heading", { name: "Shop order arrived damaged", exact: true }).waitFor();
      await panel.locator('textarea[name="resolution"]').waitFor();
      await ctx.settle();
      await ctx.title("Resolve a member complaint", "Read the complaint and record the resolution.", [
        "Complaints are raised by members about trades, conduct, or disclosures.",
        "Only administrators can resolve complaints.",
      ]);
      await ctx.step("1", "Select the complaint to read the member's issue.");
      await blockRefresh(ctx);
      await panel.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1300);
      await ctx.clearFocus();
      await scrollStart(panel);
      await ctx.capture("admin-complaints", { fullPage: false });
      await ctx.step("2", "Write a factual resolution for the member.");
      const resolution =
        "Replacement keyboard shipped on 29 December; the damaged item was collected for inspection.";
      await panel.locator('textarea[name="resolution"]').fill(resolution);
      await panel.locator('textarea[name="resolution"]').evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1200);
      await ctx.clearFocus();
      await ctx.capture("admin-complaints-resolve", { fullPage: false });
      await ctx.step("3", "Select Resolve complaint.");
      await panel.getByRole("button", { name: "Resolve complaint" }).click();
      await panel.getByText("Complaint resolved.").waitFor();
      await panel.getByText(/Status: Resolved/).waitFor();
      await panel.getByRole("heading", { name: "Resolution", exact: true }).waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.step("4", "The complaint is Resolved and the resolution is recorded.");
      await panel.getByRole("heading", { name: "Resolution", exact: true }).evaluate((el) => window.DCMSDemo.focus(el.parentElement));
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.end("Complaint resolved", [
        "The complaint status changed from Open to Resolved.",
        "The resolution is shown in the complaint detail and written to the audit trail.",
      ]);
    },
  },
  {
    slug: "admin-sanctions",
    group: "admin",
    title: "Propose, approve, and review a sanction",
    async run(ctx) {
      const admin = await adminMfaClient(ctx.baseURL);
      const members = await admin.get("/members?limit=100");
      const bobItem = (members.payload.items || []).find((item) => item.username === "bob");
      if (!bobItem) throw new Error("bob not found");
      const reviewer = await apiLogin(ctx.baseURL, "evaluator1");
      await reviewer.post("/sanctions", {
        member_id: bobItem.id,
        kind: "WARNING",
        reason: "Missed two agreed review deadlines without notice.",
        evidence: "Deadline reminders dated 2 and 9 December.",
        duration_minutes: 10080,
      });
      await openAdminFresh(ctx);
      await ctx.openTab("Operations");
      await blockRefresh(ctx);
      const panel = panelByHeading(ctx, "Sanctions");
      await panel.getByRole("button", { name: "Approve" }).waitFor();
      await ctx.settle();
      await ctx.title("Propose and approve a sanction", "Record a sanction with evidence; a second administrator approves it.", [
        "A reviewer proposed a warning for Bob with supporting evidence.",
        "An administrator with MFA approves it after reviewing the evidence.",
      ]);
      await ctx.step("1", "The Sanctions form records member, kind, reason, evidence, and duration.");
      await panel.getByLabel("Username").fill("bob");
      await panel.getByLabel("Kind").selectOption("WARNING");
      await panel
        .getByLabel("Reason")
        .fill("Missed two agreed review deadlines without notice.");
      await panel
        .getByLabel("Evidence")
        .fill("Deadline reminders dated 2 and 9 December.");
      await panel.getByLabel("Duration in minutes").fill("10080");
      await blockRefresh(ctx);
      await panel.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1200);
      await ctx.clearFocus();
      await scrollStart(panel);
      await ctx.capture("admin-sanctions-propose", { fullPage: false });
      await ctx.step("2", "The proposed warning waits for an independent administrator's decision.");
      const row = panel.locator("tbody tr").filter({ hasText: "bob" }).first();
      await scrollCenter(row);
      await row.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1200);
      await ctx.clearFocus();
      await ctx.capture("admin-sanctions", { fullPage: false });
      await ctx.step("3", "Select Approve to activate the sanction.");
      await row.getByRole("button", { name: "Approve" }).click();
      await panel.getByText("Sanction activated.").waitFor();
      await row.getByText("Active", { exact: true }).waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.step("4", "The sanction is Active and ends after seven days.");
      await scrollCenter(row);
      await row.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.end("Sanction activated", [
        "Bob's warning changed from Proposed to Active.",
        "The approval was recorded under the administrator's account.",
      ]);
    },
  },
  {
    slug: "admin-abuse-review",
    group: "admin",
    title: "Run an abuse scan and review flags",
    async run(ctx) {
      await postWithIdempotency(ctx.baseURL, "bob", "/transfers", {
        recipient_username: "alice",
        amount: 500,
        description: "Rehearsal transfer one",
      });
      await sleep(1100);
      await postWithIdempotency(ctx.baseURL, "alice", "/transfers", {
        recipient_username: "bob",
        amount: 500,
        description: "Rehearsal transfer two",
      });
      const admin = await adminMfaClient(ctx.baseURL);
      const scan = await admin.post("/abuse/scan", {});
      if (!scan.payload || scan.payload.flags_created < 1) {
        throw new Error("abuse scan created no flags");
      }
      await openAdminFresh(ctx);
      await ctx.openTab("Operations");
      await blockRefresh(ctx);
      const panel = panelByHeading(ctx, "Abuse review");
      const row = panel.locator("tbody tr").filter({ hasText: "Circular transfer" }).first();
      await row.getByRole("button", { name: "Dismiss" }).waitFor();
      await ctx.settle();
      await ctx.title("Review an abuse flag", "Automated checks raise review leads for staff.", [
        "Two transfers in both directions inside 24 hours raised a circular-transfer flag.",
        "A flag is a lead, not a finding of guilt: review it or dismiss it with a note.",
      ]);
      await ctx.step("1", "Open Operations and find the Abuse review panel.");
      await scrollStart(panel);
      await blockRefresh(ctx);
      await panel.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.capture("admin-abuse-flags", { fullPage: false });
      await ctx.step("2", "Select Dismiss and enter a reason of at least 10 characters.");
      await row.getByRole("button", { name: "Dismiss" }).click();
      const dialog = ctx.page.getByRole("dialog");
      await dialog.waitFor();
      await dialog
        .getByLabel("Reason")
        .fill("Transfers were a rehearsal between two members, not circular abuse.");
      await ctx.wait(1100);
      await ctx.step("3", "Confirm Dismiss flag.");
      await dialog.getByRole("button", { name: "Dismiss flag" }).click();
      await panel.getByText("Flag dismissed.").waitFor();
      await row.getByText("Dismissed", { exact: true }).waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.step("4", "The flag is Dismissed and the review note is recorded.");
      await scrollStart(panel);
      await row.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.end("Flag dismissed", [
        "The circular-transfer flag changed from Open to Dismissed.",
        "The reason was recorded with the reviewing administrator.",
      ]);
    },
  },
  {
    slug: "admin-disclosures",
    group: "admin",
    title: "Publish a member disclosure",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.openTab("Operations");
      await blockRefresh(ctx);
      const panel = panelByHeading(ctx, "Publish a disclosure");
      await panel.waitFor();
      await ctx.settle();
      await ctx.title("Publish a member disclosure", "Publish an official notice that members see on their Dashboard.", [
        "Publishing creates a new version effective at the chosen time.",
        "Leave Effective at empty to make it effective now.",
      ]);
      await ctx.step("1", "Enter a title and the notice body.");
      await panel.getByLabel("Title").fill("Club room winter closure");
      await panel
        .getByLabel("Body")
        .fill(
          "The club room closes at 18:00 UTC on 24 December and reopens on 2 January. Online services stay available during the closure.",
        );
      await blockRefresh(ctx);
      await panel.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1200);
      await ctx.clearFocus();
      await scrollStart(panel);
      await ctx.capture("admin-disclosures", { fullPage: false });
      await ctx.step("2", "Select Publish disclosure.");
      await panel.getByRole("button", { name: "Publish disclosure" }).click();
      await panel.getByText(/Disclosure published\. Version \d+\./).waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.step("3", "The notice confirms the new version number.");
      await panel.getByText(/Disclosure published\. Version \d+\./).evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1400);
      await ctx.clearFocus();
      await scrollStart(panel);
      await ctx.capture("admin-disclosures-published", { fullPage: false });
      await ctx.end("Disclosure published", [
        "The notice reads Disclosure published with its version number.",
        "Members see the new version on the Dashboard Disclosures panel.",
      ]);
    },
  },
  {
    slug: "admin-audit",
    group: "admin",
    title: "Read the audit trail and refresh events",
    async run(ctx) {
      const admin = await adminMfaClient(ctx.baseURL);
      await admin.post("/disclosures", {
        title: "Audit trail demo notice",
        body: "Published during the admin guide recording so the audit trail shows a fresh event.",
      });
      await openAdminFresh(ctx);
      await ctx.title("Read the audit trail", "Check who changed what, newest first.", [
        "Events are append-only: the UI offers no edit or delete.",
        "Refresh reloads the latest 100 events.",
      ]);
      await ctx.step("1", "Open the Audit tab from Admin.");
      await ctx.openTab("Audit");
      await ctx.page.getByRole("heading", { name: "Audit trail", exact: true }).waitFor();
      await ctx.settle();
      await ctx.wait(1700);
      if (!(await ctx.page.getByRole("heading", { name: "Audit trail", exact: true }).isVisible().catch(() => false))) {
        await ctx.openTab("Audit");
        await ctx.page.getByRole("heading", { name: "Audit trail", exact: true }).waitFor();
        await ctx.settle();
      }
      await ctx.page.evaluate(() => window.scrollTo(0, 0));
      await ctx.step("2", "Read When, Actor, Event, and Reference for each record.");
      await ctx.page.locator("#app-view .panel").first().evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.page.evaluate(() => window.scrollTo(0, 0));
      await ctx.capture("admin-audit", { fullPage: false });
      await ctx.step("3", "Select Refresh to reload the latest events.");
      await ctx.page.getByRole("button", { name: "Refresh", exact: true }).click();
      await ctx.page.getByRole("heading", { name: "Audit trail", exact: true }).waitFor();
      await ctx.settle();
      await ctx.wait(1300);
      await ctx.end("Audit trail reviewed", [
        "The Audit tab lists append-only events with actor and reference.",
        "Refresh reloaded the latest 100 events from the server.",
      ]);
    },
  },
  {
    slug: "admin-feature-flags",
    group: "admin",
    title: "Enable and disable a feature flag",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.openTab("Features");
      await ctx.page.getByRole("heading", { name: "Economy", exact: true }).waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.title("Disable and re-enable a feature flag", "Turn an optional feature off and back on with a reason.", [
        "Each change is written to the audit trail with your name and reason.",
        "Required features cannot be disabled.",
      ]);
      await ctx.step("1", "Find Auctions and untick its Enabled checkbox.");
      let row = ctx.page.getByLabel("Auctions enabled").locator("xpath=ancestor::tr");
      await scrollCenter(row);
      await ctx.page.getByLabel("Auctions enabled").uncheck();
      const dialog = ctx.page.getByRole("dialog");
      await dialog.waitFor();
      await ctx.step("2", "Enter a short reason and confirm Disable feature.");
      await dialog.getByLabel("Reason").fill("Guide demo: pause auctions while listings are checked.");
      await ctx.wait(1000);
      await dialog.getByRole("button", { name: "Disable feature" }).click();
      await ctx.page.getByText("Auctions disabled.").waitFor();
      await ctx.page.waitForFunction(() => {
        const input = document.querySelector('input[aria-label="Auctions enabled"]');
        return !!(input && input.checked === false && input.disabled === false);
      });
      await ctx.page.getByText(/Last changed by admin/).first().waitFor();
      await blockRefresh(ctx);
      await ctx.step("3", "The feature is off and shows who changed it, when, and why.");
      row = ctx.page.getByLabel("Auctions enabled").locator("xpath=ancestor::tr");
      await scrollCenter(row);
      await row.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.capture("admin-feature-toggle", { fullPage: false });
      await ctx.step("4", "Tick Enabled again and give a reason to turn it back on.");
      await ctx.page.getByLabel("Auctions enabled").check();
      await dialog.waitFor();
      await dialog.getByLabel("Reason").fill("Guide demo: auctions checked and turned back on.");
      await ctx.wait(900);
      await dialog.getByRole("button", { name: "Enable feature" }).click();
      await ctx.page.getByText("Auctions enabled.").waitFor();
      await ctx.page.waitForFunction(() => {
        const input = document.querySelector('input[aria-label="Auctions enabled"]');
        return !!(input && input.checked === true);
      });
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.wait(1000);
      await ctx.end("Feature flag restored", [
        "Auctions was disabled with a reason, then enabled again.",
        "Both changes were recorded in the audit trail.",
      ]);
    },
  },
  {
    slug: "admin-maintenance",
    group: "admin",
    title: "Turn maintenance mode on and off safely",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.openTab("Features");
      await ctx.page.getByRole("heading", { name: "Economy", exact: true }).waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.title("Turn maintenance mode on and off", "Pause member traffic for a change window, then restore service.", [
        "Maintenance mode rejects non-administrative API traffic with 503.",
        "Administrators keep working and turn it off when the work is done.",
      ]);
      await ctx.step("1", "Find Maintenance mode in Features and tick Enabled.");
      let row = ctx.page.getByLabel("Maintenance mode enabled").locator("xpath=ancestor::tr");
      await scrollCenter(row);
      await ctx.page.getByLabel("Maintenance mode enabled").check();
      const dialog = ctx.page.getByRole("dialog");
      await dialog.waitFor();
      await ctx.step("2", "Enter a reason and confirm Enable feature.");
      await dialog.getByLabel("Reason").fill("Guide demo: short maintenance window for database checks.");
      await ctx.wait(1000);
      await dialog.getByRole("button", { name: "Enable feature" }).click();
      await ctx.page.getByText("Maintenance mode enabled.").waitFor();
      await ctx.page.waitForFunction(() => {
        const input = document.querySelector('input[aria-label="Maintenance mode enabled"]');
        return !!(input && input.checked === true);
      });
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.step("3", "Open Overview and confirm Maintenance mode reads on.");
      await ctx.openTab("Overview");
      await ctx.page.getByRole("heading", { name: "Deployment", exact: true }).waitFor();
      await ctx.settle();
      const overviewRow = ctx.page.locator("#app-view tbody tr").filter({ hasText: "Maintenance mode" }).first();
      await overviewRow.getByText("on", { exact: true }).waitFor();
      await ctx.wait(1600);
      await ctx.settle();
      await ctx.page.getByRole("heading", { name: "Deployment", exact: true }).waitFor();
      await ctx.page.locator("#app-view tbody tr").filter({ hasText: "Maintenance mode" }).first().getByText("on", { exact: true }).waitFor();
      await blockRefresh(ctx);
      await overviewRow.evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.capture("admin-maintenance");
      await ctx.step("4", "Return to Features and untick Maintenance mode.");
      await ctx.openTab("Features");
      await ctx.page.getByRole("heading", { name: "Economy", exact: true }).waitFor();
      await ctx.page.getByLabel("Maintenance mode enabled").waitFor();
      await ctx.settle();
      row = ctx.page.getByLabel("Maintenance mode enabled").locator("xpath=ancestor::tr");
      await scrollCenter(row);
      await ctx.page.getByLabel("Maintenance mode enabled").uncheck();
      await dialog.waitFor();
      await dialog.getByLabel("Reason").fill("Guide demo: maintenance window complete; service restored.");
      await ctx.wait(900);
      await ctx.step("5", "Confirm Disable feature and verify service is restored.");
      await dialog.getByRole("button", { name: "Disable feature" }).click();
      await ctx.page.getByText("Maintenance mode disabled.").waitFor();
      await ctx.page.waitForFunction(() => {
        const input = document.querySelector('input[aria-label="Maintenance mode enabled"]');
        return !!(input && input.checked === false);
      });
      await ctx.settle();
      await blockRefresh(ctx);
      await ctx.openTab("Overview");
      await ctx.page.getByRole("heading", { name: "Deployment", exact: true }).waitFor();
      await ctx.settle();
      const restored = ctx.page.locator("#app-view tbody tr").filter({ hasText: "Maintenance mode" }).first();
      await restored.getByText("off", { exact: true }).waitFor();
      await ctx.wait(1400);
      await ctx.settle();
      await ctx.page.getByRole("heading", { name: "Deployment", exact: true }).waitFor();
      await ctx.page.locator("#app-view tbody tr").filter({ hasText: "Maintenance mode" }).first().getByText("off", { exact: true }).waitFor();
      await ctx.end("Maintenance mode off", [
        "Overview showed Maintenance mode on during the change window.",
        "Maintenance mode is off again and member traffic is restored.",
      ]);
    },
  },
  {
    slug: "admin-screens-member-dialogs",
    group: "admin",
    screensOnly: true,
    title: "Member confirmation dialogs",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.openTab("Members");
      await blockRefresh(ctx);
      await waitMembersLoaded(ctx);
      await blockRefresh(ctx);
      let row = memberRow(ctx, "bob");
      await row.getByRole("button", { name: "Revoke sessions" }).click();
      let dialog = ctx.page.getByRole("dialog");
      await dialog.waitFor();
      await ctx.wait(700);
      await ctx.capture("admin-members-sessions", { fullPage: false });
      await dialog.getByRole("button", { name: "Cancel" }).click();
      await dialog.waitFor({ state: "detached" });
      await ctx.wait(700);
      row = memberRow(ctx, "bob");
      await row.getByRole("button", { name: "Anonymize" }).click();
      dialog = ctx.page.getByRole("dialog");
      await dialog.waitFor();
      await dialog.getByLabel("Type ANONYMIZE to confirm").fill("ANONYMIZE");
      await ctx.wait(700);
      await ctx.capture("admin-members-anonymize", { fullPage: false });
      await dialog.getByRole("button", { name: "Cancel" }).click();
      await dialog.waitFor({ state: "detached" });
      await ctx.end("Dialogs captured", ["Revoke sessions and Anonymize confirmation dialogs."]);
    },
  },
  {
    slug: "admin-screens-settings-saved",
    group: "admin",
    screensOnly: true,
    title: "Organization settings saved",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.openTab("Settings");
      const panel = panelByHeading(ctx, "Organization settings");
      await panel.waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      const budget = panel.getByLabel("Procurement budget (USD cents)");
      const current = Number(await budget.inputValue());
      await budget.fill(String(current + 1000));
      await panel.getByRole("button", { name: "Save settings" }).click();
      await ctx.page.getByText("Settings saved.", { exact: true }).waitFor();
      await blockRefresh(ctx);
      await ctx.settle();
      await ctx.page.evaluate(() => window.scrollTo(0, 0));
      await ctx.capture("admin-settings-saved");
      await ctx.end("Settings saved", ["Procurement budget updated with a verified second factor."]);
    },
  },
  {
    slug: "admin-screens-reports",
    group: "admin",
    screensOnly: true,
    title: "Staff reports on Analytics",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.wait(1300);
      await ctx.openSection("Analytics");
      await ctx.page.getByRole("heading", { name: "Analytics", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Supply report", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Analytics report", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Audit events", exact: true }).waitFor();
      await ctx.settle();
      await ctx.wait(1500);
      await ctx.settle();
      await ctx.page.getByRole("heading", { name: "Supply report", exact: true }).waitFor();
      await ctx.capture("admin-reports");
      await ctx.end("Reports captured", ["Supply report, Analytics report, and Audit events on Analytics."]);
    },
  },
  {
    slug: "admin-screens-mastery-award",
    group: "admin",
    screensOnly: true,
    title: "Award mastery on Profile",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.goto("/index.html#profile");
      await ctx.page.getByRole("heading", { name: "Profile", exact: true }).waitFor();
      const panel = panelByHeading(ctx, "Award mastery");
      await panel.waitFor();
      await ctx.settle();
      await panel.locator('select[name="member_id"] option', { hasText: "(bob)" }).first().waitFor({ state: "attached" });
      const bobValue = await panel
        .locator('select[name="member_id"] option', { hasText: "(bob)" })
        .first()
        .getAttribute("value");
      await panel.getByLabel("Member").selectOption(bobValue || "");
      await panel.getByLabel("Track").selectOption("programming");
      await panel.getByLabel("Stage").selectOption("2");
      await panel
        .getByLabel("Evidence")
        .fill("Reviewed three club patches and explained each change clearly.");
      await blockRefresh(ctx);
      await scrollStart(panel);
      await panel.getByLabel("Evidence").evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1200);
      await ctx.clearFocus();
      await ctx.capture("admin-mastery-award", { fullPage: false });
      await ctx.end("Mastery award form captured", ["Award mastery panel with member, track, stage, and evidence."]);
    },
  },
  {
    slug: "admin-screens-subsidy-review",
    group: "admin",
    screensOnly: true,
    title: "AI subsidy review queue",
    async run(ctx) {
      const admin = await adminMfaClient(ctx.baseURL);
      const expensive = await admin.post("/ai/models", {
        provider: "Guide demo",
        model_name: "long-context model",
        model_version: "2026-12",
        input_price_micro_per_mtok: 3000000,
        output_price_micro_per_mtok: 15000000,
        official_reference: "Synthetic demo price for the admin guide",
      });
      const cheap = await admin.post("/ai/models", {
        provider: "Guide demo",
        model_name: "compact model",
        model_version: "2026-12",
        input_price_micro_per_mtok: 300000,
        output_price_micro_per_mtok: 1500000,
        official_reference: "Synthetic demo price for the admin guide",
      });
      const modelId = expensive.payload.model.id;
      const comparatorId = cheap.payload.model.id;
      const proposals = await admin.get("/governance/proposals?status=APPROVED&limit=200");
      const envelope = (proposals.payload.items || []).find(
        (item) => item.kind === "ISSUANCE_ENVELOPE" && Number(item.envelope_remaining || 0) > 0,
      );
      if (!envelope) throw new Error("no approved funding envelope with room");
      const created = await admin.post("/bounties", {
        title: "Document the attendance form fix",
        description: "Write a short guide explaining the attendance form fix and its tests.",
        category: "ENGINEERING",
        difficulty: "INTRO",
        reward_min: 100,
        reward_max: 1000,
        envelope_id: envelope.id,
        reviewer_username: "evaluator1",
      });
      const bountyId = created.payload.bounty.id;
      const alice = await apiLogin(ctx.baseURL, "alice");
      await alice.post(`/bounties/${bountyId}/claim`, null);
      const submission = await alice.post(`/bounties/${bountyId}/submissions`, {
        content: "Guide draft for the attendance form fix with a test checklist.",
      });
      const submissionId = submission.payload.submission_id;
      const reviewer = await mfaClient(ctx.baseURL, "evaluator1");
      await reviewer.post(`/submissions/${submissionId}/reviews`, {
        total_score: 90,
        decision: "ACCEPTED",
        reward_amount: 1000,
        comments: "Accepted; the guide is clear and accurate.",
      });
      await postWithIdempotency(ctx.baseURL, "alice", "/ai/claims", {
        bounty_id: bountyId,
        submission_id: submissionId,
        model_id: modelId,
        comparator_model_id: comparatorId,
        period_start: "2026-12-01",
        period_end: "2026-12-07",
        input_tokens: 1000000,
        output_tokens: 500000,
        functionality: 35,
        quality: 25,
        understanding: 25,
        evidence: "Redacted usage export",
        explanation: "Usage for the accepted submission",
      });
      await ctx.loginQuietly("admin");
      await ctx.goto("/index.html#ai-subsidy");
      await ctx.page.getByRole("heading", { name: "AI subsidy", exact: true }).waitFor();
      const panel = panelByHeading(ctx, "Review queue");
      await panel.waitFor();
      await panel.locator(".report-block").first().waitFor();
      await ctx.settle();
      await blockRefresh(ctx);
      const block = panel.locator(".report-block").first();
      await block.getByLabel("Decision note").fill("Usage, prices, and comparator verified.");
      await block.evaluate((el) => el.scrollIntoView({ block: "center" }));
      await block.getByLabel("Decision note").evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1200);
      await ctx.clearFocus();
      await ctx.capture("admin-subsidy-review", { fullPage: false });
      await ctx.end("Review queue captured", ["AI subsidy Review queue with a submitted claim."]);
    },
  },
  {
    slug: "admin-screens-deadlines",
    group: "admin",
    screensOnly: true,
    title: "Deadline suspensions on Governance",
    async run(ctx) {
      await loginAdminQuiet(ctx);
      await ctx.goto("/index.html#governance");
      await ctx.page.getByRole("heading", { name: "Governance", exact: true }).waitFor();
      const panel = panelByHeading(ctx, "Deadline suspensions");
      await panel.waitFor();
      await ctx.settle();
      const now = new Date();
      const pad = (value) => String(value).padStart(2, "0");
      const stamp = (offsetDays) => {
        const value = new Date(now.getTime() + offsetDays * 24 * 60 * 60 * 1000);
        return `${value.getFullYear()}-${pad(value.getMonth() + 1)}-${pad(value.getDate())}T${pad(value.getHours())}:${pad(value.getMinutes())}`;
      };
      await panel.getByLabel("Scope").selectOption("ORGANIZATION");
      await panel.getByLabel("Original deadline").fill(stamp(1));
      await panel.getByLabel("Revised deadline").fill(stamp(3));
      await panel.getByLabel("Reason").fill("Winter closure shifted the review deadline by two days.");
      await blockRefresh(ctx);
      await scrollStart(panel);
      await panel.getByLabel("Reason").evaluate((el) => window.DCMSDemo.focus(el));
      await ctx.wait(1200);
      await ctx.clearFocus();
      await ctx.capture("admin-deadlines", { fullPage: false });
      await ctx.end("Deadline suspensions panel captured", ["Organization-wide extension form on Governance."]);
    },
  },
];
