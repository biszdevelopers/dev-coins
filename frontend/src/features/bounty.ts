import { generateIdempotencyKey, get, post, put, withQuery } from "../core/api-client";
import { featureEnabled, getSession, hasAnyRole } from "../core/application";
import { renderRewards } from "../core/data-view";
import { confirmAction, openDialog, promptForText } from "../core/dialogs";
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
  setHidden,
  setNotice,
  showEmpty,
  showError,
  showLoading,
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { formatBps, formatDc, formatLocalWithUtc, formatUtc, humanize, truncate } from "../core/format";
import { readItems, isRecord, readString } from "../core/json";
import type {
  Bounty,
  BountyDetail,
  BountyMilestone,
  BountyTeam,
  BountyTeamMember,
  RubricCriterion,
  Submission,
} from "../core/models";
import {
  parseDc,
  parseDateTimeLocal,
  parseJsonObject,
  parseNonNegativeInteger,
  parsePositiveInteger,
  readField,
  requireText,
} from "../core/validation";

interface BountyList {
  items?: Bounty[];
}

var statusOptions = [
  { value: "", label: "All statuses" },
  { value: "DRAFT", label: humanize("DRAFT") },
  { value: "OPEN", label: humanize("OPEN") },
  { value: "CLAIMED", label: humanize("CLAIMED") },
  { value: "SUBMITTED", label: humanize("SUBMITTED") },
  { value: "UNDER_REVIEW", label: humanize("UNDER_REVIEW") },
  { value: "ACCEPTED", label: humanize("ACCEPTED") },
  { value: "REVISION_REQUESTED", label: humanize("REVISION_REQUESTED") },
  { value: "REJECTED", label: humanize("REJECTED") },
  { value: "CANCELLED", label: humanize("CANCELLED") },
];

var difficultyOptions = [
  { value: "INTRO", label: humanize("INTRO") },
  { value: "STANDARD", label: humanize("STANDARD") },
  { value: "ADVANCED", label: humanize("ADVANCED") },
  { value: "EXPERT", label: humanize("EXPERT") },
];

var decisionOptions = [
  { value: "ACCEPTED", label: humanize("ACCEPTED") },
  { value: "REVISION_REQUESTED", label: humanize("REVISION_REQUESTED") },
  { value: "REJECTED", label: humanize("REJECTED") },
];

interface MilestoneRowControls {
  row: HTMLElement;
  title: HTMLInputElement;
  amount: HTMLInputElement;
  deadline: HTMLInputElement;
}

interface ShareRowControls {
  memberId: string;
  input: HTMLInputElement;
}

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

function rubricCriteriaOf(bounty: Bounty | undefined): RubricCriterion[] {
  if (!bounty || !bounty.rubric || !bounty.rubric.criteria) {
    return [];
  }
  return bounty.rubric.criteria;
}

function memberLabel(member: BountyTeamMember): string {
  if (member.display_name) {
    return member.display_name;
  }
  if (member.username) {
    return member.username;
  }
  return member.member_id;
}

function milestoneById(
  milestones: BountyMilestone[],
  id: string | null | undefined,
): BountyMilestone | null {
  if (!id) {
    return null;
  }
  var index: number;
  for (index = 0; index < milestones.length; index += 1) {
    var milestone = milestones[index];
    if (milestone && milestone.id === id) {
      return milestone;
    }
  }
  return null;
}

