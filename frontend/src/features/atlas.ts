import { get, post } from "../core/api-client";
import { featureEnabled, hasRole } from "../core/application";
import { confirmAction } from "../core/dialogs";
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
import { formatUtc, humanize } from "../core/format";
import { isRecord, readItems, readString } from "../core/json";
import { parseDateTimeLocal, parsePositiveInteger, requireText } from "../core/validation";

interface ChapterView {
  code: string;
  title: string;
  description: string;
  knowledge_entry: string;
  status: string;
  prerequisite_code: string | null;
  scenario_code: string | null;
  challenge_code: string | null;
  xp_reward: number;
  requirement: string;
  xp_awarded: number;
}

function numberValue(record: unknown, key: string): number {
  if (!isRecord(record)) {
    return 0;
  }
  var value = record[key];
  return typeof value === "number" ? value : 0;
}

function readChapters(payload: unknown): { regions: unknown[]; completed: number; total: number } {
  var regions = isRecord(payload) && Array.isArray(payload["regions"]) ? payload["regions"] : [];
  return {
    regions: regions,
    completed: numberValue(payload, "completed_chapters"),
    total: numberValue(payload, "total_chapters"),
  };
}

export function renderAtlas(container: HTMLElement): void {
  container.appendChild(heading("Atlas", 1));
  container.appendChild(
    paragraph(
      "The Atlas is the learning campaign. Regions group chapters, and each chapter connects a Build Lab scenario, a reviewed challenge, and a short reading. Completing a chapter for the first time pays its XP once; locked chapters unlock when their requirement is met.",
      "muted",
    ),
  );

  var sectionError = alertBox();
  var summary = el("div", "notice");
  var regionBody = el("div");
  var challengeNotice = alertBox();
  var challengeBody = el("div");
  var reviewNotice = alertBox();
  var reviewBody = el("div");

  container.appendChild(sectionError);
  container.appendChild(summary);
  container.appendChild(regionBody);
  container.appendChild(challengeNotice);
  container.appendChild(challengeBody);
  container.appendChild(reviewNotice);
  container.appendChild(reviewBody);


  function loadOverview(): void {
    showLoading(regionBody, "Loading campaign...");
    get<unknown>("/atlas", function (error, data) {
      if (error) {
        showError(
          regionBody,
          "Could not load the Atlas. " + error.message,
          loadOverview,
          "/guide/atlas.html",
        );
        return;
      }
      setNotice(sectionError, "", "error");
      var parsed = readChapters(data);
      summary.textContent =
        "Campaign progress: " + parsed.completed + " of " + parsed.total + " chapters completed.";
      clearChildren(regionBody);
      if (parsed.regions.length === 0) {
        regionBody.appendChild(
          paragraph(
            "No campaign regions are published yet. New chapters appear here once they are published.",
            "muted",
          ),
        );
        return;
      }
      regionBody.appendChild(
        paragraph(
          "Each chapter shows its status and what is required. Only available chapters can be completed; completing one marks it done, pays its XP once, and can unlock later chapters and readings.",
          "muted small",
        ),
      );

      var regionIndex: number;
      for (regionIndex = 0; regionIndex < parsed.regions.length; regionIndex += 1) {
        var region = parsed.regions[regionIndex];
        if (!isRecord(region)) {
          continue;
        }
        var panel = el("div", "panel");
        panel.appendChild(heading(readString(region, "name"), 2));
        if (region["ended"] === true) {
          panel.appendChild(
            paragraph(
              "This season has ended. Its chapters remain available to read.",
              "muted small",
            ),
          );
        }
        var chapters = Array.isArray(region["chapters"]) ? region["chapters"] : [];
        var rows: Array<Array<string | HTMLElement>> = [];
        var chapterIndex: number;
        for (chapterIndex = 0; chapterIndex < chapters.length; chapterIndex += 1) {
          var chapter = chapters[chapterIndex] as ChapterView;
          if (!isRecord(chapter)) {
            continue;
          }
          var action: string | HTMLElement = humanize(chapter.status);
          if (chapter.status === "AVAILABLE") {
            var complete = buttonEl("Complete chapter", "button");
            complete.setAttribute("data-chapter-code", chapter.code);
            complete.addEventListener("click", function (event) {
              var target = event.currentTarget as HTMLButtonElement;
              var code = target.getAttribute("data-chapter-code");
              if (!code) {
                return;
              }
              target.disabled = true;
              post<unknown>(
                "/atlas/chapters/" + encodeURIComponent(code) + "/complete",
                {},
                function (completeError) {
                  target.disabled = false;
                  if (completeError) {
                    setNotice(sectionError, completeError.message, "error");
                    return;
                  }
                  setNotice(sectionError, "Chapter completed.", "success");
                  loadOverview();
                  loadChallenges();
                  loadReviewQueue();
                },
              );
            });
            action = complete;
          }
          rows.push([
            chapter.title +
              (chapter.xp_reward > 0 ? " (" + chapter.xp_reward + " XP)" : ""),
            humanize(chapter.status),
            chapter.requirement ? chapter.requirement : "Ready to complete.",
            action,
          ]);
        }
        panel.appendChild(
          wrapTable(tableEl(["Chapter", "Status", "Requirement", "Action"], rows)),
        );

        var entries = el("div");
        for (chapterIndex = 0; chapterIndex < chapters.length; chapterIndex += 1) {
          var detail = chapters[chapterIndex] as ChapterView;
          if (!isRecord(detail) || detail.status === "LOCKED" || !detail.knowledge_entry) {
            continue;
          }
          entries.appendChild(heading(detail.title, 3));
          entries.appendChild(paragraph(detail.description, "muted small"));
          entries.appendChild(paragraph(detail.knowledge_entry));
        }
        if (entries.childNodes.length > 0) {
          panel.appendChild(entries);
        }
        regionBody.appendChild(panel);
      }
    });
  }

  function submitChallenge(code: string, content: string, button: HTMLButtonElement): void {
    button.disabled = true;
    post<unknown>(
      "/atlas/challenges/" + encodeURIComponent(code) + "/submissions",
      { content: content },
      function (error) {
        button.disabled = false;
        if (error) {
          setNotice(challengeNotice, error.message, "error");
          return;
        }
        setNotice(challengeNotice, "Evidence submitted for review.", "success");
        loadChallenges();
        loadReviewQueue();
      },
    );
  }

  function loadChallenges(): void {
    showLoading(challengeBody, "Loading challenges...");
    get<unknown>("/atlas/challenges", function (error, data) {
      if (error) {
        showError(
          challengeBody,
          "Could not load challenges. " + error.message,
          loadChallenges,
          "/guide/atlas.html",
        );
        return;
      }
      var records = readItems(data);
      clearChildren(challengeBody);
      if (records.length === 0) {
        challengeBody.appendChild(
          paragraph(
            "No challenges are available yet. New challenges appear here when they are published.",
            "muted",
          ),
        );
        return;
      }
      challengeBody.appendChild(
        paragraph(
          "Challenges ask you to submit evidence for review. A reviewer checks it against the rubric and records a decision, score, and feedback. You can submit another attempt unless the challenge is accepted.",
          "muted small",
        ),
      );
      var index: number;
      for (index = 0; index < records.length; index += 1) {
        var challenge = records[index];
        if (!isRecord(challenge)) {
          continue;
        }
        var panel = el("div", "panel");
        var title = readString(challenge, "title");
        panel.appendChild(heading(title, 2));
        panel.appendChild(
          paragraph(
            humanize(readString(challenge, "kind")) +
              ", " +
              humanize(readString(challenge, "difficulty")) +
              ", " +
              numberValue(challenge, "xp_reward") +
              " XP",
            "muted small",
          ),
        );
        panel.appendChild(paragraph(readString(challenge, "prompt")));
        var evidenceRequired = readString(challenge, "evidence_required");
        if (evidenceRequired) {
          panel.appendChild(paragraph(evidenceRequired, "small"));
        }
        var rubric = challenge["rubric"];
        if (isRecord(rubric) && Array.isArray(rubric["criteria"])) {
          var rows: string[][] = [];
          var criteria = rubric["criteria"] as unknown[];
          var criterionIndex: number;
          for (criterionIndex = 0; criterionIndex < criteria.length; criterionIndex += 1) {
            var criterion = criteria[criterionIndex];
            if (!isRecord(criterion)) {
              continue;
            }
            rows.push([
              readString(criterion, "name"),
              String(numberValue(criterion, "weight")) + "%",
              readString(criterion, "description"),
            ]);
          }
          panel.appendChild(wrapTable(tableEl(["Criterion", "Weight", "What is checked"], rows)));
        }

        var status = readString(challenge, "status");
        if (status) {
          panel.appendChild(
            paragraph(
              "Latest submission: " +
                humanize(status) +
                (isRecord(challenge) && challenge["score"] !== null && typeof challenge["score"] === "number"
                  ? " (score " + challenge["score"] + ")"
                  : "") +
                (readString(challenge, "feedback")
                  ? ". Feedback: " + readString(challenge, "feedback")
                  : ""),
              "small",
            ),
          );
        }
        if (status !== "ACCEPTED") {
          var form = document.createElement("form");
          form.setAttribute("novalidate", "novalidate");
          var evidence = textAreaEl("content", 5);
          var submit = buttonEl(
            status === "SUBMITTED" ? "Submit another attempt" : "Submit evidence",
            "submit",
            "button-primary",
          );
          form.appendChild(
            formField(
              "Evidence",
              evidence,
              "Write or paste your evidence (at least 20 characters). A reviewer will check it against the rubric above.",
            ),
          );
          form.appendChild(submit);
          panel.appendChild(form);
          form.setAttribute("data-challenge-code", readString(challenge, "code"));
          form.addEventListener("submit", function (event) {
            event.preventDefault();
            var target = event.currentTarget as HTMLFormElement;
            var area = target.querySelector("textarea") as HTMLTextAreaElement | null;
            var button = target.querySelector("button") as HTMLButtonElement | null;
            if (!area || !button) {
              return;
            }
            var content = area.value.trim();
            var contentError = requireText(content, "evidence", 20000);
            if (contentError) {
              setNotice(challengeNotice, contentError, "error");
              area.focus();
              return;
            }
            if (content.length < 20) {
              setNotice(challengeNotice, "Submit at least 20 characters of evidence.", "error");
              area.focus();
              return;
            }
            submitChallenge(
              target.getAttribute("data-challenge-code") || "",
              content,
              button,
            );
          });
        }
        challengeBody.appendChild(panel);
      }
    });
  }

  function loadReviewQueue(): void {
    if (!reviewBody) {
      return;
    }
    get<unknown>("/atlas/submissions?limit=100", function (error, data) {
      if (error || !isRecord(data) || data["can_review"] !== true) {
        clearChildren(reviewBody);
        return;
      }
      var records = readItems(data);
      var pending: unknown[] = [];
      var index: number;
      for (index = 0; index < records.length; index += 1) {
        var record = records[index];
        if (isRecord(record) && readString(record, "status") === "SUBMITTED") {
          pending.push(record);
        }
      }
      clearChildren(reviewBody);
      if (pending.length === 0) {
        return;
      }
      var panel = el("div", "panel");
      panel.appendChild(heading("Challenge review queue", 2));
      panel.appendChild(
        paragraph(
          "Each row is a member submission waiting for a decision. Choose a submission, a decision, a score from 0 to 100, and feedback, then record the review. The member sees your decision, score, and feedback.",
          "muted small",
        ),
      );
      var rows: string[][] = [];
      for (index = 0; index < pending.length; index += 1) {
        var item = pending[index];
        if (!isRecord(item)) {
          continue;
        }
        rows.push([
          readString(item, "challenge_title"),
          readString(item, "username"),
          formatUtc(readString(item, "created_at")),
          readString(item, "content").slice(0, 120),
        ]);
      }
      panel.appendChild(
        wrapTable(tableEl(["Challenge", "Member", "Submitted", "Evidence"], rows)),
      );

      var form = document.createElement("form");
      form.setAttribute("novalidate", "novalidate");
      var options: Array<{ value: string; label: string }> = [];
      for (index = 0; index < pending.length; index += 1) {
        var pendingItem = pending[index];
        if (!isRecord(pendingItem)) {
          continue;
        }
        options.push({
          value: readString(pendingItem, "id"),
          label:
            readString(pendingItem, "username") +
            ": " +
            readString(pendingItem, "challenge_title"),
        });
      }
      var submissionSelect = selectEl("submission_id", options, false);
      var decisionSelect = selectEl(
        "decision",
        [
          { value: "ACCEPTED", label: "Accepted" },
          { value: "REVISION_REQUESTED", label: "Revision requested" },
          { value: "REJECTED", label: "Rejected" },
        ],
        false,
      );
      var score = inputEl("score", "number", "80");
      score.setAttribute("min", "0");
      score.setAttribute("max", "100");
      var feedback = textAreaEl("feedback", 3);
      var submit = buttonEl("Record review", "submit", "button-primary");
      form.appendChild(formField("Submission", submissionSelect));
      form.appendChild(formField("Decision", decisionSelect));
      form.appendChild(formField("Score", score, "0 to 100."));
      form.appendChild(formField("Feedback", feedback, "Shown to the member with your decision."));
      form.appendChild(submit);
      panel.appendChild(form);
      reviewBody.appendChild(panel);

      form.addEventListener("submit", function (event) {
        event.preventDefault();
        var submissionId = submissionSelect.value;
        if (!submissionId) {
          setNotice(reviewNotice, "Select a submission.", "error");
          return;
        }
        var scoreValue = parseInt(score.value, 10);
        if (isNaN(scoreValue) || scoreValue < 0 || scoreValue > 100) {
          setNotice(reviewNotice, "Enter a score between 0 and 100.", "error");
          score.focus();
          return;
        }
        submit.disabled = true;
        post<unknown>(
          "/atlas/submissions/" + encodeURIComponent(submissionId) + "/review",
          {
            decision: decisionSelect.value,
            score: scoreValue,
            feedback: feedback.value.trim(),
          },
          function (reviewError) {
            submit.disabled = false;
            if (reviewError) {
              setNotice(reviewNotice, reviewError.message, "error");
              return;
            }
            setNotice(reviewNotice, "Review recorded.", "success");
            form.reset();
            loadReviewQueue();
            loadOverview();
            loadChallenges();
          },
        );
      });
    });
  }

  loadOverview();
  loadChallenges();
  loadReviewQueue();
  if (featureEnabled("community")) {
    renderCommunityObjectives(container);
  }
  renderAtlasAuthoring(container);
}

