import crypto from "node:crypto";
import { apiLogin, ensureVerifiedMfa } from "../harness.mjs";

async function loginClientQuietly(ctx, client) {
  const part = client.cookie.split("; ").find((item) => item.startsWith("dcms_session="));
  if (!part) throw new Error("no session cookie on client");
  await ctx.context.addCookies([
    { name: "dcms_session", value: part.slice("dcms_session=".length), url: ctx.baseURL },
  ]);
  return client;
}

async function idempotentCall(client, baseURL, method, path, body = {}) {
  const response = await fetch(baseURL + "/api/v1" + path, {
    method,
    headers: {
      Accept: "application/json",
      Cookie: client.cookie,
      "X-CSRF-Token": client.csrf,
      "X-CSRFToken": client.csrf,
      "Idempotency-Key": crypto.randomUUID(),
      "Content-Type": "application/json",
    },
    body: JSON.stringify(body),
  });
  const text = await response.text();
  let payload = null;
  if (text) {
    try {
      payload = JSON.parse(text);
    } catch {
      payload = text;
    }
  }
  if (!response.ok) {
    throw new Error(`${method} ${path} returned ${response.status}: ${text}`);
  }
  return payload;
}

async function freezeRefresh(ctx) {
  await ctx.page.evaluate(() => {
    const view = document.getElementById("app-view");
    if (!view || view.querySelector('input[data-demo-freeze="true"]')) return;
    const input = document.createElement("input");
    input.type = "hidden";
    input.setAttribute("data-demo-freeze", "true");
    input.__dcmsDirty = true;
    view.appendChild(input);
  });
}

async function openArchive(ctx) {
  await ctx.goto("/index.html#archive");
  await ctx.page.getByRole("heading", { name: "Archive", exact: true }).waitFor();
  await ctx.page.locator(".archive-stats").waitFor();
  await ctx.settle();
  await freezeRefresh(ctx);
}

async function buyCheapCardForAlice(ctx) {
  const alice = await apiLogin(ctx.baseURL, "alice");
  const cards = await alice.get("/archive/cards?scope=all&limit=200");
  const card = (cards.payload.items || [])
    .filter((item) => item.purchasable && !item.achievement_only)
    .sort((left, right) => left.direct_price_xp - right.direct_price_xp)[0];
  if (!card) throw new Error("no purchasable archive card found");
  await idempotentCall(alice, ctx.baseURL, "POST", `/archive/cards/${encodeURIComponent(card.id)}/purchase`);
  return card;
}

async function stageScratchForAlice(ctx) {
  const alice = await apiLogin(ctx.baseURL, "alice");
  const list = await alice.get("/bounties?limit=10");
  const bounty = (list.payload.items || []).find((item) => item.status === "OPEN") || (list.payload.items || [])[0];
  if (!bounty) throw new Error("no seeded bounty found");
  await alice.post(`/bounties/${bounty.id}/claim`, {});
  const submitted = await alice.post(`/bounties/${bounty.id}/submissions`, {
    content: "Completed the attendance form fix with tests and a short explanation for review.",
  });
  const submissionId =
    submitted.payload.submission_id || submitted.payload.submission?.id || submitted.payload.id;
  if (!submissionId) throw new Error("bounty submission id missing");
  const reviewer = await ensureVerifiedMfa(ctx.baseURL, "evaluator1");
  await reviewer.post(`/submissions/${submissionId}/reviews`, {
    decision: "ACCEPTED",
    reward_amount: bounty.reward_min || 500,
    total_score: 90,
    comments: "Reviewed for the guide demo.",
  });
}

async function stageAtlasSubmission(ctx) {
  const alice = await apiLogin(ctx.baseURL, "alice");
  const submitted = await alice.post("/atlas/challenges/explain-root-cause/submissions", {
    content:
      "The trigger was a bad configuration change that put the web process into a crash loop. The logs show repeated restarts right after the deploy. I rolled back the change, patched the config parser, and added a startup validation test that catches a repeat.",
  });
  if (!submitted.payload.id) throw new Error("atlas submission id missing");
  return submitted.payload.id;
}

