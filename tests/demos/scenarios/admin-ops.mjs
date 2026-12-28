import crypto from "node:crypto";
import { apiLogin, ensureVerifiedMfa } from "../harness.mjs";

function isoInDays(days) {
  return new Date(Date.now() + days * 86400000).toISOString().replace(/\.\d{3}Z$/, "Z");
}

function localDateTime(hoursAhead) {
  const date = new Date(Date.now() + hoursAhead * 3600000);
  const pad = (value) => String(value).padStart(2, "0");
  return `${date.getFullYear()}-${pad(date.getMonth() + 1)}-${pad(date.getDate())}T${pad(date.getHours())}:${pad(date.getMinutes())}`;
}

async function verifiedSession(ctx, username) {
  const client = await ensureVerifiedMfa(ctx.baseURL, username);
  const entry = client.cookie.split("; ").find((value) => value.startsWith("dcms_session="));
  if (!entry) throw new Error("no session cookie for " + username);
  await ctx.context.addCookies([
    { name: "dcms_session", value: entry.slice("dcms_session=".length), url: ctx.baseURL },
  ]);
  return client;
}

function panelOf(ctx, heading) {
  return ctx.page
    .locator("#app-view")
    .getByRole("heading", { name: heading, exact: true })
    .first()
    .locator("xpath=ancestor::div[contains(concat(' ', normalize-space(@class), ' '), ' panel ')][1]");
}

function formOf(ctx, buttonName) {
  return ctx.page
    .locator("#app-view form")
    .filter({ has: ctx.page.getByRole("button", { name: buttonName, exact: true }) })
    .first();
}

async function focusOn(locator) {
  await locator.evaluate((node) => window.DCMSDemo.focus(node));
}

async function optionIndexContaining(select, text, timeout = 8000) {
  const deadline = Date.now() + timeout;
  let labels = [];
  while (Date.now() < deadline) {
    labels = await select.locator("option").allTextContents();
    const index = labels.findIndex((label) => label.includes(text));
    if (index >= 0) return index;
    await new Promise((resolve) => setTimeout(resolve, 150));
  }
  throw new Error(`option containing "${text}" not found in: ${labels.join(" | ")}`);
}

async function selectContaining(select, text) {
  const index = await optionIndexContaining(select, text);
  await select.selectOption({ index });
}

async function rawPost(client, path, body, headers) {
  const response = await fetch(client.baseURL + "/api/v1" + path, {
    method: "POST",
    headers: {
      Accept: "application/json",
      "Content-Type": "application/json",
      Cookie: client.cookie,
      "X-CSRF-Token": client.csrf,
      "X-CSRFToken": client.csrf,
      ...headers,
    },
    body: JSON.stringify(body),
  });
  const text = await response.text();
  let payload = null;
  try {
    payload = text ? JSON.parse(text) : null;
  } catch {
    payload = text;
  }
  if (response.status !== 200 && response.status !== 201) {
    throw new Error(`POST ${path} returned ${response.status}: ${text}`);
  }
  return payload;
}

async function postWithIdempotency(client, path, body) {
  return rawPost(client, path, body, { "Idempotency-Key": crypto.randomUUID() });
}

async function uploadEvidence(client, filename, content) {
  const bytes = Buffer.from(content, "utf8");
  const created = await client.post(
    "/evidence/uploads",
    {
      filename,
      content_type: "text/plain",
      category: "DOCUMENT",
      visibility: "PRIVATE",
      association_type: "GENERAL",
      expected_size: bytes.length,
      chunk_size: 65536,
    },
    [201],
  );
  const uploadId = created.payload.upload_id;
  const response = await fetch(
    `${client.baseURL}/api/v1/evidence/uploads/${uploadId}/chunks`,
    {
      method: "PUT",
      headers: {
        Accept: "application/json",
        Cookie: client.cookie,
        "X-CSRF-Token": client.csrf,
        "X-CSRFToken": client.csrf,
        "Content-Type": "application/octet-stream",
        "X-DCMS-Chunk-Index": "0",
      },
      body: bytes,
    },
  );
  if (response.status !== 200) {
    throw new Error(`evidence chunk upload returned ${response.status}: ${await response.text()}`);
  }
  const completed = await client.post(
    `/evidence/uploads/${uploadId}/complete`,
    {},
    [201],
  );
  if (completed.payload.status !== "QUARANTINED") {
    throw new Error("evidence upload was not quarantined");
  }
  return completed.payload;
}