function renderCommunityObjectives(container: HTMLElement): void {
  if (!featureEnabled("community")) {
    return;
  }
  var panel = el("div", "panel");
  panel.appendChild(heading("Community objectives", 2));
  panel.appendChild(
    paragraph(
      "Community objectives are shared goals. Each one counts verified contributions inside its time window - accepted bounties, accepted Atlas challenges, or completed Build Lab sessions, depending on the source. When the total reaches the threshold, every participant receives the reward XP once.",
      "muted small",
    ),
  );
  var notice = alertBox();
  var listBody = el("div");
  panel.appendChild(notice);
  panel.appendChild(listBody);
  container.appendChild(panel);

  var canManage = hasRole("ADMIN");

  if (canManage) {
    panel.appendChild(
      paragraph(
        "Creating an objective makes it active right away. Progress counts verified contributions from the chosen source inside its time window. When the total reaches the threshold, an administrator settles it to pay every participant. Cancelling stops the objective for everyone and cannot be undone.",
        "muted small",
      ),
    );
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var code = inputEl("code", "text");
    var title = inputEl("title", "text");
    var description = textAreaEl("description", 2);
    var sourceType = selectEl(
      "source_type",
      [
        { value: "BOUNTY_ACCEPTED", label: "Accepted bounty contributions" },
        { value: "ATLAS_CHALLENGE", label: "Accepted Atlas challenges" },
        { value: "BUILD_LAB_COMPLETED", label: "Completed Build Lab sessions" },
      ],
      false,
    );
    var sourceFilter = inputEl("source_filter", "text");
    var threshold = inputEl("threshold", "number", "1");
    var rewardXp = inputEl("reward_xp", "number", "100");
    var startsAt = inputEl("starts_at", "datetime-local");
    var endsAt = inputEl("ends_at", "datetime-local");
    var submit = buttonEl("Create objective", "submit", "button-primary");
    form.appendChild(formField("Code", code));
    form.appendChild(formField("Title", title));
    form.appendChild(formField("Description", description));
    form.appendChild(formField("Verified source", sourceType));
    form.appendChild(
      formField(
        "Source filter",
        sourceFilter,
        "Optional bounty category, challenge kind, or Build Lab mode.",
      ),
    );
    form.appendChild(
      formField("Threshold", threshold, "How many counted contributions are needed in total."),
    );
    form.appendChild(
      formField("Reward XP per participant", rewardXp, "Paid once to each participant when settled."),
    );
    form.appendChild(formField("Starts", startsAt, "Optional; defaults to now."));
    form.appendChild(formField("Ends", endsAt, "Optional."));
    form.appendChild(submit);
    panel.appendChild(form);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(notice, "", "error");
      var codeText = code.value.trim();
      if (!/^[a-z0-9][a-z0-9-]{2,79}$/.test(codeText)) {
        setNotice(notice, "Code must be a lowercase slug of 3 to 80 characters.", "error");
        code.focus();
        return;
      }
      var titleText = title.value.trim();
      var titleError = requireText(titleText, "a title", 200);
      if (titleError) {
        setNotice(notice, titleError, "error");
        title.focus();
        return;
      }
      var thresholdResult = parsePositiveInteger(threshold.value);
      if (!thresholdResult.ok || thresholdResult.value > 100000) {
        setNotice(
          notice,
          thresholdResult.ok ? "Threshold must be between 1 and 100000." : thresholdResult.message,
          "error",
        );
        threshold.focus();
        return;
      }
      var rewardResult = parsePositiveInteger(rewardXp.value);
      if (!rewardResult.ok || rewardResult.value < 100 || rewardResult.value > 400) {
        setNotice(
          notice,
          rewardResult.ok ? "Reward XP must be between 100 and 400." : rewardResult.message,
          "error",
        );
        rewardXp.focus();
        return;
      }
      var startsResult = parseDateTimeLocal(startsAt.value, false);
      if (!startsResult.ok) {
        setNotice(notice, startsResult.message, "error");
        startsAt.focus();
        return;
      }
      var endsResult = parseDateTimeLocal(endsAt.value, false);
      if (!endsResult.ok) {
        setNotice(notice, endsResult.message, "error");
        endsAt.focus();
        return;
      }
      if (endsResult.value) {
        var endsMs = new Date(endsResult.value).getTime();
        if (endsMs <= Date.now()) {
          setNotice(notice, "End date must be in the future.", "error");
          endsAt.focus();
          return;
        }
        if (startsResult.value && endsMs <= new Date(startsResult.value).getTime()) {
          setNotice(notice, "End date must be after the start date.", "error");
          endsAt.focus();
          return;
        }
      }
      var payload: Record<string, unknown> = {
        code: codeText,
        title: titleText,
        description: description.value.trim(),
        source_type: sourceType.value,
        source_filter: sourceFilter.value.trim(),
        threshold: thresholdResult.value,
        reward_xp: rewardResult.value,
      };
      if (startsResult.value) {
        payload["starts_at"] = startsResult.value;
      }
      if (endsResult.value) {
        payload["ends_at"] = endsResult.value;
      }
      submit.disabled = true;
      post<unknown>("/community/objectives", payload, function (error) {
        submit.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Objective created.", "success");
        form.reset();
        threshold.value = "1";
        rewardXp.value = "100";
        loadObjectives();
      });
    });
  }

  function loadObjectives(): void {
    showLoading(listBody, "Loading objectives...");
    get<unknown>("/community/objectives", function (error, data) {
      if (error) {
        showError(
          listBody,
          "Could not load community objectives. " + error.message,
          loadObjectives,
          "/guide/atlas.html",
        );
        return;
      }
      var items = readItems(data);
      clearChildren(listBody);
      if (items.length === 0) {
        listBody.appendChild(
          paragraph(
            "No community objectives are open right now. Check back later for new goals.",
            "muted",
          ),
        );
        return;
      }
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item)) {
          continue;
        }
        var thresholdValue = numberValue(item, "threshold");
        var progressValue = numberValue(item, "progress");
        var status = readString(item, "status");
        var actions = el("div");
        if (canManage && status === "ACTIVE") {
          var settle = buttonEl("Settle", "button");
          settle.setAttribute("data-objective-id", readString(item, "id"));
          settle.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-objective-id");
            if (!id) {
              return;
            }
            button.disabled = true;
            post<unknown>(
              "/community/objectives/" + encodeURIComponent(id) + "/settle",
              {},
              function (settleError) {
                button.disabled = false;
                if (settleError) {
                  setNotice(notice, settleError.message, "error");
                  return;
                }
                setNotice(notice, "Settlement checked.", "success");
                loadObjectives();
              },
            );
          });
          actions.appendChild(settle);

          var cancel = buttonEl("Cancel", "button", "button-danger");
          cancel.setAttribute("data-objective-id", readString(item, "id"));
          cancel.setAttribute("data-objective-title", readString(item, "title"));
          cancel.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-objective-id");
            if (!id) {
              return;
            }
            var objectiveId = id;
            var objectiveTitle = button.getAttribute("data-objective-title") || "";
            confirmAction(
              {
                title: "Cancel this community objective?",
                message:
                  "Cancelling stops this objective for everyone and cannot be undone. No participant will receive its reward once it is cancelled.",
                details: objectiveTitle ? [objectiveTitle] : [],
                confirmLabel: "Cancel objective",
                cancelLabel: "Keep objective",
                tone: "danger",
              },
              function () {
                button.disabled = true;
                post<unknown>(
                  "/community/objectives/" + encodeURIComponent(objectiveId) + "/cancel",
                  {},
                  function (cancelError) {
                    button.disabled = false;
                    if (cancelError) {
                      setNotice(notice, cancelError.message, "error");
                      return;
                    }
                    setNotice(notice, "Objective cancelled.", "success");
                    loadObjectives();
                  },
                );
              },
            );
          });
          actions.appendChild(cancel);
        }
        rows.push([
          readString(item, "title"),
          humanize(readString(item, "source_type")),
          String(progressValue) + " / " + String(thresholdValue),
          String(numberValue(item, "participants")),
          String(numberValue(item, "own_contribution")),
          String(numberValue(item, "reward_xp")),
          formatUtc(readString(item, "ends_at")),
          humanize(status),
          actions,
        ]);
      }
      if (canManage) {
        listBody.appendChild(
          paragraph(
            "Settle checks progress and pays every participant if the threshold has been met. Cancel stops the objective for everyone and cannot be undone.",
            "muted small",
          ),
        );
      }
      listBody.appendChild(
        wrapTable(
          tableEl(
            [
              "Objective",
              "Source",
              "Progress",
              "Participants",
              "Your share",
              "XP",
              "Ends",
              "Status",
              "Actions",
            ],
            rows,
          ),
        ),
      );
    });
  }

  loadObjectives();
}

