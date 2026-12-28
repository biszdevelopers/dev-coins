import { apiLogin, ensureVerifiedMfa } from "../harness.mjs";

async function dashboardReady(ctx) {
  await ctx.page.waitForURL(/index\.html/);
  await ctx.page.getByRole("heading", { name: "Dashboard", exact: true }).waitFor();
  await ctx.wait(300);
}

async function findMemberId(admin, username) {
  const members = await admin.get("/members?limit=100");
  const match = (members.payload.items || []).find((item) => item.username === username);
  if (!match) throw new Error("member not found: " + username);
  return match.id;
}

function groupedToken(token) {
  return token.toUpperCase().match(/.{1,8}/g).join(" ");
}

export const accountExtraScenarios = [
  {
    slug: "redeem-invitation",
    group: "public",
    title: "Redeem an invitation code and create an account",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const invitation = await admin.post("/members/invitations", {
        roles: ["MEMBER"],
        expires_in_hours: 72,
      });
      const token = invitation.payload.token;
      if (!token) throw new Error("invitation token missing");
      const username = "invited.member";
      const password = "InvitedPass!2026";

      await ctx.goto("/login.html");
      await ctx.title("Redeem an invitation", "Create your account with a one-time invitation code.", [
        "The 64-character code works once and spaces are ignored.",
      ]);
      await ctx.step("1", "Open Have an invitation code? and enter the code with your chosen details.");
      await ctx.page.locator("#invite-details summary").click();
      const register = ctx.page.locator("#register-form");
      await register.getByLabel("Invitation code").fill(groupedToken(token));
      await register.getByLabel("Username").fill(username);
      await register.getByLabel("Display name").fill("Invited Member");
      await register.getByLabel("Password", { exact: true }).fill(password);
      await register.getByLabel("Confirm password").fill(password);
      await ctx.focus("#register-submit");
      await ctx.wait(900);
      await ctx.clearFocus();
      await ctx.capture("sign-in-invitation-form");

      await ctx.step("2", "Select Create account.");
      await register.getByRole("button", { name: "Create account" }).click();
      await ctx.page.locator("#register-notice").waitFor({ state: "visible" });
      await ctx.page
        .getByText("Your account is ready. Sign in with the username and password you chose.")
        .waitFor();
      await ctx.capture("sign-in-invitation-result");

      await ctx.step("3", "Sign in with the username and password you just chose.");
      const login = ctx.page.locator("#login-form");
      const filledName = await login.getByLabel("Username").inputValue();
      if (filledName !== username) {
        throw new Error("username was not filled on the sign-in form: " + filledName);
      }
      await login.getByLabel("Password").fill(password);
      await ctx.focus("#login-submit");
      await ctx.wait(700);
      await ctx.clearFocus();
      await ctx.page.locator("#login-submit").click();
      await dashboardReady(ctx);
      await ctx.page.locator("#app-view").getByRole("heading", { name: "Dashboard", exact: true }).waitFor();
      await ctx.page.getByText("Total balance:").waitFor();

      await ctx.step("4", "The new member dashboard opens with the opening balance.");
      await ctx.focus("#app-view .quick-panel");
      await ctx.wait(1600);
      await ctx.clearFocus();
      await ctx.poster();
      await ctx.end("Invitation redeemed", [
        "The invitation created the member account " + username + ".",
        "Signing in opens the new member dashboard and wallet.",
      ]);
    },
  },
  {
    slug: "recover-account",
    group: "public",
    title: "Recover a locked account with a recovery code",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const aliceId = await findMemberId(admin, "alice");
      const recovery = await admin.post(`/members/${aliceId}/recovery`, {
        expires_in_minutes: 30,
        reset_mfa: true,
      });
      const token = recovery.payload.token;
      if (!token) throw new Error("recovery token missing");
      const newPassword = "Recovered!Alice2";

      await ctx.goto("/login.html");
      await ctx.title("Recover an account", "Use a one-time recovery code to choose a new password.", [
        "A recovery code ends existing sessions and resets the password once.",
      ]);
      await ctx.step("1", "Open Forgot your password? and enter the recovery code and a new password.");
      await ctx.page.locator("#recover-details summary").click();
      const recover = ctx.page.locator("#recover-form");
      await recover.getByLabel("Recovery code").fill(groupedToken(token));
      await recover.getByLabel("New password", { exact: true }).fill(newPassword);
      await recover.getByLabel("Confirm new password").fill(newPassword);
      await ctx.focus("#recover-submit");
      await ctx.wait(900);
      await ctx.clearFocus();
      await ctx.capture("sign-in-recover-form");

      await ctx.step("2", "Select Reset password.");
      await ctx.page.locator("#recover-submit").click();
      await ctx.page.locator("#recover-notice").waitFor({ state: "visible" });
      await ctx.page.getByText("Your password was reset. Sign in with the new password.").waitFor();
      await ctx.capture("sign-in-recover-result");

      await ctx.step("3", "Sign in with the new password.");
      const login = ctx.page.locator("#login-form");
      const filledName = await login.getByLabel("Username").inputValue();
      if (filledName !== "alice") {
        throw new Error("username was not filled after recovery: " + filledName);
      }
      await login.getByLabel("Password").fill(newPassword);
      await ctx.focus("#login-submit");
      await ctx.wait(700);
      await ctx.clearFocus();
      await ctx.page.locator("#login-submit").click();
      await dashboardReady(ctx);
      await ctx.page.locator("#app-view").getByRole("heading", { name: "Dashboard", exact: true }).waitFor();
      await ctx.page.getByText("Total balance:").waitFor();

      await ctx.step("4", "The dashboard opens with the new password.");
      await ctx.focus("#app-view .quick-panel");
      await ctx.wait(1600);
      await ctx.clearFocus();
      await ctx.poster();
      await ctx.end("Account recovered", [
        "The recovery code set a new password for alice.",
        "The new password signs in to the dashboard.",
      ]);
    },
  },
  {
    slug: "services-dispute",
    group: "public",
    title: "Open a service dispute",
    async run(ctx) {
      const alice = await apiLogin(ctx.baseURL, "alice");
      await alice.post("/services/listings", {
        title: "Review a small patch",
        scope: "Review one small code patch and explain any problems clearly.",
        deliverable: "A short written review with concrete suggestions.",
        completion_conditions: "The buyer confirms the review covers the patch and questions.",
        price_minor: 5000,
        policy_attested: true,
      });
      const listings = await alice.get("/services/listings");
      const listing = (listings.payload.items || []).find((item) => item.title === "Review a small patch");
      if (!listing) throw new Error("service listing missing");
      const bob = await apiLogin(ctx.baseURL, "bob");
      await bob.post(`/services/listings/${listing.id}/orders`, {});

      await ctx.loginQuietly("bob");
      await ctx.goto("/index.html#services");
      await ctx.page.getByRole("heading", { name: "Service marketplace" }).waitFor();
      await ctx.settle();
      await ctx.title("Open a service dispute", "Ask a reviewer to step in when a service order goes wrong.", [
        "Bob's 50.00 DC stays in escrow while the dispute is open.",
      ]);
      const ordersPanel = ctx.page
        .locator("#app-view .panel")
        .filter({ has: ctx.page.getByRole("heading", { name: "Orders", exact: true }) })
        .first();
      await ctx.step("1", "Find the held order under Orders.");
      await ordersPanel.getByRole("button", { name: "Dispute" }).waitFor();
      await ordersPanel.scrollIntoViewIfNeeded();
      await ctx.focus("#app-view .panel:has-text('Orders')");
      await ctx.wait(1400);
      await ctx.clearFocus();

      await ctx.step("2", "Select Dispute on the held order.");
      await ordersPanel.getByRole("button", { name: "Dispute" }).click();
      const dialog = ctx.page.getByRole("dialog");
      await dialog.waitFor();
      await dialog.getByRole("heading", { name: "Open a service dispute" }).waitFor();

      await ctx.step("3", "Describe what went wrong. A clear reason needs at least 20 characters.");
      await dialog
        .getByLabel("What went wrong")
        .fill("The provider never delivered the review after two weeks.");
      await ctx.focus('[role="dialog"] textarea[name="reason"]');
      await ctx.wait(900);
      await ctx.clearFocus();
      await ctx.capture("services-dispute-form", { fullPage: false });
      await ctx.wait(200);

      await ctx.step("4", "Choose Open dispute.");
      await dialog.getByRole("button", { name: "Open dispute" }).click();
      await ctx.page.getByText("Dispute opened.").waitFor();
      await ctx.settle();
      await ctx.page.getByRole("cell", { name: "Disputed", exact: true }).waitFor();

      await ctx.step("5", "The order now shows Disputed for staff to review.");
      await ctx.focus("#app-view .panel:has-text('Orders')");
      await ctx.wait(1800);
      await ctx.clearFocus();
      await ctx.poster();
      await ctx.end("Dispute opened", [
        "Bob's order is marked Disputed.",
        "Escrowed DC stays held until an administrator or evaluator resolves the dispute.",
      ]);
    },
  },
];