export const adminOpsScenarios = [
  {
    slug: "admin-evidence-review",
    group: "admin",
    title: "Review quarantined evidence",
    async run(ctx) {
      const alice = await apiLogin(ctx.baseURL, "alice");
      await uploadEvidence(
        alice,
        "workshop-attendance-notes.txt",
        "Workshop attendance notes for the week of 12 October.\nSigned by the session lead.\n",
      );
      await uploadEvidence(
        alice,
        "badge-signin-scan.txt",
        "Scanned sign-in sheet from the workshop desk.\n",
      );
      await verifiedSession(ctx, "admin");
      await ctx.goto("/index.html#evidence");
      await ctx.page.getByRole("heading", { name: "Evidence", exact: true }).waitFor();
      await ctx.settle();
      await ctx.title(
        "Review quarantined evidence",
        "Uploads stay quarantined until an administrator or auditor records a decision.",
        ["Alice uploaded two evidence files from her Evidence screen."],
      );
      const review = panelOf(ctx, "Evidence review");
      const evidenceSelect = review.getByLabel("Evidence");
      await optionIndexContaining(evidenceSelect, "workshop-attendance-notes.txt from alice");

      await ctx.step("1", "Choose a quarantined file, then set a decision and reason.");
      await selectContaining(evidenceSelect, "workshop-attendance-notes.txt from alice");
      await review.getByLabel("Decision").selectOption("INSUFFICIENT");
      await review
        .getByLabel("Reason")
        .fill("The notes list attendance but not the session date or the lead signature.");
      await focusOn(review);
      await ctx.wait(1100);
      await ctx.capture("admin-evidence-review");
      await ctx.clearFocus();

      await ctx.step("2", "Select Record review to save the decision.");
      await review.getByRole("button", { name: "Record review", exact: true }).click();
      await ctx.page
        .locator("#app-view table tbody tr")
        .filter({ hasText: "workshop-attendance-notes.txt" })
        .getByText("Insufficient", { exact: true })
        .waitFor();
      await ctx.settle();
      await focusOn(panelOf(ctx, "Evidence review"));
      await ctx.wait(1600);
      await ctx.clearFocus();

      await ctx.step("3", "Review the second file as Verified so it can be used.");
      await selectContaining(evidenceSelect, "badge-signin-scan.txt from alice");
      await review.getByLabel("Decision").selectOption("VERIFIED");
      await ctx.wait(600);
      await review.getByRole("button", { name: "Record review", exact: true }).click();
      await review.getByText("No evidence is waiting for review.").waitFor();
      await ctx.settle();
      await ctx.page
        .locator("#app-view table tbody tr")
        .filter({ hasText: "badge-signin-scan.txt" })
        .getByText("Verified", { exact: true })
        .waitFor();
      await focusOn(ctx.page.locator("#app-view table").first());
      await ctx.wait(1800);
      await ctx.clearFocus();
      await ctx.poster();
      await ctx.end("Evidence reviewed", [
        "Attendance notes were marked Insufficient with a reason.",
        "The sign-in scan was Verified and is now usable under its visibility.",
      ]);
    },
  },
  {
    slug: "admin-bounty-review",
    group: "admin",
    title: "Review a bounty submission and record a defence",
    async run(ctx) {
      const admin = await verifiedSession(ctx, "admin");
      const proposals = await admin.get("/governance/proposals?status=APPROVED");
      const envelope = (proposals.payload.items || []).find(
        (item) => item.kind === "ISSUANCE_ENVELOPE",
      );
      if (!envelope) throw new Error("approved reward envelope not found");
      const created = await admin.post(
        "/bounties",
        {
          title: "Document the club shop checkout flow",
          description:
            "Write a short guide that walks a new member through reserving a club shop item and collecting it.",
          objective: "Explain each step from placing a shop order to confirming delivery.",
          deliverables: "A markdown guide and a short checklist.",
          acceptance_criteria:
            "Every step matches the account page and the checkout rules are stated correctly.",
          category: "EDUCATION",
          difficulty: "STANDARD",
          reward_min: 5000,
          reward_max: 5000,
          deadline: isoInDays(7),
          reviewer_username: "evaluator1",
          envelope_id: envelope.id,
        },
        [200, 201],
      );
      const bounty = created.payload.bounty || created.payload;
      const bountyId = bounty.id;
      if (!bountyId) throw new Error("bounty id missing from create response");
      const alice = await apiLogin(ctx.baseURL, "alice");
      const walletsBefore = await alice.get("/wallets");
      const balanceBefore = Number(walletsBefore.payload.items[0].balance);
      await alice.post(`/bounties/${bountyId}/claim`, null, [200, 201]);
      const submitted = await alice.post(
        `/bounties/${bountyId}/submissions`,
        {
          content:
            "The guide walks through choosing a shop item, reserving it with DC, checking the order under My orders, confirming delivery, and opening a dispute when something is wrong. It ends with a checklist for treasury staff.",
        },
        [200, 201],
      );
      const submissionId =
        submitted.payload.submission_id ||
        submitted.payload.id ||
        (submitted.payload.submission && submitted.payload.submission.id);
      if (!submissionId) throw new Error("submission id missing from submit response");

      await verifiedSession(ctx, "evaluator1");
      await ctx.goto("/index.html#bounties");
      await ctx.page.getByRole("heading", { name: "Bounties", exact: true }).first().waitFor();
      await ctx.settle();
      await ctx.title(
        "Review a bounty submission",
        "Record a defence check, score the work, and accept the submission.",
        ["Evaluator One is the assigned reviewer for this bounty."],
      );

      const viewBounty = async () => {
        const row = ctx.page
          .locator("#app-view table tbody tr")
          .filter({ hasText: "Document the club shop checkout flow" })
          .first();
        await row.getByRole("button", { name: /^View bounty/ }).click();
        await ctx.page
          .getByRole("heading", { name: "Document the club shop checkout flow", exact: true })
          .waitFor();
        await ctx.settle();
      };

      await ctx.step("1", "Open the bounty and schedule a defence for the submission.");
      await viewBounty();
      const defencePanel = panelOf(ctx, "Demonstrations and defences");
      const scheduleForm = defencePanel
        .locator("form")
        .filter({ has: ctx.page.getByRole("button", { name: "Schedule defence", exact: true }) })
        .first();
      await scheduleForm.getByLabel("Submission id").fill(submissionId);
      await scheduleForm.getByLabel("Scheduled at").fill(localDateTime(24));
      await scheduleForm.getByLabel("Mode").selectOption("REMOTE");
      await scheduleForm.getByLabel("Notes").fill("Join the remote review room to walk through the guide.");
      await focusOn(scheduleForm);
      await ctx.wait(900);
      await scheduleForm.getByRole("button", { name: "Schedule defence", exact: true }).click();
      await defencePanel.getByText("Defence scheduled.", { exact: true }).waitFor();
      await ctx.settle();
      await ctx.clearFocus();

      await ctx.step("2", "Ask the participant a defence question.");
      let block = defencePanel
        .locator(".panel")
        .filter({ hasText: "Document the club shop checkout flow" })
        .first();
      await block.getByRole("button", { name: "Ask question", exact: true }).click();
      const questionDialog = ctx.page.getByRole("dialog");
      await questionDialog.getByLabel("Question for the participant").fill(
        "Explain how you verified the checkout flow end to end.",
      );
      await questionDialog.getByRole("button", { name: "Add question", exact: true }).click();
      await defencePanel.getByText("Question added.", { exact: true }).waitFor();
      await ctx.settle();

      const defences = await alice.get("/defences");
      const defence = (defences.payload.items || []).find(
        (item) => item.submission_id === submissionId,
      );
      if (!defence) throw new Error("defence not found for participant");
      await alice.post(`/defences/${defence.id}/responses`, {
        question_id: defence.questions[0].id,
        response:
          "I placed a test order, confirmed the stock was reserved, checked the wallet debit matched the listing price, and confirmed delivery in My orders.",
      });
      await ctx.wait(1000);

      await ctx.openSection("Dashboard");
      await ctx.openSection("Bounties");
      await ctx.page.getByRole("heading", { name: "Bounties", exact: true }).first().waitFor();
      await ctx.settle();
      await viewBounty();
      const defencePanelReloaded = panelOf(ctx, "Demonstrations and defences");
      block = defencePanelReloaded
        .locator(".panel")
        .filter({ hasText: "Document the club shop checkout flow" })
        .first();
      await block
        .getByText("A: I placed a test order", { exact: false })
        .waitFor();

      await ctx.step("3", "Read the answer in the defence record before scoring the work.");
      await focusOn(block);
      await ctx.wait(1300);
      await ctx.capture("admin-bounty-defence");
      await ctx.clearFocus();

      await ctx.step("4", "Select Record outcome and enter the understanding score.");
      await block.getByRole("button", { name: "Record outcome", exact: true }).click();
      const outcomeDialog = ctx.page.getByRole("dialog");
      await outcomeDialog.getByLabel("Understanding score (0-100)").fill("88");
      await outcomeDialog
        .getByLabel("Outcome note")
        .fill("Alice walked through the checkout path and the test evidence.");
      await outcomeDialog.getByRole("button", { name: "Record outcome", exact: true }).click();
      await defencePanelReloaded.getByText("Defence outcome recorded.", { exact: true }).waitFor();
      await ctx.settle();
      await ctx.wait(900);
      await block.getByText("understanding score 88/100", { exact: false }).waitFor();

      await ctx.step("5", "In Review a submission, score the rubric and accept the work.");
      const review = panelOf(ctx, "Review a submission");
      await review.getByLabel("Submission").selectOption({ index: 0 });
      await review.getByLabel("Decision").selectOption("ACCEPTED");
      const rubricInputs = review.locator('input[name^="rubric_score_"]');
      const rubricCount = await rubricInputs.count();
      if (rubricCount === 0) throw new Error("rubric score inputs not found");
      const rubricScores = [90, 88, 85, 92, 86];
      for (let index = 0; index < rubricCount; index += 1) {
        await rubricInputs.nth(index).fill(String(rubricScores[index % rubricScores.length]));
      }
      await review
        .getByLabel("Comments")
        .fill("Clear walkthrough checked against the shop checkout flow.");
      await review.getByLabel("Reward amount").fill("50.00");
      await focusOn(review);
      await ctx.wait(1200);
      await ctx.capture("admin-bounty-review");
      await ctx.clearFocus();

      await ctx.step("6", "Select Submit review. Acceptance pays the reward.");
      await review.getByRole("button", { name: "Submit review", exact: true }).click();
      await ctx.page.getByText("Review submitted.", { exact: true }).waitFor();
      await ctx.settle();
      await viewBounty();
      const meta = ctx.page.locator("#app-view p.muted").filter({ hasText: "Status: Accepted" });
      await meta.waitFor();
      const walletsAfter = await alice.get("/wallets");
      const balanceAfter = Number(walletsAfter.payload.items[0].balance);
      await ctx.step("7", "The bounty is Accepted and the reward was paid to Alice.");
      await focusOn(meta.first());
      await ctx.wait(1600);
      await ctx.clearFocus();
      await ctx.poster();
      await ctx.end("Submission accepted", [
        "Defence recorded with an understanding score of 88/100.",
        "Bounty status is now Accepted.",
        "Alice's wallet balance rose from " +
          (balanceBefore / 100).toFixed(2) +
          " DC to " +
          (balanceAfter / 100).toFixed(2) +
          " DC.",
      ]);
    },
  },
  {
    slug: "admin-treasury-shop",
    group: "admin",
    title: "List club shop inventory and resolve a disputed order",
    async run(ctx) {
      const admin = await verifiedSession(ctx, "admin");
      const alice = await apiLogin(ctx.baseURL, "alice");
      await ctx.goto("/index.html#treasury");
      await ctx.page.getByRole("heading", { name: "Treasury", exact: true }).waitFor();
      await ctx.settle();
      await ctx.title(
        "Manage the club shop",
        "List club inventory for DC, then resolve a disputed member order.",
        ["Treasury admin actions require a verified second factor."],
      );

      await ctx.step("1", "Open Manage shop and describe the listing.");
      await ctx.openTab("Manage shop");
      const manage = panelOf(ctx, "Manage shop inventory");
      const listForm = formOf(ctx, "List item");
      const assetSelect = listForm.getByLabel("Asset");
      await selectContaining(assetSelect, "Keychron K2 mechanical keyboard");
      await listForm.getByLabel("Shop title").fill("Guide demo keyboard");
      await listForm
        .getByLabel("Description")
        .fill("Club-owned mechanical keyboard used for the guide demo.");
      await listForm.getByLabel("Condition").fill("USED_GOOD");
      await listForm.getByLabel("Price in DC").fill("15.00");
      await listForm.getByLabel("Quantity").fill("1");
      await focusOn(listForm);
      await ctx.wait(900);

      await ctx.step("2", "Select List item to publish the listing.");
      await listForm.getByRole("button", { name: "List item", exact: true }).click();
      await manage.getByText("Item listed.", { exact: true }).waitFor();
      await ctx.settle();
      const listingRow = ctx.page
        .locator("#app-view table tbody tr")
        .filter({ hasText: "Guide demo keyboard" });
      await listingRow.getByText("15.00 DC", { exact: true }).waitFor();
      await focusOn(manage);
      await ctx.wait(1200);
      await ctx.capture("admin-treasury-shop");
      await ctx.clearFocus();

      const items = await admin.get("/shop/items");
      const listing = (items.payload.items || []).find(
        (item) => item.title === "Guide demo keyboard",
      );
      if (!listing) throw new Error("shop listing not found after UI create");
      const order = await postWithIdempotency(
        alice,
        `/shop/items/${listing.id}/orders`,
        { quantity: 1 },
      );
      await alice.post(`/shop/orders/${order.id}/dispute`, {
        reason: "The keyboard did not arrive with the rest of the club order.",
      });
      await ctx.wait(1500);

      await ctx.step("3", "Open My orders to review the disputed order.");
      await ctx.openTab("My orders");
      const ordersPanel = panelOf(ctx, "Shop orders");
      const orderRow = ctx.page
        .locator("#app-view table tbody tr")
        .filter({ hasText: "Guide demo keyboard" });
      await orderRow.getByText("Disputed", { exact: true }).waitFor();
      await focusOn(ordersPanel);
      await ctx.wait(1200);
      await ctx.capture("admin-treasury-orders");
      await ctx.clearFocus();

      await ctx.step("4", "Select Refund, add a note, and confirm the resolution.");
      await orderRow.getByRole("button", { name: "Refund", exact: true }).click();
      const dialog = ctx.page.getByRole("dialog");
      await dialog
        .getByLabel("Resolution note (optional)")
        .fill("Keyboard returned to stock; DC refunded to Alice.");
      await dialog.getByRole("button", { name: "Refund buyer", exact: true }).click();
      await ordersPanel.getByText("Disputed order refunded.", { exact: true }).waitFor();
      await ctx.settle();
      await orderRow.getByText("Cancelled", { exact: true }).waitFor();
      await ctx.wait(900);
      const ordersTabSelected = await ctx.page
        .locator(".tab-bar")
        .getByRole("tab", { name: "My orders", exact: true })
        .getAttribute("aria-selected");
      if (ordersTabSelected !== "true") {
        await ctx.openTab("My orders");
      }
      await ctx.page
        .locator("#app-view table tbody tr")
        .filter({ hasText: "Guide demo keyboard" })
        .getByText("Cancelled", { exact: true })
        .waitFor();
      await focusOn(panelOf(ctx, "Shop orders"));
      await ctx.wait(1500);
      await ctx.clearFocus();
      await ctx.poster();
      await ctx.end("Listing added and dispute refunded", [
        "Guide demo keyboard is listed at 15.00 DC with 1 available.",
        "The disputed order was refunded and is now Cancelled.",
      ]);
    },
  },
  {
    slug: "admin-budget",
    group: "admin",
    title: "Update the procurement budget setting and read the budget",
    async run(ctx) {
      const admin = await verifiedSession(ctx, "admin");
      await ctx.goto("/index.html#admin");
      await ctx.page.getByRole("heading", { name: "Administration", exact: true }).waitFor();
      await ctx.settle();
      await ctx.title(
        "Update the procurement budget",
        "Save the organization procurement budget, then read the category budget in Treasury.",
        ["Settings changes are audited and need a verified second factor."],
      );

      await ctx.step("1", "Open Admin Settings and enter a new procurement budget in cents.");
      await ctx.openTab("Settings");
      const settings = panelOf(ctx, "Organization settings");
      const budgetInput = settings.getByLabel("Procurement budget (USD cents)");
      await budgetInput.waitFor();
      await budgetInput.fill("75000");
      await focusOn(budgetInput);
      await ctx.wait(1200);

      await ctx.step("2", "Select Save settings.");
      await settings.getByRole("button", { name: "Save settings", exact: true }).click();
      await ctx.page.getByText("Settings saved.", { exact: true }).waitFor();
      await ctx.settle();
      const savedValue = await budgetInput.inputValue();
      if (savedValue !== "75000") throw new Error("procurement budget input did not keep 75000");
      const saved = await admin.get("/admin/settings");
      if (Number(saved.payload.procurement_budget_usd_cents) !== 75000) {
        throw new Error("server did not persist the procurement budget setting");
      }
      await focusOn(budgetInput);
      await ctx.wait(1400);
      await ctx.clearFocus();

      await ctx.step("3", "Open Treasury and the Budget tab to read the procurement budget.");
      await ctx.openSection("Treasury");
      await ctx.page.getByRole("heading", { name: "Treasury", exact: true }).waitFor();
      await ctx.settle();
      await ctx.openTab("Budget");
      const budgetPanel = panelOf(ctx, "Procurement budget");
      await budgetPanel.getByText("Total remaining:", { exact: false }).waitFor();
      await ctx.settle();
      await focusOn(budgetPanel);
      await ctx.wait(1100);
      await ctx.capture("admin-treasury-budget");
      await ctx.clearFocus();
      await ctx.poster();
      await ctx.end("Procurement budget saved", [
        "The organization procurement budget is now 75000 USD cents ($750.00).",
        "Treasury Budget shows each category with committed, spent, and remaining USD.",
      ]);
    },
  },
  {
    slug: "admin-procurement",
    group: "admin",
    title: "Record a supplier, submit a proposal, and receive an order",
    async run(ctx) {
      await verifiedSession(ctx, "admin");
      await ctx.goto("/index.html#treasury");
      await ctx.page.getByRole("heading", { name: "Treasury", exact: true }).waitFor();
      await ctx.settle();
      await ctx.title(
        "Run a procurement purchase",
        "Add a supplier, submit a proposal, then approve, order, and receive it.",
        ["Received items create inventory and draw on the USD budget."],
      );

      await ctx.step("1", "Open Procurement and add a supplier.");
      await ctx.openTab("Procurement");
      const panel = panelOf(ctx, "Procurement");
      await panel.getByRole("heading", { name: "Procurement", exact: true }).waitFor();
      await ctx.settle();
      const supplierForm = formOf(ctx, "Add supplier");
      await supplierForm.getByLabel("Supplier name").fill("Northwind Components");
      await supplierForm.getByLabel("Contact").fill("orders@northwind.example");
      await focusOn(supplierForm);
      await ctx.wait(900);
      await supplierForm.getByRole("button", { name: "Add supplier", exact: true }).click();
      await panel.getByText("Supplier recorded.", { exact: true }).waitFor();
      await ctx.settle();

      await ctx.step("2", "Submit a procurement proposal for a workshop dock.");
      const proposalForm = formOf(ctx, "Submit proposal");
      await proposalForm.getByLabel("Category").selectOption("EQUIPMENT");
      await selectContaining(proposalForm.getByLabel("Supplier"), "Northwind Components");
      await proposalForm.getByLabel("Item").fill("USB-C dock for the workshop");
      await proposalForm.getByLabel("Description").fill("Dock for the club workshop bench.");
      await proposalForm.getByLabel("Quantity").fill("1");
      await proposalForm.getByLabel("Estimated USD cost").fill("45.00");
      await focusOn(proposalForm);
      await ctx.wait(900);
      await proposalForm.getByRole("button", { name: "Submit proposal", exact: true }).click();
      await panel.getByText("Procurement proposal submitted.", { exact: true }).waitFor();
      await ctx.settle();
      const proposalRow = ctx.page
        .locator("#app-view table tbody tr")
        .filter({ hasText: "USB-C dock for the workshop" });
      await proposalRow.getByText("Submitted", { exact: true }).waitFor();
      await ctx.clearFocus();

      const actionForm = formOf(ctx, "Apply action");
      const procurementSelect = actionForm.getByLabel("Procurement");
      await selectContaining(procurementSelect, "USB-C dock for the workshop");
      await actionForm.getByLabel("Action").selectOption("APPROVE");
      await actionForm.getByLabel("Reason").fill("Approved for the workshop bench.");
      await focusOn(actionForm);
      await ctx.wait(1000);
      await ctx.capture("admin-treasury-procurement");
      await ctx.clearFocus();

      await ctx.step("3", "Approve, order, and receive the proposal.");
      await actionForm.getByRole("button", { name: "Apply action", exact: true }).click();
      await proposalRow.getByText("Approved", { exact: true }).waitFor();
      await ctx.settle();
      await selectContaining(procurementSelect, "USB-C dock for the workshop");
      await actionForm.getByLabel("Action").selectOption("ORDER");
      await actionForm.getByRole("button", { name: "Apply action", exact: true }).click();
      await proposalRow.getByText("Ordered", { exact: true }).waitFor();
      await ctx.settle();

      await ctx.step("4", "Receive the order with its actual cost and receipt reference.");
      await selectContaining(procurementSelect, "USB-C dock for the workshop");
      await actionForm.getByLabel("Action").selectOption("RECEIVE");
      await actionForm.getByLabel("Actual USD cost").fill("44.50");
      await actionForm.getByLabel("Receipt reference").fill("RCPT-2026-041");
      await actionForm.getByRole("button", { name: "Apply action", exact: true }).click();
      await proposalRow.getByText("Received", { exact: true }).waitFor();
      await ctx.settle();
      await panel.getByText("Procurement updated.", { exact: true }).waitFor();
      await focusOn(panel);
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.poster();
      await ctx.end("Procurement received", [
        "Supplier Northwind Components was recorded.",
        "USB-C dock was approved, ordered, and received for $44.50.",
        "The received item was added to inventory and Equipment budget updated.",
      ]);
    },
  },
  {
    slug: "admin-printing",
    group: "admin",
    title: "Create and activate a print edition",
    async run(ctx) {
      await verifiedSession(ctx, "admin");
      await ctx.goto("/index.html#printing");
      await ctx.page.getByRole("heading", { name: "Printing", exact: true }).waitFor();
      await ctx.settle();
      await ctx.title(
        "Manage print editions",
        "Create a draft edition from a seeded card and activate production.",
        ["Activation requires an authorization reference and a verified second factor."],
      );

      await ctx.step("1", "Open Manage and fill in the draft edition form.");
      await ctx.openTab("Manage");
      const panel = panelOf(ctx, "Manage print editions");
      const createForm = formOf(ctx, "Create draft edition");
      const cardSelect = createForm.getByLabel("Card");
      await optionIndexContaining(cardSelect, "");
      await cardSelect.selectOption({ index: 0 });
      await createForm.getByLabel("Edition code").fill("guide-demo-print");
      await createForm.getByLabel("Edition name").fill("Guide demo print");
      await createForm.getByLabel("Price in DC").fill("12.00");
      await createForm.getByLabel("Quantity limit").fill("5");
      await focusOn(createForm);
      await ctx.wait(1300);

      await ctx.step("2", "Select Create draft edition.");
      await createForm.getByRole("button", { name: "Create draft edition", exact: true }).click();
      await panel.getByText("Draft print edition created.", { exact: true }).waitFor();
      await ctx.settle();
      const editionRow = ctx.page
        .locator("#app-view table tbody tr")
        .filter({ hasText: "guide-demo-print" });
      await editionRow.getByText("Draft", { exact: true }).waitFor();
      await ctx.wait(700);
      await ctx.clearFocus();

      await ctx.step("3", "Activate production with an authorization reference.");
      const statusForm = formOf(ctx, "Apply edition status");
      const editionSelect = statusForm.getByLabel("Edition");
      await selectContaining(editionSelect, "Guide demo print");
      await statusForm.getByLabel("Status").selectOption("ACTIVE");
      await statusForm.getByLabel("Authorization reference").fill("GUIDE-DEMO-2026");
      await focusOn(statusForm);
      await ctx.wait(1200);
      await statusForm.getByRole("button", { name: "Apply edition status", exact: true }).click();
      await panel.getByText("Edition status updated.", { exact: true }).waitFor();
      await editionRow.getByText("Active", { exact: true }).waitFor();
      await ctx.settle();
      await focusOn(panel);
      await ctx.wait(1800);
      await ctx.capture("admin-printing-manage");
      await ctx.clearFocus();
      await ctx.poster();
      await ctx.end("Print edition active", [
        "Draft edition guide-demo-print was created from a seeded card.",
        "Production is active with authorization reference GUIDE-DEMO-2026.",
      ]);
    },
  },
  {
    slug: "admin-assets-workspace",
    group: "admin",
    title: "Add an asset and record its lifecycle",
    screensOnly: true,
    async run(ctx) {
      await verifiedSession(ctx, "admin");
      await ctx.goto("/index.html#assets");
      await ctx.page.getByRole("heading", { name: "Assets and auctions", exact: true }).waitFor();
      await ctx.settle();

      const addPanel = panelOf(ctx, "Add an asset");
      const addForm = addPanel.locator("form").first();
      await addForm.getByLabel("Name").fill("Workshop label printer");
      await addForm
        .getByLabel("Description")
        .fill("Thermal label printer for archive card shipments.");
      await addForm.getByLabel("Category").fill("Computer hardware");
      await addForm.getByLabel("Condition grade").selectOption("LIKE_NEW");
      await addForm.getByLabel("Quantity").fill("1");
      await addForm.getByLabel("Custodian").fill("Club Administrator");
      await addForm.getByLabel("Location").fill("Club room cabinet B");
      await addForm.getByLabel("Fair market value").fill("85.00");
      await addPanel.getByRole("heading", { name: "Add an asset", exact: true }).scrollIntoViewIfNeeded();
      await ctx.wait(500);
      await ctx.capture("admin-assets-add");
      await addForm.getByRole("button", { name: "Add asset", exact: true }).click();
      await addPanel.getByText("Asset added.", { exact: true }).waitFor();
      await ctx.settle();

      await ctx.page.reload({ waitUntil: "domcontentloaded" });
      await ctx.overlayReady();
      await ctx.page.getByRole("heading", { name: "Assets and auctions", exact: true }).waitFor();
      await ctx.settle();
      const lifecycle = panelOf(ctx, "Asset lifecycle");
      const eventForm = lifecycle.locator("form").first();
      const assetSelect = eventForm.getByLabel("Asset");
      await selectContaining(assetSelect, "Workshop label printer");
      await eventForm.getByLabel("Event").selectOption("INSPECTION");
      await eventForm.getByLabel("Note", { exact: true }).fill("Quarterly condition inspection passed.");
      await eventForm.getByLabel("Evidence note").fill("Checked power, print head, and label feed.");
      await eventForm.getByRole("button", { name: "Record event", exact: true }).click();
      await lifecycle.getByText("Lifecycle event recorded.", { exact: true }).waitFor();
      await lifecycle
        .locator("table tbody tr")
        .filter({ hasText: "Quarterly condition inspection passed." })
        .waitFor();
      await ctx.settle();

      const disposalForm = lifecycle
        .locator("form")
        .filter({ has: ctx.page.getByRole("button", { name: "Propose disposal", exact: true }) })
        .first();
      await disposalForm
        .getByLabel("Disposal reason")
        .fill("Printer is beyond economical repair after workshop use.");
      await disposalForm.getByLabel("Expected proceeds in USD cents").fill("1500");
      await lifecycle.getByRole("heading", { name: "Asset lifecycle", exact: true }).scrollIntoViewIfNeeded();
      await ctx.wait(500);
      await ctx.capture("admin-assets-lifecycle");
      await disposalForm.getByRole("button", { name: "Propose disposal", exact: true }).click();
      await lifecycle.getByText("Disposal proposed.", { exact: true }).waitFor();
      await ctx.settle();
      await lifecycle
        .locator("table tbody tr")
        .filter({ hasText: "Workshop label printer" })
        .filter({ hasText: "Proposed" })
        .waitFor();
    },
  },
  {
    slug: "admin-buildlab-authoring",
    group: "admin",
    title: "Author a Build Lab scenario",
    screensOnly: true,
    async run(ctx) {
      const admin = await verifiedSession(ctx, "admin");
      const list = await admin.get("/build-lab/admin/scenarios");
      const source = (list.payload.items || [])[0];
      if (!source) throw new Error("no seeded Build Lab scenarios");
      const code = "guide-shop-checkout";
      await admin.post(
        "/build-lab/admin/scenarios",
        {
          code,
          title: "Guide: shop checkout walkthrough",
          mode: "INCIDENT",
          difficulty: "STANDARD",
          description: "Walk through a failing shop checkout flow.",
          reward_xp: 40,
          definition: source.definition,
        },
        [201],
      );
      await ctx.goto("/index.html#build-lab");
      await ctx.page.getByRole("heading", { name: "Build Lab", exact: true }).waitFor();
      await ctx.settle();
      await ctx.openTab("Author");
      await ctx.page.getByRole("heading", { name: "Scenario authoring", exact: true }).waitFor();
      const row = ctx.page
        .locator("#app-view table tbody tr")
        .filter({ hasText: code })
        .first();
      await row.waitFor();
      await row.getByRole("button", { name: "Edit", exact: true }).click();
      await ctx.page.getByText(`Editing ${code}`, { exact: false }).waitFor();
      await ctx.page.getByRole("heading", { name: "Scenario authoring", exact: true }).scrollIntoViewIfNeeded();
      await ctx.wait(500);
      await ctx.capture("admin-buildlab-author");
    },
  },
  {
    slug: "admin-atlas-authoring",
    group: "admin",
    title: "Save Atlas authoring drafts",
    screensOnly: true,
    async run(ctx) {
      await verifiedSession(ctx, "admin");
      await ctx.goto("/index.html#atlas");
      await ctx.page.getByRole("heading", { name: "Atlas", exact: true }).waitFor();
      await ctx.settle();
      const authoring = panelOf(ctx, "Atlas authoring");
      await authoring.getByRole("heading", { name: "Atlas authoring", exact: true }).waitFor();

      const regionForm = formOf(ctx, "Save region draft");
      await regionForm.getByLabel("Region code").fill("guide-ops");
      await regionForm.getByLabel("Name").fill("Guide operations");
      await regionForm
        .getByLabel("Description")
        .fill("Season used for staff guide demonstrations.");
      await regionForm.getByLabel("Sort order").fill("3");
      await regionForm.getByRole("button", { name: "Save region draft", exact: true }).click();
      await authoring.getByText("Region draft saved.", { exact: true }).waitFor();
      await authoring
        .locator("table tbody tr")
        .filter({ hasText: "guide-ops" })
        .waitFor();
      await ctx.settle();

      const challengeForm = formOf(ctx, "Save challenge draft");
      await challengeForm.getByLabel("Challenge code").fill("guide-shop-audit");
      await challengeForm.getByLabel("Title").fill("Audit the shop checkout");
      await challengeForm
        .getByLabel("Prompt")
        .fill("Describe how you would verify a shop order from placement to delivery.");
      await challengeForm.getByLabel("Kind").selectOption("WRITING");
      await challengeForm.getByLabel("Difficulty").selectOption("STANDARD");
      await challengeForm.getByLabel("XP reward").fill("60");
      await challengeForm.getByLabel("Evidence required").fill("A written audit checklist");
      await challengeForm.getByRole("button", { name: "Save challenge draft", exact: true }).click();
      await authoring.getByText("Challenge draft saved.", { exact: true }).waitFor();
      await authoring
        .locator("table tbody tr")
        .filter({ hasText: "guide-shop-audit" })
        .waitFor();
      await ctx.settle();
      await authoring.getByRole("heading", { name: "Atlas authoring", exact: true }).scrollIntoViewIfNeeded();
      await ctx.wait(500);
      await ctx.capture("admin-atlas-author");
    },
  },
  {
    slug: "admin-ai-models",
    group: "admin",
    title: "Register an AI model price",
    screensOnly: true,
    async run(ctx) {
      const admin = await verifiedSession(ctx, "admin");
      await ctx.goto("/index.html#ai-subsidy");
      await ctx.page.getByRole("heading", { name: "AI subsidy", exact: true }).waitFor();
      await ctx.settle();
      const registry = panelOf(ctx, "Model pricing registry");
      const form = registry.locator("form").first();
      await form.getByLabel("Provider").fill("OpenAI");
      await form.getByLabel("Model", { exact: true }).fill("gpt-4.1-mini");
      await form.getByLabel("Version").fill("2025-04-14");
      await form.getByLabel("Input price, USD per million tokens").fill("0.40");
      await form.getByLabel("Output price, USD per million tokens").fill("1.60");
      await form.getByLabel("Official reference").fill("https://openai.com/api/pricing/");
      await registry
        .getByRole("heading", { name: "Model pricing registry", exact: true })
        .scrollIntoViewIfNeeded();
      await ctx.wait(500);
      await ctx.capture("admin-ai-models");
      await form.getByRole("button", { name: "Register model", exact: true }).click();
      await ctx.page.getByText("Model registered.", { exact: true }).waitFor();
      await ctx.settle();
      const models = await admin.get("/ai/models");
      const items = models.payload.items || models.payload.models || [];
      if (!items.some((item) => item.model_name === "gpt-4.1-mini" || (item.model && item.model.model_name === "gpt-4.1-mini"))) {
        throw new Error("registered model not found in /ai/models");
      }
    },
  },
];
