import { get, post, putBinary } from "../core/api-client";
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
import { formatUtc, humanize } from "../core/format";
import { isRecord, readItems, readString } from "../core/json";

var categoryOptions = [
  { value: "DOCUMENT", label: "Document" },
  { value: "SOURCE_CODE", label: "Source code" },
  { value: "REPOSITORY", label: "Repository evidence" },
  { value: "EXECUTABLE", label: "Executable or build" },
  { value: "IMAGE", label: "Image" },
  { value: "VIDEO", label: "Video" },
  { value: "AUDIO", label: "Audio" },
  { value: "DATA", label: "Structured data" },
  { value: "TESTING", label: "Test report or benchmark" },
  { value: "AI_EVIDENCE", label: "AI usage evidence" },
  { value: "CREATIVE", label: "Creative work" },
  { value: "EXTERNAL", label: "External work" },
  { value: "OTHER", label: "Other" },
];

var associationOptions = [
  { value: "GENERAL", label: "General" },
  { value: "SUBMISSION", label: "Bounty submission" },
  { value: "AI_CLAIM", label: "AI subsidy claim" },
  { value: "COMPLAINT", label: "Complaint" },
  { value: "ASSET_VALUATION", label: "Asset valuation" },
  { value: "ATLAS_SUBMISSION", label: "Atlas challenge submission" },
];

function contentTypeFor(file: File): string {
  if (file.type) {
    return file.type;
  }
  var name = file.name.toLowerCase();
  var dot = name.lastIndexOf(".");
  var extension = dot >= 0 ? name.slice(dot) : "";
  var types: { [key: string]: string } = {
    ".txt": "text/plain",
    ".md": "text/markdown",
    ".csv": "text/csv",
    ".json": "application/json",
    ".pdf": "application/pdf",
    ".zip": "application/zip",
    ".png": "image/png",
    ".jpg": "image/jpeg",
    ".jpeg": "image/jpeg",
    ".gif": "image/gif",
    ".webp": "image/webp",
    ".mp4": "video/mp4",
    ".webm": "video/webm",
    ".mp3": "audio/mpeg",
    ".ogg": "audio/ogg",
    ".wav": "audio/wav",
  };
  var mapped = types[extension];
  return typeof mapped === "string" ? mapped : "application/octet-stream";
}

function sizeText(bytes: number): string {
  if (bytes >= 1024 * 1024) {
    return (bytes / (1024 * 1024)).toFixed(1) + " MB";
  }
  if (bytes >= 1024) {
    return Math.ceil(bytes / 1024) + " KB";
  }
  return bytes + " bytes";
}

