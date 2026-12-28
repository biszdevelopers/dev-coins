import crypto from "node:crypto";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { apiLogin, ensureVerifiedMfa } from "../harness.mjs";

const SEEDED_BOUNTY = "Fix and document the club attendance form";
const AI_BOUNTY_TITLE = "Add an attendance summary to the club form";

function panelByHeading(page, heading) {
  return page
    .locator("#app-view .panel")
    .filter({ has: page.getByRole("heading", { name: heading, exact: true }) })
    .first();
}

async function focusLocator(ctx, locator) {
  await locator.first().evaluate((node) => window.DCMSDemo.focus(node));
}

async function pinClientSession(ctx, client) {
  let sessionValue = "";
  for (const part of client.cookie.split("; ")) {
    if (part.startsWith("dcms_session=")) {
      sessionValue = part.slice("dcms_session=".length);
    }
  }
  if (!sessionValue) throw new Error("missing session cookie for browser session");
  await ctx.context.clearCookies();
  await ctx.context.addCookies([
    { name: "dcms_session", value: sessionValue, url: ctx.baseURL },
  ]);
}

async function openAsClient(ctx, client, hash) {
  await pinClientSession(ctx, client);
  await ctx.goto(`/index.html#${hash}`);
  await ctx.page.reload({ waitUntil: "domcontentloaded" });
  await ctx.overlayReady();
}

async function openAsUser(ctx, username, hash) {
  await ctx.context.clearCookies();
  await ctx.loginQuietly(username);
  await ctx.goto(`/index.html#${hash}`);
  await ctx.page.reload({ waitUntil: "domcontentloaded" });
  await ctx.overlayReady();
}

function isoInDays(days) {
  return new Date(Date.now() + days * 86400000).toISOString();
}

function dateOnly(offsetDays) {
  return new Date(Date.now() + offsetDays * 86400000).toISOString().slice(0, 10);
}

function localDateTimeInHours(hours) {
  const date = new Date(Date.now() + hours * 3600000);
  const pad = (value) => String(value).padStart(2, "0");
  return `${date.getFullYear()}-${pad(date.getMonth() + 1)}-${pad(date.getDate())}T${pad(date.getHours())}:${pad(date.getMinutes())}`;
}

async function approvedEnvelopeId(client) {
  const proposals = await client.get("/governance/proposals?status=APPROVED&limit=200");
  const envelope = (proposals.payload.items || []).find(
    (item) => item.kind === "ISSUANCE_ENVELOPE" && Number(item.envelope_remaining || 0) > 0,
  );
  if (!envelope) throw new Error("no approved funding envelope with remaining room");
  return envelope.id;
}

async function registerDemoModels(admin) {
  const version = "demo-" + Date.now().toString(36);
  const expensive = await admin.post(
    "/ai/models",
    {
      provider: "DemoAI",
      model_name: "Flagship",
      model_version: version,
      input_price_micro_per_mtok: 3000000,
      output_price_micro_per_mtok: 15000000,
      official_reference: "Demo fixture price list",
    },
    [200, 201],
  );
  const cheap = await admin.post(
    "/ai/models",
    {
      provider: "DemoAI",
      model_name: "Economy",
      model_version: version,
      input_price_micro_per_mtok: 300000,
      output_price_micro_per_mtok: 1500000,
      official_reference: "Demo fixture price list",
    },
    [200, 201],
  );
  return {
    modelId: expensive.payload.model.id,
    comparatorId: cheap.payload.model.id,
  };
}

async function stageAcceptedSubmission(admin, reviewer) {
  const envelopeId = await approvedEnvelopeId(admin);
  const created = await admin.post(
    "/bounties",
    {
      title: AI_BOUNTY_TITLE,
      description: "Summarize attendance counts and absences on the club attendance form.",
      objective: "Ship a tested attendance summary.",
      deliverables: "A patch, tests, and a short explanation.",
      acceptance_criteria: "Tests pass and the summary matches the stored attendance entries.",
      category: "PROGRAMMING",
      difficulty: "STANDARD",
      reward_min: 100,
      reward_max: 1000,
      reviewer_username: "evaluator1",
      envelope_id: envelopeId,
    },
    [200, 201],
  );
  const bountyId = created.payload.bounty ? created.payload.bounty.id : created.payload.id;
  if (!bountyId) throw new Error("bounty id missing from create response");
  const alice = await apiLogin(admin.baseURL, "alice");
  await alice.post(`/bounties/${bountyId}/claim`, null, [200, 201]);
  const submitted = await alice.post(
    `/bounties/${bountyId}/submissions`,
    { content: "Added the attendance summary, tests, and a short explanation of the change." },
    [200, 201],
  );
  const submissionId =
    submitted.payload.submission_id ||
    submitted.payload.id ||
    (submitted.payload.submission && submitted.payload.submission.id);
  if (!submissionId) throw new Error("submission id missing");
  const reviewed = await reviewer.post(
    `/submissions/${submissionId}/reviews`,
    {
      total_score: 90,
      decision: "ACCEPTED",
      reward_amount: 1000,
      comments: "Accepted after checking the summary output and tests.",
    },
    [200, 201],
  );
  if (reviewed.payload.submission_status !== "ACCEPTED") {
    throw new Error("submission was not accepted");
  }
  return { alice, envelopeId, bountyId, submissionId };
}

