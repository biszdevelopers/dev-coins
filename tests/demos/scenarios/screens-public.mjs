import { randomUUID } from "node:crypto";
import { PASSWORDS, apiLogin, ensureVerifiedMfa, storedSecret, totp } from "../harness.mjs";

async function waitIdle(ctx, timeout = 12000) {
  const deadline = Date.now() + timeout;
  let idleChecks = 0;
  while (Date.now() < deadline) {
    let idle = false;
    try {
      idle = await ctx.page.evaluate(() => {
        const view = document.getElementById("app-view");
        if (!view) return true;
        if (view.querySelector("button[disabled]")) return false;
        const buttons = Array.from(view.querySelectorAll("button"));
        if (
          buttons.some((button) =>
            /^(Loading|Getting|Pulling|Saving|Submitting|Placing|Sending|Creating|Resetting|Changing|Confirming|Allocating|Converting|Publishing|Applying|Refreshing|Signing|Disabling|Enrolling|Updating|Recording|Awarding)\b/i.test(
              (button.textContent || "").trim(),
            ),
          )
        ) {
          return false;
        }
        const paragraphs = Array.from(view.querySelectorAll("p"));
        return !paragraphs.some((node) =>
          /^(Loading|Getting|Pulling|Saving|Submitting)\b/i.test((node.textContent || "").trim()),
        );
      });
    } catch {
      idle = false;
    }
    if (idle) {
      idleChecks += 1;
      if (idleChecks >= 3) break;
    } else {
      idleChecks = 0;
    }
    await ctx.wait(120);
  }
  await ctx.wait(150);
}

async function dashboardReady(ctx) {
  await ctx.page.waitForURL(/index\.html/);
  await ctx.page.getByRole("heading", { name: "Dashboard", exact: true }).waitFor();
  await waitIdle(ctx);
}

function panelByHeading(ctx, heading) {
  return ctx.page
    .locator("#app-view .panel")
    .filter({ has: ctx.page.getByRole("heading", { name: heading, exact: true }) })
    .first();
}

async function waitForNewTotp(ctx, username) {
  const secret = storedSecret(username);
  if (!secret) return;
  const start = totp(secret);
  const deadline = Date.now() + 35000;
  while (Date.now() < deadline && totp(secret) === start) {
    await ctx.wait(400);
  }
}

async function switchUser(ctx, username) {
  await ctx.context.clearCookies();
  try {
    await ctx.loginQuietly(username);
  } catch (error) {
    const message = String(error && error.message);
    if (!message.includes("INVALID_CREDENTIALS")) throw error;
    await waitForNewTotp(ctx, username);
    await ctx.loginQuietly(username);
  }
  await ctx.page.goto("about:blank");
}

function groupedToken(token) {
  return token.toUpperCase().match(/.{1,8}/g).join(" ");
}

async function disableRealtime(ctx) {
  await ctx.context.addInitScript(() => {
    class SilentWebSocket {
      constructor() {
        this.readyState = 0;
      }
      close() {
        this.readyState = 3;
      }
      send() {}
    }
    window.WebSocket = SilentWebSocket;
  });
}

async function clickAndWait(ctx, locator, pathPattern, expectedStatus = [200, 201, 204]) {
  const responsePromise = ctx.page.waitForResponse(
    (response) =>
      response.request().method() === "POST" && pathPattern.test(new URL(response.url()).pathname),
  );
  await locator.click();
  const response = await responsePromise;
  if (!expectedStatus.includes(response.status())) {
    throw new Error("POST " + pathPattern + " returned " + response.status());
  }
  await ctx.wait(80);
  await waitIdle(ctx);
  return response;
}

async function openMarket(ctx) {
  await ctx.goto("/index.html#markets");
  await ctx.page.getByRole("heading", { name: "Markets", exact: true }).waitFor();
  const viewButton = ctx.page.locator("#app-view").getByRole("button", { name: /View market/ }).first();
  await viewButton.waitFor();
  await viewButton.click();
  await ctx.page.getByRole("heading", { name: "Buy units" }).waitFor();
  await waitIdle(ctx);
}