export function renderEvidence(container: HTMLElement): void {
  container.appendChild(heading("Evidence", 1));
  container.appendChild(
    paragraph(
      "Upload proof for submissions, claims, complaints, or valuations in chunks. New files are quarantined (held for review) and cannot be used until an administrator or auditor reviews them.",
      "muted",
    ),
  );

  var sectionError = alertBox();
  var uploadNotice = alertBox();
  var listNotice = alertBox();
  var listBody = el("div");
  var reviewNotice = alertBox();
  var reviewBody = el("div");
  container.appendChild(sectionError);

  var uploadPanel = el("div", "panel");
  uploadPanel.appendChild(heading("Upload evidence", 2));
  uploadPanel.appendChild(
    paragraph(
      "The limit is 20 MB per file. The file uploads in chunks, so keep this page open until it finishes. After upload, the file appears under Evidence records as Quarantined (held for review) until an administrator or auditor reviews it.",
      "muted small",
    ),
  );
  var uploadForm = document.createElement("form");
  uploadForm.setAttribute("novalidate", "novalidate");
  var fileInput = inputEl("file", "file");
  var association = selectEl("association_type", associationOptions, false);
  var associationId = inputEl("association_id", "text");
  associationId.setAttribute("autocomplete", "off");
  var category = selectEl("category", categoryOptions, false);
  var visibility = selectEl(
    "visibility",
    [
      { value: "PRIVATE", label: "Private" },
      { value: "REVIEWERS", label: "Reviewers" },
      { value: "ORGANIZATION", label: "Organization" },
    ],
    false,
  );
  var progress = document.createElement("progress");
  progress.max = 100;
  progress.value = 0;
  progress.setAttribute("aria-label", "Upload progress");
  var submit = buttonEl("Upload file", "submit", "button-primary");
  uploadForm.appendChild(formField("File", fileInput, "Choose a file of up to 20 MB."));
  uploadForm.appendChild(
    formField(
      "Association",
      association,
      "What this evidence supports. Choose General if it is not tied to one record.",
    ),
  );
  uploadForm.appendChild(
    formField(
      "Associated record id",
      associationId,
      "ID of the submission, claim, complaint, or valuation this evidence supports. Required unless Association is General.",
    ),
  );
  uploadForm.appendChild(
    formField("Category", category, "The kind of file you are uploading."),
  );
  uploadForm.appendChild(
    formField(
      "Visibility",
      visibility,
      "Private: only you and administrators or auditors. Reviewers: reviewers can view it once verified. Organization: all members can view it once verified.",
    ),
  );
  var progressRow = el("div", "form-row");
  var progressLabel = document.createElement("label");
  progressLabel.textContent = "Upload progress";
  progressRow.appendChild(progressLabel);
  progressRow.appendChild(progress);
  uploadForm.appendChild(progressRow);
  uploadForm.appendChild(submit);
  uploadPanel.appendChild(uploadNotice);
  uploadPanel.appendChild(uploadForm);

  association.addEventListener("change", function () {
    associationId.disabled = association.value === "GENERAL";
    if (associationId.disabled) {
      associationId.value = "";
    }
  });
  associationId.disabled = true;

  var listPanel = el("div", "panel");
  listPanel.appendChild(heading("Evidence records", 2));
  listPanel.appendChild(
    paragraph(
      "Quarantined means the file is held for review. Scan shows the safety check result. You can download your own files; other members can download verified files according to visibility.",
      "muted small",
    ),
  );
  listPanel.appendChild(listNotice);
  listPanel.appendChild(listBody);

  var reviewPanel = el("div", "panel");
  reviewPanel.appendChild(heading("Evidence review", 2));
  reviewPanel.appendChild(
    paragraph(
      "Review files that are quarantined (held for review). Verified makes the file usable under its visibility; any other decision keeps it out of use and needs a reason. The uploader is notified of the decision and reason.",
      "muted small",
    ),
  );
  reviewPanel.appendChild(reviewNotice);
  reviewPanel.appendChild(reviewBody);

  container.appendChild(uploadPanel);
  container.appendChild(listPanel);
  if (hasAnyRole(["ADMIN", "AUDITOR"])) {
    container.appendChild(reviewPanel);
  } else {
    reviewPanel.hidden = true;
  }

  function loadEvidence(): void {
    showLoading(listBody, "Loading evidence...");
    get<unknown>("/evidence?limit=100", function (error, data) {
      if (error) {
        setNotice(listNotice, error.message, "error");
        showError(listBody, "Could not load evidence.", loadEvidence, "/guide/evidence.html");
        return;
      }
      setNotice(listNotice, "", "error");
      var records = readItems(data);
      clearChildren(listBody);
      if (records.length === 0) {
        listBody.appendChild(paragraph("No evidence has been uploaded yet.", "muted"));
        loadReviewQueue(records);
        return;
      }
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < records.length; index += 1) {
        var item = records[index];
        if (!isRecord(item)) {
          continue;
        }
        var link = document.createElement("a");
        link.href = readString(item, "download_url");
        link.textContent = "Download";
        link.setAttribute("download", readString(item, "filename"));
        rows.push([
          readString(item, "filename"),
          humanize(readString(item, "category")),
          sizeText(Number(item["size_bytes"] || 0)),
          humanize(readString(item, "status")),
          humanize(readString(item, "scan_status")),
          readString(item, "uploader_username"),
          formatUtc(readString(item, "created_at")),
          link,
        ]);
      }
      listBody.appendChild(
        wrapTable(
          tableEl(
            ["File", "Category", "Size", "Status", "Scan", "Uploader", "Uploaded", ""],
            rows,
          ),
        ),
      );
      loadReviewQueue(records);
    });
  }

  function loadReviewQueue(records: unknown[]): void {
    if (!hasAnyRole(["ADMIN", "AUDITOR"])) {
      return;
    }
    clearChildren(reviewBody);
    var pending: unknown[] = [];
    var index: number;
    for (index = 0; index < records.length; index += 1) {
      var record = records[index];
      if (isRecord(record) && readString(record, "status") === "QUARANTINED") {
        pending.push(record);
      }
    }
    if (pending.length === 0) {
      reviewBody.appendChild(paragraph("No evidence is waiting for review.", "muted"));
      return;
    }
    var options: Array<{ value: string; label: string }> = [];
    for (index = 0; index < pending.length; index += 1) {
      var pendingRecord = pending[index];
      if (!isRecord(pendingRecord)) {
        continue;
      }
      options.push({
        value: readString(pendingRecord, "id"),
        label:
          readString(pendingRecord, "filename") +
          " from " +
          readString(pendingRecord, "uploader_username"),
      });
    }
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var evidence = selectEl("evidence_id", options, false);
    var status = selectEl(
      "status",
      [
        { value: "VERIFIED", label: "Verified" },
        { value: "INSUFFICIENT", label: "Insufficient" },
        { value: "IRRELEVANT", label: "Irrelevant" },
        { value: "DISPUTED", label: "Disputed" },
        { value: "REJECTED", label: "Rejected" },
        { value: "CLARIFICATION_REQUIRED", label: "Clarification required" },
      ],
      false,
    );
    var reason = textAreaEl("reason", 3);
    var reviewButton = buttonEl("Record review", "submit", "button-primary");
    form.appendChild(
      formField("Evidence", evidence, "Quarantined files waiting for review."),
    );
    form.appendChild(
      formField(
        "Decision",
        status,
        "Verified makes the file usable. Other decisions explain why it is not accepted as-is.",
      ),
    );
    form.appendChild(
      formField(
        "Reason",
        reason,
        "Required unless the decision is Verified. Explain the decision for the uploader.",
      ),
    );
    form.appendChild(reviewButton);
    reviewBody.appendChild(form);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      var evidenceId = evidence.value;
      if (!evidenceId) {
        setNotice(reviewNotice, "Select an evidence record.", "error");
        return;
      }
      var reasonText = reason.value.trim();
      if (status.value !== "VERIFIED" && reasonText.length < 3) {
        setNotice(reviewNotice, "Enter a reason for this decision.", "error");
        reason.focus();
        return;
      }
      reviewButton.disabled = true;
      post<unknown>(
        "/evidence/" + encodeURIComponent(evidenceId) + "/review",
        { status: status.value, reason: reasonText },
        function (error) {
          reviewButton.disabled = false;
          if (error) {
            setNotice(reviewNotice, error.message, "error");
            return;
          }
          setNotice(reviewNotice, "Evidence review recorded.", "success");
          form.reset();
          loadEvidence();
        },
      );
    });
  }

  uploadForm.addEventListener("submit", function (event) {
    event.preventDefault();
    setNotice(uploadNotice, "", "error");
    var file = fileInput.files && fileInput.files[0];
    if (!file) {
      setNotice(uploadNotice, "Choose a file.", "error");
      fileInput.focus();
      return;
    }
    var chosenFile: File = file;
    if (chosenFile.size <= 0) {
      setNotice(uploadNotice, "The file is empty.", "error");
      return;
    }
    if (chosenFile.size > 20 * 1024 * 1024) {
      setNotice(uploadNotice, "The file exceeds the 20 MB limit.", "error");
      return;
    }
    if (association.value !== "GENERAL" && !associationId.value.trim()) {
      setNotice(uploadNotice, "Enter the associated record id.", "error");
      associationId.focus();
      return;
    }
    var content = contentTypeFor(file);
    var metadata: { [key: string]: unknown } = {
      filename: chosenFile.name,
      content_type: content,
      category: category.value,
      visibility: visibility.value,
      association_type: association.value,
      expected_size: chosenFile.size,
      chunk_size: 524288,
    };
    if (association.value !== "GENERAL") {
      metadata["association_id"] = associationId.value.trim();
    }

    submit.disabled = true;
    progress.value = 0;
    post<unknown>("/evidence/uploads", metadata, function (createError, created) {
      if (createError || !isRecord(created)) {
        submit.disabled = false;
        setNotice(uploadNotice, createError ? createError.message : "Upload failed.", "error");
        return;
      }
      var uploadId = readString(created, "upload_id");
      var chunkSize = Number(created["chunk_size"] || 524288);
      var total = Number(created["total_chunks"] || 0);
      var index = 0;

      function nextChunk(): void {
        if (index >= total) {
          post<unknown>(
            "/evidence/uploads/" + encodeURIComponent(uploadId) + "/complete",
            {},
            function (completeError) {
              submit.disabled = false;
              if (completeError) {
                setNotice(uploadNotice, completeError.message, "error");
                return;
              }
              progress.value = 100;
              setNotice(
                uploadNotice,
                "Upload complete. The evidence is quarantined (held for review) until an administrator or auditor reviews it.",
                "success",
              );
              uploadForm.reset();
              associationId.disabled = true;
              loadEvidence();
            },
          );
          return;
        }
        var offset = index * chunkSize;
        var chunk = chosenFile.slice(offset, Math.min(chosenFile.size, offset + chunkSize));
        putBinary<unknown>(
          "/evidence/uploads/" + encodeURIComponent(uploadId) + "/chunks",
          chunk,
          "application/octet-stream",
          function (chunkError) {
            if (chunkError) {
              submit.disabled = false;
              setNotice(uploadNotice, chunkError.message, "error");
              return;
            }
            index += 1;
            progress.value = Math.round((index / total) * 100);
            nextChunk();
          },
          String(index),
        );
      }

      nextChunk();
    });
  });

  loadEvidence();
}
