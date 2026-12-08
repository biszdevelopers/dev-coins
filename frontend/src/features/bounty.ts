import { generateIdempotencyKey, get, post, withQuery } from "../core/api-client";
import { getSession, hasAnyRole } from "../core/application";
import { renderRewards } from "../core/data-view";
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
  showEmpty,
  showLoading,
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { formatDc, formatUtc, humanize, truncate } from "../core/format";
import { readItems } from "../core/json";
import type { Bounty, BountyDetail, Submission } from "../core/models";
import {
  parseDc,
  parseDateTimeLocal,
  parseJsonObject,
  parseNonNegativeInteger,
  readField,
  requireText,
} from "../core/validation";

interface BountyList {
  items?: Bounty[];
}

var statusOptions = [
  { value: "", label: "All statuses" },
  { value: "DRAFT", label: "DRAFT" },
  { value: "OPEN", label: "OPEN" },
  { value: "CLAIMED", label: "CLAIMED" },
  { value: "SUBMITTED", label: "SUBMITTED" },
  { value: "UNDER_REVIEW", label: "UNDER_REVIEW" },
  { value: "ACCEPTED", label: "ACCEPTED" },
  { value: "REVISION_REQUESTED", label: "REVISION_REQUESTED" },
  { value: "REJECTED", label: "REJECTED" },
  { value: "CANCELLED", label: "CANCELLED" },
];

var difficultyOptions = [
  { value: "INTRO", label: "INTRO" },
  { value: "STANDARD", label: "STANDARD" },
  { value: "ADVANCED", label: "ADVANCED" },
  { value: "EXPERT", label: "EXPERT" },
];

var decisionOptions = [
  { value: "ACCEPTED", label: "ACCEPTED" },
  { value: "REVISION_REQUESTED", label: "REVISION_REQUESTED" },
  { value: "REJECTED", label: "REJECTED" },
];

function rewardRange(bounty: Bounty): string {
  if (typeof bounty.reward_min === "undefined" && typeof bounty.reward_max === "undefined") {
    return "\u2014";
  }
  return formatDc(bounty.reward_min) + " to " + formatDc(bounty.reward_max);
}

function appendTextBlock(container: HTMLElement, title: string, text: string | undefined): void {
  container.appendChild(heading(title, 3));
  container.appendChild(paragraph(text ? text : "\u2014", "pre-wrap"));
}