function renderAtlasAuthoring(container: HTMLElement): void {
  if (!hasRole("ADMIN")) {
    return;
  }
  var panel = el("div", "panel");
  panel.appendChild(heading("Atlas authoring", 2));
  panel.appendChild(
    paragraph(
      "Atlas authoring is for administrators. Regions group chapters, chapters connect readings to scenarios and challenges, and challenges are written tasks that members answer with evidence. Saving creates a new draft version and unpublishes the item until you publish it. A chapter's region must be published before the chapter can be published.",
      "muted small",
    ),
  );
  var notice = alertBox();
  var listBody = el("div");
  panel.appendChild(notice);
  panel.appendChild(listBody);
  container.appendChild(panel);

  var regions: unknown[] = [];
  var chapters: unknown[] = [];
  var challenges: unknown[] = [];
  var scenarios: unknown[] = [];

  panel.appendChild(heading("Region", 3));
  panel.appendChild(
    paragraph(
      "A region groups chapters, for example one season. Save it as a draft, then publish it before publishing chapters that belong to it.",
      "muted small",
    ),
  );
  var regionForm = document.createElement("form");
  regionForm.setAttribute("novalidate", "novalidate");
  var regionCode = inputEl("code", "text");
  var regionName = inputEl("name", "text");
  var regionDescription = textAreaEl("description", 2);
  var regionSort = inputEl("sort_order", "number", "0");
  var regionSeason = inputEl("season_code", "text");
  var regionStarts = inputEl("starts_at", "datetime-local");
  var regionEnds = inputEl("ends_at", "datetime-local");
  var regionSave = buttonEl("Save region draft", "submit", "button-primary");
  regionForm.appendChild(formField("Region code", regionCode));
  regionForm.appendChild(formField("Name", regionName));
  regionForm.appendChild(formField("Description", regionDescription));
  regionForm.appendChild(formField("Sort order", regionSort));
  regionForm.appendChild(formField("Season code", regionSeason, "Optional seasonal label."));
  regionForm.appendChild(formField("Season starts", regionStarts, "Optional."));
  regionForm.appendChild(formField("Season ends", regionEnds, "Optional."));
  regionForm.appendChild(regionSave);
  panel.appendChild(regionForm);

  panel.appendChild(heading("Challenge", 3));
  panel.appendChild(
    paragraph(
      "A challenge is a written task. Members submit evidence, and reviewers score it against the rubric. Save the draft, then publish it when it is ready.",
      "muted small",
    ),
  );
  var challengeForm = document.createElement("form");
  challengeForm.setAttribute("novalidate", "novalidate");
  var challengeCode = inputEl("code", "text");
  var challengeTitle = inputEl("title", "text");
  var challengePrompt = textAreaEl("prompt", 3);
  var challengeKind = selectEl(
    "kind",
    [
      { value: "CODING", label: "Coding" },
      { value: "WRITING", label: "Writing" },
      { value: "RESEARCH", label: "Research" },
      { value: "DESIGN", label: "Design" },
      { value: "OTHER", label: "Other" },
    ],
    false,
  );
  var challengeDifficulty = selectEl(
    "difficulty",
    [
      { value: "INTRO", label: "Intro" },
      { value: "STANDARD", label: "Standard" },
      { value: "ADVANCED", label: "Advanced" },
      { value: "EXPERT", label: "Expert" },
    ],
    false,
  );
  var challengeXp = inputEl("xp_reward", "number", "50");
  var challengeEvidence = inputEl("evidence_required", "text");
  var challengeRubric = textAreaEl("rubric", 5);
  challengeRubric.value = '{"criteria":[{"name":"Evidence","weight":100,"description":"What is checked."}]}';
  var challengeSave = buttonEl("Save challenge draft", "submit", "button-primary");
  challengeForm.appendChild(formField("Challenge code", challengeCode));
  challengeForm.appendChild(formField("Title", challengeTitle));
  challengeForm.appendChild(formField("Prompt", challengePrompt));
  challengeForm.appendChild(formField("Kind", challengeKind));
  challengeForm.appendChild(formField("Difficulty", challengeDifficulty));
  challengeForm.appendChild(formField("XP reward", challengeXp));
  challengeForm.appendChild(formField("Evidence required", challengeEvidence));
  challengeForm.appendChild(
    formField(
      "Rubric JSON",
      challengeRubric,
      "JSON list of criteria and weights. Reviewers see these criteria when marking submissions.",
    ),
  );
  challengeForm.appendChild(challengeSave);
  panel.appendChild(challengeForm);

  panel.appendChild(heading("Chapter", 3));
  panel.appendChild(
    paragraph(
      "A chapter is one step in the campaign. It holds a short reading and can point to a Build Lab scenario, a challenge, and an earlier chapter that must be completed first.",
      "muted small",
    ),
  );
  var chapterForm = document.createElement("form");
  chapterForm.setAttribute("novalidate", "novalidate");
  var chapterCode = inputEl("code", "text");
  var chapterRegion = selectEl("region_code", [], false);
  var chapterTitle = inputEl("title", "text");
  var chapterDescription = textAreaEl("description", 2);
  var chapterKnowledge = textAreaEl("knowledge_entry", 3);
  var chapterSort = inputEl("sort_order", "number", "0");
  var chapterPrerequisite = selectEl("prerequisite_code", [{ value: "", label: "None" }], false);
  var chapterScenario = selectEl("scenario_code", [{ value: "", label: "None" }], false);
  var chapterChallenge = selectEl("challenge_code", [{ value: "", label: "None" }], false);
  var chapterXp = inputEl("xp_reward", "number", "100");
  var chapterSave = buttonEl("Save chapter draft", "submit", "button-primary");
  chapterForm.appendChild(formField("Chapter code", chapterCode));
  chapterForm.appendChild(formField("Region", chapterRegion));
  chapterForm.appendChild(formField("Title", chapterTitle));
  chapterForm.appendChild(formField("Description", chapterDescription));
  chapterForm.appendChild(
    formField(
      "Knowledge entry",
      chapterKnowledge,
      "The reading shown to members once the chapter is unlocked.",
    ),
  );
  chapterForm.appendChild(formField("Sort order", chapterSort));
  chapterForm.appendChild(formField("Prerequisite", chapterPrerequisite));
  chapterForm.appendChild(formField("Scenario", chapterScenario));
  chapterForm.appendChild(formField("Challenge", chapterChallenge));
  chapterForm.appendChild(formField("XP reward", chapterXp));
  chapterForm.appendChild(chapterSave);
  panel.appendChild(chapterForm);

  panel.appendChild(heading("Publish saved content", 3));
  panel.appendChild(
    paragraph(
      "Publishing makes the latest saved version visible to members. Choose what to publish, pick the item, and submit.",
      "muted small",
    ),
  );
  var publishForm = document.createElement("form");
  publishForm.setAttribute("novalidate", "novalidate");
  var publishType = selectEl(
    "type",
    [
      { value: "regions", label: "Region" },
      { value: "challenges", label: "Challenge" },
      { value: "chapters", label: "Chapter" },
    ],
    false,
  );
  var publishCode = selectEl("code", [], false);
  var publishButton = buttonEl("Publish", "submit", "button-primary");
  publishForm.appendChild(formField("Content type", publishType));
  publishForm.appendChild(formField("Code", publishCode));
  publishForm.appendChild(publishButton);
  panel.appendChild(publishForm);

  function optionsFrom(records: unknown[], valueKey: string): Array<{ value: string; label: string }> {
    var options: Array<{ value: string; label: string }> = [];
    var index: number;
    for (index = 0; index < records.length; index += 1) {
      var record = records[index];
      if (!isRecord(record)) {
        continue;
      }
      var value = readString(record, valueKey);
      if (value) {
        options.push({ value: value, label: value + " - " + readString(record, "title") });
      }
    }
    return options;
  }

  function refill(select: HTMLSelectElement, options: Array<{ value: string; label: string }>, blank: boolean): void {
    clearChildren(select);
    if (blank) {
      var empty = document.createElement("option");
      empty.value = "";
      empty.textContent = "None";
      select.appendChild(empty);
    }
    var index: number;
    for (index = 0; index < options.length; index += 1) {
      var option = document.createElement("option");
      var choice = options[index];
      if (!choice) {
        continue;
      }
      option.value = choice.value;
      option.textContent = choice.label;
      select.appendChild(option);
    }
  }

  function refillPublishCodes(): void {
    var source = publishType.value === "regions"
      ? regions
      : publishType.value === "challenges"
        ? challenges
        : chapters;
    refill(publishCode, optionsFrom(source, "code"), false);
  }

  function loadAuthoring(): void {
    showLoading(listBody, "Loading Atlas authoring...");
    get<unknown>("/atlas/admin", function (error, data) {
      if (error) {
        showError(
          listBody,
          "Could not load Atlas authoring. " + error.message,
          loadAuthoring,
          "/guide/atlas.html",
        );
        return;
      }
      if (!isRecord(data)) {
        return;
      }
      regions = Array.isArray(data["regions"]) ? data["regions"] : [];
      chapters = Array.isArray(data["chapters"]) ? data["chapters"] : [];
      challenges = Array.isArray(data["challenges"]) ? data["challenges"] : [];
      refill(chapterRegion, optionsFrom(regions, "code"), false);
      refill(chapterPrerequisite, optionsFrom(chapters, "code"), true);
      refill(chapterChallenge, optionsFrom(challenges, "code"), true);
      refillPublishCodes();
      clearChildren(listBody);
      var rows: string[][] = [];
      var index: number;
      for (index = 0; index < regions.length; index += 1) {
        var region = regions[index];
        if (!isRecord(region)) {
          continue;
        }
        rows.push([
          "Region",
          readString(region, "code"),
          readString(region, "name"),
          region["published"] === true ? "Published" : "Draft",
          String(region["version_count"] || 0),
        ]);
      }
      for (index = 0; index < chapters.length; index += 1) {
        var chapter = chapters[index];
        if (!isRecord(chapter)) {
          continue;
        }
        rows.push([
          "Chapter",
          readString(chapter, "code"),
          readString(chapter, "title"),
          chapter["published"] === true ? "Published" : "Draft",
          String(chapter["version_count"] || 0),
        ]);
      }
      for (index = 0; index < challenges.length; index += 1) {
        var challenge = challenges[index];
        if (!isRecord(challenge)) {
          continue;
        }
        rows.push([
          "Challenge",
          readString(challenge, "code"),
          readString(challenge, "title"),
          challenge["published"] === true ? "Published" : "Draft",
          String(challenge["version_count"] || 0),
        ]);
      }
      listBody.appendChild(
        wrapTable(tableEl(["Type", "Code", "Title", "State", "Versions"], rows)),
      );
      get<unknown>("/build-lab/scenarios", function (scenarioError, scenarioData) {
        if (scenarioError) {
          return;
        }
        scenarios = readItems(scenarioData);
        refill(chapterScenario, optionsFrom(scenarios, "code"), true);
      });
    });
  }

  regionForm.addEventListener("submit", function (event) {
    event.preventDefault();
    setNotice(notice, "", "error");
    var regionStartsResult = parseDateTimeLocal(regionStarts.value, false);
    if (!regionStartsResult.ok) {
      setNotice(notice, regionStartsResult.message, "error");
      regionStarts.focus();
      return;
    }
    var regionEndsResult = parseDateTimeLocal(regionEnds.value, false);
    if (!regionEndsResult.ok) {
      setNotice(notice, regionEndsResult.message, "error");
      regionEnds.focus();
      return;
    }
    regionSave.disabled = true;
    post<unknown>(
      "/atlas/admin/regions",
      {
        code: regionCode.value.trim(),
        name: regionName.value.trim(),
        description: regionDescription.value.trim(),
        sort_order: parseInt(regionSort.value, 10) || 0,
        season_code: regionSeason.value.trim(),
        starts_at: regionStartsResult.value ? regionStartsResult.value : "",
        ends_at: regionEndsResult.value ? regionEndsResult.value : "",
      },
      function (error) {
        regionSave.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Region draft saved.", "success");
        loadAuthoring();
      },
    );
  });

  challengeForm.addEventListener("submit", function (event) {
    event.preventDefault();
    var rubric: unknown;
    try {
      rubric = JSON.parse(challengeRubric.value);
    } catch (error) {
      void error;
      setNotice(notice, "The challenge rubric is not valid JSON.", "error");
      return;
    }
    challengeSave.disabled = true;
    post<unknown>(
      "/atlas/admin/challenges",
      {
        code: challengeCode.value.trim(),
        title: challengeTitle.value.trim(),
        prompt: challengePrompt.value.trim(),
        kind: challengeKind.value,
        difficulty: challengeDifficulty.value,
        xp_reward: parseInt(challengeXp.value, 10) || 0,
        evidence_required: challengeEvidence.value.trim(),
        rubric: rubric,
      },
      function (error) {
        challengeSave.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Challenge draft saved.", "success");
        loadAuthoring();
      },
    );
  });

  chapterForm.addEventListener("submit", function (event) {
    event.preventDefault();
    chapterSave.disabled = true;
    post<unknown>(
      "/atlas/admin/chapters",
      {
        code: chapterCode.value.trim(),
        region_code: chapterRegion.value,
        title: chapterTitle.value.trim(),
        description: chapterDescription.value.trim(),
        knowledge_entry: chapterKnowledge.value.trim(),
        sort_order: parseInt(chapterSort.value, 10) || 0,
        prerequisite_code: chapterPrerequisite.value,
        scenario_code: chapterScenario.value,
        challenge_code: chapterChallenge.value,
        xp_reward: parseInt(chapterXp.value, 10) || 0,
      },
      function (error) {
        chapterSave.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Chapter draft saved.", "success");
        loadAuthoring();
      },
    );
  });

  publishType.addEventListener("change", refillPublishCodes);

  publishForm.addEventListener("submit", function (event) {
    event.preventDefault();
    if (!publishCode.value) {
      setNotice(notice, "Select content to publish.", "error");
      return;
    }
    publishButton.disabled = true;
    post<unknown>(
      "/atlas/admin/" + publishType.value + "/" +
        encodeURIComponent(publishCode.value) + "/publish",
      {},
      function (error) {
        publishButton.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Atlas content published.", "success");
        loadAuthoring();
      },
    );
  });

  loadAuthoring();
}
