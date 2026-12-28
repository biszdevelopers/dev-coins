import { PASSWORDS, apiLogin, ensureVerifiedMfa, totp } from "../harness.mjs";

async function dashboardReady(ctx) {
  await ctx.page.waitForURL(/index\.html/);
  await ctx.page.getByRole("heading", { name: "Dashboard" }).waitFor();
  await ctx.settle();
}

export const coreScenarios = [
  {
    slug: "sign-in",
    group: "public",
    title: "Sign in to DCMS",
    async run(ctx) {
      await ctx.goto("/login.html");
      await ctx.title("Sign in to DCMS", "Use your username and password to open your workspace.", [
        "This demo signs in as Alice, a club member.",
      ]);
      await ctx.step("1", "Enter your username and password.");
      const form = ctx.page.locator("#login-form");
      await form.getByLabel("Username").fill("alice");
      await form.getByLabel("Password").fill(PASSWORDS.alice);
      await ctx.focus("#login-submit");
      await ctx.wait(900);
      await ctx.step("2", "Select Sign in.");
      await form.getByRole("button", { name: "Sign in" }).click();
      await dashboardReady(ctx);
      await ctx.capture("sign-in-dashboard");
      await ctx.step("3", "Your dashboard opens with your balance and next steps.");
      await ctx.wait(1800);
      await ctx.end("Signed in", [
        "Alice reached the dashboard.",
        "The session stays active until sign-out or expiry.",
      ]);
    },
  },
  {
    slug: "dashboard-overview",
    group: "public",
    title: "Find your way around the dashboard",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html");
      await dashboardReady(ctx);
      await ctx.title("Your dashboard", "See your balance, common tasks, and recent activity.", [
        "The Start here panel links to everyday tasks.",
        "The guide button at the top of each screen opens step-by-step help.",
      ]);
      await ctx.step("1", "The Start here panel shows common tasks in plain language.");
      await ctx.focus(".quick-panel");
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.capture("dashboard-overview");
      await ctx.step("2", "Use Refresh to reload balances and recent activity.");
      await ctx.page.getByRole("button", { name: "Refresh", exact: true }).click();
      await ctx.settle();
      await ctx.wait(1000);
      await ctx.step("3", "Quick links open the matching screen. Choose Check my DC and XP.");
      await ctx.page.getByRole("link", { name: "Check my DC and XP" }).click();
      await ctx.settle();
      await ctx.page.getByRole("heading", { name: "Wallet", exact: true }).waitFor();
      await ctx.capture("wallet-overview");
      await ctx.wait(1000);
      await ctx.end("Wallet opened", [
        "The quick link moved directly to the Wallet screen.",
        "Balances and XP history loaded from the live demo server.",
      ]);
    },
  },
  {
    slug: "member-tour",
    group: "public",
    title: "Find any section quickly",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html");
      await dashboardReady(ctx);
      await ctx.title("Find any section", "Use Find or the grouped menu to reach every feature.", [
        "Find searches screens and guide pages at the same time.",
      ]);
      await ctx.step("1", "Open Find from the header or press the / key.");
      await ctx.page.locator("#find-toggle").click();
      await ctx.wait(500);
      await ctx.page.locator("#find-input").fill("bounty");
      await ctx.wait(900);
      await ctx.focus("#find-results");
      await ctx.wait(1400);
      await ctx.capture("find-results");
      await ctx.step("2", "Choose the Bounties screen from the results.");
      await ctx.page
        .locator("#find-results")
        .getByRole("link", { name: "Bounties", exact: true })
        .click();
      await ctx.settle();
      await ctx.page.getByRole("heading", { name: /bount/i }).first().waitFor();
      await ctx.wait(1200);
      await ctx.capture("bounties-overview");
      await ctx.step("3", "The grouped menu keeps every section one click away.");
      await ctx.page.locator("#nav-links").getByRole("link", { name: "Governance", exact: true }).click();
      await ctx.settle();
      await ctx.page.getByRole("heading", { name: "Governance", exact: true }).waitFor();
      await ctx.capture("governance-overview");
      await ctx.wait(1000);
      await ctx.end("Navigation works", [
        "Find opened Bounties directly.",
        "The grouped menu opened Governance without hunting through a long list.",
      ]);
    },
  },
  {
    slug: "theme-and-simple-mode",
    group: "public",
    title: "Switch theme and Simple mode",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html");
      await dashboardReady(ctx);
      await ctx.title("Make DCMS easier to read", "Switch light or dark mode, and turn on Simple mode.", [
        "Both choices are remembered on this browser.",
        "Simple mode never removes features.",
      ]);
      await ctx.step("1", "Select Dark mode in the header.");
      await ctx.page.locator("[data-theme-toggle]").first().click();
      await ctx.wait(1300);
      await ctx.capture("theme-dark");
      await ctx.step("2", "Select Simple mode. Text and controls grow and the menu becomes shorter.");
      await ctx.page.locator("[data-simple-toggle]").first().click();
      await ctx.wait(1300);
      await ctx.capture("simple-mode");
      await ctx.step("3", "Open All sections to confirm every feature is still available.");
      await ctx.page.locator("#nav-links details.nav-all > summary").click();
      await ctx.wait(1000);
      await ctx.focus("#nav-links details.nav-all");
      await ctx.wait(1200);
      await ctx.clearFocus();
      await ctx.step("4", "Turn both options back off from the header.");
      await ctx.page.locator("[data-simple-toggle]").first().click();
      await ctx.page.locator("[data-theme-toggle]").first().click();
      await ctx.wait(900);
      await ctx.end("Preferences remembered", [
        "Dark mode and Simple mode are saved in this browser.",
        "Every section stayed reachable while Simple mode was on.",
      ]);
    },
  },
  {
    slug: "wallet-send-dc",
    group: "public",
    title: "Send DC to another member",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html");
      await dashboardReady(ctx);
      await ctx.title("Send DC", "Transfer DevCoins to another member from your dashboard.", [
        "Alice starts with 200.00 DC and Bob with 200.00 DC.",
      ]);
      await ctx.step("1", "Enter the recipient, amount, and an optional note.");
      const form = ctx.page.locator("#app-view form").filter({ has: ctx.page.getByRole("button", { name: "Send DC" }) });
      await form.getByLabel("Recipient username").fill("bob");
      await form.getByLabel("Amount", { exact: false }).fill("25.50");
      await form.getByLabel("Description", { exact: false }).fill("Demo transfer from the guide");
      await ctx.wait(1100);
      await ctx.capture("wallet-send-dc-form");
      await ctx.step("2", "Select Send DC, then review the confirmation.");
      await ctx.page.getByRole("button", { name: "Send DC", exact: true }).click();
      await ctx.page.getByRole("dialog").waitFor();
      await ctx.wait(1300);
      await ctx.capture("wallet-send-dc-confirm");
      await ctx.step("3", "Confirm the transfer.");
      await ctx.page.getByRole("dialog").getByRole("button", { name: /Send 25\.50 DC/ }).click();
      await ctx.settle();
      await ctx.page.getByText(/Sent 25\.50 DC to bob/).waitFor();
      await ctx.step("4", "The success message appears and balances refresh.");
      await ctx.focus("#app-view .alert-success");
      await ctx.wait(1500);
      await ctx.clearFocus();
      await ctx.capture("wallet-send-dc-result");
      await ctx.page.getByRole("link", { name: "Wallet", exact: true }).click();
      await ctx.settle();
      await ctx.page.getByRole("heading", { name: "Wallet", exact: true }).waitFor();
      await ctx.wait(1400);
      await ctx.end("25.50 DC sent", [
        "Bob received 25.50 DC.",
        "Alice's member wallet went from 200.00 DC to 174.50 DC.",
        "The transfer appears in recent ledger activity.",
      ]);
    },
  },
  {
    slug: "wallet-xp-conversion",
    group: "public",
    title: "Convert DC to XP",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#wallet");
      await ctx.page.getByRole("heading", { name: "Wallet", exact: true }).waitFor();
      await ctx.settle();
      await ctx.title("Convert DC to XP", "Get a quote, then confirm the one-way conversion.", [
        "XP cannot be converted back to DC or cash.",
      ]);
      await ctx.step("1", "Enter a whole DC amount and select Get quote.");
      const panel = ctx.page.locator("#app-view .panel").filter({ hasText: "Convert DC to XP" }).first();
      await panel.getByLabel("DC amount").fill("25");
      await panel.getByRole("button", { name: "Get quote" }).click();
      await panel.getByRole("button", { name: "Confirm conversion" }).waitFor();
      await ctx.wait(1100);
      await ctx.focus(".quote-panel");
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.capture("wallet-xp-quote");
      await ctx.step("2", "Review the quote and select Confirm conversion.");
      await panel.getByRole("button", { name: "Confirm conversion" }).click();
      await ctx.settle();
      await ctx.page.getByText(/Converted 25\.00 DC/).waitFor();
      await ctx.step("3", "The conversion completes and the XP history updates.");
      await ctx.focus("#app-view .alert-success");
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.capture("wallet-xp-result");
      await ctx.wait(900);
      await ctx.end("DC converted", [
        "25.00 DC left the member wallet.",
        "Deterministic-use XP was added at the quoted rate.",
        "The XP history shows the new entry.",
      ]);
    },
  },
  {
    slug: "profile-edit",
    group: "public",
    title: "Update your member profile",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#profile");
      await ctx.page.getByRole("heading", { name: "Profile", exact: true }).waitFor();
      await ctx.settle();
      await ctx.title("Update your profile", "Choose what other members can see and save your details.", [
        "Private hides your profile. Visible to organization members publishes it.",
      ]);
      await ctx.step("1", "Write a short biography and choose who can see your profile.");
      await ctx.page.getByLabel("Biography").fill("Learning accounting and governance with the DevCoin club.");
      await ctx.page.getByLabel("Visibility").selectOption("MEMBERS");
      await ctx.wait(900);
      await ctx.capture("profile-edit-form");
      await ctx.step("2", "Select Save profile.");
      await ctx.page.getByRole("button", { name: "Save profile" }).click();
      await ctx.page.getByText("Profile saved.").first().waitFor();
      await ctx.wait(900);
      await ctx.step("3", "Look up a member to see how a public profile appears.");
      const lookup = ctx.page.locator("#app-view .panel").filter({ hasText: "Member profiles" }).first();
      await lookup.getByLabel("Username").fill("alice");
      await lookup.getByRole("button", { name: "View profile" }).click();
      await ctx.page.waitForTimeout(900);
      await ctx.capture("profile-published");
      await ctx.wait(900);
      await ctx.end("Profile saved", [
        "Biography and visibility were saved.",
        "The member lookup shows the published profile.",
      ]);
    },
  },
  {
    slug: "security-change-password",
    group: "public",
    title: "Change your password",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#settings");
      await ctx.page.getByRole("heading", { name: "Security and privacy" }).waitFor();
      await ctx.settle();
      await ctx.title("Change your password", "Confirm your current password and choose a new one.", [
        "New passwords need at least 12 characters.",
      ]);
      await ctx.step("1", "Enter the current password, a new password, and the confirmation.");
      const panel = ctx.page.locator("#app-view .panel").filter({ has: ctx.page.getByRole("heading", { name: "Change password", exact: true }) }).first();
      await panel.getByLabel("Current password", { exact: true }).fill(PASSWORDS.alice);
      await panel.getByLabel("New password", { exact: true }).fill("DemoPass!Alice2");
      await panel.getByLabel("Confirm new password", { exact: true }).fill("DemoPass!Alice2");
      await ctx.wait(1000);
      await ctx.capture("security-change-password");
      await ctx.step("2", "Select Change password.");
      await panel.getByRole("button", { name: "Change password" }).click();
      await panel.getByText("Password changed.").waitFor();
      await ctx.focus("#app-view .alert-success");
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.wait(800);
      await ctx.end("Password changed", [
        "The new password works for the next sign-in.",
        "Other sessions for this account were ended.",
      ]);
    },
  },
  {
    slug: "security-enable-mfa",
    group: "public",
    title: "Enable multi-factor authentication",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#settings");
      await ctx.page.getByRole("heading", { name: "Security and privacy" }).waitFor();
      await ctx.settle();
      await ctx.title("Enable MFA", "Protect your account with an authenticator app.", [
        "MFA is required for DevCoin Monetary Council actions.",
      ]);
      await ctx.step("1", "Enter your current password and start enrollment.");
      const security = ctx.page.locator("#app-view .panel").filter({ hasText: "Account security" }).first();
      await security.getByLabel("Current password", { exact: false }).fill(PASSWORDS.alice);
      await security.getByRole("button", { name: "Start MFA enrollment" }).click();
      await ctx.page.getByRole("heading", { name: "Complete MFA enrollment" }).waitFor();
      await ctx.wait(900);
      await ctx.step("2", "Add the secret to your authenticator app, then enter the current code.");
      const secretText = await ctx.page.locator("#app-view").evaluate((root) => {
        const walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
        let node;
        while ((node = walker.nextNode())) {
          const text = (node.textContent || "").trim();
          if (/^[A-Z2-7]{16,}$/.test(text)) return text;
        }
        return "";
      });
      if (!secretText) throw new Error("MFA secret not found in enrollment panel");
      await ctx.focus("text=Complete MFA enrollment");
      await ctx.wait(900);
      await ctx.clearFocus();
      await ctx.capture("security-mfa-enrollment");
      const code = totp(secretText);
      const confirmForm = ctx.page.locator("#app-view form").filter({ has: ctx.page.getByRole("button", { name: "Confirm MFA" }) });
      await confirmForm.getByLabel("Authenticator code").fill(code);
      await ctx.wait(600);
      await ctx.step("3", "Select Confirm MFA.");
      await confirmForm.getByRole("button", { name: "Confirm MFA" }).click();
      await ctx.page.getByText(/MFA enabled/i).first().waitFor();
      await ctx.settle();
      await ctx.wait(900);
      await ctx.capture("security-mfa-enabled");
      await ctx.end("MFA enabled", [
        "The account now requires an authenticator code at sign-in.",
        "Existing sessions remain valid; new sign-ins must use the code.",
      ]);
    },
  },
  {
    slug: "notifications-read",
    group: "public",
    title: "Read and clear notifications",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const members = await admin.get("/members?limit=100");
      const alice = (members.payload.items || []).find((item) => item.username === "alice");
      if (!alice) throw new Error("alice not found");
      await admin.post(`/members/${alice.id}/recovery`, { reset_mfa: false, expires_in_minutes: 5 });
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#notifications");
      await ctx.page.getByRole("heading", { name: "Notifications", exact: true }).waitFor();
      await ctx.settle();
      await ctx.title("Notifications", "See updates that need your attention and mark them read.", [
        "A recovery code notice was created by the administrator for this demo.",
      ]);
      await ctx.step("1", "Unread notifications are highlighted and show a Mark read button.");
      await ctx.capture("notifications-unread");
      await ctx.wait(1300);
      await ctx.step("2", "Select Mark read on the notification.");
      await ctx.page.getByRole("button", { name: "Mark read" }).first().click();
      await ctx.settle();
      await ctx.wait(900);
      await ctx.step("3", "The notice is no longer highlighted and the unread count drops.");
      await ctx.focus("#app-view p.muted.small");
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.capture("notifications-read");
      await ctx.end("Notification marked read", [
        "The unread count changed.",
        "The notice stays available under All.",
      ]);
    },
  },
];