export function renderBounties(container: HTMLElement): void {
  container.appendChild(heading("Bounties", 1));
  container.appendChild(
    paragraph("Claim educational bounties, submit work, and review submissions.", "muted"),
  );

  var sectionError = alertBox();
  container.appendChild(sectionError);

  var toolbar = el("div", "toolbar");
  var filterLabel = document.createElement("label");
  filterLabel.textContent = "Status";
  var filter = selectEl("status", statusOptions);
  filter.id = "bounty-status-filter";
  filterLabel.setAttribute("for", filter.id);
  toolbar.appendChild(filterLabel);
  toolbar.appendChild(filter);
  container.appendChild(toolbar);

  var listPanel = el("div", "panel");
  listPanel.appendChild(heading("Bounties", 2));
  var listBody = el("div");
  listPanel.appendChild(listBody);
  container.appendChild(listPanel);

  var detailNotice = alertBox();
  container.appendChild(detailNotice);
  var detail = el("div");
  container.appendChild(detail);

  var rewardsPanel = el("div", "panel");
  rewardsPanel.appendChild(heading("Rewards", 2));
  var rewardsToolbar = el("div", "toolbar");
  var rewardsRefresh = buttonEl("Refresh rewards", "button");
  rewardsToolbar.appendChild(rewardsRefresh);
  rewardsPanel.appendChild(rewardsToolbar);
  var rewardsBody = el("div");
  rewardsPanel.appendChild(rewardsBody);
  container.appendChild(rewardsPanel);

  var selectedId = "";
  var isReviewer = hasAnyRole(["BOUNTY_REVIEWER", "ADMIN"]);

  function loadRewards(): void {
    showLoading(rewardsBody, "Loading rewards...");
    get<unknown>("/rewards", function (error, data) {
      if (error) {
        showEmpty(rewardsBody, "Could not load rewards.");
        return;
      }
      renderRewards(rewardsBody, readItems(data));
    });
  }

  function refreshAll(): void {
    loadBounties();
    loadRewards();
  }

  function selectBounty(id: string): void {
    selectedId = id;
    setNotice(detailNotice, "", "error");
    loadDetail(id);
  }

  function renderReviewForm(submissions: Submission[]): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Review a submission", 3));
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");

    var submissionOptions: Array<{ value: string; label: string }> = [];
    var index: number;
    for (index = 0; index < submissions.length; index += 1) {
      var submission = submissions[index];
      if (!submission) {
        continue;
      }
      submissionOptions.push({
        value: submission.id,
        label:
          humanize(submission.status ? submission.status : "") +
          " - " +
          (submission.member_username ? submission.member_username : submission.id),
      });
    }
    var submissionSelect = selectEl("submission_id", submissionOptions);
    var scores = textAreaEl("scores", 3);
    scores.value = "{}";
    var total = inputEl("total_score", "text");
    total.setAttribute("inputmode", "numeric");
    var decision = selectEl("decision", decisionOptions);
    var comments = textAreaEl("comments", 4);
    var reward = inputEl("reward_amount", "text");
    reward.setAttribute("inputmode", "decimal");
    var submit = buttonEl("Submit review", "submit", "button-primary");

    form.appendChild(formField("Submission", submissionSelect));
    form.appendChild(formField("Scores", scores, 'JSON object, for example {"clarity": 8}.'));
    form.appendChild(formField("Total score", total, "Whole number from 0 to 100."));
    form.appendChild(formField("Decision", decision));
    form.appendChild(formField("Comments", comments));
    form.appendChild(formField("Reward amount", reward, "Optional DC amount."));
    form.appendChild(submit);
    panel.appendChild(feedback);
    panel.appendChild(form);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var submissionId = readField(form, "submission_id");
      if (!submissionId) {
        setNotice(feedback, "Select a submission.", "error");
        return;
      }
      var parsedScores = parseJsonObject(readField(form, "scores"));
      if (!parsedScores.ok) {
        setNotice(feedback, parsedScores.message, "error");
        scores.focus();
        return;
      }
      var totalText = readField(form, "total_score");
      if (!totalText.trim()) {
        setNotice(feedback, "Enter a total score.", "error");
        total.focus();
        return;
      }
      var parsedTotal = parseNonNegativeInteger(totalText);
      if (!parsedTotal.ok || parsedTotal.value > 100) {
        setNotice(
          feedback,
          parsedTotal.ok ? "Total score must be between 0 and 100." : parsedTotal.message,
          "error",
        );
        total.focus();
        return;
      }
      var rewardText = readField(form, "reward_amount");
      var parsedReward: { ok: true; value: number } | null = null;
      if (rewardText.trim()) {
        var rewardResult = parseDc(rewardText, false);
        if (!rewardResult.ok) {
          setNotice(feedback, rewardResult.message, "error");
          reward.focus();
          return;
        }
        parsedReward = rewardResult;
      }

      var body: { [key: string]: unknown } = {
        scores: parsedScores.value,
        total_score: parsedTotal.value,
        comments: readField(form, "comments"),
        decision: readField(form, "decision"),
      };
      if (parsedReward) {
        body["reward_amount"] = parsedReward.value;
      }

      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Submitting...";
      post<unknown>(
        "/submissions/" + encodeURIComponent(submissionId) + "/reviews",
        body,
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(detailNotice, "Review submitted.", "success");
          refreshAll();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });

    return panel;
  }

  function renderDetail(data: BountyDetail): void {
    var bounty = data.bounty;
    if (!bounty) {
      showEmpty(detail, "Bounty not found.");
      return;
    }
    var submissions = data.submissions ? data.submissions : [];
    var bountyId = bounty.id;

    var meta: string[] = [];
    meta.push("Status: " + humanize(bounty.status));
    if (bounty.category) {
      meta.push("Category: " + humanize(bounty.category));
    }
    if (bounty.difficulty) {
      meta.push("Difficulty: " + humanize(bounty.difficulty));
    }
    meta.push("Reward: " + rewardRange(bounty));
    if (bounty.deadline) {
      meta.push("Deadline: " + formatUtc(bounty.deadline));
    }
    if (bounty.reviewer_username) {
      meta.push("Reviewer: " + bounty.reviewer_username);
    }

    detail.appendChild(heading(bounty.title, 2));
    detail.appendChild(paragraph(meta.join(" | "), "muted"));
    appendTextBlock(detail, "Description", bounty.description);
    appendTextBlock(detail, "Objective", bounty.objective);
    appendTextBlock(detail, "Deliverables", bounty.deliverables);
    appendTextBlock(detail, "Acceptance criteria", bounty.acceptance_criteria);

    var actionsPanel = el("div", "panel");
    actionsPanel.appendChild(heading("Actions", 3));

    if (bounty.status === "OPEN") {
      var claim = buttonEl("Claim bounty", "button", "button-primary");
      claim.addEventListener("click", function () {
        claim.disabled = true;
        post<unknown>(
          "/bounties/" + encodeURIComponent(bountyId) + "/claim",
          null,
          function (error) {
            claim.disabled = false;
            if (error) {
              setNotice(detailNotice, error.message, "error");
              return;
            }
            setNotice(detailNotice, "Bounty claimed.", "success");
            refreshAll();
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      });
      actionsPanel.appendChild(claim);
    }

    var submissionsClosed =
      bounty.status === "ACCEPTED" ||
      bounty.status === "REJECTED" ||
      bounty.status === "CANCELLED" ||
      bounty.status === "DRAFT";
    if (!submissionsClosed) {
      var submitForm = document.createElement("form");
      submitForm.setAttribute("novalidate", "novalidate");
      var submitFeedback = alertBox();
      var content = textAreaEl("content", 5);
      var submitButton = buttonEl("Submit work", "submit");
      submitForm.appendChild(formField("Submission", content, "Describe the delivered work."));
      submitForm.appendChild(submitButton);
      actionsPanel.appendChild(submitFeedback);
      actionsPanel.appendChild(submitForm);

      submitForm.addEventListener("submit", function (event) {
        event.preventDefault();
        setNotice(submitFeedback, "", "error");
        var contentText = readField(submitForm, "content");
        var contentError = requireText(contentText, "submission content", 20000);
        if (contentError) {
          setNotice(submitFeedback, contentError, "error");
          content.focus();
          return;
        }
        var originalLabel = submitButton.textContent;
        submitButton.disabled = true;
        submitButton.textContent = "Submitting...";
        post<unknown>(
          "/bounties/" + encodeURIComponent(bountyId) + "/submissions",
          { content: contentText },
          function (error) {
            submitButton.disabled = false;
            submitButton.textContent = originalLabel;
            if (error) {
              setNotice(submitFeedback, error.message, "error");
              return;
            }
            setNotice(detailNotice, "Work submitted.", "success");
            refreshAll();
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      });
    }

    if (actionsPanel.childNodes.length > 1) {
      detail.appendChild(actionsPanel);
    }

    var submissionsPanel = el("div", "panel");
    submissionsPanel.appendChild(heading("Submissions", 3));
    if (submissions.length === 0) {
      submissionsPanel.appendChild(paragraph("No submissions yet.", "muted"));
    } else {
      var rows: string[][] = [];
      var index: number;
      for (index = 0; index < submissions.length; index += 1) {
        var submission = submissions[index];
        if (!submission) {
          continue;
        }
        rows.push([
          submission.member_username ? submission.member_username : "\u2014",
          submission.status ? humanize(submission.status) : "\u2014",
          formatUtc(submission.created_at),
          truncate(submission.content ? submission.content : "\u2014", 240),
        ]);
      }
      submissionsPanel.appendChild(
        wrapTable(tableEl(["Member", "Status", "Created", "Content"], rows)),
      );
      var session = getSession();
      if (
        session &&
        bounty.reviewer_username &&
        bounty.reviewer_username === session.member.username
      ) {
        submissionsPanel.appendChild(renderReviewForm(submissions));
      }
    }
    detail.appendChild(submissionsPanel);
  }

  function loadDetail(id: string): void {
    showLoading(detail, "Loading bounty...");
    get<BountyDetail>("/bounties/" + encodeURIComponent(id), function (error, data) {
      if (selectedId !== id) {
        return;
      }
      if (error) {
        showEmpty(detail, "Could not load this bounty.");
        setNotice(sectionError, error.message, "error");
        return;
      }
      if (!data) {
        showEmpty(detail, "Bounty not found.");
        return;
      }
      clearChildren(detail);
      renderDetail(data);
    });
  }

  function renderList(items: Bounty[]): void {
    clearChildren(listBody);
    if (items.length === 0) {
      listBody.appendChild(paragraph("No bounties match this filter.", "muted"));
      clearChildren(detail);
      return;
    }
    var rows: Array<Array<string | HTMLElement>> = [];
    var index: number;
    for (index = 0; index < items.length; index += 1) {
      var bounty = items[index];
      if (!bounty) {
        continue;
      }
      var select = buttonEl("View", "button");
      select.setAttribute("data-bounty-id", bounty.id);
      select.setAttribute("aria-label", "View bounty " + bounty.title);
      select.addEventListener("click", function (event) {
        var button = event.currentTarget as HTMLButtonElement;
        var bountyId = button.getAttribute("data-bounty-id");
        if (bountyId) {
          selectBounty(bountyId);
        }
      });
      rows.push([
        bounty.title,
        bounty.category ? humanize(bounty.category) : "\u2014",
        bounty.difficulty ? humanize(bounty.difficulty) : "\u2014",
        humanize(bounty.status),
        rewardRange(bounty),
        formatUtc(bounty.deadline),
        select,
      ]);
    }
    listBody.appendChild(
      wrapTable(
        tableEl(
          ["Title", "Category", "Difficulty", "Status", "Reward", "Deadline", "Action"],
          rows,
        ),
      ),
    );
  }

  function loadBounties(): void {
    showLoading(listBody, "Loading bounties...");
    var status = filter.value;
    get<BountyList>(withQuery("/bounties", [["status", status]]), function (error, data) {
      if (error) {
        setNotice(sectionError, error.message, "error");
        showEmpty(listBody, "Could not load bounties.");
        return;
      }
      var items = data && data.items ? data.items : [];
      renderList(items);
      if (items.length === 0) {
        selectedId = "";
        return;
      }
      var stillSelected = false;
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var bounty = items[index];
        if (bounty && bounty.id === selectedId) {
          stillSelected = true;
          break;
        }
      }
      var first = items[0];
      if (!stillSelected && first) {
        selectedId = first.id;
        setNotice(detailNotice, "", "error");
      }
      if (selectedId) {
        loadDetail(selectedId);
      }
    });
  }

  function renderCreateForm(): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Create a bounty", 2));
    panel.appendChild(
      paragraph("Reviewers and administrators can publish new bounties.", "muted small"),
    );
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");

    var title = inputEl("title", "text");
    var category = inputEl("category", "text");
    var difficulty = selectEl("difficulty", difficultyOptions);
    var rewardMin = inputEl("reward_min", "text");
    rewardMin.setAttribute("inputmode", "decimal");
    var rewardMax = inputEl("reward_max", "text");
    rewardMax.setAttribute("inputmode", "decimal");
    var deadline = inputEl("deadline", "datetime-local");
    var description = textAreaEl("description", 4);
    var objective = textAreaEl("objective", 3);
    var deliverables = textAreaEl("deliverables", 3);
    var criteria = textAreaEl("acceptance_criteria", 3);
    var reviewer = inputEl("reviewer_username", "text");
    var envelope = inputEl("envelope_id", "text");
    var submit = buttonEl("Create bounty", "submit", "button-primary");

    form.appendChild(formField("Title", title));
    form.appendChild(formField("Category", category, "For example: EDUCATION, TOOLING, RESEARCH."));
    form.appendChild(formField("Difficulty", difficulty));
    form.appendChild(formField("Minimum reward", rewardMin, "DC amount."));
    form.appendChild(formField("Maximum reward", rewardMax, "DC amount, at least the minimum."));
    form.appendChild(formField("Deadline", deadline, "Optional. Local date and time."));
    form.appendChild(formField("Description", description));
    form.appendChild(formField("Objective", objective));
    form.appendChild(formField("Deliverables", deliverables));
    form.appendChild(formField("Acceptance criteria", criteria));
    form.appendChild(formField("Reviewer username", reviewer, "Optional."));
    form.appendChild(formField("Envelope proposal ID", envelope, "Optional issuance envelope."));
    form.appendChild(submit);

    panel.appendChild(feedback);
    panel.appendChild(form);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var titleText = readField(form, "title");
      var titleError = requireText(titleText, "a title", 200);
      if (titleError) {
        setNotice(feedback, titleError, "error");
        title.focus();
        return;
      }
      var categoryText = readField(form, "category");
      var categoryError = requireText(categoryText, "a category", 100);
      if (categoryError) {
        setNotice(feedback, categoryError, "error");
        category.focus();
        return;
      }
      var descriptionText = readField(form, "description");
      var descriptionError = requireText(descriptionText, "a description", 20000);
      if (descriptionError) {
        setNotice(feedback, descriptionError, "error");
        description.focus();
        return;
      }
      var minResult = parseDc(readField(form, "reward_min"), false);
      if (!minResult.ok) {
        setNotice(feedback, minResult.message, "error");
        rewardMin.focus();
        return;
      }
      var maxResult = parseDc(readField(form, "reward_max"), false);
      if (!maxResult.ok) {
        setNotice(feedback, maxResult.message, "error");
        rewardMax.focus();
        return;
      }
      if (maxResult.value < minResult.value) {
        setNotice(feedback, "Maximum reward must be at least the minimum reward.", "error");
        rewardMax.focus();
        return;
      }
      var deadlineResult = parseDateTimeLocal(readField(form, "deadline"), false);
      if (!deadlineResult.ok) {
        setNotice(feedback, deadlineResult.message, "error");
        deadline.focus();
        return;
      }

      var body: { [key: string]: unknown } = {
        title: titleText,
        description: descriptionText,
        objective: readField(form, "objective"),
        deliverables: readField(form, "deliverables"),
        acceptance_criteria: readField(form, "acceptance_criteria"),
        category: categoryText,
        difficulty: readField(form, "difficulty"),
        reward_min: minResult.value,
        reward_max: maxResult.value,
      };
      if (deadlineResult.value) {
        body["deadline"] = deadlineResult.value;
      }
      var reviewerText = readField(form, "reviewer_username").trim();
      if (reviewerText) {
        body["reviewer_username"] = reviewerText;
      }
      var envelopeText = readField(form, "envelope_id").trim();
      if (envelopeText) {
        body["envelope_id"] = envelopeText;
      }

      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Creating...";
      post<unknown>(
        "/bounties",
        body,
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(feedback, "Bounty created.", "success");
          form.reset();
          loadBounties();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });

    return panel;
  }

  filter.addEventListener("change", function () {
    loadBounties();
  });
  rewardsRefresh.addEventListener("click", function () {
    loadRewards();
  });

  if (isReviewer) {
    container.appendChild(renderCreateForm());
  }

  loadBounties();
  loadRewards();
}
