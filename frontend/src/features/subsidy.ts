import { generateIdempotencyKey, get, post } from "../core/api-client";
import { hasAnyRole } from "../core/application";
import {
  alertBox,
  buttonEl,
  clearChildren,
  el,
  formField,
  heading,
  inputEl,
  paragraph,
  selectEl,
  setNotice,
  showError,
  showLoading,
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { formatDc, formatUtc, humanize, toNumber } from "../core/format";
import { isRecord, readString } from "../core/json";

interface Submission {
  submission_id: string;
  bounty_id: string;
  title: string;
  reward: number;
  reward_min: number;
  reward_max: number;
  review_id: string | null;
}

interface ModelOption {
  id: string;
  provider: string;
  model_name: string;
  model_version: string;
  input_price_micro_per_mtok: number;
  output_price_micro_per_mtok: number;
}

interface Envelope {
  id: string;
  title: string;
  remaining: number;
}

interface Eligibility {
  submissions: Submission[];
  models: ModelOption[];
  envelopes: Envelope[];
  is_reviewer: boolean;
}

interface Claim {
  id: string;
  bounty_title: string;
  member_username: string;
  provider: string;
  model_name: string;
  model_version: string;
  period_start: string;
  period_end: string;
  input_tokens: number;
  output_tokens: number;
  functionality: number;
  quality: number;
  understanding: number;
  quality_score: string;
  actual_cost_micro: number;
  comparator_cost_micro: number;
  recognized_cost_micro: number;
  base_reward: number;
  subsidy_ceiling: number;
  subsidy: number;
  status: string;
  decision_note: string;
  reviewer_username: string | null;
  created_at: string;
}

function asNumber(value: unknown): number {
  return typeof value === "number" || typeof value === "string"
    ? toNumber(value)
    : 0;
}

function optionalString(raw: Record<string, unknown>, key: string): string | null {
  var value = raw[key];
  return typeof value === "string" ? value : null;
}

function parseEligibility(data: unknown): Eligibility {
  var result: Eligibility = {
    submissions: [],
    models: [],
    envelopes: [],
    is_reviewer: false,
  };
  if (!isRecord(data)) {
    return result;
  }
  result.is_reviewer = data["is_reviewer"] === true;
  if (Array.isArray(data["submissions"])) {
    (data["submissions"] as unknown[]).forEach(function (item) {
      if (isRecord(item)) {
        result.submissions.push({
          submission_id: readString(item, "submission_id"),
          bounty_id: readString(item, "bounty_id"),
          title: readString(item, "title"),
          reward: asNumber(item["reward"]),
          reward_min: asNumber(item["reward_min"]),
          reward_max: asNumber(item["reward_max"]),
          review_id: optionalString(item, "review_id"),
        });
      }
    });
  }
  if (Array.isArray(data["models"])) {
    (data["models"] as unknown[]).forEach(function (item) {
      if (isRecord(item)) {
        result.models.push({
          id: readString(item, "id"),
          provider: readString(item, "provider"),
          model_name: readString(item, "model_name"),
          model_version: readString(item, "model_version"),
          input_price_micro_per_mtok: asNumber(item["input_price_micro_per_mtok"]),
          output_price_micro_per_mtok: asNumber(item["output_price_micro_per_mtok"]),
        });
      }
    });
  }
  if (Array.isArray(data["envelopes"])) {
    (data["envelopes"] as unknown[]).forEach(function (item) {
      if (isRecord(item)) {
        result.envelopes.push({
          id: readString(item, "id"),
          title: readString(item, "title"),
          remaining: asNumber(item["remaining"]),
        });
      }
    });
  }
  return result;
}

function parseClaims(data: unknown): Claim[] {
  var items: Claim[] = [];
  if (!isRecord(data) || !Array.isArray(data["items"])) {
    return items;
  }
  (data["items"] as unknown[]).forEach(function (item) {
    if (!isRecord(item)) {
      return;
    }
    items.push({
      id: readString(item, "id"),
      bounty_title: readString(item, "bounty_title"),
      member_username: readString(item, "member_username"),
      provider: readString(item, "provider"),
      model_name: readString(item, "model_name"),
      model_version: readString(item, "model_version"),
      period_start: readString(item, "period_start"),
      period_end: readString(item, "period_end"),
      input_tokens: asNumber(item["input_tokens"]),
      output_tokens: asNumber(item["output_tokens"]),
      functionality: asNumber(item["functionality"]),
      quality: asNumber(item["quality"]),
      understanding: asNumber(item["understanding"]),
      quality_score: readString(item, "quality_score"),
      actual_cost_micro: asNumber(item["actual_cost_micro"]),
      comparator_cost_micro: asNumber(item["comparator_cost_micro"]),
      recognized_cost_micro: asNumber(item["recognized_cost_micro"]),
      base_reward: asNumber(item["base_reward"]),
      subsidy_ceiling: asNumber(item["subsidy_ceiling"]),
      subsidy: asNumber(item["subsidy"]),
      status: readString(item, "status"),
      decision_note: readString(item, "decision_note"),
      reviewer_username: optionalString(item, "reviewer_username"),
      created_at: readString(item, "created_at"),
    });
  });
  return items;
}

function usd(micro: number): string {
  return "$" + (micro / 1000000).toFixed(4);
}

export function renderSubsidy(container: HTMLElement): void {
  var feedback = alertBox();
  var body = el("div");
  var state: { eligibility: Eligibility; claims: Claim[] } = {
    eligibility: { submissions: [], models: [], envelopes: [], is_reviewer: false },
    claims: [],
  };

  container.appendChild(heading("AI subsidy", 1));
  container.appendChild(
    paragraph(
      "AI subsidy shares part of the extra cost of using a more expensive AI model for an accepted bounty submission. It is not a bonus for using AI, and a higher price never improves an assessment. Only usage with verified token counts, official model prices, and a lower-cost comparator is recognized. Actual cost is the cost at official prices; recognized cost is the extra cost above the lower-cost comparator. The subsidy is the lower of the quality ceiling (3% to 20% of the base reward, rising with the quality score) and 25% of the recognized cost.",
      "muted",
    ),
  );
  container.appendChild(feedback);
  container.appendChild(body);

  function load(callback?: () => void): void {
    showLoading(body, "Loading claims...");
    get<unknown>("/ai/eligibility", function (eligibilityError, eligibilityData) {
      if (eligibilityError) {
        setNotice(feedback, eligibilityError.message, "error");
        showError(
          body,
          "Could not load AI eligibility.",
          function () {
            load();
          },
          "/guide/ai-subsidy.html",
        );
        return;
      }
      state.eligibility = parseEligibility(eligibilityData);
      get<unknown>("/ai/claims?limit=100", function (claimError, claimData) {
        if (claimError) {
          setNotice(feedback, claimError.message, "error");
          showError(
            body,
            "Could not load claims.",
            function () {
              load();
            },
            "/guide/ai-subsidy.html",
          );
          return;
        }
        state.claims = parseClaims(claimData);
        render(callback);
      });
    });
  }

  function modelLabel(model: ModelOption): string {
    return model.provider + " " + model.model_name +
      (model.model_version ? " " + model.model_version : "");
  }

  function render(callback?: () => void): void {
    clearChildren(body);
    renderClaimForm();
    renderClaims();
    if (state.eligibility.is_reviewer) {
      renderReviewQueue();
    }
    if (hasAnyRole(["ADMIN", "DMC_MEMBER"])) {
      renderModelForm();
    }
    if (callback) {
      callback();
    }
  }

  function renderClaimForm(): void {
    var panel = el("div", "panel");
    panel.appendChild(heading("Submit a claim", 2));
    if (state.eligibility.submissions.length === 0) {
      panel.appendChild(
        paragraph("No accepted submissions with a reward grant are available.", "muted"),
      );
      body.appendChild(panel);
      return;
    }
    if (state.eligibility.models.length === 0) {
      panel.appendChild(
        paragraph(
          "No model prices are registered yet. An administrator must add the official model prices before a claim can be submitted.",
          "muted",
        ),
      );
      body.appendChild(panel);
      return;
    }
    panel.appendChild(
      paragraph(
        "Fill in the model, usage period, token counts, and rubric scores for one accepted submission. When you submit, the subsidy is calculated and the claim waits in the review queue; a reviewer can approve it against a spending envelope or reject it.",
        "muted small",
      ),
    );
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var submission = selectEl("submission_id", []);
    state.eligibility.submissions.forEach(function (item) {
      var option = document.createElement("option");
      option.value = item.submission_id;
      option.textContent =
        item.title + " (" + formatDc(item.reward) + " base)";
      submission.appendChild(option);
    });
    var model = selectEl("model_id", []);
    var comparator = selectEl("comparator_model_id", []);
    state.eligibility.models.forEach(function (item) {
      var option = document.createElement("option");
      option.value = item.id;
      option.textContent = modelLabel(item);
      model.appendChild(option);
      var comparison = document.createElement("option");
      comparison.value = item.id;
      comparison.textContent = modelLabel(item);
      comparator.appendChild(comparison);
    });
    if (comparator.options.length > 1) {
      comparator.selectedIndex = 1;
    }
    var periodStart = inputEl("period_start", "date");
    var periodEnd = inputEl("period_end", "date");
    var now = new Date();
    var weekAgo = new Date(now.getTime() - 7 * 24 * 60 * 60 * 1000);
    periodEnd.value = now.toISOString().substring(0, 10);
    periodStart.value = weekAgo.toISOString().substring(0, 10);
    var inputTokens = inputEl("input_tokens", "number");
    inputTokens.value = "0";
    var outputTokens = inputEl("output_tokens", "number");
    outputTokens.value = "0";
    var cachedTokens = inputEl("cached_input_tokens", "number");
    cachedTokens.value = "0";
    var toolCost = inputEl("tool_cost_micro", "number");
    toolCost.value = "0";
    var functionality = inputEl("functionality", "number");
    functionality.value = "0";
    var quality = inputEl("quality", "number");
    quality.value = "0";
    var understanding = inputEl("understanding", "number");
    understanding.value = "0";
    var evidence = inputEl("evidence", "text");
    evidence.setAttribute("maxlength", "2000");
    var explanation = textAreaEl("explanation", 3);
    var submit = buttonEl("Submit claim", "submit", "button-primary");
    form.appendChild(
      formField(
        "Accepted submission",
        submission,
        "An accepted bounty submission with a recorded reward grant. Its reward is the base for the subsidy ceiling.",
      ),
    );
    form.appendChild(
      formField(
        "Model",
        model,
        "The model you actually used. Its official price is set in the model pricing registry.",
      ),
    );
    form.appendChild(
      formField(
        "Lower-cost comparator",
        comparator,
        "A cheaper model that could have done the same work. Recognized cost is the extra cost above this comparator.",
      ),
    );
    form.appendChild(formField("Usage start", periodStart, "First day of the usage period."));
    form.appendChild(
      formField(
        "Usage end",
        periodEnd,
        "Last day of the usage period. The same model and period can be claimed only once per submission.",
      ),
    );
    form.appendChild(
      formField("Input tokens", inputTokens, "Input tokens from the provider's usage report."),
    );
    form.appendChild(
      formField("Output tokens", outputTokens, "Output tokens from the provider's usage report."),
    );
    form.appendChild(
      formField(
        "Cached input tokens",
        cachedTokens,
        "Cached input tokens from the provider's usage report, if any.",
      ),
    );
    form.appendChild(
      formField(
        "Direct tool cost, micro-USD",
        toolCost,
        "Tool fees in micro-USD. 1,000,000 micro-USD = $1.00.",
      ),
    );
    form.appendChild(
      formField("Functionality 0-35", functionality, "How well the work runs, scored 0 to 35."),
    );
    form.appendChild(formField("Quality 0-25", quality, "Output quality, scored 0 to 25."));
    form.appendChild(
      formField(
        "Understanding 0-25",
        understanding,
        "Demonstrated understanding, scored 0 to 25. Together the three scores give a quality score out of 100; 70 or more is needed to approve.",
      ),
    );
    form.appendChild(
      formField(
        "Evidence reference",
        evidence,
        "Where usage and cost can be checked, such as an evidence record ID. Do not include secrets or API keys.",
      ),
    );
    form.appendChild(
      formField(
        "Explanation",
        explanation,
        "Plain summary of what the AI was used for and why this model was needed.",
      ),
    );
    form.appendChild(submit);
    panel.appendChild(form);
    body.appendChild(panel);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      var selectedSubmission =
        state.eligibility.submissions[submission.selectedIndex];
      if (!selectedSubmission) {
        setNotice(feedback, "Choose an accepted submission.", "error");
        return;
      }
      submit.disabled = true;
      post<unknown>(
        "/ai/claims",
        {
          bounty_id: selectedSubmission.bounty_id,
          submission_id: submission.value,
          model_id: model.value,
          comparator_model_id: comparator.value,
          period_start: periodStart.value,
          period_end: periodEnd.value,
          input_tokens: Number(inputTokens.value),
          output_tokens: Number(outputTokens.value),
          cached_input_tokens: Number(cachedTokens.value),
          tool_cost_micro: Number(toolCost.value),
          functionality: Number(functionality.value),
          quality: Number(quality.value),
          understanding: Number(understanding.value),
          evidence: evidence.value.trim(),
          explanation: explanation.value.trim(),
        },
        function (error, data) {
          submit.disabled = false;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          var calculation =
            isRecord(data) && isRecord(data["calculation"]) ? data["calculation"] : null;
          var subsidy = calculation ? asNumber(calculation["subsidy"]) : 0;
          setNotice(
            feedback,
            "Claim submitted. Calculated subsidy: " + formatDc(subsidy) + ".",
            "success",
          );
          load();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });
  }

  function renderClaims(): void {
    var panel = el("div", "panel");
    panel.appendChild(heading("Claims", 2));
    panel.appendChild(
      paragraph(
        "Each claim shows the calculated subsidy and its current status. Waiting claims are reviewed by a reviewer; settled or rejected claims can be appealed below.",
        "muted small",
      ),
    );
    if (state.claims.length === 0) {
      panel.appendChild(paragraph("No claims yet.", "muted"));
      body.appendChild(panel);
      return;
    }
    var rows: Array<Array<Node | string>> = [];
    state.claims.forEach(function (claim) {
      rows.push([
        claim.bounty_title,
        state.eligibility.is_reviewer ? claim.member_username : claim.model_name,
        formatUtc(claim.period_start) + " to " + formatUtc(claim.period_end),
        humanize(claim.status),
        asNumber(claim.quality_score).toFixed(2),
        formatDc(claim.subsidy),
        formatUtc(claim.created_at),
      ]);
    });
    panel.appendChild(
      wrapTable(
        tableEl(
          ["Bounty", state.eligibility.is_reviewer ? "Member" : "Model", "Period", "Status", "Quality", "Subsidy", "Created"],
          rows,
        ),
      ),
    );
    body.appendChild(panel);
  }

  function renderReviewQueue(): void {
    var pending = state.claims.filter(function (claim) {
      return claim.status === "SUBMITTED" || claim.status === "UNDER_REVIEW";
    });
    var panel = el("div", "panel");
    panel.appendChild(heading("Review queue", 2));
    panel.appendChild(
      paragraph(
        "Actual cost is calculated from official model prices, comparator cost is the cheaper model, and recognized cost is the extra cost above the comparator. Adjust the scores if needed, write a decision note, and approve against a spending envelope or reject. Approval pays the subsidy and records XP; rejection notifies the claimant.",
        "muted small",
      ),
    );
    if (pending.length === 0) {
      panel.appendChild(paragraph("No claims are waiting for review.", "muted"));
      body.appendChild(panel);
      return;
    }
    pending.forEach(function (claim) {
      var details = el("div", "report-block");
      details.appendChild(heading(claim.bounty_title + " by " + claim.member_username, 3));
      details.appendChild(
        paragraph(
          "Model: " + claim.model_name +
            " | Actual cost: " + usd(claim.actual_cost_micro) +
            " | Lower-cost comparator: " + usd(claim.comparator_cost_micro) +
            " | Recognized cost (extra cost above comparator): " + usd(claim.recognized_cost_micro),
          "muted small",
        ),
      );
      var envelope = selectEl("envelope_id", []);
      state.eligibility.envelopes.forEach(function (item) {
        var option = document.createElement("option");
        option.value = item.id;
        option.textContent = item.title + " (" + formatDc(item.remaining) + " left)";
        envelope.appendChild(option);
      });
      var functionality = inputEl("functionality", "number");
      functionality.value = String(claim.functionality);
      var quality = inputEl("quality", "number");
      quality.value = String(claim.quality);
      var understanding = inputEl("understanding", "number");
      understanding.value = String(claim.understanding);
      var note = inputEl("note", "text");
      note.value = claim.decision_note;
      details.appendChild(
        formField(
          "Envelope",
          envelope,
          "Spending envelope (a pre-approved limit, not a wallet) that funds this subsidy. Required to approve.",
        ),
      );
      details.appendChild(formField("Functionality", functionality, "Score 0 to 35."));
      details.appendChild(formField("Quality", quality, "Score 0 to 25."));
      details.appendChild(formField("Understanding", understanding, "Score 0 to 25."));
      details.appendChild(
        formField(
          "Decision note",
          note,
          "Required for approval and rejection. Explain the decision for the claimant.",
        ),
      );
      var actions = el("div", "toolbar");
      var approve = buttonEl("Approve", "button", "button-primary");
      var reject = buttonEl("Reject", "button", "button-danger");
      actions.appendChild(approve);
      actions.appendChild(reject);
      details.appendChild(actions);
      approve.addEventListener("click", function () {
        review(claim, "approve", note.value, functionality.value, quality.value, understanding.value, envelope.value);
      });
      reject.addEventListener("click", function () {
        review(claim, "reject", note.value, functionality.value, quality.value, understanding.value, "");
      });
      panel.appendChild(details);
    });
    body.appendChild(panel);
  }

  function review(
    claim: Claim,
    action: string,
    note: string,
    functionality: string,
    quality: string,
    understanding: string,
    envelopeId: string,
  ): void {
    if (!note.trim()) {
      setNotice(feedback, "A decision note is required.", "error");
      return;
    }
    if (action === "approve" && !envelopeId) {
      setNotice(feedback, "An approved funding envelope is required.", "error");
      return;
    }
    post<unknown>(
      "/ai/claims/" + encodeURIComponent(claim.id) + "/review",
      {
        action: action,
        note: note.trim(),
        functionality: Number(functionality),
        quality: Number(quality),
        understanding: Number(understanding),
        envelope_id: action === "approve" ? envelopeId : undefined,
      },
      function (error, data) {
        if (error) {
          setNotice(feedback, error.message, "error");
          return;
        }
        var settlement =
          isRecord(data) && isRecord(data["claim"]) ? data["claim"] : null;
        setNotice(
          feedback,
          action === "approve"
            ? "Claim settled for " + formatDc(settlement ? asNumber(settlement["subsidy"]) : 0) + "."
            : "Claim rejected.",
          "success",
        );
        load();
      },
    );
  }

  function renderModelForm(): void {
    var panel = el("div", "panel");
    panel.appendChild(heading("Model pricing registry", 2));
    panel.appendChild(
      paragraph(
        "Enter official prices in USD per million tokens. Do not invent a price.",
        "muted small",
      ),
    );
    panel.appendChild(
      paragraph(
        "These prices are used to calculate actual cost and comparator cost. Registering a model adds it to the claim form and the lower-cost comparator list.",
        "muted small",
      ),
    );
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var provider = inputEl("provider", "text");
    var modelName = inputEl("model_name", "text");
    var modelVersion = inputEl("model_version", "text");
    var inputPrice = inputEl("input_price", "number");
    var outputPrice = inputEl("output_price", "number");
    var reference = inputEl("official_reference", "text");
    var submit = buttonEl("Register model", "submit", "button-primary");
    form.appendChild(formField("Provider", provider, "For example: OpenAI, Anthropic."));
    form.appendChild(formField("Model", modelName, "Model name as listed by the provider."));
    form.appendChild(
      formField("Version", modelVersion, "Model version or snapshot, if the provider lists one."),
    );
    form.appendChild(
      formField(
        "Input price, USD per million tokens",
        inputPrice,
        "Official price for input tokens.",
      ),
    );
    form.appendChild(
      formField(
        "Output price, USD per million tokens",
        outputPrice,
        "Official price for output tokens.",
      ),
    );
    form.appendChild(
      formField(
        "Official reference",
        reference,
        "Link or citation for the provider's official price list.",
      ),
    );
    form.appendChild(submit);
    panel.appendChild(form);
    body.appendChild(panel);
    form.addEventListener("submit", function (event) {
      event.preventDefault();
      submit.disabled = true;
      post<unknown>(
        "/ai/models",
        {
          provider: provider.value.trim(),
          model_name: modelName.value.trim(),
          model_version: modelVersion.value.trim(),
          input_price_micro_per_mtok: Math.round(Number(inputPrice.value) * 1000000),
          output_price_micro_per_mtok: Math.round(Number(outputPrice.value) * 1000000),
          official_reference: reference.value.trim(),
        },
        function (error) {
          submit.disabled = false;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(feedback, "Model registered.", "success");
          form.reset();
          load();
        },
      );
    });
  }

  load();
  renderAppeals(container);
}

function renderAppeals(container: HTMLElement): void {
  var panel = el("div", "panel");
  panel.appendChild(heading("AI subsidy appeals", 2));
  panel.appendChild(
    paragraph(
      "A claimant may appeal a settled or rejected claim. An independent reviewer records the outcome. An overturned appeal may change the amount paid: a positive adjustment is paid from an approved spending envelope, a negative adjustment (clawback) takes DC back from the claimant's wallet, and zero leaves DC unchanged.",
      "muted small",
    ),
  );
  var notice = alertBox();
  var list = el("div");
  panel.appendChild(notice);
  panel.appendChild(list);
  container.appendChild(panel);

  var claimSelect = selectEl("claim_id", [], false);
  var reason = textAreaEl("reason", 3);
  var evidence = textAreaEl("evidence", 2);
  var submit = buttonEl("Open appeal", "submit", "button-primary");
  var form = document.createElement("form");
  form.setAttribute("novalidate", "novalidate");
  form.appendChild(
    paragraph(
      "Choose a settled or rejected claim and explain why it should be reviewed again. Opening an appeal sends it to an independent reviewer; only one open appeal is allowed per claim.",
      "muted small",
    ),
  );
  form.appendChild(
    formField("Claim", claimSelect, "Only settled or rejected claims can be appealed."),
  );
  form.appendChild(
    formField("Reason", reason, "At least 20 characters. Explain what the review missed."),
  );
  form.appendChild(
    formField("Evidence", evidence, "Optional text evidence to support the appeal."),
  );
  form.appendChild(submit);
  panel.appendChild(form);

  var reviewForm: HTMLFormElement | null = null;
  var reviewSelect: HTMLSelectElement | null = null;
  var reviewDecision: HTMLSelectElement | null = null;
  var reviewNote: HTMLTextAreaElement | null = null;
  var reviewAdjustment: HTMLInputElement | null = null;
  var reviewEnvelope: HTMLInputElement | null = null;

  function loadAppeals(): void {
    showLoading(list, "Loading appeals...");
    get<unknown>("/ai/appeals?limit=100", function (error, data) {
      if (error) {
        setNotice(notice, error.message, "error");
        showError(list, "Could not load appeals.", loadAppeals, "/guide/ai-subsidy.html");
        return;
      }
      var items = isRecord(data) && Array.isArray(data["items"]) ? data["items"] : [];
      clearChildren(list);
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item)) {
          continue;
        }
        rows.push([
          readString(item, "bounty_title"),
          readString(item, "model_name"),
          readString(item, "username"),
          humanize(readString(item, "status")),
          typeof item["adjustment_minor"] === "number"
            ? formatDc(item["adjustment_minor"])
            : "\u2014",
          formatUtc(readString(item, "created_at")),
        ]);
      }
      list.appendChild(
        wrapTable(
          tableEl(["Bounty", "Model", "Claimant", "Status", "Adjustment", "Opened"], rows),
        ),
      );
      if (isRecord(data) && data["can_review"] === true && items.length > 0) {
        renderReviewForm(items);
      }
    });
    get<unknown>("/ai/claims?limit=100", function (error, data) {
      if (error) {
        return;
      }
      var claims = isRecord(data) && Array.isArray(data["items"]) ? data["items"] : [];
      clearChildren(claimSelect);
      var index: number;
      for (index = 0; index < claims.length; index += 1) {
        var claim = claims[index];
        if (!isRecord(claim)) {
          continue;
        }
        var status = readString(claim, "status");
        if (status !== "SETTLED" && status !== "REJECTED") {
          continue;
        }
        var option = document.createElement("option");
        option.value = readString(claim, "id");
        option.textContent =
          readString(claim, "bounty_title") +
          " / " +
          readString(claim, "provider") +
          " " +
          readString(claim, "model_name");
        claimSelect.appendChild(option);
      }
    });
  }

  function appendOpenAppealOptions(select: HTMLSelectElement, items: unknown[]): void {
    var index: number;
    for (index = 0; index < items.length; index += 1) {
      var item = items[index];
      if (!isRecord(item) || readString(item, "status") !== "OPEN") {
        continue;
      }
      var option = document.createElement("option");
      option.value = readString(item, "id");
      option.textContent =
        readString(item, "username") +
        " / " +
        readString(item, "bounty_title");
      select.appendChild(option);
    }
  }

  function renderReviewForm(items: unknown[]): void {
    if (reviewForm) {
      if (reviewSelect) {
        clearChildren(reviewSelect);
        appendOpenAppealOptions(reviewSelect, items);
      }
      return;
    }
    reviewForm = document.createElement("form");
    reviewForm.setAttribute("novalidate", "novalidate");
    reviewSelect = selectEl("appeal_id", [], false);
    reviewDecision = selectEl(
      "decision",
      [
        { value: "UPHELD", label: "Upheld" },
        { value: "OVERTURNED", label: "Overturned" },
        { value: "DISMISSED", label: "Dismissed" },
      ],
      false,
    );
    reviewNote = textAreaEl("note", 3);
    reviewAdjustment = inputEl("adjustment_minor", "number", "0");
    reviewEnvelope = inputEl("envelope_id", "text");
    var reviewSubmit = buttonEl("Record appeal decision", "submit", "button-primary");
    reviewForm.appendChild(
      paragraph(
        "Choose an open appeal and record the decision. Only an overturned appeal may adjust DC: a positive adjustment is paid from the chosen spending envelope, and a negative adjustment is taken from the claimant's wallet.",
        "muted small",
      ),
    );
    reviewForm.appendChild(formField("Appeal", reviewSelect, "Open appeals waiting for a decision."));
    reviewForm.appendChild(
      formField(
        "Decision",
        reviewDecision,
        "Upheld keeps the original decision, overturned replaces it, and dismissed closes the appeal without a change.",
      ),
    );
    reviewForm.appendChild(
      formField("Note", reviewNote, "Required, at least 3 characters. Explain the decision for the claimant."),
    );
    reviewForm.appendChild(
      formField(
        "Adjustment in minor units",
        reviewAdjustment,
        "Optional. 100 minor units = 1 DC. Negative for a clawback; positive requires an envelope; only overturned appeals may adjust.",
      ),
    );
    reviewForm.appendChild(
      formField(
        "Envelope id",
        reviewEnvelope,
        "Required for a positive adjustment. Approved spending envelope that funds the increase.",
      ),
    );
    reviewForm.appendChild(reviewSubmit);
    panel.appendChild(reviewForm);

    if (reviewSelect) {
      appendOpenAppealOptions(reviewSelect, items);
    }

    reviewForm.addEventListener("submit", function (event) {
      event.preventDefault();
      var appealId = reviewSelect ? reviewSelect.value : "";
      var decision = reviewDecision ? reviewDecision.value : "";
      var noteText = reviewNote ? reviewNote.value.trim() : "";
      if (!appealId || noteText.length < 3) {
        setNotice(notice, "Select an appeal and record a note.", "error");
        return;
      }
      var adjustment = reviewAdjustment
        ? parseInt(reviewAdjustment.value, 10)
        : 0;
      if (isNaN(adjustment)) {
        adjustment = 0;
      }
      var body: { [key: string]: unknown } = {
        decision: decision,
        note: noteText,
        adjustment_minor: adjustment,
      };
      if (reviewEnvelope && reviewEnvelope.value.trim()) {
        body["envelope_id"] = reviewEnvelope.value.trim();
      }
      reviewSubmit.disabled = true;
      post<unknown>(
        "/ai/appeals/" + encodeURIComponent(appealId) + "/decide",
        body,
        function (error) {
          reviewSubmit.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          setNotice(notice, "Appeal decision recorded.", "success");
          if (reviewForm) {
            reviewForm.reset();
          }
          loadAppeals();
        },
      );
    });
  }

  form.addEventListener("submit", function (event) {
    event.preventDefault();
    if (!claimSelect.value) {
      setNotice(notice, "No decided claim is available.", "error");
      return;
    }
    var reasonText = reason.value.trim();
    if (reasonText.length < 20) {
      setNotice(notice, "Enter at least 20 characters of reason.", "error");
      reason.focus();
      return;
    }
    submit.disabled = true;
    post<unknown>(
      "/ai/claims/" + encodeURIComponent(claimSelect.value) + "/appeals",
      { reason: reasonText, evidence: evidence.value.trim() },
      function (error) {
        submit.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Appeal opened.", "success");
        form.reset();
        loadAppeals();
      },
    );
  });

  loadAppeals();
}