export const screensPublicScenarios = [
  {
    slug: "screens-sign-in",
    group: "public",
    screensOnly: true,
    async run(ctx) {
      await disableRealtime(ctx);
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const invitation = await admin.post("/members/invitations", {
        roles: ["MEMBER"],
        expires_in_hours: 72,
      });
      const inviteToken = invitation.payload.token;
      if (!inviteToken) throw new Error("invitation token missing");

      await ensureVerifiedMfa(ctx.baseURL, "alice");
      await ctx.goto("/login.html");
      await ctx.capture("sign-in-overview");

      const mfaForm = ctx.page.locator("#login-form");
      await mfaForm.getByLabel("Username").fill("alice");
      await mfaForm.getByLabel("Password").fill(PASSWORDS.alice);
      await mfaForm.getByRole("button", { name: "Sign in" }).click();
      await ctx.page.locator("#mfa-row").waitFor({ state: "visible" });
      await ctx.page.locator("#mfa-code").waitFor();
      await ctx.page.getByText("Enter the authenticator code and sign in again.").waitFor();
      await ctx.capture("sign-in-mfa");

      await ctx.context.clearCookies();
      await ctx.page.goto("about:blank");
      await ctx.goto("/login.html");
      await ctx.page.locator("#invite-details summary").click();
      const register = ctx.page.locator("#register-form");
      await register.getByLabel("Invitation code").fill(groupedToken(inviteToken));
      await register.getByLabel("Username").fill("invited.member");
      await register.getByLabel("Display name").fill("Invited Member");
      await register.getByLabel("Password", { exact: true }).fill("InvitedPass!2026");
      await register.getByLabel("Confirm password").fill("InvitedPass!2026");
      await ctx.capture("sign-in-invitation-form");
      await register.getByRole("button", { name: "Create account" }).click();
      await ctx.page.locator("#register-notice").waitFor({ state: "visible" });
      await ctx.page
        .getByText("Your account is ready. Sign in with the username and password you chose.")
        .waitFor();
      await ctx.wait(550);
      await ctx.capture("sign-in-invitation-result");

      await ctx.page.goto("about:blank");
      await ctx.goto("/login.html");
      const members = await admin.get("/members?limit=100");
      const alice = (members.payload.items || []).find((item) => item.username === "alice");
      if (!alice) throw new Error("alice not found");
      const recovery = await admin.post(`/members/${alice.id}/recovery`, {
        expires_in_minutes: 30,
        reset_mfa: false,
      });
      const recoverToken = recovery.payload.token;
      await ctx.page.locator("#recover-details summary").click();
      const recover = ctx.page.locator("#recover-form");
      await recover.getByLabel("Recovery code").fill(groupedToken(recoverToken));
      await recover.getByLabel("New password", { exact: true }).fill("Recovered!Alice2");
      await recover.getByLabel("Confirm new password").fill("Recovered!Alice2");
      await ctx.capture("sign-in-recover-form");
      await recover.getByRole("button", { name: "Reset password" }).click();
      await ctx.page.locator("#recover-notice").waitFor({ state: "visible" });
      await ctx.page.getByText("Your password was reset. Sign in with the new password.").waitFor();
      await ctx.wait(550);
      await ctx.capture("sign-in-recover-result");

      const created = await admin.post("/members", {
        username: "temp.member",
        display_name: "Temp Member",
        password: "InitialPass!2026",
        roles: ["MEMBER"],
      });
      const memberId = created.payload.id || (created.payload.member && created.payload.member.id);
      if (!memberId) throw new Error("temp member id missing");
      const reset = await admin.post(`/members/${memberId}/password-reset`, { reset_mfa: true });
      const temporaryPassword = reset.payload.temporary_password;
      if (!temporaryPassword) throw new Error("temporary password missing");

      await ctx.context.clearCookies();
      await ctx.page.goto("about:blank");
      await ctx.goto("/login.html");
      const login = ctx.page.locator("#login-form");
      await login.getByLabel("Username").fill("temp.member");
      await login.getByLabel("Password").fill(temporaryPassword);
      await login.getByRole("button", { name: "Sign in" }).click();
      await ctx.page.waitForURL(/index\.html/);
      await ctx.page.getByRole("heading", { name: "Choose a new password" }).waitFor();
      const forced = ctx.page
        .locator("#app-view form")
        .filter({ has: ctx.page.getByRole("button", { name: "Save new password" }) });
      await forced.getByLabel("Temporary password").fill(temporaryPassword);
      await forced.getByLabel("New password", { exact: true }).fill("TempMember!New2026");
      await forced.getByLabel("Confirm new password").fill("TempMember!New2026");
      await ctx.capture("sign-in-first-password-change");
      await forced.getByRole("button", { name: "Save new password" }).click();
      await ctx.page.getByRole("heading", { name: "Dashboard", exact: true }).waitFor();
      await waitIdle(ctx);
    },
  },
  {
    slug: "screens-shell",
    group: "public",
    screensOnly: true,
    async run(ctx) {
      await disableRealtime(ctx);
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html");
      await dashboardReady(ctx);
      await ctx.capture("getting-started-overview");
      await ctx.capture("dashboard-overview");

      const transfer = panelByHeading(ctx, "Send DC");
      await transfer.getByLabel("Recipient username").fill("bob");
      await transfer.getByLabel("Amount", { exact: false }).fill("25.50");
      await transfer.getByLabel("Description", { exact: false }).fill("Guide demo transfer");
      await ctx.capture("wallet-send-dc-form");
      await transfer.getByRole("button", { name: "Send DC", exact: true }).click();
      const dialog = ctx.page.getByRole("dialog");
      await dialog.waitFor();
      await dialog.getByRole("button", { name: /Send 25\.50 DC/ }).click();
      await ctx.page.getByText(/Sent 25\.50 DC to bob\./).waitFor();
      await waitIdle(ctx);
      await ctx.capture("wallet-send-dc-result");

      const complaint = panelByHeading(ctx, "File a complaint");
      await complaint.getByLabel("Subject").fill("Missing item from club order");
      await complaint
        .getByLabel("Complaint")
        .fill("I ordered a club store item two weeks ago and have not received it yet. Please check the order status.");
      await ctx.capture("dashboard-complaint-form");
      await complaint.getByRole("button", { name: "Submit complaint" }).click();
      await complaint.getByText(/Complaint filed\./).waitFor();
      await ctx.capture("dashboard-complaint-result");
    },
  },
  {
    slug: "screens-money",
    group: "public",
    screensOnly: true,
    async run(ctx) {
      await disableRealtime(ctx);
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const assets = await admin.get("/assets?limit=200");
      const assetItems = assets.payload.items || [];
      const asset = assetItems.find((item) => item.status === "IN_INVENTORY") || assetItems[0];
      if (!asset) throw new Error("no seeded asset for shop item");
      await admin.post("/shop/items", {
        asset_id: asset.id,
        title: "Guide demo keyboard",
        description: "Club-owned mechanical keyboard used for the guide demo.",
        condition: "USED_GOOD",
        price_minor: 1500,
        quantity: 1,
      });
      const extraAsset = await admin.post("/assets", {
        name: "USB-C travel hub",
        description: "Compact USB-C hub kept for club room use.",
        category: "Computer hardware",
        condition_grade: "NEW_OPEN_BOX",
        quantity: 2,
        custodian: "Club Administrator",
        location: "Club room cabinet B",
        fair_market_value_usd_cents: 3000,
        liquidation_value_usd_cents: 1800,
      });
      const extraAssetId =
        (extraAsset.payload.asset && extraAsset.payload.asset.id) ||
        extraAsset.payload.asset_id ||
        extraAsset.payload.id;
      if (!extraAssetId) throw new Error("extra asset id missing");
      await admin.post("/shop/items", {
        asset_id: extraAssetId,
        title: "Spare USB-C hub",
        description: "Compact USB-C hub kept for club room use.",
        condition: "NEW_OPEN_BOX",
        price_minor: 900,
        quantity: 2,
      });
      const cards = await admin.get("/archive/cards?limit=200");
      const items = cards.payload.items || [];
      const card =
        items.find((item) => item.code === "atl-composition") ||
        items.find((item) => item.print_eligible === true) ||
        items[0];
      if (!card) throw new Error("no card available for print edition");
      const edition = await admin.post("/print/editions", {
        card_definition_id: card.id,
        code: "guide-demo-print",
        name: "Guide demo print",
        price_minor: 1000,
        quantity_limit: 2,
        design: { trimmed_mm: "63x88", bleed_mm: 3, orientation: "PORTRAIT", raster_dpi: 300 },
      });
      const editionId = edition.payload.id || (edition.payload.edition && edition.payload.edition.id);
      if (!editionId) throw new Error("print edition id missing");
      await admin.post(`/print/editions/${editionId}/status`, {
        status: "ACTIVE",
        authorization_reference: "GUIDE-DEMO",
      });

      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#wallet");
      await ctx.page.getByRole("heading", { name: "Wallet", exact: true }).waitFor();
      await waitIdle(ctx);
      await ctx.capture("wallet-overview");
      const convert = panelByHeading(ctx, "Convert DC to XP");
      await convert.getByLabel("DC amount").fill("25");
      await convert.getByRole("button", { name: "Get quote" }).click();
      await convert.getByRole("button", { name: "Confirm conversion" }).waitFor();
      await waitIdle(ctx);
      await ctx.capture("wallet-convert-quote");
      await convert.getByRole("button", { name: "Confirm conversion" }).click();
      await ctx.page.getByText(/Converted 25\.00 DC/).waitFor();
      await waitIdle(ctx);
      await ctx.capture("wallet-convert-result");

      await openMarket(ctx);
      await ctx.capture("markets-overview");
      const buy = panelByHeading(ctx, "Buy units");
      await buy.getByLabel("Price").fill("9.00");
      await buy.getByLabel("Quantity").fill("2");
      await ctx.capture("markets-order-form");
      await buy.getByRole("button", { name: "Place buy order" }).click();
      await waitIdle(ctx);
      await buy.getByText("Order placed.").waitFor();
      await ctx.capture("markets-order-result");

      const account = panelByHeading(ctx, "Your position");
      async function placeResting(price) {
        await buy.getByLabel("Price").fill(price);
        await buy.getByLabel("Quantity").fill("1");
        await buy.getByRole("button", { name: "Place buy order" }).click();
        await waitIdle(ctx);
        await ctx.page.waitForFunction(() => {
          const input = document.querySelector('#app-view input[name="price"]');
          return !!input && input.value === "";
        });
      }
      await placeResting("1.00");
      await account.getByRole("button", { name: /Cancel order/ }).first().waitFor();
      await placeResting("1.50");
      await account.getByRole("button", { name: /Cancel order/ }).nth(1).waitFor();
      await account.getByRole("button", { name: /Cancel order/ }).first().click();
      const cancelDialog = ctx.page.getByRole("dialog");
      await cancelDialog.waitFor();
      await cancelDialog.getByRole("button", { name: "Cancel order", exact: true }).click();
      await ctx.page.getByText("Order cancelled.").waitFor();
      await waitIdle(ctx);
      await ctx.capture("markets-cancel-order");

      await switchUser(ctx, "admin");
      await openMarket(ctx);
      await ctx.page.getByRole("heading", { name: "Treasury order" }).waitFor();
      const treasuryForm = panelByHeading(ctx, "Treasury order");
      await treasuryForm.getByLabel("Price").fill("9.50");
      await treasuryForm.getByLabel("Quantity").fill("5");
      const allocationForm = panelByHeading(ctx, "Allocate market units");
      await allocationForm.getByLabel("Member username").fill("alice");
      await allocationForm.getByLabel("Quantity").fill("1");
      await ctx.capture("markets-treasury-order");

      await switchUser(ctx, "alice");
      await ctx.goto("/index.html#treasury");
      await ctx.page.getByRole("heading", { name: "Treasury", exact: true }).waitFor();
      await waitIdle(ctx);
      await ctx.page.getByRole("cell", { name: "Guide demo keyboard", exact: true }).waitFor();
      await ctx.capture("treasury-overview");
      const shop = panelByHeading(ctx, "Club shop");
      const itemSelect = shop.getByLabel("Item");
      await itemSelect.locator("option", { hasText: "Guide demo keyboard" }).first().waitFor({ state: "attached" });
      await itemSelect.selectOption({ label: "Guide demo keyboard (15.00 DC)" });
      await shop.getByLabel("Quantity").fill("1");
      await clickAndWait(ctx, shop.getByRole("button", { name: "Place order" }), /\/api\/v1\/shop\/items\/\d+\/orders$/);
      await ctx.openTab("My orders");
      await ctx.page.getByRole("heading", { name: "Shop orders" }).waitFor();
      await ctx.page.getByRole("cell", { name: "Reserved", exact: true }).first().waitFor();
      await waitIdle(ctx);
      await ctx.capture("treasury-order-result");

      await ctx.openTab("Requests");
      await ctx.page.getByRole("heading", { name: "Member procurement requests" }).waitFor();
      await waitIdle(ctx);
      const requestForm = ctx.page
        .locator("#app-view form")
        .filter({ has: ctx.page.getByRole("button", { name: "Submit request" }) });
      await requestForm.getByLabel("Item").fill("Spare USB-C cables");
      await requestForm
        .getByLabel("Why it helps")
        .fill("Replace frayed cables in the club room so members can charge laptops during sessions.");
      await requestForm.getByLabel("Estimated USD cost").fill("18.50");
      await ctx.capture("treasury-request-form");
      await clickAndWait(
        ctx,
        requestForm.getByRole("button", { name: "Submit request" }),
        /\/api\/v1\/treasury\/requests$/,
      );
      await ctx.page.getByRole("cell", { name: "Spare USB-C cables", exact: true }).waitFor();

      await switchUser(ctx, "admin");
      await ctx.goto("/index.html#treasury");
      await ctx.page.getByRole("heading", { name: "Treasury", exact: true }).waitFor();
      await waitIdle(ctx);
      await ctx.openTab("Procurement");
      await ctx.page.getByRole("heading", { name: "Procurement", exact: true }).waitFor();
      await waitIdle(ctx);
      const supplierForm = ctx.page
        .locator("#app-view form")
        .filter({ has: ctx.page.getByRole("button", { name: "Add supplier" }) });
      await supplierForm.getByLabel("Supplier name").fill("Northwind Parts");
      await supplierForm.getByLabel("Contact").fill("orders@northwind.example");
      await supplierForm.getByRole("button", { name: "Add supplier" }).click();
      await ctx.page.getByText("Supplier recorded.").waitFor();
      await waitIdle(ctx);
      const proposalForm = ctx.page
        .locator("#app-view form")
        .filter({ has: ctx.page.getByRole("button", { name: "Submit proposal" }) });
      await proposalForm
        .getByLabel("Supplier")
        .locator("option", { hasText: "Northwind Parts" })
        .waitFor({ state: "attached" });
      await proposalForm.getByLabel("Category").selectOption("EQUIPMENT");
      await proposalForm.getByLabel("Supplier").selectOption({ label: "Northwind Parts" });
      await proposalForm.getByLabel("Item").fill("USB-C dock");
      await proposalForm.getByLabel("Description").fill("Docking station for the club room workstation.");
      await proposalForm.getByLabel("Quantity").fill("2");
      await proposalForm.getByLabel("Estimated USD cost").fill("49.00");
      await proposalForm.getByRole("button", { name: "Submit proposal" }).click();
      await ctx.page.getByText("Procurement proposal submitted.").waitFor();
      await waitIdle(ctx);
      const actionForm = ctx.page
        .locator("#app-view form")
        .filter({ has: ctx.page.getByRole("button", { name: "Apply action" }) });
      await actionForm.getByLabel("Action").selectOption("APPROVE");
      await actionForm.getByLabel("Reason").fill("Club room needs a second docking station.");
      await actionForm.getByRole("button", { name: "Apply action" }).click();
      await ctx.page.getByText("Procurement updated.").waitFor();
      await waitIdle(ctx);
      await ctx.page.getByRole("cell", { name: "Approved", exact: true }).waitFor();
      await ctx.capture("treasury-admin-procurement");

      await ctx.openTab("Manage shop");
      await ctx.page.getByRole("heading", { name: "Manage shop inventory" }).waitFor();
      await ctx.page.locator('#app-view select[name="asset_id"] option').nth(1).waitFor({ state: "attached" });
      await ctx.page.getByRole("cell", { name: "Spare USB-C hub", exact: true }).first().waitFor();
      await waitIdle(ctx);
      await ctx.capture("treasury-admin-manage");

      await switchUser(ctx, "alice");
      await ctx.goto("/index.html#printing");
      await ctx.page.getByRole("heading", { name: "Printing", exact: true }).waitFor();
      await waitIdle(ctx);
      await ctx.page.getByRole("cell", { name: "Guide demo print", exact: true }).waitFor();
      await ctx.capture("printing-overview");
      const editionSelect = ctx.page.locator('#app-view select[name="edition_id"]');
      const address = ctx.page.locator('#app-view textarea[name="delivery_address"]');
      async function submitPrint() {
        await editionSelect
          .locator("option", { hasText: "Guide demo print" })
          .waitFor({ state: "attached" });
        await editionSelect.selectOption({ label: "Guide demo print" });
        await address.fill("Club room, front shelf, example club");
        await clickAndWait(
          ctx,
          ctx.page.getByRole("button", { name: "Submit print order" }),
          /\/api\/v1\/print\/editions\/\d+\/orders$/,
        );
        await editionSelect
          .locator("option", { hasText: "Guide demo print" })
          .waitFor({ state: "attached" });
      }
      await submitPrint();
      await submitPrint();
      const printOrders = await admin.get("/print/orders?limit=100");
      const mine = (printOrders.payload.items || []).filter((item) => item.username === "alice");
      if (mine.length < 2) throw new Error("expected two print orders for alice, got " + mine.length);
      const deliverId = mine[0].id;
      await admin.post(`/print/orders/${deliverId}/approve`);
      await admin.post(`/print/orders/${deliverId}/batch`, { batch_code: "GUIDE-2026-01" });
      await admin.post(`/print/orders/${deliverId}/ready`);
      await admin.post(`/print/orders/${deliverId}/deliver`, { note: "Handed over at the club room." });

      await ctx.openTab("My print orders");
      await ctx.page.getByRole("heading", { name: "Print orders", exact: true }).waitFor();
      await ctx.page.getByRole("cell", { name: "Delivered", exact: true }).waitFor();
      await ctx.page.getByRole("cell", { name: "Submitted", exact: true }).waitFor();
      await ctx.page.getByText("GUIDE-2026-01").waitFor();
      await waitIdle(ctx);
      await ctx.capture("printing-order-result");
      await ctx.page.getByRole("button", { name: "Report defect" }).first().click();
      const defectDialog = ctx.page.getByRole("dialog");
      await defectDialog.waitFor();
      await defectDialog
        .getByLabel("What is wrong with the card")
        .fill("The top edge of the card arrived bent and the title is smudged.");
      await ctx.wait(550);
      await ctx.capture("printing-defect-report", { fullPage: false });
      await clickAndWait(
        ctx,
        defectDialog.getByRole("button", { name: "Submit defect report" }),
        /\/api\/v1\/print\/orders\/\d+\/reprint$/,
      );

      await switchUser(ctx, "admin");
      await ctx.goto("/index.html#printing");
      await ctx.page.getByRole("heading", { name: "Printing", exact: true }).waitFor();
      await waitIdle(ctx);
      await ctx.openTab("Manage");
      await ctx.page.getByRole("heading", { name: "Manage print editions" }).waitFor();
      await ctx.page.locator('#app-view select[name="order_id"] option').first().waitFor({ state: "attached" });
      await ctx.page.locator('#app-view select[name="card_definition_id"] option').first().waitFor({ state: "attached" });
      await ctx.page.locator('#app-view select[name="edition_id"] option').first().waitFor({ state: "attached" });
      await waitIdle(ctx);
      await ctx.capture("printing-admin-manage");
    },
  },
  {
    slug: "screens-work-extra",
    group: "public",
    screensOnly: true,
    async run(ctx) {
      await disableRealtime(ctx);
      const alice = await apiLogin(ctx.baseURL, "alice");
      await alice.post("/services/listings", {
        title: "Review a small patch",
        scope: "Review one small code patch and explain any problems clearly.",
        deliverable: "A short written review with concrete suggestions.",
        completion_conditions: "The buyer confirms the review covers the patch and questions.",
        price_minor: 5000,
        policy_attested: true,
      });
      await ctx.loginQuietly("bob");
      await ctx.goto("/index.html#services");
      await ctx.page.getByRole("heading", { name: "Service marketplace" }).waitFor();
      await waitIdle(ctx);
      await ctx.capture("services-overview");

      const offerForm = ctx.page
        .locator("#app-view form")
        .filter({ has: ctx.page.getByRole("button", { name: "Publish service" }) });
      await offerForm.getByLabel("Title").fill("Design a one-page study guide");
      await offerForm
        .getByLabel("Scope")
        .fill("Lay out a one-page study guide for the club's accounting basics session.");
      await offerForm
        .getByLabel("Deliverable")
        .fill("A print-ready one-page study guide in the club template.");
      await offerForm
        .getByLabel("Completion conditions")
        .fill("The club room committee confirms the guide is accurate and ready to print.");
      await offerForm.getByLabel("Price in DC").fill("40");
      await offerForm.getByLabel("Policy attestation").check();
      await ctx.capture("services-offer-form");
      await offerForm.getByRole("button", { name: "Publish service" }).click();
      await ctx.page.getByText("Service listing published.").waitFor();
      await waitIdle(ctx);

      const listings = panelByHeading(ctx, "Listings");
      const aliceRow = listings.getByRole("row", { name: /Review a small patch/ });
      await aliceRow.getByRole("button", { name: "Order" }).click();
      const orderDialog = ctx.page.getByRole("dialog");
      await orderDialog.waitFor();
      await orderDialog.getByRole("button", { name: "Order service" }).click();
      await ctx.page.getByText("Order placed and DC held in escrow.").waitFor();
      await waitIdle(ctx);
      const orders = panelByHeading(ctx, "Orders");
      await orders.getByRole("cell", { name: "Held", exact: true }).waitFor();
      await ctx.capture("services-order-result");

      await orders.getByRole("button", { name: "Dispute" }).first().click();
      const disputeDialog = ctx.page.getByRole("dialog");
      await disputeDialog.waitFor();
      await disputeDialog
        .getByLabel("What went wrong")
        .fill("The provider never delivered the review after two weeks.");
      await ctx.wait(550);
      await ctx.capture("services-dispute-form", { fullPage: false });
      await disputeDialog.getByRole("button", { name: "Open dispute" }).click();
      await ctx.page.getByText("Dispute opened.").waitFor();
      await waitIdle(ctx);
      await orders.getByRole("cell", { name: "Disputed", exact: true }).waitFor();

      await switchUser(ctx, "admin");
      await ctx.goto("/index.html#services");
      await ctx.page.getByRole("heading", { name: "Service marketplace" }).waitFor();
      await waitIdle(ctx);
      const adminOrders = panelByHeading(ctx, "Orders");
      await adminOrders.getByRole("cell", { name: "Disputed", exact: true }).waitFor();
      await adminOrders.getByRole("button", { name: "Release" }).waitFor();
      await adminOrders.getByRole("button", { name: "Refund" }).waitFor();
      await waitIdle(ctx);
      await ctx.capture("services-admin-resolve");
    },
  },
  {
    slug: "screens-account",
    group: "public",
    screensOnly: true,
    async run(ctx) {
      await disableRealtime(ctx);
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const members = await admin.get("/members?limit=100");
      const alice = (members.payload.items || []).find((item) => item.username === "alice");
      if (!alice) throw new Error("alice not found");
      await admin.post("/profiles/mastery", {
        member_id: alice.id,
        track_code: "programming",
        stage: 2,
        evidence: "Reviewed the member's patch review, tests, and written explanation.",
      });
      const aliceApi = await apiLogin(ctx.baseURL, "alice");
      const pullResponse = await fetch(ctx.baseURL + "/api/v1/archive/pulls", {
        method: "POST",
        headers: {
          Accept: "application/json",
          "Content-Type": "application/json",
          Cookie: aliceApi.cookie,
          "X-CSRF-Token": aliceApi.csrf,
          "X-CSRFToken": aliceApi.csrf,
          "Idempotency-Key": "screens-account-pull-" + randomUUID(),
        },
        body: JSON.stringify({ batch_size: 1 }),
      });
      if (!pullResponse.ok) {
        throw new Error("archive pull failed: " + pullResponse.status + " " + (await pullResponse.text()));
      }
      await admin.post("/archive/achievements/BUG_HUNTER/grant", {
        username: "alice",
        evidence: "Found and documented a defect in the attendance form.",
      });
      await admin.post(`/members/${alice.id}/recovery`, {
        expires_in_minutes: 30,
        reset_mfa: false,
      });

      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#profile");
      await ctx.page.getByRole("heading", { name: "Profile", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Your details" }).waitFor();
      await ctx.page.getByRole("heading", { name: "Verified contribution leaderboard" }).waitFor();
      await waitIdle(ctx);
      await ctx.capture("profile-overview");

      const details = panelByHeading(ctx, "Your details");
      await details.getByLabel("Biography").fill("Learning accounting and governance with the DevCoin club.");
      await details.getByLabel("Visibility").selectOption("MEMBERS");
      await details.getByLabel("Show accepted contributions").check();
      await details.getByLabel("Show collection").check();
      await details.getByLabel("Show achievements").check();
      await details.getByLabel("Selected mastery tracks").selectOption(["programming"]);
      await details.getByRole("button", { name: "Save profile" }).click();
      await ctx.page.getByText("Profile saved.").waitFor();
      await waitIdle(ctx);
      await ctx.capture("profile-edit-result");

      await ctx.page.goto("about:blank");
      await ctx.goto("/index.html#profile");
      await ctx.page.getByRole("heading", { name: "Profile", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Your details" }).waitFor();
      await ctx.page.getByRole("cell", { name: "Alice Chen", exact: true }).waitFor();
      await waitIdle(ctx);
      const lookup = panelByHeading(ctx, "Member profiles");
      await lookup.getByLabel("Username").fill("alice");
      await lookup.getByRole("button", { name: "View profile" }).click();
      await lookup.getByRole("heading", { name: "Alice Chen" }).waitFor();
      await lookup.getByRole("heading", { name: "Mastery" }).waitFor();
      await lookup.getByRole("heading", { name: "Collection" }).waitFor();
      await lookup.getByRole("heading", { name: "Achievements" }).waitFor();
      await waitIdle(ctx);
      await ctx.capture("profile-lookup-result");

      await ctx.goto("/index.html#notifications");
      await ctx.page.getByRole("heading", { name: "Notifications", exact: true }).waitFor();
      await waitIdle(ctx);
      await ctx.page.locator(".notification-row.unread").first().waitFor();
      await ctx.capture("notifications-overview");
      const unreadBefore = await ctx.page.locator(".notification-row.unread").count();
      await ctx.page.getByRole("button", { name: "Mark read" }).first().click();
      await waitIdle(ctx);
      await ctx.page.waitForFunction(
        (previous) => document.querySelectorAll(".notification-row.unread").length < previous,
        unreadBefore,
      );
      await ctx.capture("notifications-read-result");

      await ctx.goto("/index.html#settings");
      await ctx.page.getByRole("heading", { name: "Security and privacy" }).waitFor();
      await ctx.page.getByRole("heading", { name: "Account security" }).waitFor();
      await ctx.page.getByRole("heading", { name: "Export your data" }).waitFor();
      await waitIdle(ctx);
      await ctx.capture("security-overview");
      const accountPanel = panelByHeading(ctx, "Account security");
      await accountPanel.getByLabel("Current password", { exact: true }).fill(PASSWORDS.alice);
      await accountPanel.getByRole("button", { name: "Start MFA enrollment" }).click();
      await ctx.page.getByRole("heading", { name: "Complete MFA enrollment" }).waitFor();
      await waitIdle(ctx);
      await ctx.capture("security-mfa-enroll");
      const secret = await ctx.page.locator("#app-view").evaluate((root) => {
        const walker = document.createTreeWalker(root, NodeFilter.SHOW_TEXT);
        let node;
        while ((node = walker.nextNode())) {
          const text = (node.textContent || "").trim();
          if (/^[A-Z2-7]{16,}$/.test(text)) return text;
        }
        return "";
      });
      if (!secret) throw new Error("MFA secret not found in enrollment panel");
      const confirmForm = ctx.page
        .locator("#app-view form")
        .filter({ has: ctx.page.getByRole("button", { name: "Confirm MFA" }) });
      await confirmForm.getByLabel("Authenticator code").fill(totp(secret));
      const mfaResponse = ctx.page.waitForResponse(
        (response) => response.url().endsWith("/api/v1/auth/mfa/confirm") && response.request().method() === "POST",
      );
      await confirmForm.getByRole("button", { name: "Confirm MFA" }).click();
      const mfaResult = await mfaResponse;
      if (mfaResult.status() !== 200 && mfaResult.status() !== 201) {
        throw new Error("MFA confirm failed: " + mfaResult.status());
      }
      await waitIdle(ctx);
      await ctx.page.getByText("MFA enabled.").waitFor();

      await switchUser(ctx, "bob");
      await ctx.goto("/index.html#settings");
      await ctx.page.getByRole("heading", { name: "Security and privacy" }).waitFor();
      await waitIdle(ctx);
      const passwordPanel = panelByHeading(ctx, "Change password");
      await passwordPanel.getByLabel("Current password", { exact: true }).fill(PASSWORDS.bob);
      await passwordPanel.getByLabel("New password", { exact: true }).fill("DemoPass!Bob2");
      await passwordPanel.getByLabel("Confirm new password", { exact: true }).fill("DemoPass!Bob2");
      await passwordPanel.getByRole("button", { name: "Change password" }).click();
      await passwordPanel.getByText("Password changed.").waitFor();
      await waitIdle(ctx);
      await ctx.capture("security-password-result");

      await switchUser(ctx, "admin");
      await ctx.goto("/index.html#profile");
      await ctx.page.getByRole("heading", { name: "Profile", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Award mastery" }).waitFor();
      const award = panelByHeading(ctx, "Award mastery");
      await award.locator('select[name="member_id"] option').nth(1).waitFor({ state: "attached" });
      await award.getByLabel("Member").selectOption({ label: "Bob Ramos (bob)" });
      await award.getByLabel("Track").selectOption("web-development");
      await award.getByLabel("Stage").selectOption("2");
      await award
        .getByLabel("Evidence")
        .fill("Reviewed the member's accessible study guide, layout notes, and browser checks.");
      await ctx.capture("profile-mastery-award");
      const awardResponse = ctx.page.waitForResponse(
        (response) => response.url().endsWith("/api/v1/profiles/mastery") && response.request().method() === "POST",
      );
      await award.getByRole("button", { name: "Award stage" }).click();
      const awardResult = await awardResponse;
      if (awardResult.status() !== 200 && awardResult.status() !== 201) {
        throw new Error("mastery award failed: " + awardResult.status());
      }
      await waitIdle(ctx);
      await award.locator('select[name="member_id"] option').nth(1).waitFor({ state: "attached" });
    },
  },
];