async function stageApprovedAcquisition(ctx) {
  const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
  const title = "Acquire a spare laptop dock for the club";
  const created = await admin.post("/governance/proposals", {
    kind: "ASSET_ACQUISITION",
    category: "ASSET_ACQUISITION",
    amount: 1200,
    title,
    rationale: "The club room needs a second dock for workshops and member demos. Seller is Bob.",
    recipient_username: "bob",
  });
  const proposalId = created.payload.proposal && created.payload.proposal.id;
  if (!proposalId) throw new Error("acquisition proposal id missing");
  await admin.post(`/governance/proposals/${proposalId}/votes`, {
    vote: "APPROVE",
    reason: "Needed for club workshops.",
  });
  const evaluator = await ensureVerifiedMfa(ctx.baseURL, "evaluator1");
  await evaluator.post(`/governance/proposals/${proposalId}/votes`, {
    vote: "APPROVE",
    reason: "Approved for the guide demo.",
  });
  const detail = await admin.get(`/governance/proposals/${proposalId}`);
  const status = detail.payload.proposal && detail.payload.proposal.status;
  if (status !== "APPROVED") throw new Error("acquisition proposal not approved: " + status);
  return admin;
}

export const learnScenarios = [
  {
    slug: "archive-pull",
    group: "public",
    title: "Pull cards with earned XP",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await openArchive(ctx);
      await ctx.title("Pull cards with earned XP", "Spend earned XP on the Pull tab and open a new card.", [
        "Alice starts with 300 earned XP; a single pull costs 100.",
      ]);
      await ctx.step("1", "The Archive header shows earned XP, pulls available, level, fragments, and vouchers.");
      await ctx.focus(".archive-summary");
      await ctx.wait(1200);
      await ctx.clearFocus();
      await ctx.capture("archive-overview");
      await ctx.step("2", "Select Single pull 100 XP on the Pull tab.");
      await ctx.page.getByRole("button", { name: /Single pull/ }).click();
      await ctx.page.getByRole("heading", { name: "Pull result" }).waitFor();
      await ctx.settle();
      await ctx.step("3", "The pull result names the card, its rarity, and guarantee progress.");
      await ctx.focus(".pull-result");
      await ctx.wait(1500);
      await ctx.clearFocus();
      await ctx.capture("archive-pull-result");
      await ctx.step("4", "Open the Binder tab to see the new card copy.");
      await ctx.openTab("Binder");
      await ctx.page.locator(".archive-body").getByText(/card instance/).waitFor();
      await ctx.wait(700);
      await ctx.capture("archive-binder");
      await ctx.step("5", "The Achievements tab records the unlock.");
      await ctx.openTab("Achievements");
      await ctx.page.getByRole("heading", { name: "Achievements", exact: true }).waitFor();
      await ctx.page.locator(".achievement-grid").waitFor();
      await ctx.wait(700);
      await ctx.capture("archive-achievements");
      await ctx.end("Card pulled", [
        "100 earned XP was spent and the card joined Alice's binder.",
        "Guarantee progress updated and the First pull achievement unlocked.",
      ]);
    },
  },
  {
    slug: "archive-card-market",
    group: "public",
    title: "List and cancel a card on the card market",
    async run(ctx) {
      const card = await buyCheapCardForAlice(ctx);
      await ctx.loginQuietly("alice");
      await openArchive(ctx);
      await ctx.title("Trade cards on the card market", "List a binder card for XP, then cancel the listing.", [
        "Card market trades settle in XP and charge a 5% fee on sales.",
      ]);
      await ctx.step("1", "Open the Catalog tab to browse cards and their actions.");
      await ctx.openTab("Catalog");
      await ctx.page.getByRole("heading", { name: "Card catalog", exact: true }).waitFor();
      await ctx.page.locator(".archive-body .archive-card").first().waitFor();
      await ctx.wait(700);
      await ctx.capture("archive-catalog");
      await ctx.step("2", "Open the Binder, inspect the card, and list it for 150 XP.");
      await ctx.openTab("Binder");
      await ctx.page.locator(".archive-body").getByText(/card instance/).waitFor();
      const tile = ctx.page.locator(".archive-card").filter({ hasText: card.name }).first();
      await tile.getByRole("button", { name: "Inspect" }).click();
      const detail = ctx.page.locator(".card-detail");
      await detail.waitFor();
      await detail.getByLabel("List on the card market").fill("150");
      await ctx.wait(700);
      await detail.getByRole("button", { name: "List card" }).click();
      await ctx.settle();
      await ctx.page.locator(".archive-card").first().waitFor();
      await ctx.step("3", "The Card market tab shows the active listing under My listings.");
      await ctx.openTab("Card market");
      await ctx.page.getByRole("heading", { name: "Card market", exact: true }).waitFor();
      const mine = ctx.page.locator(".market-section").filter({ hasText: "My listings" }).first();
      await mine.getByRole("button", { name: "Cancel listing" }).waitFor();
      await ctx.wait(800);
      await ctx.capture("archive-market");
      await ctx.step("4", "Select Cancel listing to remove it and unlock the card.");
      await mine.getByRole("button", { name: "Cancel listing" }).click();
      await ctx.page.getByText("Listing cancelled.").waitFor();
      await ctx.settle();
      await ctx.focus("#app-view .alert-success");
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.end("Listing created and cancelled", [
        card.name + " was listed for 150 XP.",
        "The listing was cancelled and the card is available in the binder again.",
      ]);
    },
  },
  {
    slug: "archive-scratch",
    group: "public",
    title: "Reveal a weekly scratch card",
    async run(ctx) {
      await stageScratchForAlice(ctx);
      await ctx.loginQuietly("alice");
      await openArchive(ctx);
      await ctx.title("Reveal a weekly scratch card", "Scratch the current week's card to reveal its fixed reward.", [
        "A qualifying contribution earns one scratch card each week.",
      ]);
      await ctx.step("1", "Open the Scratch cards tab.");
      await ctx.openTab("Scratch cards");
      await ctx.page.getByRole("heading", { name: "Scratch cards", exact: true }).waitFor();
      await ctx.page.getByText(/Week of/).waitFor();
      await ctx.wait(1200);
      await ctx.capture("archive-scratch");
      await ctx.wait(1200);
      await ctx.step("2", "Select Scratch on the current week's row.");
      await ctx.page.getByRole("button", { name: "Scratch", exact: true }).click();
      await ctx.page.getByText(/Revealed:/).waitFor();
      await ctx.settle();
      await ctx.step("3", "The outcome is revealed once and recorded on the row.");
      await ctx.focus("#app-view .alert-success");
      await ctx.wait(1800);
      await ctx.clearFocus();
      await ctx.wait(1300);
      await ctx.end("Scratch card revealed", [
        "The weekly scratch card was revealed through the Archive.",
        "The outcome was added to Alice's account and the entitlement closed.",
      ]);
    },
  },
  {
    slug: "build-lab-play",
    group: "public",
    title: "Play a Build Lab scenario",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#build-lab");
      await ctx.page.getByRole("heading", { name: "Build Lab", exact: true }).waitFor();
      await ctx.settle();
      await freezeRefresh(ctx);
      await ctx.page.getByRole("button", { name: "Solo", exact: true }).first().waitFor();
      await ctx.title("Play a Build Lab scenario", "Build a deck, start a solo scenario, and play cards.", [
        "Turn-based scenarios use action points and a deck of 12 cards.",
      ]);
      await ctx.step("1", "The Scenarios tab lists published scenarios with Rewards and Start buttons.");
      await ctx.wait(700);
      await ctx.capture("build-lab-overview");
      await ctx.step("2", "In Deck builder, name a deck, choose 12 cards, and save it.");
      await ctx.openTab("Deck builder");
      await ctx.page.getByRole("heading", { name: "Deck builder", exact: true }).waitFor();
      await ctx.page.getByLabel("Deck name").fill("Club starter deck");
      const boxes = ctx.page.locator(".deck-list input[type=checkbox]");
      for (let index = 0; index < 12; index += 1) {
        await boxes.nth(index).check();
      }
      await ctx.page.getByText("12 of 12 cards selected.").waitFor();
      await ctx.wait(600);
      await ctx.capture("build-lab-deck");
      await ctx.page.getByRole("button", { name: "Save deck" }).click();
      await ctx.page.getByText("Deck saved.").waitFor();
      await ctx.settle();
      await ctx.step("3", "Back on Scenarios, choose the saved deck and start The first incident Solo.");
      await ctx.openTab("Scenarios");
      await ctx.page.locator("#build-lab-deck").waitFor();
      await ctx.page.locator("#build-lab-deck").selectOption({ label: "Club starter deck" });
      const scenarioRow = ctx.page.locator("#app-view tr").filter({ hasText: "The first incident" }).first();
      await scenarioRow.getByRole("button", { name: "Solo", exact: true }).click();
      await ctx.page.getByRole("heading", { name: "The first incident", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Your hand", exact: true }).waitFor();
      await ctx.settle();
      const defectPanel = () =>
        ctx.page
          .locator("#app-view .panel")
          .filter({ has: ctx.page.getByRole("heading", { name: "Discovered defects", exact: true }) })
          .first();
      await ctx.step("4", "Target the Web process component and play Debugger to reveal a hidden defect.");
      await ctx.page.locator('#app-view select[name="target"]').selectOption({ label: "Component: Web process" });
      await ctx.page.getByRole("button", { name: /^Debugger/ }).click();
      await defectPanel()
        .getByRole("cell", { name: "Crash loop after a bad config change", exact: true })
        .waitFor();
      await ctx.settle();
      await ctx.step("5", "Select the defect and play Patch to fix it.");
      await ctx.page
        .locator('#app-view select[name="target"]')
        .selectOption({ label: "Crash loop after a bad config change" });
      await ctx.page.getByRole("button", { name: /^Patch/ }).click();
      await defectPanel().getByRole("cell", { name: "Fixed", exact: true }).waitFor();
      await ctx.settle();
      await ctx.focus("#app-view .panel:has-text('Discovered defects')");
      await ctx.wait(1300);
      await ctx.clearFocus();
      await ctx.capture("build-lab-session");
      await ctx.step("6", "End turn to draw the next card and continue the scenario.");
      await ctx.page.getByRole("button", { name: "End turn" }).click();
      await ctx.page.getByText(/turn 2 of/).waitFor();
      await ctx.settle();
      await ctx.wait(900);
      await ctx.end("Scenario in progress", [
        "Debugger revealed the crash loop defect in the Web process.",
        "Patch fixed the defect and End turn advanced the session to turn 2.",
      ]);
    },
  },
  {
    slug: "build-lab-author",
    group: "public",
    title: "Author a Build Lab scenario",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      await loginClientQuietly(ctx, admin);
      await ctx.goto("/index.html#build-lab");
      await ctx.page.getByRole("heading", { name: "Build Lab", exact: true }).waitFor();
      await ctx.settle();
      await freezeRefresh(ctx);
      await ctx.title("Author a Build Lab scenario", "Create a scenario draft, save it, and publish it from the Author tab.", [
        "Definitions use the same validation rules as the content loader.",
      ]);
      await ctx.step("1", "Open the Author tab. Administrators see the scenario list and authoring form.");
      await ctx.openTab("Author");
      await ctx.page.getByRole("heading", { name: "Scenario authoring", exact: true }).waitFor();
      await ctx.page.locator("#app-view table").waitFor();
      const form = ctx.page
        .locator("#app-view form")
        .filter({ has: ctx.page.getByRole("button", { name: "Save draft" }) })
        .first();
      await ctx.page.getByRole("button", { name: "New scenario" }).click();
      await form.getByLabel("Code").fill("guide-demo-scenario");
      await form.getByLabel("Title").fill("Guide demo scenario");
      await form.getByLabel("Mode").selectOption("INCIDENT");
      await form.getByLabel("Difficulty").selectOption("INTRO");
      await form.getByLabel("Reward XP").fill("30");
      const definition = {
        rules: { max_turns: 4, action_points: 3, hand_size: 4, draw_per_turn: 1 },
        initial: { stability: 70, technical_debt: 1, test_coverage: 20, compute: 8, memory: 8, insight: 0 },
        components: [{ id: "api", name: "API", stability: 70, critical: true }],
        defects: [
          { id: "leak", component: "api", kind: "BUG", name: "Leaked connection", critical: true },
        ],
        objectives: [
          { id: "fix", text: "Fix the leak", type: "DISCOVER_CRITICAL", points: 50, required: true },
        ],
        deck: [
          "patch",
          "debugger",
          "regression_test",
          "code_review",
          "rollback",
          "load_balancer",
          "refactor",
          "backup",
          "pair_programming",
          "integration_test",
          "profiler",
          "documentation",
        ],
      };
      await form.getByLabel("Definition JSON").fill(JSON.stringify(definition, null, 2));
      await form.getByLabel("Definition JSON").evaluate((node) => {
        node.scrollTop = 0;
      });
      await ctx.wait(900);
      await ctx.step("2", "Fill Code, Title, Mode, Difficulty, Reward XP, and a valid Definition JSON.");
      await ctx.capture("build-lab-author");
      await ctx.wait(800);
      await ctx.step("3", "Select Save draft to validate and store version 1.");
      await form.getByRole("button", { name: "Save draft" }).click();
      await ctx.page.getByText("Scenario draft created.").waitFor();
      await ctx.settle();
      const scenarioRow = ctx.page.locator("#app-view table tr").filter({ hasText: "guide-demo-scenario" }).first();
      await scenarioRow.waitFor();
      await scenarioRow.getByText("Draft", { exact: true }).waitFor();
      await ctx.wait(1100);
      await ctx.step("4", "Select Publish to make the saved scenario available to members.");
      await ctx.page.getByRole("button", { name: "Publish", exact: true }).click();
      await ctx.page.getByText("Scenario published.").waitFor();
      await ctx.settle();
      await ctx.page
        .locator("#app-view table tr")
        .filter({ hasText: "guide-demo-scenario" })
        .first()
        .getByText("Published", { exact: true })
        .waitFor();
      await ctx.wait(1000);
      await ctx.step("5", "The Scenarios tab now lists the published scenario for members.");
      await ctx.openTab("Scenarios");
      await ctx.page.locator("#app-view").getByText("Guide demo scenario").waitFor();
      await ctx.wait(1600);
      await ctx.end("Scenario published", [
        "guide-demo-scenario was created, saved as a draft, and published.",
        "The new scenario now appears on the Scenarios tab.",
      ]);
    },
  },
  {
    slug: "atlas-learner-screens",
    group: "public",
    title: "Atlas learner states",
    screensOnly: true,
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#atlas");
      await ctx.page.getByRole("heading", { name: "Atlas", exact: true }).waitFor();
      await ctx.page.getByText(/Campaign progress:/).waitFor();
      await ctx.page.getByRole("heading", { name: "Explain a root cause" }).waitFor();
      await ctx.settle();
      await freezeRefresh(ctx);
      await ctx.capture("atlas-overview");
      const challengePanel = ctx.page
        .locator("#app-view .panel")
        .filter({ has: ctx.page.getByRole("heading", { name: "Explain a root cause", exact: true }) })
        .first();
      await challengePanel
        .getByLabel("Evidence")
        .fill(
          "The trigger was a bad configuration change that put the web process into a crash loop. The logs show repeated restarts right after the deploy. I rolled back the change, patched the config parser, and added a startup validation test that catches a repeat.",
        );
      await ctx.wait(500);
      await ctx.capture("atlas-challenge-submit");
      await challengePanel.getByRole("button", { name: "Submit evidence" }).click();
      await ctx.page.getByText("Evidence submitted for review.").waitFor();
      await ctx.settle();
      await ctx.page.getByText(/Latest submission: Submitted/).waitFor();
      await ctx.page.locator('button[data-chapter-code="atlas-welcome"]').click();
      await ctx.settle();
      await ctx.page.getByText(/Campaign progress: 1 of/).waitFor();
      await ctx.page
        .locator("#app-view tr")
        .filter({ hasText: "Read the map" })
        .first()
        .getByRole("cell", { name: "Completed", exact: true })
        .first()
        .waitFor();
      await ctx.wait(600);
      await ctx.capture("atlas-chapter-complete");
    },
  },
  {
    slug: "atlas-review-queue",
    group: "public",
    title: "Atlas review queue",
    screensOnly: true,
    async run(ctx) {
      await stageAtlasSubmission(ctx);
      await ctx.loginQuietly("admin");
      await ctx.goto("/index.html#atlas");
      await ctx.page.getByRole("heading", { name: "Atlas", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Challenge review queue" }).waitFor();
      await ctx.page.locator("#app-view").getByText("alice").first().waitFor();
      await ctx.settle();
      await freezeRefresh(ctx);
      await ctx.capture("atlas-review-queue");
    },
  },
  {
    slug: "atlas-objective",
    group: "public",
    title: "Create and settle a community objective",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const alice = await apiLogin(ctx.baseURL, "alice");
      const submitted = await alice.post("/atlas/challenges/explain-root-cause/submissions", {
        content:
          "The trigger was a bad configuration change that put the web process into a crash loop. The logs show repeated restarts right after the deploy. I rolled back the change, patched the config parser, and added a startup validation test that catches a repeat.",
      });
      const submissionId = submitted.payload.id;
      await loginClientQuietly(ctx, admin);
      await ctx.goto("/index.html#atlas");
      await ctx.page.getByRole("heading", { name: "Atlas", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Community objectives" }).waitFor();
      await ctx.settle();
      await freezeRefresh(ctx);
      await ctx.title("Create and settle a community objective", "Administrators create shared goals, then settle them to pay participants.", [
        "Progress counts verified contributions inside the objective window.",
      ]);
      const objectivePanel = () =>
        ctx.page
          .locator("#app-view .panel")
          .filter({ has: ctx.page.getByRole("heading", { name: "Community objectives", exact: true }) })
          .first();
      await ctx.step("1", "Fill the objective form with a code, title, source, threshold, and reward.");
      const form = objectivePanel()
        .locator("form")
        .filter({ has: ctx.page.getByRole("button", { name: "Create objective" }) })
        .first();
      await form.getByLabel("Code").fill("guide-atlas-objective");
      await form.getByLabel("Title").fill("Explain one root cause");
      await form.getByLabel("Description").fill("Submit and get one approved root-cause challenge.");
      await form.getByLabel("Verified source").selectOption("ATLAS_CHALLENGE");
      await form.getByLabel("Threshold").fill("1");
      await form.getByLabel("Reward XP per participant").fill("150");
      await ctx.wait(600);
      await ctx.step("2", "Select Create objective.");
      await form.getByRole("button", { name: "Create objective" }).click();
      await objectivePanel().getByText("Objective created.").waitFor();
      await ctx.settle();
      await objectivePanel().locator("tr").filter({ hasText: "Explain one root cause" }).waitFor();
      const pendingList = await admin.get("/atlas/submissions?limit=100");
      const pending = (pendingList.payload.items || []).find(
        (item) => item.id === submissionId && item.status === "SUBMITTED",
      );
      if (!pending) throw new Error("staged atlas submission not pending");
      await admin.post(`/atlas/submissions/${pending.id}/review`, {
        decision: "ACCEPTED",
        score: 94,
        feedback: "Clear separation of trigger, cause, fix, and prevention.",
      });
      await ctx.step("3", "After a member's challenge is accepted, progress reaches 1 / 1 and participants update.");
      await ctx.openSection("Dashboard");
      await ctx.openSection("Atlas");
      await ctx.page.getByRole("heading", { name: "Community objectives" }).waitFor();
      await objectivePanel().locator("tr").filter({ hasText: "Explain one root cause" }).waitFor();
      await objectivePanel().getByText("1 / 1").waitFor();
      await freezeRefresh(ctx);
      await ctx.wait(700);
      await ctx.focus("#app-view .panel:has-text('Community objectives')");
      await ctx.wait(1200);
      await ctx.clearFocus();
      await ctx.capture("atlas-objective-create");
      await ctx.step("4", "Select Settle to check progress and pay the participant 150 XP.");
      await objectivePanel().getByRole("button", { name: "Settle", exact: true }).click();
      await objectivePanel().getByText("Settlement checked.").waitFor();
      await ctx.settle();
      const settledRow = objectivePanel().locator("tr").filter({ hasText: "Explain one root cause" });
      await settledRow.getByText("Completed", { exact: true }).waitFor();
      await ctx.wait(1000);
      await ctx.end("Objective created and settled", [
        "The community objective counted Alice's accepted challenge (1 / 1).",
        "Settling paid 150 XP to the participant and marked it Completed.",
      ]);
    },
  },
  {
    slug: "assets-auction-bid",
    group: "public",
    title: "Bid in an asset auction",
    async run(ctx) {
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#assets");
      await ctx.page.getByRole("heading", { name: "Assets and auctions", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Auctions", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Place a bid" }).waitFor();
      await ctx.page.getByText("Keychron K2 mechanical keyboard").first().waitFor();
      await ctx.settle();
      await freezeRefresh(ctx);
      await ctx.title("Bid in an asset auction", "Review the auction terms and place a valid bid in DC.", [
        "The seeded auction reserve is 15.00 DC with a 1.00 DC minimum increment.",
      ]);
      await ctx.step("1", "The Assets page shows Inventory, asset detail, Auctions, and the selected auction.");
      await ctx.wait(1000);
      await ctx.capture("assets-overview");
      await ctx.step("2", "The auction detail lists terms and bids, with a Place a bid form.");
      await ctx.focus("#app-view .panel:has-text('Place a bid')");
      await ctx.wait(1600);
      await ctx.clearFocus();
      await ctx.capture("assets-bid-form");
      await ctx.step("3", "Enter a 16.00 DC bid and select Place bid.");
      const bidPanel = () =>
        ctx.page
          .locator("#app-view .panel")
          .filter({ has: ctx.page.getByRole("heading", { name: "Place a bid", exact: true }) })
          .first();
      await bidPanel().locator('input[name="amount"]').fill("16.00");
      await bidPanel().getByRole("button", { name: "Place bid" }).click();
      await ctx.page.getByText("Bid placed.").waitFor();
      await ctx.settle();
      await ctx.page.getByText("16.00 DC").first().waitFor();
      await ctx.page
        .locator("#app-view .panel")
        .filter({ has: ctx.page.getByRole("heading", { name: "Bids", exact: true }) })
        .first()
        .getByText("alice")
        .waitFor();
      await ctx.step("4", "The Bids table shows Alice leading with 16.00 DC and DC held in escrow.");
      await ctx.focus("#app-view .panel:has-text('Place a bid')");
      await ctx.wait(1800);
      await ctx.clearFocus();
      await ctx.wait(900);
      await ctx.capture("assets-bid-result");
      await ctx.end("Bid placed", [
        "Alice bid 16.00 DC, above the 15.00 DC reserve and minimum increment.",
        "The Bids table shows Alice as the leading bidder and 16.00 DC is held in escrow.",
      ]);
    },
  },
  {
    slug: "assets-admin-screens",
    group: "public",
    title: "Assets staff tools",
    screensOnly: true,
    async run(ctx) {
      const admin = await stageApprovedAcquisition(ctx);
      await loginClientQuietly(ctx, admin);
      await ctx.goto("/index.html#assets");
      await ctx.page.getByRole("heading", { name: "Assets and auctions", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Add an asset", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Record a valuation", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Acquire an asset", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Asset lifecycle", exact: true }).waitFor();
      await ctx.page.waitForFunction(() => {
        const select = document.querySelector('#app-view select[name="proposal_id"]');
        return (
          !!select &&
          Array.from(select.options).some((option) =>
            (option.textContent || "").includes("Acquire a spare laptop dock"),
          )
        );
      });
      await ctx.settle();
      await freezeRefresh(ctx);
      await ctx.capture("assets-valuation-form");
      await ctx.capture("assets-acquire-form");
      await ctx.capture("assets-lifecycle-form");
    },
  },
  {
    slug: "analytics-reports",
    group: "public",
    title: "Read the price index and staff reports",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      await admin.post("/index/snapshots", {});
      await loginClientQuietly(ctx, admin);
      await ctx.goto("/index.html");
      await ctx.page.getByRole("heading", { name: "Dashboard" }).waitFor();
      await ctx.settle();
      await freezeRefresh(ctx);
      await ctx.title("Analytics and reports", "Open Analytics to read the price index, supply report, and audit events.", [
        "Administrators, auditors, evaluators, and council members see staff reports.",
      ]);
      await ctx.step("1", "Open Analytics from Your account in the menu.");
      await ctx.openSection("Analytics");
      await ctx.page.getByRole("heading", { name: "Analytics", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Price index", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Snapshot", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Supply report", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Analytics report", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Audit events", exact: true }).waitFor();
      await ctx.settle();
      await freezeRefresh(ctx);
      await ctx.step("2", "The Price index panel shows the latest snapshot, staleness warning, basket, and observations.");
      await ctx.focus("#app-view .panel:has-text('Price index')");
      await ctx.wait(1800);
      await ctx.clearFocus();
      await ctx.step("3", "Staff roles also see Supply report, Analytics report, and Audit events.");
      await ctx.wait(700);
      await ctx.capture("analytics-reports");
      await ctx.wait(900);
      await ctx.focus("#app-view .panel:has-text('Supply report')");
      await ctx.wait(1800);
      await ctx.clearFocus();
      await ctx.wait(1100);
      await ctx.end("Reports loaded", [
        "Analytics loaded the DCPI price index snapshot and staff reports from the live server.",
        "Supply, analytics, and audit panels are visible to the administrator role.",
      ]);
    },
  },
  {
    slug: "analytics-member-screens",
    group: "public",
    title: "Analytics member view",
    screensOnly: true,
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      await admin.post("/index/snapshots", {});
      await ctx.loginQuietly("alice");
      await ctx.goto("/index.html#analytics");
      await ctx.page.getByRole("heading", { name: "Analytics", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Snapshot", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Basket", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Observations", exact: true }).waitFor();
      await ctx.settle();
      await freezeRefresh(ctx);
      await ctx.capture("analytics-overview");
    },
  },
];