async function postWithIdempotency(client, apiPath, body, expected = [200, 201]) {
  const response = await fetch(client.baseURL + "/api/v1" + apiPath, {
    method: "POST",
    headers: {
      Accept: "application/json",
      "Content-Type": "application/json",
      Cookie: client.cookie,
      "X-CSRF-Token": client.csrf,
      "X-CSRFToken": client.csrf,
      "Idempotency-Key": crypto.randomUUID(),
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
  if (!expected.includes(response.status)) {
    throw new Error(`POST ${apiPath} returned ${response.status}: ${text}`);
  }
  return payload;
}

async function createAiClaim(alice, { bountyId, submissionId, modelId, comparatorId }) {
  const payload = await postWithIdempotency(alice, "/ai/claims", {
    bounty_id: bountyId,
    submission_id: submissionId,
    model_id: modelId,
    comparator_model_id: comparatorId,
    period_start: dateOnly(-6),
    period_end: dateOnly(0),
    input_tokens: 1000000,
    output_tokens: 500000,
    cached_input_tokens: 0,
    tool_cost_micro: 0,
    functionality: 35,
    quality: 25,
    understanding: 25,
    evidence: "attendance-usage-export.txt",
    explanation: "Used the flagship model to draft the attendance summary and tests.",
  });
  const claimId = payload && payload.claim ? payload.claim.id : "";
  if (!claimId) throw new Error("claim id missing");
  return claimId;
}

async function uploadEvidence(client, filename, content, overrides = {}) {
  const bytes = Buffer.from(content, "utf8");
  const created = await client.post(
    "/evidence/uploads",
    {
      filename,
      content_type: "text/plain",
      category: "DOCUMENT",
      visibility: "REVIEWERS",
      association_type: "GENERAL",
      expected_size: bytes.length,
      chunk_size: 65536,
      ...overrides,
    },
    [200, 201],
  );
  const uploadId = created.payload.upload_id;
  const chunkSize = Number(created.payload.chunk_size || 65536);
  let index = 0;
  for (let offset = 0; offset < bytes.length; offset += chunkSize) {
    const chunk = bytes.subarray(offset, Math.min(bytes.length, offset + chunkSize));
    const response = await fetch(
      `${client.baseURL}/api/v1/evidence/uploads/${uploadId}/chunks`,
      {
        method: "PUT",
        headers: {
          Accept: "application/json",
          Cookie: client.cookie,
          "X-CSRF-Token": client.csrf,
          "Content-Type": "application/octet-stream",
          "X-DCMS-Chunk-Index": String(index),
        },
        body: chunk,
      },
    );
    if (response.status !== 200 && response.status !== 201) {
      throw new Error(`evidence chunk failed: ${response.status} ${await response.text()}`);
    }
    index += 1;
  }
  const completed = await client.post(
    `/evidence/uploads/${uploadId}/complete`,
    {},
    [200, 201],
  );
  return completed.payload;
}

export const workScenarios = [
  {
    slug: "bounties-browse",
    group: "public",
    title: "Browse and filter bounties",
    async run(ctx) {
      await openAsUser(ctx, "alice", "bounties");
      await ctx.page.getByRole("heading", { name: "Bounties", exact: true }).first().waitFor();
      await ctx.settle();
      const detailHeading = ctx.page.getByRole("heading", { name: SEEDED_BOUNTY, exact: true });
      await detailHeading.waitFor();
      await ctx.page.getByRole("heading", { name: "Rewards", exact: true }).waitFor();
      await ctx.page.getByRole("heading", { name: "Demonstrations and defences", exact: true }).waitFor();

      await ctx.title(
        "Browse bounties",
        "Filter the list, open a bounty, and read the reward, rubric, and deadline.",
        ["The seeded open bounty is ready to review as Alice."],
      );

      await ctx.step("1", "The Bounties page lists open work and opens the first bounty automatically.");
      await ctx.wait(900);
      await ctx.capture("bounties-overview");

      await ctx.step("2", "Filter the list to OPEN bounties and refresh rewards.");
      await ctx.page.locator("#bounty-status-filter").selectOption("OPEN");
      await ctx.settle();
      await ctx.page
        .locator("#app-view table")
        .filter({ hasText: SEEDED_BOUNTY })
        .first()
        .waitFor();
      await ctx.page.getByRole("button", { name: "Refresh rewards" }).click();
      await ctx.settle();

      await ctx.step("3", "Open the bounty detail and check the reward range, rubric, and deadline.");
      await ctx.page
        .getByRole("button", { name: `View bounty ${SEEDED_BOUNTY}`, exact: true })
        .click();
      await ctx.settle();
      await detailHeading.waitFor();
      await ctx.page.getByText(/Reward: 5\.00 DC to 20\.00 DC/).first().waitFor();
      await ctx.page.getByText(/Deadline:/).first().waitFor();
      await focusLocator(ctx, detailHeading);
      await ctx.wait(1300);
      await ctx.clearFocus();

      await ctx.step("4", "Use Content proposals to suggest original club content.");
      const contentPanel = panelByHeading(ctx.page, "Content proposals");
      await contentPanel.waitFor();
      await contentPanel.locator('select[name="kind"]').selectOption("ARTWORK");
      await contentPanel.locator('input[name="title"]').fill("Attendance form explainer card");
      await contentPanel
        .locator('textarea[name="description"]')
        .fill("An original card explaining how attendance entries are saved and checked.");
      await contentPanel.locator('input[name="license"]').fill("CC BY-SA 4.0");
      await contentPanel.locator('input[name="attribution"]').fill("Alice Chen");
      await ctx.wait(700);
      await focusLocator(ctx, contentPanel);
      await ctx.wait(900);
      await ctx.clearFocus();
      await ctx.capture("bounties-content-proposal");
      await ctx.wait(700);

      await ctx.end("Bounty and proposal form reviewed", [
        "The OPEN filter showed the seeded bounty worth 5.00 to 20.00 DC.",
        "The detail panel listed deliverables, acceptance criteria, and the rubric.",
        "The Content proposals panel is ready to submit a member suggestion.",
      ]);
    },
  },
  {
    slug: "bounties-claim-submit",
    group: "public",
    title: "Claim a bounty and submit work",
    async run(ctx) {
      await openAsUser(ctx, "alice", "bounties");
      await ctx.page.getByRole("heading", { name: "Bounties", exact: true }).first().waitFor();
      await ctx.settle();
      const detailHeading = ctx.page.getByRole("heading", { name: SEEDED_BOUNTY, exact: true });
      await detailHeading.waitFor();

      await ctx.title(
        "Claim a bounty and submit work",
        "Claim the open attendance form bounty, then submit completed work for review.",
        ["Alice is a club member and not the bounty reviewer."],
      );

      await ctx.step("1", "Open the seeded OPEN bounty from the list.");
      await ctx.page
        .getByRole("button", { name: `View bounty ${SEEDED_BOUNTY}`, exact: true })
        .click();
      await ctx.settle();
      await detailHeading.waitFor();
      const claimButton = ctx.page.getByRole("button", { name: "Claim bounty", exact: true });
      await claimButton.waitFor();
      await focusLocator(ctx, claimButton);
      await ctx.wait(1100);
      await ctx.clearFocus();
      await ctx.capture("bounties-claim-form");

      await ctx.step("2", "Select Claim bounty to assign the work to Alice.");
      await claimButton.click();
      await ctx.page.locator("#bounty-status-filter").focus();
      const submitForm = ctx.page
        .locator("#app-view form")
        .filter({ has: ctx.page.getByRole("button", { name: "Submit work", exact: true }) })
        .first();
      const submitContent = submitForm.locator('textarea[name="content"]');
      await submitContent.waitFor();
      await ctx.page.getByText("Bounty claimed.").waitFor();
      await ctx.settle();

      await ctx.step("3", "Describe what was delivered in the Submission field.");
      await submitContent.fill(
        "Fixed the attendance form so entries survive a page refresh. Added automated tests and a short write-up explaining the fix and how to verify it.",
      );
      await ctx.wait(700);
      await focusLocator(ctx, submitForm);
      await ctx.wait(900);
      await ctx.clearFocus();
      await ctx.capture("bounties-submit-work");

      await ctx.step("4", "Select Submit work and check the submission status.");
      await submitForm.getByRole("button", { name: "Submit work", exact: true }).click();
      await ctx.page.locator("#bounty-status-filter").focus();
      await ctx.page.getByText(/Status: Submitted/).first().waitFor({ timeout: 10000 });
      await ctx.settle();
      const submissionsPanel = panelByHeading(ctx.page, "Submissions");
      await submissionsPanel.getByRole("cell", { name: "Submitted", exact: true }).first().waitFor();
      await submissionsPanel.getByRole("cell", { name: "alice", exact: true }).first().waitFor();
      await focusLocator(ctx, submissionsPanel);
      await ctx.wait(1400);
      await ctx.clearFocus();

      await ctx.end("Work submitted", [
        "Alice claimed the seeded bounty and the status moved to CLAIMED.",
        "The submission is listed under Submissions with status SUBMITTED.",
        "The reviewer can now record a decision on the work.",
      ]);
    },
  },
  {
    slug: "bounties-team",
    group: "public",
    title: "Join and manage a bounty team",
    async run(ctx) {
      const reviewer = await ensureVerifiedMfa(ctx.baseURL, "evaluator1");
      const envelopeId = await approvedEnvelopeId(reviewer);
      const bountyTitle = "Document the attendance handover checklist";
      const created = await reviewer.post(
        "/bounties",
        {
          title: bountyTitle,
          description: "Write a handover checklist for the club attendance form.",
          objective: "Produce a checklist new helpers can follow.",
          deliverables: "A one-page checklist and a short verification note.",
          acceptance_criteria: "The checklist covers opening, saving, and handing over the form.",
          category: "PROGRAMMING",
          difficulty: "STANDARD",
          reward_min: 100,
          reward_max: 500,
          max_team_size: 2,
          deadline: isoInDays(21),
          registration_deadline: isoInDays(14),
          reviewer_username: "evaluator1",
          envelope_id: envelopeId,
        },
        [200, 201],
      );
      const bountyId = created.payload.bounty ? created.payload.bounty.id : created.payload.id;
      if (!bountyId) throw new Error("team bounty id missing");
      const aliceApi = await apiLogin(ctx.baseURL, "alice");
      await aliceApi.post(`/bounties/${bountyId}/claim`, null, [200, 201]);

      await openAsUser(ctx, "bob", "bounties");
      await ctx.page.getByRole("heading", { name: "Bounties", exact: true }).first().waitFor();
      await ctx.settle();

      await ctx.title(
        "Join and manage a bounty team",
        "Bob requests a seat on Alice's claimed bounty, then Alice approves him and sets team shares.",
        ["Team shares are recorded in basis points and must total 10,000."],
      );

      await ctx.step("1", "Open the claimed team bounty and select Request to join.");
      await ctx.page
        .getByRole("button", { name: `View bounty ${bountyTitle}`, exact: true })
        .click();
      await ctx.settle();
      await ctx.page.getByRole("heading", { name: bountyTitle, exact: true }).waitFor();
      const joinButton = ctx.page.getByRole("button", { name: "Request to join", exact: true });
      await joinButton.waitFor();
      await joinButton.click();
      await ctx.page.locator("#bounty-status-filter").focus();
      await ctx.page.getByText("Join request sent.").waitFor();
      await ctx.settle();
      await ctx.page.getByText("Your join request is pending leader approval.").waitFor();
      await focusLocator(ctx, panelByHeading(ctx.page, "Team"));
      await ctx.wait(1400);
      await ctx.clearFocus();

      await ctx.step("2", "As the team leader, Alice approves the join request.");
      await openAsUser(ctx, "alice", "bounties");
      await ctx.page.getByRole("heading", { name: "Bounties", exact: true }).first().waitFor();
      await ctx.settle();
      await ctx.page
        .getByRole("button", { name: `View bounty ${bountyTitle}`, exact: true })
        .click();
      await ctx.page.locator("#bounty-status-filter").focus();
      await ctx.settle();
      await ctx.page.getByRole("heading", { name: bountyTitle, exact: true }).waitFor();
      const teamPanel = panelByHeading(ctx.page, "Team");
      const approveButton = teamPanel.getByRole("button", { name: "Approve", exact: true });
      await approveButton.waitFor();
      await approveButton.click();
      await ctx.page.locator("#bounty-status-filter").focus();
      await ctx.page.getByText("Team member approved.").waitFor();
      await ctx.settle();
      await teamPanel.getByRole("cell", { name: "Bob Ramos", exact: true }).waitFor();

      await ctx.step("3", "Set shares to 6000 and 4000 basis points, then select Save shares.");
      const aliceShare = teamPanel.getByLabel("Alice Chen share (bps)");
      const bobShare = teamPanel.getByLabel("Bob Ramos share (bps)");
      await aliceShare.waitFor();
      await aliceShare.fill("6000");
      await bobShare.fill("4000");
      await ctx.wait(700);
      await teamPanel.getByRole("button", { name: "Save shares", exact: true }).click();
      await ctx.page.locator("#bounty-status-filter").focus();
      await ctx.page.getByText("Shares updated. Changed members must consent again.").waitFor();
      await ctx.settle();
      await teamPanel.getByRole("cell", { name: /6,000 bps \(60\.00%\)/ }).waitFor();
      await teamPanel.getByRole("cell", { name: /4,000 bps \(40\.00%\)/ }).waitFor();
      await teamPanel.getByText(/Allocation pending consent/).waitFor();
      await focusLocator(ctx, teamPanel);
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.capture("bounties-team-panel");

      await ctx.end("Team shares saved", [
        "Bob joined Alice's claimed bounty and Alice approved the request.",
        "Shares were saved as 6,000 bps for Alice and 4,000 bps for Bob (100% total).",
        "Both members must accept the new allocation before payout.",
      ]);
    },
  },
  {
    slug: "bounties-defence",
    group: "public",
    title: "Answer a defence question",
    async run(ctx) {
      const reviewer = await ensureVerifiedMfa(ctx.baseURL, "evaluator1");
      const alice = await apiLogin(ctx.baseURL, "alice");
      const bounties = await alice.get("/bounties?status=OPEN");
      const bounty =
        (bounties.payload.items || []).find((item) => item.title === SEEDED_BOUNTY) ||
        (bounties.payload.items || [])[0];
      if (!bounty) throw new Error("no open bounty available for defence setup");
      await alice.post(`/bounties/${bounty.id}/claim`, null, [200, 201]);
      const submitted = await alice.post(
        `/bounties/${bounty.id}/submissions`,
        {
          content:
            "The attendance form now keeps entries in local state and saves them before a refresh. Tests cover the reload case.",
        },
        [200, 201],
      );
      const submissionId =
        submitted.payload.submission_id ||
        submitted.payload.id ||
        (submitted.payload.submission && submitted.payload.submission.id);
      if (!submissionId) throw new Error("submission id missing");
      const defence = await reviewer.post(
        `/bounties/submissions/${submissionId}/defence`,
        {
          scheduled_at: isoInDays(1),
          mode: "ASYNCHRONOUS",
          notes: "Answer in writing before the final review decision.",
        },
        [200, 201],
      );
      const defenceId = defence.payload.id || (defence.payload.defence && defence.payload.defence.id);
      if (!defenceId) throw new Error("defence id missing");
      const question = "Explain how your fix prevents lost attendance entries after a page refresh.";
      await reviewer.post(`/defences/${defenceId}/questions`, { question }, [200, 201]);

      await openAsUser(ctx, "alice", "bounties");
      await ctx.page.getByRole("heading", { name: "Bounties", exact: true }).first().waitFor();
      await ctx.settle();

      await ctx.title(
        "Answer a defence question",
        "A reviewer scheduled a written defence on Alice's submission.",
        ["The Demonstrations and defences panel lists the question and the Answer button."],
      );

      await ctx.step("1", "Find the scheduled defence in Demonstrations and defences.");
      await ctx.page.getByText("Q: " + question).waitFor({ timeout: 10000 });
      const answerButton = ctx.page.getByRole("button", { name: "Answer", exact: true });
      await answerButton.waitFor();
      await ctx.page.getByRole("button", { name: "Decline defence", exact: true }).waitFor();
      const defenceBlock = ctx.page.locator("#app-view .panel").filter({ hasText: question }).last();
      await focusLocator(ctx, defenceBlock);
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.capture("bounties-defence-panel");

      await ctx.step("2", "Select Answer and write the response in the in-app dialog.");
      await answerButton.click();
      const dialog = ctx.page.getByRole("dialog");
      await dialog.waitFor();
      const response =
        "The form keeps entries in local state and saves them before the page reloads, so a refresh no longer drops the list.";
      await dialog.getByLabel("Your answer").fill(response);
      await ctx.wait(800);
      await focusLocator(ctx, dialog);
      await ctx.wait(900);
      await ctx.clearFocus();

      await ctx.step("3", "Submit the answer and check that it is recorded.");
      await dialog.getByRole("button", { name: "Submit answer", exact: true }).click();
      await ctx.page.locator("#bounty-status-filter").focus();
      await ctx.page.getByText("Answer recorded.").waitFor();
      await ctx.settle();
      await ctx.page.getByText("A: " + response).waitFor();
      await focusLocator(ctx, ctx.page.locator("#app-view .panel").filter({ hasText: question }).last());
      await ctx.wait(1400);
      await ctx.clearFocus();

      await ctx.end("Defence answer recorded", [
        "The written answer is stored against the defence question.",
        "The question is now read-only for the participant.",
        "The reviewer can record an understanding score and outcome.",
      ]);
    },
  },
  {
    slug: "evidence-upload",
    group: "public",
    title: "Upload evidence",
    async run(ctx) {
      const tempFile = path.join(os.tmpdir(), "dcms-demo-attendance-notes.txt");
      fs.writeFileSync(
        tempFile,
        "Attendance form fix notes for the evidence upload demo.\n",
        "utf8",
      );
      try {
        await openAsUser(ctx, "alice", "evidence");
        await ctx.page.getByRole("heading", { name: "Evidence", exact: true }).first().waitFor();
        await ctx.settle();

        await ctx.title(
          "Upload evidence",
          "Attach a proof file to the club record and see it quarantined for review.",
          ["New files stay quarantined until an administrator or auditor reviews them."],
        );

        await ctx.step("1", "Choose the file, association, category, and visibility.");
        const uploadForm = ctx.page
          .locator("#app-view form")
          .filter({ has: ctx.page.getByRole("button", { name: "Upload file", exact: true }) })
          .first();
        await uploadForm.getByLabel("File").setInputFiles(tempFile);
        await uploadForm.getByLabel("Association").selectOption("GENERAL");
        await uploadForm.getByLabel("Category").selectOption("DOCUMENT");
        await uploadForm.getByLabel("Visibility").selectOption("REVIEWERS");
        await ctx.wait(800);
        await focusLocator(ctx, uploadForm);
        await ctx.wait(900);
        await ctx.clearFocus();
        await ctx.capture("evidence-upload-form");

        await ctx.step("2", "Select Upload file and wait for the upload to finish.");
        await uploadForm.getByRole("button", { name: "Upload file", exact: true }).click();
        await uploadForm.getByLabel("Association").focus();
        const recordsPanel = panelByHeading(ctx.page, "Evidence records");
        await recordsPanel.getByText("dcms-demo-attendance-notes.txt").waitFor({ timeout: 15000 });
        await ctx.settle();
        const fileRow = recordsPanel
          .locator("tr")
          .filter({ hasText: "dcms-demo-attendance-notes.txt" });
        await fileRow.getByText("Quarantined", { exact: true }).waitFor();
        await fileRow.getByText("alice", { exact: true }).waitFor();

        await ctx.step("3", "The file appears under Evidence records as Quarantined for Alice.");
        await focusLocator(ctx, recordsPanel);
        await ctx.wait(1300);
        await ctx.clearFocus();
        await ctx.capture("evidence-upload-result");
        await ctx.wait(700);

        await ctx.end("Evidence uploaded", [
          "The file was sent in chunks and stored with a content hash.",
          "Evidence records shows dcms-demo-attendance-notes.txt as Quarantined.",
          "A reviewer can now verify or reject the evidence.",
        ]);
      } finally {
        fs.rmSync(tempFile, { force: true });
      }
    },
  },
  {
    slug: "ai-subsidy-claim",
    group: "public",
    title: "Submit an AI subsidy claim",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const reviewer = await ensureVerifiedMfa(ctx.baseURL, "evaluator1");
      const models = await registerDemoModels(admin);
      const staged = await stageAcceptedSubmission(admin, reviewer);

      await openAsUser(ctx, "alice", "ai-subsidy");
      await ctx.page.getByRole("heading", { name: "AI subsidy", exact: true }).first().waitFor();
      await ctx.settle();
      const claimForm = ctx.page
        .locator("#app-view form")
        .filter({ has: ctx.page.getByRole("button", { name: "Submit claim", exact: true }) })
        .first();
      await claimForm.waitFor();
      await ctx.page.getByRole("heading", { name: "AI subsidy appeals", exact: true }).waitFor();

      await ctx.title(
        "Submit an AI subsidy claim",
        "Claim part of the extra AI cost for an accepted bounty submission.",
        ["The claim compares the model used with a lower-cost comparator."],
      );

      await ctx.step("1", "Review the claim form, claims table, and appeals panel.");
      await ctx.wait(900);
      await ctx.capture("ai-subsidy-overview");

      await ctx.step("2", "Fill in the accepted submission, models, usage, and quality scores.");
      await claimForm.locator('select[name="submission_id"]').selectOption(staged.submissionId);
      await claimForm.locator('select[name="model_id"]').selectOption(models.modelId);
      await claimForm.locator('select[name="comparator_model_id"]').selectOption(models.comparatorId);
      await claimForm.locator('input[name="period_start"]').fill(dateOnly(-6));
      await claimForm.locator('input[name="period_end"]').fill(dateOnly(0));
      await claimForm.locator('input[name="input_tokens"]').fill("1000000");
      await claimForm.locator('input[name="output_tokens"]').fill("500000");
      await claimForm.locator('input[name="functionality"]').fill("35");
      await claimForm.locator('input[name="quality"]').fill("25");
      await claimForm.locator('input[name="understanding"]').fill("25");
      await claimForm.locator('input[name="evidence"]').fill("attendance-usage-export.txt");
      await claimForm
        .locator('textarea[name="explanation"]')
        .fill("Used the flagship model to draft the attendance summary and tests.");
      await ctx.wait(800);
      await focusLocator(ctx, claimForm);
      await ctx.wait(900);
      await ctx.clearFocus();
      await ctx.capture("ai-subsidy-claim-form");

      await ctx.step("3", "Select Submit claim and read the calculated subsidy.");
      await claimForm.getByRole("button", { name: "Submit claim", exact: true }).click();
      await ctx.page.locator('#app-view select[name="claim_id"]').focus();
      const notice = ctx.page
        .locator("#app-view .alert-success")
        .filter({ hasText: /Claim submitted\. Calculated subsidy:/ });
      await notice.waitFor({ timeout: 10000 });
      const noticeText = await notice.innerText();
      if (!/Claim submitted\. Calculated subsidy: 2\.00 DC\./.test(noticeText)) {
        throw new Error("unexpected AI subsidy result: " + noticeText);
      }
      await ctx.settle();
      const claimsPanel = panelByHeading(ctx.page, "Claims");
      await claimsPanel.getByText(AI_BOUNTY_TITLE).waitFor();
      await claimsPanel.getByText("Submitted", { exact: true }).first().waitFor();
      await focusLocator(ctx, notice);
      await ctx.wait(1400);
      await ctx.clearFocus();
      await ctx.capture("ai-subsidy-claim-result");
      await ctx.wait(700);

      await ctx.end("AI subsidy claim submitted", [
        "Calculated subsidy: 2.00 DC for the accepted submission.",
        "The claim is listed in Claims with status Submitted.",
        "A reviewer can now approve it against a spending envelope or reject it.",
      ]);
    },
  },
  {
    slug: "ai-subsidy-appeal",
    group: "public",
    title: "Appeal an AI subsidy decision",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const reviewer = await ensureVerifiedMfa(ctx.baseURL, "evaluator1");
      const models = await registerDemoModels(admin);
      const staged = await stageAcceptedSubmission(admin, reviewer);
      const claimId = await createAiClaim(staged.alice, {
        bountyId: staged.bountyId,
        submissionId: staged.submissionId,
        modelId: models.modelId,
        comparatorId: models.comparatorId,
      });
      const settled = await admin.post(
        `/ai/claims/${claimId}/review`,
        {
          action: "approve",
          envelope_id: staged.envelopeId,
          note: "Usage, official prices, and the lower-cost comparator were verified.",
          functionality: 35,
          quality: 25,
          understanding: 25,
        },
        [200, 201],
      );
      if (!settled.payload.claim || settled.payload.claim.status !== "SETTLED") {
        throw new Error("claim was not settled for appeal setup");
      }

      await openAsUser(ctx, "alice", "ai-subsidy");
      await ctx.page.getByRole("heading", { name: "AI subsidy", exact: true }).first().waitFor();
      await ctx.settle();
      const appealsPanel = panelByHeading(ctx.page, "AI subsidy appeals");
      await appealsPanel.waitFor();
      const claimSelect = appealsPanel.locator('select[name="claim_id"]');
      await claimSelect.locator("option").first().waitFor({ state: "attached", timeout: 10000 });

      await ctx.title(
        "Appeal an AI subsidy decision",
        "Open an appeal on a settled claim and explain what the review missed.",
        ["Appeals are available for settled or rejected claims only."],
      );

      await ctx.step("1", "Choose the settled claim and write the reason and evidence.");
      await claimSelect.selectOption(claimId);
      await appealsPanel
        .locator('textarea[name="reason"]')
        .fill("The comparator price used in the decision was out of date for the claimed week.");
      await appealsPanel
        .locator('textarea[name="evidence"]')
        .fill("Official provider price page captured on the claim date.");
      await ctx.wait(800);
      await focusLocator(ctx, appealsPanel);
      await ctx.wait(900);
      await ctx.clearFocus();
      await ctx.capture("ai-subsidy-appeal-form");

      await ctx.step("2", "Select Open appeal.");
      await appealsPanel.getByRole("button", { name: "Open appeal", exact: true }).click();
      await claimSelect.focus();
      const appealNotice = ctx.page
        .locator("#app-view .alert-success")
        .filter({ hasText: "Appeal opened." });
      await appealNotice.waitFor({ timeout: 10000 });
      await ctx.settle();
      const appealsList = appealsPanel.locator(".table-wrap");
      await appealsList.getByText("alice", { exact: true }).waitFor();
      await appealsList.getByText("Open", { exact: true }).waitFor();

      await ctx.step("3", "The appeal is listed with status Open for an independent reviewer.");
      await focusLocator(ctx, appealsPanel);
      await ctx.wait(1400);
      await ctx.clearFocus();

      await ctx.end("Appeal opened", [
        "The settled claim now has an open appeal.",
        "The appeal table lists the claimant, model, and status Open.",
        "An independent reviewer can uphold, overturn, or dismiss it.",
      ]);
    },
  },
  {
    slug: "governance-vote",
    group: "public",
    title: "Cast a governance vote",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const created = await admin.post(
        "/governance/proposals",
        {
          kind: "ISSUANCE",
          category: "EDUCATIONAL_REWARD",
          amount: 2500,
          recipient_username: "bob",
          title: "Fund the attendance form follow-up",
          rationale:
            "Reward the follow-up work that keeps the club attendance records reliable.",
          financial_impact: "Issues 25.00 DC from the educational reward allocation.",
          supply_change: "+25.00 DC",
          purchasing_power_impact: "Small and monitored by the council.",
        },
        [200, 201],
      );
      const proposalId = created.payload.proposal ? created.payload.proposal.id : created.payload.id;
      if (!proposalId) throw new Error("proposal id missing");
      const evaluator = await ensureVerifiedMfa(ctx.baseURL, "evaluator1");

      await openAsClient(ctx, evaluator, "governance");
      await ctx.page.getByRole("heading", { name: "Governance", exact: true }).first().waitFor();
      await ctx.settle();
      const viewProposal = ctx.page.getByRole("button", {
        name: "View proposal Fund the attendance form follow-up",
        exact: true,
      });
      await viewProposal.waitFor();
      const proposalHeading = ctx.page.getByRole("heading", {
        name: "Fund the attendance form follow-up",
        exact: true,
      });
      const voteHeading = ctx.page.getByRole("heading", { name: "Cast your vote", exact: true });

      await ctx.title(
        "Cast a governance vote",
        "As a DMC member with MFA, evaluator1 votes on an open issuance proposal.",
        ["Votes are recorded in the Votes table and the tally updates."],
      );

      await ctx.step("1", "Open the proposal and read the rationale, tally, and votes.");
      await viewProposal.click();
      await ctx.page.locator("#governance-status-filter").focus();
      await ctx.settle();
      await proposalHeading.waitFor();
      await voteHeading.waitFor();
      const tallyPanel = ctx.page
        .locator("#app-view .panel")
        .filter({ has: ctx.page.getByRole("heading", { name: "Tally", exact: true }) })
        .first();
      const tallyBefore = await tallyPanel.innerText();
      await focusLocator(ctx, proposalHeading);
      await ctx.wait(1100);
      await ctx.clearFocus();
      await ctx.capture("governance-overview");

      await ctx.step("2", "Choose APPROVE, enter a reason, and review the vote form.");
      const votePanel = panelByHeading(ctx.page, "Cast your vote");
      await votePanel.locator('select[name="vote"]').selectOption("APPROVE");
      await votePanel
        .locator('textarea[name="reason"]')
        .fill("The issuance supports reliable attendance records and fits the educational reward policy.");
      await ctx.wait(700);
      await focusLocator(ctx, votePanel);
      await ctx.wait(900);
      await ctx.clearFocus();
      await ctx.capture("governance-vote-form");

      await ctx.step("3", "Select Submit vote.");
      await votePanel.getByRole("button", { name: "Submit vote", exact: true }).click();
      await ctx.page.locator("#governance-status-filter").focus();
      const voteNotice = ctx.page
        .locator("#app-view .alert-success")
        .filter({ hasText: "Vote recorded." });
      await voteNotice.waitFor({ timeout: 10000 });
      await ctx.settle();
      const votesPanel = ctx.page
        .locator("#app-view .panel")
        .filter({ has: ctx.page.getByRole("heading", { name: "Votes", exact: true }) })
        .first();
      await votesPanel.getByRole("cell", { name: "evaluator1", exact: true }).waitFor();
      await votesPanel.getByRole("cell", { name: "APPROVE", exact: true }).waitFor();
      await ctx.page.getByText("You have already voted on this proposal.").waitFor();
      const tallyAfter = await tallyPanel.innerText();
      if (tallyAfter === tallyBefore) throw new Error("tally did not update after voting");

      await ctx.step("4", "The vote is recorded and the tally is updated.");
      await focusLocator(ctx, votesPanel);
      await ctx.wait(1400);
      await ctx.clearFocus();

      await ctx.end("Vote recorded", [
        "evaluator1 voted APPROVE with a recorded reason.",
        "The Votes table lists evaluator1 and the tally reflects the new vote.",
        "The page confirms that this member has already voted.",
      ]);
    },
  },
  {
    slug: "governance-proposal",
    group: "public",
    title: "Create a governance proposal",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");

      await openAsClient(ctx, admin, "governance");
      await ctx.page.getByRole("heading", { name: "Governance", exact: true }).first().waitFor();
      await ctx.settle();
      const createPanel = panelByHeading(ctx.page, "Create a proposal");
      await createPanel.waitFor();

      await ctx.title(
        "Create a governance proposal",
        "As a DMC member with verified MFA, open an issuance proposal paying Bob.",
        ["Only DMC members see Create a proposal, and the action requires MFA."],
      );

      await ctx.step(
        "1",
        "Fill in Kind, Category, Amount, Recipient, Title, Rationale, and impact fields.",
      );
      await createPanel.locator('select[name="kind"]').selectOption("ISSUANCE");
      await createPanel.locator('select[name="category"]').selectOption("EDUCATIONAL_REWARD");
      await createPanel.locator('input[name="amount"]').fill("25.00");
      await createPanel.locator('input[name="recipient_username"]').fill("bob");
      await createPanel.locator('input[name="title"]').fill("Reward the attendance form follow-up");
      await createPanel
        .locator('textarea[name="rationale"]')
        .fill("Reward the follow-up work that keeps attendance records reliable for every club session.");
      await createPanel
        .locator('textarea[name="financial_impact"]')
        .fill("Issues 25.00 DC from the educational reward allocation.");
      await createPanel
        .locator('textarea[name="supply_change"]')
        .fill("+25.00 DC outstanding supply.");
      await createPanel
        .locator('textarea[name="purchasing_power_impact"]')
        .fill("Small and monitored by the council.");
      await ctx.wait(800);
      await focusLocator(ctx, createPanel);
      await ctx.wait(900);
      await ctx.clearFocus();
      await ctx.capture("governance-proposal-form");

      await ctx.step("2", "Select Create proposal.");
      await createPanel.getByRole("button", { name: "Create proposal", exact: true }).click();
      const createdNotice = ctx.page
        .locator("#app-view .alert-success")
        .filter({ hasText: "Proposal created." });
      await createdNotice.waitFor({ timeout: 10000 });
      await ctx.settle();
      const viewButton = ctx.page.getByRole("button", {
        name: "View proposal Reward the attendance form follow-up",
        exact: true,
      });
      await viewButton.waitFor();

      await ctx.step("3", "Open the new proposal and verify the recipient and status.");
      await viewButton.click();
      await ctx.settle();
      const detailHeading = ctx.page.getByRole("heading", {
        name: "Reward the attendance form follow-up",
        exact: true,
      });
      await detailHeading.waitFor();
      await ctx.page.getByText("Recipient: bob").waitFor();
      await ctx.page.getByText(/Status: Open/).first().waitFor();
      await focusLocator(ctx, detailHeading);
      await ctx.wait(1400);
      await ctx.clearFocus();

      await ctx.end("Proposal created", [
        "The ISSUANCE proposal asks for 25.00 DC to be issued to bob.",
        "It appears in the Proposals table with status OPEN.",
        "DMC members can now cast votes on the proposal.",
      ]);
    },
  },
  {
    slug: "work-staff-screens",
    group: "public",
    screensOnly: true,
    title: "Staff review screens",
    async run(ctx) {
      const admin = await ensureVerifiedMfa(ctx.baseURL, "admin");
      const reviewer = await ensureVerifiedMfa(ctx.baseURL, "evaluator1");
      const alice = await apiLogin(ctx.baseURL, "alice");

      await uploadEvidence(
        alice,
        "attendance-form-notes.txt",
        "Attendance form fix notes and test output.\n",
      );

      const models = await registerDemoModels(admin);
      const staged = await stageAcceptedSubmission(admin, reviewer);
      await createAiClaim(staged.alice, {
        bountyId: staged.bountyId,
        submissionId: staged.submissionId,
        modelId: models.modelId,
        comparatorId: models.comparatorId,
      });

      await openAsClient(ctx, admin, "evidence");
      await ctx.page.getByRole("heading", { name: "Evidence", exact: true }).first().waitFor();
      await ctx.settle();
      const evidenceReviewForm = ctx.page
        .locator("#app-view form")
        .filter({ has: ctx.page.getByRole("button", { name: "Record review", exact: true }) })
        .first();
      await evidenceReviewForm.waitFor();
      const evidenceSelect = ctx.page.locator('#app-view select[name="evidence_id"]');
      await evidenceSelect.locator("option").first().waitFor({ state: "attached" });
      await evidenceSelect.focus();
      await ctx.capture("evidence-overview");
      await evidenceReviewForm.getByLabel("Decision").selectOption("CLARIFICATION_REQUIRED");
      await evidenceReviewForm
        .getByLabel("Reason")
        .fill("Please upload the signed attendance sheet for the same date.");
      await ctx.wait(600);
      await ctx.capture("evidence-review-form");

      await openAsClient(ctx, admin, "ai-subsidy");
      await ctx.page.getByRole("heading", { name: "AI subsidy", exact: true }).first().waitFor();
      await ctx.settle();
      const reviewBlock = ctx.page
        .locator("#app-view .report-block")
        .filter({ hasText: AI_BOUNTY_TITLE })
        .first();
      await reviewBlock.waitFor();
      await reviewBlock
        .locator('select[name="envelope_id"] option')
        .first()
        .waitFor({ state: "attached" });
      await reviewBlock
        .locator('input[name="note"]')
        .fill("Usage, official prices, and the lower-cost comparator were verified.");
      await ctx.wait(600);
      await ctx.capture("ai-subsidy-review");

      await openAsClient(ctx, admin, "governance");
      await ctx.page.getByRole("heading", { name: "Governance", exact: true }).first().waitFor();
      await ctx.settle();
      const suspensionPanel = panelByHeading(ctx.page, "Deadline suspensions");
      const scopeSelect = suspensionPanel.locator('select[name="scope"]');
      await scopeSelect.waitFor();
      await scopeSelect.selectOption("BOUNTY");
      await suspensionPanel.locator('input[name="reference_id"]').fill(staged.bountyId);
      await suspensionPanel
        .locator('input[name="original_deadline"]')
        .fill(localDateTimeInHours(24));
      await suspensionPanel
        .locator('input[name="revised_deadline"]')
        .fill(localDateTimeInHours(48));
      await suspensionPanel
        .locator('textarea[name="reason"]')
        .fill("The club room closed for two days, so the submission deadline was extended.");
      await ctx.wait(600);
      await ctx.capture("governance-suspension-form");

      await ctx.end("Staff screens captured", [
        "Reviewer and administrator screens were opened with real data.",
      ]);
    },
  },
  {
    slug: "work-reviewer-review-form",
    group: "public",
    screensOnly: true,
    title: "Reviewer submission review form",
    async run(ctx) {
      const reviewer = await ensureVerifiedMfa(ctx.baseURL, "evaluator1");
      const alice = await apiLogin(ctx.baseURL, "alice");
      const list = await alice.get("/bounties?status=OPEN");
      const seeded =
        (list.payload.items || []).find((item) => item.title === SEEDED_BOUNTY) ||
        (list.payload.items || [])[0];
      if (!seeded) throw new Error("seeded bounty not found");
      await alice.post(`/bounties/${seeded.id}/claim`, null, [200, 201]);
      await alice.post(
        `/bounties/${seeded.id}/submissions`,
        {
          content:
            "Fixed the attendance form so entries survive a refresh, with tests and a short write-up.",
        },
        [200, 201],
      );

      await openAsClient(ctx, reviewer, "bounties");
      await ctx.page.getByRole("heading", { name: "Bounties", exact: true }).first().waitFor();
      await ctx.settle();
      const bountyFilter = ctx.page.locator("#bounty-status-filter");
      await bountyFilter.focus();
      await ctx.page
        .getByRole("button", { name: `View bounty ${SEEDED_BOUNTY}`, exact: true })
        .click();
      await bountyFilter.focus();
      await ctx.page.getByRole("heading", { name: SEEDED_BOUNTY, exact: true }).waitFor();
      await ctx.settle();
      const reviewHeading = ctx.page.getByRole("heading", {
        name: "Review a submission",
        exact: true,
      });
      await reviewHeading.waitFor();
      const reviewPanel = ctx.page
        .locator("#app-view .panel")
        .filter({ has: reviewHeading })
        .last();
      const reviewForm = reviewPanel.locator("form").first();
      await reviewForm.getByLabel(/Functional correctness/).fill("90");
      await reviewForm.getByLabel(/Technical understanding/).fill("85");
      await reviewForm.getByLabel(/^Testing/).fill("90");
      await reviewForm.getByLabel(/Maintainability/).fill("85");
      await reviewForm.getByLabel(/Collaboration/).fill("80");
      await reviewForm
        .getByLabel("Comments")
        .fill("Clear fix, tests cover the reload case, and the write-up is easy to follow.");
      await reviewForm.getByLabel("Reward amount").fill("10.00");
      await ctx.wait(700);
      await ctx.capture("bounties-review-form");
      await ctx.end("Review form captured", [
        "Reviewer form rendered with real submission data.",
      ]);
    },
  },
];