function submissionById(submissions: Submission[], id: string): Submission | null {
  var index: number;
  for (index = 0; index < submissions.length; index += 1) {
    var submission = submissions[index];
    if (submission && submission.id === id) {
      return submission;
    }
  }
  return null;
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
        showError(rewardsBody, "Could not load rewards.", loadRewards, "/guide/bounties.html");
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

  function renderReviewForm(
    submissions: Submission[],
    bounty: Bounty,
    milestones: BountyMilestone[],
  ): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Review a submission", 3));
    panel.appendChild(
      paragraph(
        "Choose a submitted piece of work, record your decision, and score it. An acceptance pays the reward and closes the bounty. A revision request sends the work back to the participant; a rejection ends the review.",
        "muted small",
      ),
    );
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");

    var submissionOptions: Array<{ value: string; label: string }> = [];
    var reviewSession = getSession();
    var reviewUsername = reviewSession ? reviewSession.member.username : "";
    var index: number;
    for (index = 0; index < submissions.length; index += 1) {
      var submission = submissions[index];
      if (!submission || submission.status !== "SUBMITTED") {
        continue;
      }
      if (submission.member_username && submission.member_username === reviewUsername) {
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
    if (submissionOptions.length === 0) {
      panel.appendChild(
        paragraph("No submitted submissions are awaiting review.", "muted"),
      );
      return panel;
    }
    var submissionSelect = selectEl("submission_id", submissionOptions);
    var decision = selectEl("decision", decisionOptions);
    var comments = textAreaEl("comments", 4);
    var reward = inputEl("reward_amount", "text");
    reward.setAttribute("inputmode", "decimal");
    var submit = buttonEl("Submit review", "submit", "button-primary");

    form.appendChild(formField("Submission", submissionSelect));
    form.appendChild(
      formField(
        "Decision",
        decision,
        "Accepted pays the reward, revision requested sends the work back, and rejected closes the review.",
      ),
    );

    var criteria = rubricCriteriaOf(bounty);
    var rubricNames: string[] = [];
    var rubricWeights: number[] = [];
    var rubricInputs: HTMLInputElement[] = [];
    var computedTotal: HTMLElement | null = null;
    var legacyScores: HTMLTextAreaElement | null = null;
    var legacyTotal: HTMLInputElement | null = null;

    if (criteria.length > 0) {
      var criterionIndex: number;
      for (criterionIndex = 0; criterionIndex < criteria.length; criterionIndex += 1) {
        var criterion = criteria[criterionIndex];
        if (!criterion || !criterion.name) {
          continue;
        }
        var weight = Number(criterion.weight ? criterion.weight : 0);
        if (!isFinite(weight) || weight <= 0) {
          weight = 1;
        }
        var score = inputEl("rubric_score_" + criterionIndex, "number");
        score.setAttribute("min", "0");
        score.setAttribute("max", "100");
        score.setAttribute("inputmode", "numeric");
        score.setAttribute("placeholder", "0");
        rubricNames.push(criterion.name);
        rubricWeights.push(weight);
        rubricInputs.push(score);
        form.appendChild(
          formField(
            criterion.name + " (weight " + weight + ")",
            score,
            "Whole number from 0 to 100.",
          ),
        );
      }
      computedTotal = paragraph("Computed total: 0", "muted");
      form.appendChild(computedTotal);
    } else {
      legacyScores = textAreaEl("scores", 3);
      legacyScores.value = "{}";
      legacyTotal = inputEl("total_score", "text");
      legacyTotal.setAttribute("inputmode", "numeric");
      form.appendChild(formField("Scores", legacyScores, 'JSON object, for example {"clarity": 8}.'));
      form.appendChild(formField("Total score", legacyTotal, "Whole number from 0 to 100."));
    }

    form.appendChild(
      formField("Comments", comments, "Notes shared with the participant."),
    );
    form.appendChild(
      formField(
        "Reward amount",
        reward,
        "In DC. Required for a final acceptance, unless the submission completes a milestone.",
      ),
    );
    var payoutHint = paragraph("", "hint");
    form.appendChild(payoutHint);
    form.appendChild(submit);

    function computeRubricTotal(): number {
      var weighted = 0;
      var weightTotal = 0;
      var itemIndex: number;
      for (itemIndex = 0; itemIndex < rubricInputs.length; itemIndex += 1) {
        var input = rubricInputs[itemIndex];
        var weightValue = rubricWeights[itemIndex];
        if (!input || !weightValue) {
          continue;
        }
        if (!input.value.trim()) {
          return -1;
        }
        var parsed = parseNonNegativeInteger(input.value);
        if (!parsed.ok || parsed.value > 100) {
          return -1;
        }
        weighted += parsed.value * weightValue;
        weightTotal += weightValue;
      }
      if (weightTotal <= 0) {
        return -1;
      }
      return Math.round(weighted / weightTotal);
    }

    function updateComputedTotal(): void {
      if (!computedTotal) {
        return;
      }
      var total = computeRubricTotal();
      computedTotal.textContent = total < 0 ? "Computed total: complete every score." : "Computed total: " + total;
    }

    function updatePayoutHint(): void {
      var selected = readField(form, "submission_id");
      var submission = submissionById(submissions, selected);
      var milestone =
        submission && submission.milestone_id
          ? milestoneById(milestones, submission.milestone_id)
          : null;
      if (milestone) {
        payoutHint.textContent =
          "Milestone payment: " +
          formatDc(milestone.amount_minor) +
          " split by the accepted team allocation. The final reward amount is not used.";
        reward.disabled = true;
        reward.value = "";
      } else {
        payoutHint.textContent =
          "Final acceptance pays the reward amount, split by the accepted team allocation, and closes the bounty.";
        reward.disabled = false;
      }
    }

    if (rubricInputs.length > 0) {
      var rubricListener: number;
      for (rubricListener = 0; rubricListener < rubricInputs.length; rubricListener += 1) {
        var rubricInput = rubricInputs[rubricListener];
        if (rubricInput) {
          rubricInput.addEventListener("input", updateComputedTotal);
        }
      }
    }
    submissionSelect.addEventListener("change", updatePayoutHint);
    updatePayoutHint();

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var submissionId = readField(form, "submission_id");
      if (!submissionId) {
        setNotice(feedback, "Select a submission.", "error");
        return;
      }

      var body: { [key: string]: unknown } = {
        comments: readField(form, "comments"),
        decision: readField(form, "decision"),
      };

      if (rubricInputs.length > 0) {
        var scores: { [key: string]: number } = {};
        var scoreIndex: number;
        for (scoreIndex = 0; scoreIndex < rubricInputs.length; scoreIndex += 1) {
          var input = rubricInputs[scoreIndex];
          var name = rubricNames[scoreIndex];
          if (!input || !name) {
            continue;
          }
          if (!input.value.trim()) {
            setNotice(feedback, "Enter a score for every rubric criterion.", "error");
            input.focus();
            return;
          }
          var parsedScore = parseNonNegativeInteger(input.value);
          if (!parsedScore.ok || parsedScore.value > 100) {
            setNotice(feedback, "Rubric scores must be whole numbers from 0 to 100.", "error");
            input.focus();
            return;
          }
          scores[name] = parsedScore.value;
        }
        var total = computeRubricTotal();
        if (total < 0) {
          setNotice(feedback, "Enter a score for every rubric criterion.", "error");
          return;
        }
        body["scores"] = scores;
        body["total_score"] = total;
      } else {
        var parsedScores = parseJsonObject(readField(form, "scores"));
        if (!parsedScores.ok) {
          setNotice(feedback, parsedScores.message, "error");
          if (legacyScores) {
            legacyScores.focus();
          }
          return;
        }
        var totalText = legacyTotal ? legacyTotal.value : "";
        if (!totalText.trim()) {
          setNotice(feedback, "Enter a total score.", "error");
          if (legacyTotal) {
            legacyTotal.focus();
          }
          return;
        }
        var parsedTotal = parseNonNegativeInteger(totalText);
        if (!parsedTotal.ok || parsedTotal.value > 100) {
          setNotice(
            feedback,
            parsedTotal.ok ? "Total score must be between 0 and 100." : parsedTotal.message,
            "error",
          );
          if (legacyTotal) {
            legacyTotal.focus();
          }
          return;
        }
        body["scores"] = parsedScores.value;
        body["total_score"] = parsedTotal.value;
      }

      var rewardText = readField(form, "reward_amount");
      if (rewardText.trim()) {
        var rewardResult = parseDc(rewardText, false);
        if (!rewardResult.ok) {
          setNotice(feedback, rewardResult.message, "error");
          reward.focus();
          return;
        }
        body["reward_amount"] = rewardResult.value;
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

    panel.appendChild(feedback);
    panel.appendChild(form);
    return panel;
  }

  function renderTeamPanel(bounty: Bounty, team: BountyTeam | undefined): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Team", 3));
    if (!team) {
      panel.appendChild(paragraph("No team information.", "muted"));
      return panel;
    }
    var seats = typeof team.seats_available === "undefined" ? 0 : Number(team.seats_available);
    var maxSize = typeof team.max_team_size === "undefined" ? 1 : Number(team.max_team_size);
    var totalShareBps =
      typeof team.total_share_bps === "undefined" ? 0 : Number(team.total_share_bps);
    panel.appendChild(
      paragraph(
        "Seats: " + (maxSize - seats) + " of " + maxSize + " filled | Team shares: " +
          formatBps(totalShareBps) + " | Allocation " +
          (team.allocation_accepted ? "accepted" : "pending consent") +
          ". Team shares split the reward between members and must add up to 10,000 bps (100%).",
        "muted",
      ),
    );

    var members = team.members ? team.members : [];
    if (members.length === 0) {
      panel.appendChild(paragraph("No team members yet.", "muted"));
    } else {
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < members.length; index += 1) {
        var member = members[index];
        if (!member) {
          continue;
        }
        var actions = el("div", "toolbar");
        if (member.status === "PENDING" && team.can_manage) {
          var approve = buttonEl("Approve", "button");
          approve.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var memberId = button.getAttribute("data-member-id");
            if (!memberId) {
              return;
            }
            button.disabled = true;
            post<unknown>(
              "/bounties/" + encodeURIComponent(bounty.id) + "/team/approve",
              { member_id: memberId },
              function (error) {
                button.disabled = false;
                if (error) {
                  setNotice(detailNotice, error.message, "error");
                  return;
                }
                setNotice(detailNotice, "Team member approved.", "success");
                refreshAll();
              },
              { idempotencyKey: generateIdempotencyKey() },
            );
          });
          approve.setAttribute("data-member-id", member.member_id);
          actions.appendChild(approve);

          var reject = buttonEl("Reject", "button");
          reject.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var memberId = button.getAttribute("data-member-id");
            if (!memberId) {
              return;
            }
            button.disabled = true;
            post<unknown>(
              "/bounties/" + encodeURIComponent(bounty.id) + "/team/reject",
              { member_id: memberId },
              function (error) {
                button.disabled = false;
                if (error) {
                  setNotice(detailNotice, error.message, "error");
                  return;
                }
                setNotice(detailNotice, "Join request rejected.", "success");
                refreshAll();
              },
              { idempotencyKey: generateIdempotencyKey() },
            );
          });
          reject.setAttribute("data-member-id", member.member_id);
          actions.appendChild(reject);
        }
        rows.push([
          memberLabel(member),
          member.is_leader ? "Leader" : "\u2014",
          formatBps(typeof member.share_bps === "undefined" ? 0 : member.share_bps),
          humanize(member.status ? member.status : ""),
          member.allocation_accepted ? "Yes" : "No",
          actions.childNodes.length > 0 ? actions : "\u2014",
        ]);
      }
      panel.appendChild(
        wrapTable(
          tableEl(["Member", "Role", "Share", "Status", "Accepted", "Actions"], rows),
        ),
      );
    }

    var controls = el("div", "toolbar");
    var canJoin =
      bounty.status === "CLAIMED" ||
      bounty.status === "REVISION_REQUESTED";
    if (!team.viewer_joined && !team.viewer_pending && canJoin && seats > 0) {
      var join = buttonEl("Request to join", "button", "button-primary");
      join.addEventListener("click", function () {
        join.disabled = true;
        post<unknown>(
          "/bounties/" + encodeURIComponent(bounty.id) + "/team/join",
          null,
          function (error) {
            join.disabled = false;
            if (error) {
              setNotice(detailNotice, error.message, "error");
              return;
            }
            setNotice(detailNotice, "Join request sent.", "success");
            refreshAll();
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      });
      controls.appendChild(join);
    }
    if (team.viewer_pending) {
      controls.appendChild(paragraph("Your join request is pending leader approval.", "hint"));
    }
    if (team.viewer_joined) {
      if (!team.viewer_allocation_accepted) {
        var consent = buttonEl("Accept allocation", "button", "button-primary");
        consent.addEventListener("click", function () {
          consent.disabled = true;
          post<unknown>(
            "/bounties/" + encodeURIComponent(bounty.id) + "/team/consent",
            null,
            function (error) {
              consent.disabled = false;
              if (error) {
                setNotice(detailNotice, error.message, "error");
                return;
              }
              setNotice(detailNotice, "Allocation accepted.", "success");
              refreshAll();
            },
            { idempotencyKey: generateIdempotencyKey() },
          );
        });
        controls.appendChild(consent);
      }
      var leave = buttonEl("Leave team", "button");
      leave.addEventListener("click", function () {
        leave.disabled = true;
        post<unknown>(
          "/bounties/" + encodeURIComponent(bounty.id) + "/team/leave",
          null,
          function (error) {
            leave.disabled = false;
            if (error) {
              setNotice(detailNotice, error.message, "error");
              return;
            }
            setNotice(detailNotice, "You left the team.", "success");
            refreshAll();
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      });
      controls.appendChild(leave);
    }
    if (controls.childNodes.length > 0) {
      panel.appendChild(controls);
    }

    if (team.can_manage && members.length > 0) {
      var shareForm = document.createElement("form");
      shareForm.setAttribute("novalidate", "novalidate");
      shareForm.appendChild(heading("Set exact shares", 4));
      shareForm.appendChild(
        paragraph(
          "Enter each active member's share of the reward in basis points (1,000 bps = 10%). Shares must add up to 10,000 bps (100%). After saving, changed members must accept the allocation again.",
          "muted small",
        ),
      );
      var shareRows: ShareRowControls[] = [];
      var shareTotalHint = paragraph("", "hint");
      var updateShareTotalHint = function (): void {
        var total = 0;
        var totalIndex: number;
        for (totalIndex = 0; totalIndex < shareRows.length; totalIndex += 1) {
          var totalRow = shareRows[totalIndex];
          if (totalRow) {
            var parsedRow = parseNonNegativeInteger(totalRow.input.value);
            if (parsedRow.ok) {
              total += parsedRow.value;
            }
          }
        }
        shareTotalHint.textContent = "Total: " + formatBps(total);
      };
      var addShareRow = function (shareMember: BountyTeamMember, rowNumber: number): void {
        var shareInput = inputEl("share_member_" + rowNumber, "text");
        shareInput.setAttribute("inputmode", "numeric");
        shareInput.value = String(
          typeof shareMember.share_bps === "undefined" ? 0 : shareMember.share_bps,
        );
        var sharePercent = paragraph("", "hint");
        var updatePercent = function (): void {
          var parsedShare = parseNonNegativeInteger(shareInput.value);
          sharePercent.textContent = parsedShare.ok
            ? "= " + (parsedShare.value / 100).toFixed(2) + "%"
            : "";
        };
        shareInput.addEventListener("input", function () {
          updatePercent();
          updateShareTotalHint();
        });
        updatePercent();
        shareRows.push({ memberId: shareMember.member_id, input: shareInput });
        var shareField = formField(
          memberLabel(shareMember) + " share (bps)",
          shareInput,
          "Whole number from 0 to 10000. 1,000 bps = 10%.",
        );
        shareField.appendChild(sharePercent);
        shareForm.appendChild(shareField);
      };
      var memberIndex: number;
      for (memberIndex = 0; memberIndex < members.length; memberIndex += 1) {
        var shareMember = members[memberIndex];
        if (!shareMember || shareMember.status !== "ACTIVE") {
          continue;
        }
        addShareRow(shareMember, memberIndex);
      }
      updateShareTotalHint();
      shareForm.appendChild(shareTotalHint);
      var shareFeedback = alertBox();
      var saveShares = buttonEl("Save shares", "submit");
      shareForm.appendChild(shareFeedback);
      shareForm.appendChild(saveShares);
      shareForm.addEventListener("submit", function (event) {
        event.preventDefault();
        setNotice(shareFeedback, "", "error");
        var shares: Array<{ member_id: string; share_bps: number }> = [];
        var shareIndex: number;
        var shareTotal = 0;
        for (shareIndex = 0; shareIndex < shareRows.length; shareIndex += 1) {
          var shareRow = shareRows[shareIndex];
          if (!shareRow) {
            continue;
          }
          var parsed = parseNonNegativeInteger(shareRow.input.value);
          if (!parsed.ok || parsed.value > 10000) {
            setNotice(
              shareFeedback,
              "Shares must be whole numbers from 0 to 10000 bps (0% to 100%).",
              "error",
            );
            shareRow.input.focus();
            return;
          }
          shares.push({ member_id: shareRow.memberId, share_bps: parsed.value });
          shareTotal += parsed.value;
        }
        if (shareTotal !== 10000) {
          setNotice(
            shareFeedback,
            "Shares must total exactly 10000 basis points (100%).",
            "error",
          );
          return;
        }
        saveShares.disabled = true;
        post<unknown>(
          "/bounties/" + encodeURIComponent(bounty.id) + "/team/shares",
          { shares: shares },
          function (error) {
            saveShares.disabled = false;
            if (error) {
              setNotice(shareFeedback, error.message, "error");
              return;
            }
            setNotice(detailNotice, "Shares updated. Changed members must consent again.", "success");
            refreshAll();
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      });
      panel.appendChild(shareForm);
    }
    return panel;
  }

  function renderMilestonesPanel(
    milestones: BountyMilestone[],
    bounty: Bounty,
  ): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Milestones", 3));
    panel.appendChild(
      paragraph(
        "Milestones are agreed stages of the bounty. Each stage has its own amount and deadline, and the amounts together cannot exceed the maximum reward.",
        "muted small",
      ),
    );
    if (milestones.length === 0) {
      panel.appendChild(paragraph("No milestones defined.", "muted"));
      return panel;
    }
    var rows: Array<Array<string | HTMLElement>> = [];
    var accepted = 0;
    var index: number;
    for (index = 0; index < milestones.length; index += 1) {
      var milestone = milestones[index];
      if (!milestone) {
        continue;
      }
      if (milestone.status === "ACCEPTED") {
        accepted += 1;
      }
      rows.push([
        String(typeof milestone.ordinal === "undefined" ? index + 1 : milestone.ordinal),
        milestone.title,
        formatDc(milestone.amount_minor),
        humanize(milestone.status ? milestone.status : ""),
        formatLocalWithUtc(milestone.deadline),
        milestone.settled_at ? formatLocalWithUtc(milestone.settled_at) : "\u2014",
      ]);
    }
    panel.appendChild(
      paragraph(
        accepted + " of " + milestones.length + " milestones accepted for " +
          bounty.title + ".",
        "muted",
      ),
    );
    panel.appendChild(
      wrapTable(
        tableEl(["#", "Title", "Amount", "Status", "Deadline", "Settled"], rows),
      ),
    );
    return panel;
  }

  function renderDetail(data: BountyDetail): void {
    var bounty = data.bounty;
    if (!bounty) {
      showEmpty(detail, "Bounty not found.");
      return;
    }
    var submissions = data.submissions ? data.submissions : [];
    var milestones = data.milestones ? data.milestones : [];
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
    meta.push("Max team size: " + (bounty.max_team_size ? bounty.max_team_size : 1));
    if (bounty.deadline) {
      meta.push("Deadline: " + formatLocalWithUtc(bounty.deadline));
    }
    if (bounty.registration_deadline) {
      meta.push("Registration deadline: " + formatLocalWithUtc(bounty.registration_deadline));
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
    var currentSession = getSession();
    var currentMemberId =
      currentSession && currentSession.member.id ? currentSession.member.id : "";
    var currentUsername = currentSession ? currentSession.member.username : "";
    var reviewerId = readString(bounty, "reviewer_id");
    var reviewerUsername =
      bounty.reviewer_username || readString(bounty, "reviewer_username");
    var createdById = readString(bounty, "created_by");
    var createdByUsername = readString(bounty, "created_by_username");
    var isAssignedReviewer =
      (!!reviewerId && !!currentMemberId && reviewerId === currentMemberId) ||
      (!!reviewerUsername && !!currentUsername && reviewerUsername === currentUsername);
    var isBountyCreator =
      (!!createdById && !!currentMemberId && createdById === currentMemberId) ||
      (!!createdByUsername && !!currentUsername && createdByUsername === currentUsername);

    if (
      bounty.status === "OPEN" &&
      currentSession &&
      !isAssignedReviewer &&
      !isBountyCreator
    ) {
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

    var claimedById = readString(bounty, "claimed_by");
    var claimedByUsername = readString(bounty, "claimed_by_username");
    var isClaimant =
      (!!currentMemberId && claimedById === currentMemberId) ||
      (!!currentUsername && claimedByUsername === currentUsername);
    var canSubmitWork =
      (bounty.status === "CLAIMED" || bounty.status === "REVISION_REQUESTED") &&
      !!currentSession &&
      isClaimant;
    if (!canSubmitWork && data.team && data.team.viewer_joined === true) {
      canSubmitWork =
        bounty.status === "CLAIMED" || bounty.status === "REVISION_REQUESTED";
    }
    if (canSubmitWork) {
      var submitForm = document.createElement("form");
      submitForm.setAttribute("novalidate", "novalidate");
      var submitFeedback = alertBox();
      var content = textAreaEl("content", 5);
      var milestoneOptions: Array<{ value: string; label: string }> = [
        { value: "", label: "Final submission (no milestone)" },
      ];
      var milestoneIndex: number;
      for (milestoneIndex = 0; milestoneIndex < milestones.length; milestoneIndex += 1) {
        var milestone = milestones[milestoneIndex];
        if (!milestone) {
          continue;
        }
        if (milestone.status === "PENDING" || milestone.status === "SUBMITTED") {
          milestoneOptions.push({
            value: milestone.id,
            label:
              "#" +
              (typeof milestone.ordinal === "undefined" ? milestoneIndex + 1 : milestone.ordinal) +
              " " +
              milestone.title +
              " (" +
              formatDc(milestone.amount_minor) +
              ")",
          });
        }
      }
      var milestoneSelect = selectEl("milestone_id", milestoneOptions);
      var submitButton = buttonEl("Submit work", "submit");
      submitForm.appendChild(
        paragraph(
          "Describe what you finished and submit it for review. Choose a milestone to submit only that stage, or leave the final option to submit the whole bounty.",
          "muted small",
        ),
      );
      submitForm.appendChild(
        formField(
          "Submission",
          content,
          "Describe the delivered work. At most 20,000 characters.",
        ),
      );
      submitForm.appendChild(
        formField(
          "Milestone",
          milestoneSelect,
          "Optional. Pick the milestone this work completes, or leave as a final submission.",
        ),
      );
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
        var body: { [key: string]: unknown } = { content: contentText };
        var milestoneId = readField(submitForm, "milestone_id");
        if (milestoneId) {
          body["milestone_id"] = milestoneId;
        }
        var originalLabel = submitButton.textContent;
        submitButton.disabled = true;
        submitButton.textContent = "Submitting...";
        post<unknown>(
          "/bounties/" + encodeURIComponent(bountyId) + "/submissions",
          body,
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

    detail.appendChild(renderTeamPanel(bounty, data.team));
    detail.appendChild(renderMilestonesPanel(milestones, bounty));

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
        var milestoneLabel = "\u2014";
        var submissionMilestone = milestoneById(milestones, submission.milestone_id);
        if (submissionMilestone) {
          milestoneLabel = "#" + submissionMilestone.ordinal + " " + submissionMilestone.title;
        }
        rows.push([
          submission.member_username ? submission.member_username : "\u2014",
          submission.status ? humanize(submission.status) : "\u2014",
          milestoneLabel,
          formatUtc(submission.created_at),
          truncate(submission.content ? submission.content : "\u2014", 240),
        ]);
      }
      submissionsPanel.appendChild(
        wrapTable(tableEl(["Member", "Status", "Milestone", "Created", "Content"], rows)),
      );
      if (currentSession && isAssignedReviewer) {
        submissionsPanel.appendChild(renderReviewForm(submissions, bounty, milestones));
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
        setNotice(sectionError, error.message, "error");
        showError(
          detail,
          "Could not load this bounty.",
          function () {
            if (selectedId === id) {
              loadDetail(id);
            }
          },
          "/guide/bounties.html",
        );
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
        bounty.max_team_size ? String(bounty.max_team_size) : "1",
        formatLocalWithUtc(bounty.deadline),
        select,
      ]);
    }
    listBody.appendChild(
      wrapTable(
        tableEl(
          ["Title", "Category", "Difficulty", "Status", "Reward", "Team", "Deadline", "Action"],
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
        showError(listBody, "Could not load bounties.", loadBounties, "/guide/bounties.html");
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
    panel.appendChild(
      paragraph(
        "Fill in the brief and reward range, then create the bounty. It appears in the bounty list as Open for members to claim. Milestones are optional stages with their own amounts and deadlines.",
        "muted small",
      ),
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
    var registrationDeadline = inputEl("registration_deadline", "datetime-local");
    var maxTeamSize = inputEl("max_team_size", "text");
    maxTeamSize.setAttribute("inputmode", "numeric");
    maxTeamSize.value = "1";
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
    form.appendChild(formField("Minimum reward", rewardMin, "Reward in DC, greater than zero."));
    form.appendChild(formField("Maximum reward", rewardMax, "Reward in DC, at least the minimum reward."));
    form.appendChild(formField("Max team size", maxTeamSize, "Whole number from 1 to 8."));
    form.appendChild(
      formField("Deadline", deadline, "Optional. Local date and time. Must be in the future."),
    );
    form.appendChild(
      formField(
        "Registration deadline",
        registrationDeadline,
        "Optional. Local date and time. Must be in the future.",
      ),
    );
    form.appendChild(formField("Description", description));
    form.appendChild(formField("Objective", objective));
    form.appendChild(formField("Deliverables", deliverables));
    form.appendChild(formField("Acceptance criteria", criteria));
    form.appendChild(formField("Reviewer username", reviewer, "Optional. The reviewer judges submissions for this bounty."));
    form.appendChild(
      formField(
        "Envelope proposal ID",
        envelope,
        "Optional. Approved spending envelope (a pre-approved limit, not a wallet) that funds this bounty.",
      ),
    );

    var milestoneRows: MilestoneRowControls[] = [];
    var milestoneContainer = el("div");
    form.appendChild(heading("Milestones", 3));
    form.appendChild(
      paragraph(
        "Optional milestones are separately assessed stages of the bounty. Each has its own amount and deadline, and their amounts together must stay within the maximum reward.",
        "muted small",
      ),
    );
    form.appendChild(milestoneContainer);
    var addMilestone = buttonEl("Add milestone", "button");
    form.appendChild(addMilestone);

    function addMilestoneRow(): void {
      var row = el("div", "form-row");
      var ordinal = milestoneRows.length + 1;
      var milestoneTitle = inputEl("milestone_title_" + ordinal, "text");
      var milestoneAmount = inputEl("milestone_amount_" + ordinal, "text");
      milestoneAmount.setAttribute("inputmode", "decimal");
      var milestoneDeadline = inputEl("milestone_deadline_" + ordinal, "datetime-local");
      row.appendChild(formField("Milestone " + ordinal + " title", milestoneTitle));
      row.appendChild(
        formField("Milestone " + ordinal + " amount", milestoneAmount, "Amount in DC."),
      );
      row.appendChild(
        formField(
          "Milestone " + ordinal + " deadline",
          milestoneDeadline,
          "Optional. Local date and time.",
        ),
      );
      var remove = buttonEl("Remove", "button");
      row.appendChild(remove);
      milestoneContainer.appendChild(row);
      var controls: MilestoneRowControls = {
        row: row,
        title: milestoneTitle,
        amount: milestoneAmount,
        deadline: milestoneDeadline,
      };
      milestoneRows.push(controls);
      remove.addEventListener("click", function () {
        milestoneContainer.removeChild(row);
        var index: number;
        for (index = 0; index < milestoneRows.length; index += 1) {
          if (milestoneRows[index] === controls) {
            milestoneRows.splice(index, 1);
            break;
          }
        }
      });
    }

    addMilestoneRow();
    addMilestone.addEventListener("click", function () {
      if (milestoneRows.length >= 20) {
        setNotice(feedback, "A bounty may define at most 20 milestones.", "error");
        return;
      }
      addMilestoneRow();
    });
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
      var teamResult = parsePositiveInteger(readField(form, "max_team_size"));
      if (!teamResult.ok || teamResult.value > 8) {
        setNotice(feedback, "Max team size must be a whole number from 1 to 8.", "error");
        maxTeamSize.focus();
        return;
      }
      var deadlineResult = parseDateTimeLocal(readField(form, "deadline"), false);
      if (!deadlineResult.ok) {
        setNotice(feedback, deadlineResult.message, "error");
        deadline.focus();
        return;
      }
      var registrationResult = parseDateTimeLocal(
        readField(form, "registration_deadline"),
        false,
      );
      if (!registrationResult.ok) {
        setNotice(feedback, registrationResult.message, "error");
        registrationDeadline.focus();
        return;
      }

      var milestones: Array<{ [key: string]: unknown }> = [];
      var milestoneTotal = 0;
      var rowIndex: number;
      for (rowIndex = 0; rowIndex < milestoneRows.length; rowIndex += 1) {
        var row = milestoneRows[rowIndex];
        if (!row) {
          continue;
        }
        var milestoneTitle = row.title.value.trim();
        var milestoneAmountText = row.amount.value.trim();
        if (!milestoneTitle && !milestoneAmountText) {
          continue;
        }
        if (!milestoneTitle) {
          setNotice(feedback, "Enter a title for milestone " + (rowIndex + 1) + ".", "error");
          row.title.focus();
          return;
        }
        if (!milestoneAmountText) {
          setNotice(feedback, "Enter an amount for milestone " + (rowIndex + 1) + ".", "error");
          row.amount.focus();
          return;
        }
        var amountResult = parseDc(milestoneAmountText, false);
        if (!amountResult.ok) {
          setNotice(feedback, amountResult.message, "error");
          row.amount.focus();
          return;
        }
        var milestoneDeadlineResult = parseDateTimeLocal(row.deadline.value, false);
        if (!milestoneDeadlineResult.ok) {
          setNotice(feedback, milestoneDeadlineResult.message, "error");
          row.deadline.focus();
          return;
        }
        milestoneTotal += amountResult.value;
        var milestone: { [key: string]: unknown } = {
          ordinal: milestones.length + 1,
          title: milestoneTitle,
          amount_minor: amountResult.value,
        };
        if (milestoneDeadlineResult.value) {
          milestone["deadline"] = milestoneDeadlineResult.value;
        }
        milestones.push(milestone);
      }
      if (milestoneTotal > maxResult.value) {
        setNotice(
          feedback,
          "Milestone amounts may not exceed the maximum reward.",
          "error",
        );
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
        max_team_size: teamResult.value,
      };
      if (deadlineResult.value) {
        body["deadline"] = deadlineResult.value;
      }
      if (registrationResult.value) {
        body["registration_deadline"] = registrationResult.value;
      }
      if (milestones.length > 0) {
        body["milestones"] = milestones;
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

  if (featureEnabled("content_proposals")) {
    container.appendChild(renderContentProposals(loadBounties));
  }
  container.appendChild(renderDefences());
  loadBounties();
  loadRewards();
}

function renderDefences(): HTMLElement {
  var panel = el("div", "panel");
  panel.appendChild(heading("Demonstrations and defences", 2));
  panel.appendChild(
    paragraph(
      "A defence is a short question-and-answer check before a final review decision. A reviewer schedules it within five days, asks questions, and records an understanding score from 0 to 100. The participant answers the questions or declines the defence.",
      "muted small",
    ),
  );
  var notice = alertBox();
  var listBody = el("div");
  panel.appendChild(notice);
  panel.appendChild(listBody);
  var canReview = hasAnyRole(["ADMIN", "BOUNTY_REVIEWER"]);
  var session = getSession();
  var username = session && session.member ? session.member.username : "";

  if (canReview) {
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var submission = inputEl("submission_id", "text");
    var scheduled = inputEl("scheduled_at", "datetime-local");
    var mode = selectEl(
      "mode",
      [
        { value: "IN_PERSON", label: "In person" },
        { value: "REMOTE", label: "Remote" },
        { value: "ASYNCHRONOUS", label: "Asynchronous" },
      ],
      false,
    );
    var notes = textAreaEl("notes", 2);
    var submit = buttonEl("Schedule defence", "submit", "button-primary");
    form.appendChild(
      paragraph(
        "Schedule a defence for a submission under review. The participant is notified and can answer questions on this page. The time must be in the future and within five days.",
        "muted small",
      ),
    );
    form.appendChild(
      formField("Submission id", submission, "ID of the submission under review."),
    );
    form.appendChild(
      formField(
        "Scheduled at",
        scheduled,
        "Local date and time. Must be in the future and within five days.",
      ),
    );
    form.appendChild(
      formField(
        "Mode",
        mode,
        "In person is face to face, remote is a live call, and asynchronous means written answers.",
      ),
    );
    form.appendChild(formField("Notes", notes, "Optional context for the participant."));
    form.appendChild(submit);
    panel.appendChild(form);
    form.addEventListener("submit", function (event) {
      event.preventDefault();
      var submissionId = submission.value.trim();
      if (!submissionId) {
        setNotice(notice, "Enter a submission id.", "error");
        submission.focus();
        return;
      }
      var scheduledResult = parseDateTimeLocal(scheduled.value, true);
      if (!scheduledResult.ok || !scheduledResult.value) {
        setNotice(
          notice,
          scheduledResult.ok ? "Enter a scheduled time." : scheduledResult.message,
          "error",
        );
        scheduled.focus();
        return;
      }
      submit.disabled = true;
      post<unknown>(
        "/bounties/submissions/" + encodeURIComponent(submissionId) + "/defence",
        {
          scheduled_at: scheduledResult.value,
          mode: mode.value,
          notes: notes.value.trim(),
        },
        function (error) {
          submit.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          setNotice(notice, "Defence scheduled.", "success");
          form.reset();
          loadDefences();
        },
      );
    });

    var verificationForm = document.createElement("form");
    verificationForm.setAttribute("novalidate", "novalidate");
    var verificationSubmission = inputEl("submission_id", "text");
    var manualRecord = textAreaEl("manual_test_record", 2);
    var checklist = textAreaEl("acceptance_checklist", 2);
    var sourceInspection = textAreaEl("source_inspection", 2);
    var benchmark = textAreaEl("benchmark_evidence", 2);
    var reproducibility = textAreaEl("reproducibility_record", 2);
    var isolated = textAreaEl("isolated_execution", 2);
    var saveVerification = buttonEl("Save verification", "submit", "button-primary");
    verificationForm.appendChild(
      paragraph(
        "Record what you checked for this submission: manual tests, acceptance checklist, source inspection, benchmarks, reproducibility, and isolated execution. Saved records stay with the submission for reviewers and auditors.",
        "muted small",
      ),
    );
    verificationForm.appendChild(
      formField(
        "Submission id",
        verificationSubmission,
        "ID of the submission under review.",
      ),
    );
    verificationForm.appendChild(
      formField("Manual test record", manualRecord, "What you ran and what you saw."),
    );
    verificationForm.appendChild(formField("Acceptance checklist", checklist));
    verificationForm.appendChild(formField("Source inspection", sourceInspection));
    verificationForm.appendChild(formField("Benchmark evidence", benchmark));
    verificationForm.appendChild(formField("Reproducibility record", reproducibility));
    verificationForm.appendChild(
      formField(
        "Isolated execution",
        isolated,
        "State manual-only when no isolated runner is available.",
      ),
    );
    verificationForm.appendChild(saveVerification);
    panel.appendChild(verificationForm);
    verificationForm.addEventListener("submit", function (event) {
      event.preventDefault();
      var submissionId = verificationSubmission.value.trim();
      if (!submissionId) {
        setNotice(notice, "Enter a submission id.", "error");
        return;
      }
      saveVerification.disabled = true;
      put<unknown>(
        "/bounties/submissions/" +
          encodeURIComponent(submissionId) +
          "/verification",
        {
          manual_test_record: manualRecord.value.trim(),
          acceptance_checklist: checklist.value.trim(),
          source_inspection: sourceInspection.value.trim(),
          benchmark_evidence: benchmark.value.trim(),
          reproducibility_record: reproducibility.value.trim(),
          isolated_execution: isolated.value.trim(),
        },
        function (error) {
          saveVerification.disabled = false;
          if (error) {
            setNotice(notice, error.message, "error");
            return;
          }
          setNotice(notice, "Verification record saved.", "success");
          verificationForm.reset();
        },
      );
    });
  }

  function loadDefences(): void {
    showLoading(listBody, "Loading defences...");
    get<unknown>("/defences", function (error, data) {
      if (error) {
        setNotice(notice, error.message, "error");
        showError(listBody, "Could not load defences.", loadDefences, "/guide/bounties.html");
        return;
      }
      var items = readItems(data);
      clearChildren(listBody);
      if (items.length === 0) {
        listBody.appendChild(paragraph("No defences are scheduled.", "muted"));
        return;
      }
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item)) {
          continue;
        }
        var block = el("div", "panel");
        block.appendChild(heading(readString(item, "bounty_title"), 3));
        block.appendChild(
          paragraph(
            readString(item, "participant") + " - " +
              humanize(readString(item, "mode")) + " - " +
              formatLocalWithUtc(readString(item, "scheduled_at")) + " - " +
              humanize(readString(item, "status")) +
              (item["understanding_score"] != null
                ? " - understanding score " + String(item["understanding_score"]) + "/100"
                : ""),
            "muted small",
          ),
        );
        var questions = Array.isArray(item["questions"]) ? item["questions"] : [];
        var defenceId = readString(item, "id");
        var qIndex: number;
        for (qIndex = 0; qIndex < questions.length; qIndex += 1) {
          var question = questions[qIndex];
          if (!isRecord(question)) {
            continue;
          }
          block.appendChild(paragraph("Q: " + readString(question, "question")));
          if (readString(question, "response")) {
            block.appendChild(
              paragraph("A: " + readString(question, "response"), "muted"),
            );
          } else if (readString(item, "status") === "SCHEDULED" &&
                     readString(item, "participant") === username) {
            var answer = buttonEl("Answer", "button");
            answer.setAttribute("data-question-id", readString(question, "id"));
            answer.setAttribute("data-defence-id", defenceId);
            answer.addEventListener("click", function (event) {
              var button = event.currentTarget as HTMLButtonElement;
              var questionId = button.getAttribute("data-question-id");
              var targetDefenceId = button.getAttribute("data-defence-id");
              if (!questionId || !targetDefenceId) {
                return;
              }
              var answerQuestionId: string = questionId;
              var answerDefenceId: string = targetDefenceId;
              promptForText(
                {
                  title: "Answer defence question",
                  message:
                    "Your answer is recorded for the reviewer. Answer in your own words.",
                  confirmLabel: "Submit answer",
                  fields: [
                    {
                      name: "response",
                      label: "Your answer",
                      type: "textarea",
                      required: true,
                      maxLength: 10000,
                      hint: "At most 10,000 characters.",
                    },
                  ],
                },
                function (response) {
                  if (!response || !response.trim()) {
                    return;
                  }
                  button.disabled = true;
                  post<unknown>(
                    "/defences/" + encodeURIComponent(answerDefenceId) + "/responses",
                    { question_id: answerQuestionId, response: response.trim() },
                    function (answerError) {
                      button.disabled = false;
                      if (answerError) {
                        setNotice(notice, answerError.message, "error");
                        return;
                      }
                      setNotice(notice, "Answer recorded.", "success");
                      loadDefences();
                    },
                  );
                },
              );
            });
            block.appendChild(answer);
          }
        }
        if (readString(item, "status") === "SCHEDULED" && canReview) {
          var ask = buttonEl("Ask question", "button");
          ask.setAttribute("data-defence-id", defenceId);
          ask.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var targetDefenceId = button.getAttribute("data-defence-id");
            if (!targetDefenceId) {
              return;
            }
            var askDefenceId: string = targetDefenceId;
            promptForText(
              {
                title: "Ask a defence question",
                message:
                  "The participant sees this question on this page and answers it before you record the outcome.",
                confirmLabel: "Add question",
                fields: [
                  {
                    name: "question",
                    label: "Question for the participant",
                    type: "textarea",
                    required: true,
                    minLength: 10,
                    maxLength: 5000,
                    hint: "At least 10 characters. Ask one clear question about the work.",
                  },
                ],
              },
              function (question) {
                if (!question || question.trim().length < 10) {
                  return;
                }
                button.disabled = true;
                post<unknown>(
                  "/defences/" + encodeURIComponent(askDefenceId) + "/questions",
                  { question: question.trim() },
                  function (askError) {
                    button.disabled = false;
                    if (askError) {
                      setNotice(notice, askError.message, "error");
                      return;
                    }
                    setNotice(notice, "Question added.", "success");
                    loadDefences();
                  },
                );
              },
            );
          });
          block.appendChild(ask);

          var finish = buttonEl("Record outcome", "button", "button-primary");
          finish.setAttribute("data-defence-id", defenceId);
          finish.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var targetDefenceId = button.getAttribute("data-defence-id");
            if (!targetDefenceId) {
              return;
            }
            var outcomeDefenceId: string = targetDefenceId;
            var openOutcome = function (scoreValue: string, noteValue: string): void {
              openDialog(
                {
                  title: "Record defence outcome",
                  message:
                    "Record the understanding score and a short outcome note. The participant is notified when the defence is completed.",
                  confirmLabel: "Record outcome",
                  fields: [
                    {
                      name: "understanding_score",
                      label: "Understanding score (0-100)",
                      value: scoreValue,
                      inputMode: "numeric",
                      required: true,
                      hint: "Whole number from 0 to 100.",
                    },
                    {
                      name: "outcome_note",
                      label: "Outcome note",
                      type: "textarea",
                      value: noteValue,
                      required: true,
                      minLength: 3,
                      hint: "At least 3 characters. Summarize how the defence went.",
                    },
                  ],
                },
                function (result) {
                  if (!result) {
                    return;
                  }
                  var scoreText = result.values["understanding_score"];
                  var outcome = result.values["outcome_note"];
                  var score = parseInt(scoreText || "", 10);
                  if (isNaN(score) || score < 0 || score > 100) {
                    setNotice(
                      notice,
                      "Understanding score must be a whole number from 0 to 100.",
                      "error",
                    );
                    openOutcome(scoreText || "", outcome || "");
                    return;
                  }
                  if (!outcome || outcome.trim().length < 3) {
                    return;
                  }
                  button.disabled = true;
                  post<unknown>(
                    "/defences/" + encodeURIComponent(outcomeDefenceId) + "/complete",
                    {
                      understanding_score: score,
                      outcome_note: outcome.trim(),
                    },
                    function (finishError) {
                      button.disabled = false;
                      if (finishError) {
                        setNotice(notice, finishError.message, "error");
                        return;
                      }
                      setNotice(notice, "Defence outcome recorded.", "success");
                      loadDefences();
                    },
                  );
                },
              );
            };
            openOutcome("", "");
          });
          block.appendChild(finish);
        }
        if (readString(item, "status") === "SCHEDULED" &&
            readString(item, "participant") === username) {
          var decline = buttonEl("Decline defence", "button", "button-danger");
          decline.setAttribute("data-defence-id", defenceId);
          decline.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var targetDefenceId = button.getAttribute("data-defence-id");
            if (!targetDefenceId) {
              return;
            }
            var declineDefenceId: string = targetDefenceId;
            confirmAction(
              {
                title: "Decline defence",
                message:
                  "Declining closes this defence and records an understanding score of 0 with the note \"Participant declined the required defence.\" This cannot be undone.",
                confirmLabel: "Decline defence",
                cancelLabel: "Keep defence",
                tone: "danger",
              },
              function () {
                button.disabled = true;
                post<unknown>(
                  "/defences/" + encodeURIComponent(declineDefenceId) + "/decline",
                  {},
                  function (declineError) {
                    button.disabled = false;
                    if (declineError) {
                      setNotice(notice, declineError.message, "error");
                      return;
                    }
                    setNotice(notice, "Defence declined.", "success");
                    loadDefences();
                  },
                );
              },
            );
          });
          block.appendChild(decline);
        }
        listBody.appendChild(block);
      }
    });
  }

  loadDefences();
  return panel;
}

function renderContentProposals(reloadBounties: () => void): HTMLElement {
  var panel = el("div", "panel");
  if (!featureEnabled("content_proposals")) {
    setHidden(panel, true);
    return panel;
  }
  panel.appendChild(heading("Content proposals", 2));
  panel.appendChild(
    paragraph(
      "Propose original cards, artwork, educational entries, campaign chapters, scenarios, mechanics, cosmetics, challenges, or balance changes. An accepted proposal becomes an open content bounty.",
      "muted small",
    ),
  );
  panel.appendChild(
    paragraph(
      "Fill in the form and submit it for reviewer approval. A reviewer can accept the proposal, opening a content bounty with a reward range, or reject it with a reason.",
      "muted small",
    ),
  );
  var notice = alertBox();
  var form = document.createElement("form");
  form.setAttribute("novalidate", "novalidate");
  var kind = selectEl(
    "kind",
    [
      { value: "CARD_ART", label: "Card art" },
      { value: "ARTWORK", label: "Artwork" },
      { value: "EDUCATIONAL_ENTRY", label: "Educational entry" },
      { value: "CAMPAIGN_CHAPTER", label: "Campaign chapter" },
      { value: "GAME_SCENARIO", label: "Game scenario" },
      { value: "MECHANIC", label: "Mechanic" },
      { value: "COSMETIC", label: "Cosmetic" },
      { value: "CHALLENGE", label: "Challenge" },
      { value: "BALANCE_CHANGE", label: "Balance change" },
    ],
    false,
  );
  var title = inputEl("title", "text");
  var description = textAreaEl("description", 4);
  var license = inputEl("license", "text");
  var attribution = inputEl("attribution", "text");
  var submit = buttonEl("Submit proposal", "submit", "button-primary");
  form.appendChild(formField("Kind", kind, "The type of content this proposal is for."));
  form.appendChild(formField("Title", title, "Short name for the proposal. At most 200 characters."));
  form.appendChild(
    formField(
      "Description",
      description,
      "What you propose and why it fits. At least 20 characters, at most 20,000.",
    ),
  );
  form.appendChild(formField("License", license, "Optional. State the license for accepted work. At most 200 characters."));
  form.appendChild(formField("Attribution", attribution, "Optional. Name the original creator. At most 200 characters."));
  form.appendChild(submit);
  panel.appendChild(notice);
  panel.appendChild(form);
  var listBody = el("div");
  panel.appendChild(listBody);

  var canReview = hasAnyRole(["ADMIN", "BOUNTY_REVIEWER"]);
  var proposalSession = getSession();
  var proposalUsername = proposalSession ? proposalSession.member.username : "";

  function loadProposals(): void {
    showLoading(listBody, "Loading proposals...");
    get<unknown>("/content/proposals", function (error, data) {
      if (error) {
        setNotice(notice, error.message, "error");
        showError(
          listBody,
          "Could not load content proposals.",
          loadProposals,
          "/guide/bounties.html",
        );
        return;
      }
      var items = readItems(data);
      clearChildren(listBody);
      if (items.length === 0) {
        listBody.appendChild(paragraph("No content proposals are recorded.", "muted"));
        return;
      }
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item)) {
          continue;
        }
        var actions = el("div");
        var proposalAuthor = readString(item, "author");
        if (
          canReview &&
          readString(item, "status") === "PROPOSED" &&
          (!proposalUsername || proposalAuthor !== proposalUsername)
        ) {
          var accept = buttonEl("Accept", "button");
          accept.setAttribute("data-proposal-id", readString(item, "id"));
          accept.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-proposal-id");
            if (!id) {
              return;
            }
            var proposalId: string = id;
            openDialog(
              {
                title: "Accept proposal and open bounty",
                message:
                  "Accepting turns this proposal into an open content bounty with difficulty Standard. Set the reward range for the new bounty in DC.",
                confirmLabel: "Accept proposal",
                fields: [
                  {
                    name: "reward_min",
                    label: "Minimum reward in DC",
                    value: "30",
                    inputMode: "decimal",
                    required: true,
                    hint: "Greater than zero, with up to two decimal places.",
                  },
                  {
                    name: "reward_max",
                    label: "Maximum reward in DC",
                    value: "100",
                    inputMode: "decimal",
                    required: true,
                    hint: "At least the minimum reward.",
                  },
                ],
              },
              function (result) {
                if (!result) {
                  return;
                }
                var minimum = parseDc(result.values["reward_min"] || "", false);
                var maximum = parseDc(result.values["reward_max"] || "", false);
                if (!minimum.ok || !maximum.ok || maximum.value < minimum.value) {
                  setNotice(notice, "Enter a valid reward range.", "error");
                  return;
                }
                button.disabled = true;
                post<unknown>(
                  "/content/proposals/" + encodeURIComponent(proposalId) + "/review",
                  {
                    decision: "ACCEPTED",
                    note: "Accepted as a content bounty.",
                    reward_min: minimum.value,
                    reward_max: maximum.value,
                    difficulty: "STANDARD",
                  },
                  function (reviewError) {
                    button.disabled = false;
                    if (reviewError) {
                      setNotice(notice, reviewError.message, "error");
                      return;
                    }
                    setNotice(notice, "Proposal accepted and bounty opened.", "success");
                    loadProposals();
                    reloadBounties();
                  },
                );
              },
            );
          });
          actions.appendChild(accept);

          var reject = buttonEl("Reject", "button", "button-danger");
          reject.setAttribute("data-proposal-id", readString(item, "id"));
          reject.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-proposal-id");
            if (!id) {
              return;
            }
            var rejectProposalId: string = id;
            promptForText(
              {
                title: "Reject proposal",
                message:
                  "The rejection reason is recorded with the proposal. The proposal will not become a bounty.",
                confirmLabel: "Reject proposal",
                cancelLabel: "Keep proposal",
                tone: "danger",
                fields: [
                  {
                    name: "note",
                    label: "Reason for rejecting the proposal",
                    type: "textarea",
                    required: true,
                    minLength: 10,
                    hint: "At least 10 characters. Explain what needs to change.",
                  },
                ],
              },
              function (note) {
                if (!note || note.trim().length < 10) {
                  return;
                }
                button.disabled = true;
                post<unknown>(
                  "/content/proposals/" + encodeURIComponent(rejectProposalId) + "/review",
                  { decision: "REJECTED", note: note.trim() },
                  function (reviewError) {
                    button.disabled = false;
                    if (reviewError) {
                      setNotice(notice, reviewError.message, "error");
                      return;
                    }
                    setNotice(notice, "Proposal rejected.", "success");
                    loadProposals();
                  },
                );
              },
            );
          });
          actions.appendChild(reject);
        }
        var bounty = readString(item, "bounty_id");
        rows.push([
          readString(item, "title"),
          humanize(readString(item, "kind")),
          readString(item, "author"),
          readString(item, "license") || "Not stated",
          humanize(readString(item, "status")),
          bounty ? humanize(readString(item, "bounty_status")) : "None",
          actions,
        ]);
      }
      listBody.appendChild(
        wrapTable(
          tableEl(
            ["Proposal", "Kind", "Author", "License", "Status", "Bounty", "Actions"],
            rows,
          ),
        ),
      );
    });
  }

  form.addEventListener("submit", function (event) {
    event.preventDefault();
    var titleText = title.value.trim();
    var descriptionText = description.value.trim();
    if (!titleText) {
      setNotice(notice, "Enter a title.", "error");
      return;
    }
    if (descriptionText.length < 20) {
      setNotice(notice, "Describe the proposal in at least 20 characters.", "error");
      return;
    }
    if (titleText.length > 200) {
      setNotice(notice, "Title must be 200 characters or fewer.", "error");
      return;
    }
    if (descriptionText.length > 20000) {
      setNotice(notice, "Description must be 20000 characters or fewer.", "error");
      return;
    }
    if (license.value.trim().length > 200) {
      setNotice(notice, "License must be 200 characters or fewer.", "error");
      return;
    }
    if (attribution.value.trim().length > 200) {
      setNotice(notice, "Attribution must be 200 characters or fewer.", "error");
      return;
    }
    submit.disabled = true;
    post<unknown>(
      "/content/proposals",
      {
        kind: kind.value,
        title: titleText,
        description: descriptionText,
        license: license.value.trim(),
        attribution: attribution.value.trim(),
      },
      function (error) {
        submit.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Proposal submitted for review.", "success");
        form.reset();
        loadProposals();
      },
    );
  });

  loadProposals();
  return panel;
}
