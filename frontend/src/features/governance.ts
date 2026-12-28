import { generateIdempotencyKey, get, post, withQuery } from "../core/api-client";
import { getSession, hasRole } from "../core/application";
import { renderData } from "../core/data-view";
import { confirmAction } from "../core/dialogs";
import {
  alertBox,
  buttonEl,
  checkboxField,
  clearChildren,
  el,
  formField,
  heading,
  inputEl,
  paragraph,
  selectEl,
  setHidden,
  setNotice,
  showEmpty,
  showError,
  showLoading,
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { formatBps, formatDc, formatInteger, formatUtc, humanize } from "../core/format";
import { isRecord, readBoolean, readNumber, readString } from "../core/json";
import { termInfo } from "../core/labels";
import type { Proposal } from "../core/models";
import { parseDc, parseDateTimeLocal, readChecked, readField, requireText } from "../core/validation";

interface ProposalList {
  items?: Proposal[];
}

interface ProposalDetail {
  proposal?: Proposal;
  votes?: unknown[];
  tally?: unknown;
  thresholds?: unknown;
  has_voted?: boolean;
  can_vote?: boolean;
}

var statusOptions = [
  { value: "", label: "All statuses" },
  { value: "OPEN", label: "OPEN" },
  { value: "APPROVED", label: "APPROVED" },
  { value: "REJECTED", label: "REJECTED" },
  { value: "EXECUTED", label: "EXECUTED" },
  { value: "CANCELLED", label: "CANCELLED" },
];

var kindOptions = [
  { value: "ISSUANCE", label: "ISSUANCE" },
  { value: "ISSUANCE_ENVELOPE", label: "ISSUANCE_ENVELOPE" },
  { value: "RETIREMENT", label: "RETIREMENT" },
  { value: "ASSET_ACQUISITION", label: "ASSET_ACQUISITION" },
];

var categoryOptions = [
  { value: "EDUCATIONAL_REWARD", label: "EDUCATIONAL_REWARD" },
  { value: "PROJECT_CONTRIBUTION", label: "PROJECT_CONTRIBUTION" },
  { value: "ASSET_ACQUISITION", label: "ASSET_ACQUISITION" },
  { value: "MONETARY_POLICY", label: "MONETARY_POLICY" },
  { value: "RETIREMENT", label: "RETIREMENT" },
  { value: "EXTRAORDINARY", label: "EXTRAORDINARY" },
  { value: "GENESIS", label: "GENESIS" },
];

var voteOptions = [
  { value: "APPROVE", label: "APPROVE" },
  { value: "REJECT", label: "REJECT" },
  { value: "ABSTAIN", label: "ABSTAIN" },
  { value: "RECUSE", label: "RECUSE" },
];

function termDescription(term: string, fallback: string): string {
  var info = termInfo(term);
  return info ? info.description : fallback;
}

function proposalMeta(proposal: Proposal): string {
  var meta: string[] = [];
  meta.push("Kind: " + humanize(proposal.kind));
  meta.push("Category: " + humanize(proposal.category));
  meta.push("Status: " + humanize(proposal.status));
  meta.push("Amount: " + formatDc(proposal.amount));
  if (proposal.proposer_username) {
    meta.push("Proposer: " + proposal.proposer_username);
  }
  if (proposal.created_at) {
    meta.push("Created: " + formatUtc(proposal.created_at));
  }
  if (proposal.voting_starts_at) {
    meta.push("Voting starts: " + formatUtc(proposal.voting_starts_at));
  }
  if (proposal.voting_ends_at) {
    meta.push("Voting ends: " + formatUtc(proposal.voting_ends_at));
  }
  if (proposal.effective_at) {
    meta.push("Effective: " + formatUtc(proposal.effective_at));
  }
  if (proposal.decision_note) {
    meta.push("Note: " + proposal.decision_note);
  }
  return meta.join(" | ");
}

export function renderGovernance(container: HTMLElement): void {
  container.appendChild(heading("Governance", 1));
  container.appendChild(
    paragraph(
      "Review Monetary Council proposals, inspect votes and tallies, and cast your vote.",
      "muted",
    ),
  );
  container.appendChild(
    paragraph(
      "Proposals are decisions put to the DevCoin Monetary Council (DMC). Open proposals accept votes until voting ends, and approved proposals take effect after any effective date.",
      "muted small",
    ),
  );

  var sectionError = alertBox();
  container.appendChild(sectionError);

  var isCouncil = hasRole("DMC_MEMBER");
  var isAdmin = hasRole("ADMIN");

  if (isCouncil) {
    var currentSession = getSession();
    if (currentSession && currentSession.member.mfa_enabled !== true) {
      var mfaWarning = el("div", "alert alert-warning");
      mfaWarning.setAttribute("role", "status");
      mfaWarning.textContent =
        "MFA is not enabled for your account. DMC monetary actions require MFA; enable it on the Security page.";
      container.appendChild(mfaWarning);
    }
  }

  var thresholdsPanel = el("div", "panel");
  thresholdsPanel.appendChild(heading("DMC thresholds", 2));
  thresholdsPanel.appendChild(
    paragraph(
      "Thresholds are shares in basis points (bps): " +
        termDescription("BPS", "a share of 10,000. 100 bps is 1% and 1,000 bps is 10%."),
      "muted small",
    ),
  );
  var thresholdsBody = el("div");
  thresholdsPanel.appendChild(thresholdsBody);
  container.appendChild(thresholdsPanel);

  var toolbar = el("div", "toolbar");
  var filterLabel = document.createElement("label");
  filterLabel.textContent = "Status";
  var filter = selectEl("status", statusOptions);
  filter.id = "governance-status-filter";
  filterLabel.setAttribute("for", filter.id);
  toolbar.appendChild(filterLabel);
  toolbar.appendChild(filter);
  container.appendChild(toolbar);

  var listPanel = el("div", "panel");
  listPanel.appendChild(heading("Proposals", 2));
  var listBody = el("div");
  listPanel.appendChild(listBody);
  container.appendChild(listPanel);

  var detailNotice = alertBox();
  container.appendChild(detailNotice);
  var detail = el("div");
  container.appendChild(detail);

  var selectedId = "";

  function loadThresholds(): void {
    showLoading(thresholdsBody, "Loading thresholds...");
    get<unknown>("/governance/thresholds", function (error, data) {
      if (error) {
        showError(
          thresholdsBody,
          "Could not load thresholds: " + error.message,
          loadThresholds,
          "/guide/governance.html",
        );
        return;
      }
      if (!data) {
        showEmpty(thresholdsBody, "No threshold settings available.");
        return;
      }
      clearChildren(thresholdsBody);
      var rows: string[][] = [
        ["Quorum", formatBps(readNumber(data, "quorum_bps"))],
        ["Issuance threshold", formatBps(readNumber(data, "issuance_threshold_bps"))],
        ["Extraordinary threshold", formatBps(readNumber(data, "extraordinary_threshold_bps"))],
        ["Retirement threshold", formatBps(readNumber(data, "retirement_threshold_bps"))],
        ["DMC members", formatInteger(readNumber(data, "dmc_member_count"))],
        ["Evaluators", formatInteger(readNumber(data, "evaluator_count"))],
      ];
      thresholdsBody.appendChild(wrapTable(tableEl(["Setting", "Value"], rows)));
      thresholdsBody.appendChild(
        paragraph(
          "Quorum: " +
            termDescription("QUORUM", "the minimum participation needed for a vote to count.") +
            " Issuance threshold: approval level for creating new DC. Extraordinary threshold: approval level for exceptional decisions. Retirement threshold: approval level for removing DC from circulation. The server evaluates the matching threshold for each proposal kind and category.",
          "muted small",
        ),
      );
    });
  }

  loadThresholds();

  function loadDetail(id: string): void {
    showLoading(detail, "Loading proposal...");
    get<ProposalDetail>("/governance/proposals/" + encodeURIComponent(id), function (error, data) {
      if (selectedId !== id) {
        return;
      }
      if (error) {
        setNotice(sectionError, error.message, "error");
        showError(
          detail,
          "Could not load this proposal.",
          function () {
            loadDetail(id);
          },
          "/guide/governance.html",
        );
        return;
      }
      if (!data || !data.proposal) {
        showEmpty(detail, "Proposal not found.");
        return;
      }
      renderDetail(data);
    });
  }

  function renderDetail(data: ProposalDetail): void {
    clearChildren(detail);
    var proposal = data.proposal;
    if (!proposal) {
      showEmpty(detail, "Proposal not found.");
      return;
    }
    detail.appendChild(heading(proposal.title, 2));
    detail.appendChild(paragraph(proposalMeta(proposal), "muted"));
    var proposalId = proposal.id;
    var activeProposal: Proposal = proposal;

    var contentPanel = el("div", "panel");
    contentPanel.appendChild(heading("Rationale", 3));
    contentPanel.appendChild(
      paragraph(proposal.rationale ? proposal.rationale : "\u2014", "pre-wrap"),
    );
    contentPanel.appendChild(heading("Financial impact", 3));
    contentPanel.appendChild(
      paragraph(proposal.financial_impact ? proposal.financial_impact : "\u2014", "pre-wrap"),
    );
    contentPanel.appendChild(heading("Supply change", 3));
    contentPanel.appendChild(
      paragraph(proposal.supply_change ? proposal.supply_change : "\u2014", "pre-wrap"),
    );
    contentPanel.appendChild(heading("Purchasing power impact", 3));
    contentPanel.appendChild(
      paragraph(
        proposal.purchasing_power_impact ? proposal.purchasing_power_impact : "\u2014",
        "pre-wrap",
      ),
    );
    if (proposal.recipient_username) {
      contentPanel.appendChild(paragraph("Recipient: " + proposal.recipient_username, "muted"));
    }
    detail.appendChild(contentPanel);

    var tallyPanel = el("div", "panel");
    tallyPanel.appendChild(heading("Tally", 3));
    tallyPanel.appendChild(
      paragraph(
        "Recorded votes and requirements for this proposal. Quorum: " +
          termDescription("QUORUM", "the minimum participation needed for a vote to count."),
        "muted small",
      ),
    );
    if (isRecord(data.tally)) {
      var requirementRows: string[][] = [];
      if (typeof data.tally["participation_quorum_met"] !== "undefined") {
        requirementRows.push([
          "Participation quorum met",
          readBoolean(data.tally, "participation_quorum_met") ? "Yes" : "No",
        ]);
      }
      if (typeof data.tally["evaluator_requirement_met"] !== "undefined") {
        requirementRows.push([
          "Evaluator requirement met",
          readBoolean(data.tally, "evaluator_requirement_met") ? "Yes" : "No",
        ]);
      }
      if (requirementRows.length > 0) {
        tallyPanel.appendChild(wrapTable(tableEl(["Requirement", "Met"], requirementRows)));
      }
    }
    var tallyBody = el("div");
    tallyPanel.appendChild(tallyBody);
    renderData(tallyBody, data.tally);
    detail.appendChild(tallyPanel);

    var votesPanel = el("div", "panel");
    votesPanel.appendChild(heading("Votes", 3));
    var votes = data.votes ? data.votes : [];
    if (votes.length === 0) {
      votesPanel.appendChild(paragraph("No votes recorded.", "muted"));
    } else {
      var rows: string[][] = [];
      var index: number;
      for (index = 0; index < votes.length; index += 1) {
        var vote = votes[index];
        var voter = readString(vote, "voter_username");
        if (!voter) {
          voter = readString(vote, "voter");
        }
        if (!voter) {
          voter = readString(vote, "member_username");
        }
        rows.push([
          voter ? voter : "\u2014",
          readString(vote, "vote"),
          readString(vote, "reason") ? readString(vote, "reason") : "\u2014",
          readBoolean(vote, "conflict_disclosed") ? "Yes" : "No",
          formatUtc(readString(vote, "created_at")),
        ]);
      }
      votesPanel.appendChild(
        wrapTable(tableEl(["Voter", "Vote", "Reason", "Conflict disclosed", "Created"], rows)),
      );
    }
    detail.appendChild(votesPanel);

    if (isCouncil && proposal.status === "OPEN") {
      if (data.has_voted === true) {
        var votedNotice = el("div", "alert alert-info");
        votedNotice.setAttribute("role", "status");
        votedNotice.textContent = "You have already voted on this proposal.";
        detail.appendChild(votedNotice);
      } else if (data.can_vote === false) {
        var mfaNotice = el("div", "alert alert-warning");
        mfaNotice.setAttribute("role", "status");
        mfaNotice.textContent =
          "MFA is required to vote. Enable MFA on the Security page before casting a vote.";
        detail.appendChild(mfaNotice);
      }
    }

    if (
      isCouncil &&
      proposal.status === "OPEN" &&
      data.has_voted !== true &&
      data.can_vote !== false
    ) {
      var votePanel = el("div", "panel");
      votePanel.appendChild(heading("Cast your vote", 3));
      votePanel.appendChild(
        paragraph(
          "Approve supports the proposal, Reject opposes it, Abstain records no preference, and Recuse steps back because of a conflict of interest.",
          "muted small",
        ),
      );
      var feedback = alertBox();
      var form = document.createElement("form");
      form.setAttribute("novalidate", "novalidate");
      var voteSelect = selectEl("vote", voteOptions);
      var reason = textAreaEl("reason", 3);
      var conflict = checkboxField(
        "I disclosed a conflict of interest",
        "conflict_disclosed",
        false,
      );
      var submit = buttonEl("Submit vote", "submit", "button-primary");
      form.appendChild(formField("Vote", voteSelect));
      form.appendChild(formField("Reason", reason, "Optional context for the record."));
      form.appendChild(conflict);
      form.appendChild(submit);
      votePanel.appendChild(feedback);
      votePanel.appendChild(form);
      detail.appendChild(votePanel);

      form.addEventListener("submit", function (event) {
        event.preventDefault();
        setNotice(feedback, "", "error");
        var reasonText = readField(form, "reason");
        if (reasonText.length > 2000) {
          setNotice(feedback, "Reason must be 2000 characters or fewer.", "error");
          reason.focus();
          return;
        }
        var originalLabel = submit.textContent;
        submit.disabled = true;
        submit.textContent = "Submitting...";
        post<unknown>(
          "/governance/proposals/" + encodeURIComponent(proposalId) + "/votes",
          {
            vote: readField(form, "vote"),
            reason: reasonText,
            conflict_disclosed: readChecked(form, "conflict_disclosed"),
          },
          function (error) {
            submit.disabled = false;
            submit.textContent = originalLabel;
            if (error) {
              setNotice(feedback, error.message, "error");
              return;
            }
            setNotice(detailNotice, "Vote recorded.", "success");
            loadProposals();
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      });
    }

    var currentUser = getSession();
    var currentUsername = currentUser && currentUser.member.username ? currentUser.member.username : "";
    var canCancel =
      (proposal.status === "OPEN" || proposal.status === "SCHEDULED") &&
      (isAdmin ||
        (!!proposal.proposer_username && proposal.proposer_username === currentUsername));
    if (canCancel) {
      var cancelButton = buttonEl("Cancel proposal", "button", "button-danger");
      cancelButton.addEventListener("click", function () {
        confirmAction(
          {
            title: "Cancel proposal",
            message: "Cancel this proposal? This cannot be undone.",
            details: [
              "Proposal: " + activeProposal.title,
              "Kind: " + humanize(activeProposal.kind),
              "Amount: " + formatDc(activeProposal.amount),
              "Status: " + humanize(activeProposal.status),
            ],
            confirmLabel: "Cancel proposal",
            cancelLabel: "Keep proposal",
            tone: "danger",
          },
          function () {
            cancelButton.disabled = true;
            post<unknown>(
              "/governance/proposals/" + encodeURIComponent(proposalId) + "/cancel",
              null,
              function (error) {
                cancelButton.disabled = false;
                if (error) {
                  setNotice(detailNotice, error.message, "error");
                  return;
                }
                setNotice(detailNotice, "Proposal cancelled.", "success");
                loadProposals();
              },
              { idempotencyKey: generateIdempotencyKey() },
            );
          },
        );
      });
      detail.appendChild(cancelButton);
    }
  }

  function renderList(items: Proposal[]): void {
    clearChildren(listBody);
    if (items.length === 0) {
      listBody.appendChild(paragraph("No proposals match this filter.", "muted"));
      clearChildren(detail);
      return;
    }
    var rows: Array<Array<string | HTMLElement>> = [];
    var index: number;
    for (index = 0; index < items.length; index += 1) {
      var proposal = items[index];
      if (!proposal) {
        continue;
      }
      var select = buttonEl("View", "button");
      select.setAttribute("data-proposal-id", proposal.id);
      select.setAttribute("aria-label", "View proposal " + proposal.title);
      select.addEventListener("click", function (event) {
        var target = event.currentTarget as HTMLButtonElement;
        var proposalId = target.getAttribute("data-proposal-id");
        if (!proposalId) {
          return;
        }
        selectedId = proposalId;
        setNotice(detailNotice, "", "error");
        loadDetail(proposalId);
      });
      rows.push([
        proposal.title,
        humanize(proposal.kind),
        humanize(proposal.category),
        formatDc(proposal.amount),
        humanize(proposal.status),
        formatUtc(proposal.created_at),
        select,
      ]);
    }
    listBody.appendChild(
      wrapTable(
        tableEl(["Title", "Kind", "Category", "Amount", "Status", "Created", "Action"], rows),
      ),
    );
  }

  function loadProposals(): void {
    showLoading(listBody, "Loading proposals...");
    get<ProposalList>(
      withQuery("/governance/proposals", [["status", filter.value]]),
      function (error, data) {
        if (error) {
          setNotice(sectionError, error.message, "error");
          showError(
            listBody,
            "Could not load proposals.",
            loadProposals,
            "/guide/governance.html",
          );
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
          var proposal = items[index];
          if (proposal && proposal.id === selectedId) {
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
      },
    );
  }

  function renderCreateForm(): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Create a proposal", 2));
    panel.appendChild(
      paragraph(
        "Only DevCoin Monetary Council members can open proposals. DMC monetary actions require MFA.",
        "muted small",
      ),
    );
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");

    var kind = selectEl("kind", kindOptions);
    var category = selectEl("category", categoryOptions);
    var amount = inputEl("amount", "text");
    amount.setAttribute("inputmode", "decimal");
    var recipient = inputEl("recipient_username", "text");
    var title = inputEl("title", "text");
    var rationale = textAreaEl("rationale", 4);
    var financialImpact = textAreaEl("financial_impact", 3);
    var supplyChange = textAreaEl("supply_change", 3);
    var purchasingPower = textAreaEl("purchasing_power_impact", 3);
    var votingStarts = inputEl("voting_starts_at", "datetime-local");
    var votingEnds = inputEl("voting_ends_at", "datetime-local");
    var effectiveAt = inputEl("effective_at", "datetime-local");
    var submit = buttonEl("Create proposal", "submit", "button-primary");

    form.appendChild(
      formField(
        "Kind",
        kind,
        "What the proposal would do. Issuance creates new DC. Issuance envelope sets a pre-approved spending limit for a category (not a separate wallet). Retirement removes DC from circulation. Asset acquisition buys an asset into club inventory.",
      ),
    );
    form.appendChild(
      formField(
        "Category",
        category,
        "The policy area for the proposal. Some categories are restricted to matching kinds.",
      ),
    );
    form.appendChild(formField("Amount", amount, "Amount in DC (DevCoin), for example 100.00."));
    var recipientRow = formField(
      "Recipient username (required)",
      recipient,
      "Required for ISSUANCE and ASSET_ACQUISITION proposals.",
    );
    form.appendChild(recipientRow);
    form.appendChild(formField("Title", title, "A short name shown in the proposals list."));
    form.appendChild(formField("Rationale", rationale, "Why the DMC should approve this proposal."));
    form.appendChild(
      formField(
        "Financial impact",
        financialImpact,
        "How club finances change, including costs or revenue.",
      ),
    );
    form.appendChild(
      formField(
        "Supply change",
        supplyChange,
        "How the DC supply changes, for example DC issued or retired.",
      ),
    );
    form.appendChild(
      formField(
        "Purchasing power impact",
        purchasingPower,
        "Expected effect on the value of members' DC.",
      ),
    );
    form.appendChild(
      formField(
        "Voting starts",
        votingStarts,
        "Optional. Defaults to now; set a future time for a notice period.",
      ),
    );
    form.appendChild(
      formField(
        "Voting ends",
        votingEnds,
        "Optional. Defaults to seven days from creation.",
      ),
    );
    form.appendChild(
      formField(
        "Effective at",
        effectiveAt,
        "Optional. A future time delays issuance or retirement execution.",
      ),
    );
    form.appendChild(submit);
    panel.appendChild(feedback);
    panel.appendChild(form);

    function syncRecipient(): void {
      var needed = kind.value === "ISSUANCE" || kind.value === "ASSET_ACQUISITION";
      setHidden(recipientRow, !needed);
      recipient.setAttribute("aria-required", needed ? "true" : "false");
    }

    kind.addEventListener("change", function () {
      if (kind.value === "ASSET_ACQUISITION") {
        category.value = "ASSET_ACQUISITION";
      } else if (category.value === "ASSET_ACQUISITION") {
        category.value = "EDUCATIONAL_REWARD";
      }
      if (
        kind.value === "RETIREMENT" &&
        category.value !== "RETIREMENT" &&
        category.value !== "EXTRAORDINARY"
      ) {
        category.value = "RETIREMENT";
      }
      syncRecipient();
    });

    category.addEventListener("change", function () {
      if (category.value === "ASSET_ACQUISITION") {
        kind.value = "ASSET_ACQUISITION";
      } else if (kind.value === "ASSET_ACQUISITION") {
        kind.value = "ISSUANCE";
      }
      if (category.value === "GENESIS") {
        kind.value = "ISSUANCE";
      }
      if (
        kind.value === "RETIREMENT" &&
        category.value !== "RETIREMENT" &&
        category.value !== "EXTRAORDINARY"
      ) {
        kind.value = "ISSUANCE";
      }
      syncRecipient();
    });

    syncRecipient();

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
      var rationaleText = readField(form, "rationale");
      var rationaleError = requireText(rationaleText, "a rationale", 20000);
      if (rationaleError) {
        setNotice(feedback, rationaleError, "error");
        rationale.focus();
        return;
      }
      var amountResult = parseDc(readField(form, "amount"), false);
      if (!amountResult.ok) {
        setNotice(feedback, amountResult.message, "error");
        amount.focus();
        return;
      }

      var kindValue = readField(form, "kind");
      var categoryValue = readField(form, "category");
      if (kindValue === "ASSET_ACQUISITION" && categoryValue !== "ASSET_ACQUISITION") {
        setNotice(feedback, "ASSET_ACQUISITION proposals require the ASSET_ACQUISITION category.", "error");
        category.focus();
        return;
      }
      if (kindValue !== "ASSET_ACQUISITION" && categoryValue === "ASSET_ACQUISITION") {
        setNotice(feedback, "The ASSET_ACQUISITION category is reserved for ASSET_ACQUISITION proposals.", "error");
        kind.focus();
        return;
      }
      if (categoryValue === "GENESIS" && kindValue !== "ISSUANCE") {
        setNotice(feedback, "GENESIS issuance must use the ISSUANCE kind.", "error");
        kind.focus();
        return;
      }
      if (
        kindValue === "RETIREMENT" &&
        categoryValue !== "RETIREMENT" &&
        categoryValue !== "EXTRAORDINARY"
      ) {
        setNotice(feedback, "RETIREMENT proposals require the RETIREMENT or EXTRAORDINARY category.", "error");
        category.focus();
        return;
      }
      var needsRecipient = kindValue === "ISSUANCE" || kindValue === "ASSET_ACQUISITION";
      var recipientText = readField(form, "recipient_username").trim();
      if (needsRecipient) {
        var recipientError = requireText(recipientText, "a recipient username", 100);
        if (recipientError) {
          setNotice(feedback, recipientError, "error");
          recipient.focus();
          return;
        }
      }

      var body: { [key: string]: unknown } = {
        kind: kindValue,
        category: categoryValue,
        amount: amountResult.value,
        title: titleText,
        rationale: rationaleText,
        financial_impact: readField(form, "financial_impact"),
        supply_change: readField(form, "supply_change"),
        purchasing_power_impact: readField(form, "purchasing_power_impact"),
      };
      if (needsRecipient) {
        body["recipient_username"] = recipientText;
      }
      var windows: Array<[string, string]> = [
        ["voting_starts_at", readField(form, "voting_starts_at")],
        ["voting_ends_at", readField(form, "voting_ends_at")],
        ["effective_at", readField(form, "effective_at")],
      ];
      var windowIndex: number;
      for (windowIndex = 0; windowIndex < windows.length; windowIndex += 1) {
        var pair = windows[windowIndex];
        if (!pair) {
          continue;
        }
        var parsed = parseDateTimeLocal(pair[1], false);
        if (!parsed.ok) {
          setNotice(feedback, parsed.message, "error");
          return;
        }
        if (parsed.value) {
          body[pair[0]] = parsed.value;
        }
      }

      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Creating...";
      post<unknown>(
        "/governance/proposals",
        body,
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(feedback, "Proposal created.", "success");
          form.reset();
          loadProposals();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });

    return panel;
  }

  filter.addEventListener("change", function () {
    loadProposals();
  });

  if (isCouncil) {
    container.appendChild(renderCreateForm());
  }

  renderDeadlineSuspensions(container);
  loadProposals();
}

function renderDeadlineSuspensions(container: HTMLElement): void {
  var panel = el("div", "panel");
  panel.appendChild(heading("Deadline suspensions", 2));
  panel.appendChild(
    paragraph(
      "Organization, project, or individual deadline extensions are recorded with the original and revised deadlines, reason, authorizer, and announcement time.",
      "muted small",
    ),
  );
  var notice = alertBox();
  var body = el("div");
  panel.appendChild(notice);
  panel.appendChild(body);
  var suspensionSession = getSession();
  var suspensionMfa = !!(suspensionSession && suspensionSession.member.mfa_enabled === true);
  if (hasRole("ADMIN") && !suspensionMfa) {
    var suspensionMfaNotice = el("div", "alert alert-warning");
    suspensionMfaNotice.setAttribute("role", "status");
    suspensionMfaNotice.textContent =
      "MFA is required to record deadline suspensions. Enable it on the Security page.";
    panel.appendChild(suspensionMfaNotice);
  } else if (hasRole("ADMIN")) {
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var scope = selectEl(
      "scope",
      [
        { value: "ORGANIZATION", label: "Organization-wide" },
        { value: "BOUNTY", label: "Bounty" },
        { value: "MILESTONE", label: "Bounty milestone" },
        { value: "INDIVIDUAL", label: "Individual member" },
      ],
      false,
    );
    var memberId = inputEl("member_id", "text");
    var referenceId = inputEl("reference_id", "text");
    var original = inputEl("original_deadline", "datetime-local");
    var revised = inputEl("revised_deadline", "datetime-local");
    var reason = textAreaEl("reason", 3);
    var submit = buttonEl("Record suspension", "submit", "button-primary");
    form.appendChild(formField("Scope", scope));
    form.appendChild(formField("Member id", memberId, "Required for an individual extension."));
    form.appendChild(formField("Bounty or milestone id", referenceId, "Required for a project-specific extension."));
    form.appendChild(formField("Original deadline", original));
    form.appendChild(formField("Revised deadline", revised, "Must be after the original deadline and in the future."));
    form.appendChild(formField("Reason", reason, "At least 20 characters."));
    form.appendChild(submit);
    panel.appendChild(form);
    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(notice, "", "error");
      var reasonText = reason.value.trim();
      if (reasonText.length < 20) {
        setNotice(notice, "Enter a reason of at least 20 characters.", "error");
        reason.focus();
        return;
      }
      if (reasonText.length > 5000) {
        setNotice(notice, "Reason must be 5000 characters or fewer.", "error");
        reason.focus();
        return;
      }
      var originalResult = parseDateTimeLocal(original.value, true);
      if (!originalResult.ok || !originalResult.value) {
        setNotice(notice, originalResult.ok ? "Enter the original deadline." : originalResult.message, "error");
        original.focus();
        return;
      }
      var revisedResult = parseDateTimeLocal(revised.value, true);
      if (!revisedResult.ok || !revisedResult.value) {
        setNotice(notice, revisedResult.ok ? "Enter the revised deadline." : revisedResult.message, "error");
        revised.focus();
        return;
      }
      var payload: Record<string, unknown> = {
        scope: scope.value,
        original_deadline: originalResult.value,
        revised_deadline: revisedResult.value,
        reason: reasonText,
      };
      if (scope.value === "INDIVIDUAL") {
        var memberIdText = memberId.value.trim();
        if (!memberIdText) {
          setNotice(notice, "Enter the member id for an individual extension.", "error");
          memberId.focus();
          return;
        }
        payload["member_id"] = memberIdText;
      }
      if (scope.value === "BOUNTY" || scope.value === "MILESTONE") {
        var referenceIdText = referenceId.value.trim();
        if (!referenceIdText) {
          setNotice(notice, "Enter the bounty or milestone id for a project-specific extension.", "error");
          referenceId.focus();
          return;
        }
        payload["reference_id"] = referenceIdText;
      }
      submit.disabled = true;
      post<unknown>("/deadlines/suspensions", payload, function (error) {
        submit.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Deadline suspension recorded.", "success");
        form.reset();
        loadSuspensions();
      });
    });
  }
  container.appendChild(panel);

  function loadSuspensions(): void {
    showLoading(body, "Loading deadline suspensions...");
    get<unknown>("/deadlines/suspensions", function (error, data) {
      if (error) {
        showError(
          body,
          "Could not load deadline suspensions.",
          loadSuspensions,
          "/guide/governance.html",
        );
        return;
      }
      var items = isRecord(data) && Array.isArray(data["items"]) ? data["items"] : [];
      clearChildren(body);
      if (items.length === 0) {
        body.appendChild(paragraph("No deadline suspensions are recorded.", "muted"));
        return;
      }
      var rows: string[][] = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item)) {
          continue;
        }
        rows.push([
          humanize(readString(item, "scope")),
          readString(item, "member") || "All members",
          formatUtc(readString(item, "original_deadline")),
          formatUtc(readString(item, "revised_deadline")),
          readString(item, "reason"),
          readString(item, "authorized_by"),
        ]);
      }
      body.appendChild(
        wrapTable(
          tableEl(
            ["Scope", "Member", "Original", "Revised", "Reason", "Authorized by"],
            rows,
          ),
        ),
      );
    });
  }

  loadSuspensions();
}
