import { get, post } from "../core/api-client";
import {
  alertBox,
  buttonEl,
  clearChildren,
  el,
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
import { formatUtc, humanize } from "../core/format";
import { isRecord, readItems, readString } from "../core/json";
import { requireText } from "../core/validation";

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
      "Campaign chapters connect Build Lab scenarios, reviewed challenges, and short readings. Each first completion pays its XP once.",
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

  var challengeCache: unknown[] = [];

  function loadOverview(): void {
    showLoading(regionBody, "Loading campaign...");
    get<unknown>("/atlas", function (error, data) {
      if (error) {
        setNotice(sectionError, error.message, "error");
        showEmpty(regionBody, "Could not load the Atlas.");
        return;
      }
      setNotice(sectionError, "", "error");
      var parsed = readChapters(data);
      summary.textContent =
        "Campaign progress: " + parsed.completed + " of " + parsed.total + " chapters completed.";
      clearChildren(regionBody);

      var regionIndex: number;
      for (regionIndex = 0; regionIndex < parsed.regions.length; regionIndex += 1) {
        var region = parsed.regions[regionIndex];
        if (!isRecord(region)) {
          continue;
        }
        var panel = el("div", "panel");
        panel.appendChild(heading(readString(region, "name"), 2));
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
        setNotice(challengeNotice, error.message, "error");
        showEmpty(challengeBody, "Could not load challenges.");
        return;
      }
      var records = readItems(data);
      challengeCache = records;
      clearChildren(challengeBody);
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
          form.appendChild(evidence);
          form.appendChild(submit);
          panel.appendChild(form);
          var code = readString(challenge, "code");
          form.addEventListener("submit", function (event) {
            event.preventDefault();
            var area = form.querySelector("textarea") as HTMLTextAreaElement | null;
            var button = form.querySelector("button") as HTMLButtonElement | null;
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
            submitChallenge(code, content, button);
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
      form.appendChild(submissionSelect);
      form.appendChild(decisionSelect);
      form.appendChild(score);
      form.appendChild(feedback);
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
}
