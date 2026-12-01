import { get, post, withQuery } from "../core/api-client";
import { hasAnyRole, hasRole } from "../core/application";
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
import { formatUtc } from "../core/format";
import { isRecord, readItems, readString } from "../core/json";
import { readField, parseDateTimeLocal, requireText, selectedValues } from "../core/validation";

var roleOptions = [
  { value: "ADMIN", label: "ADMIN" },
  { value: "DMC_MEMBER", label: "DMC_MEMBER" },
  { value: "EVALUATOR", label: "EVALUATOR" },
  { value: "MARKET_ADMIN", label: "MARKET_ADMIN" },
  { value: "BOUNTY_REVIEWER", label: "BOUNTY_REVIEWER" },
  { value: "AUDITOR", label: "AUDITOR" },
  { value: "MEMBER", label: "MEMBER" },
];

function rolesText(value: unknown): string {
  if (!Array.isArray(value)) {
    return typeof value === "string" && value ? value : "\u2014";
  }
  var parts: string[] = [];
  var index: number;
  for (index = 0; index < value.length; index += 1) {
    var role = value[index];
    if (typeof role === "string") {
      parts.push(role);
    } else if (isRecord(role)) {
      var code = readString(role, "code");
      if (!code) {
        code = readString(role, "name");
      }
      if (code) {
        parts.push(code);
      }
    }
  }
  return parts.length > 0 ? parts.join(", ") : "\u2014";
}

export function renderAdmin(container: HTMLElement): void {
  container.appendChild(heading("Administration", 1));

  var isAdmin = hasRole("ADMIN");
  if (!hasAnyRole(["ADMIN", "EVALUATOR", "AUDITOR"])) {
    container.appendChild(
      paragraph(
        "Administrator, evaluator, or auditor access is required for this section.",
        "muted",
      ),
    );
    return;
  }

  container.appendChild(
    paragraph(
      isAdmin
        ? "Manage members, disclosures, and member complaints."
        : "Review member complaints. Only administrators can resolve them.",
      "muted",
    ),
  );

  var sectionError = alertBox();
  container.appendChild(sectionError);

  var memberPanel = el("div", "panel");
  memberPanel.appendChild(heading("Members", 2));
  var memberFeedback = alertBox();
  var memberBody = el("div");
  memberPanel.appendChild(memberFeedback);
  memberPanel.appendChild(memberBody);
  if (isAdmin) {
    container.appendChild(memberPanel);
  }

  var complaintPanel = el("div", "panel");
  complaintPanel.appendChild(heading("Complaints", 2));
  if (!isAdmin) {
    complaintPanel.appendChild(
      paragraph("Your role has read-only access to complaints.", "muted small"),
    );
  }
  var complaintNotice = alertBox();
  var complaintBody = el("div");
  var complaintDetail = el("div");
  complaintPanel.appendChild(complaintNotice);
  complaintPanel.appendChild(complaintBody);
  complaintPanel.appendChild(complaintDetail);
  container.appendChild(complaintPanel);

  var selectedComplaintId = "";

  function renderMembers(records: unknown[]): void {
    clearChildren(memberBody);
    if (records.length === 0) {
      memberBody.appendChild(paragraph("No members found.", "muted"));
      return;
    }
    var rows: string[][] = [];
    var index: number;
    for (index = 0; index < records.length; index += 1) {
      var record = records[index];
      if (!isRecord(record)) {
        continue;
      }
      rows.push([
        readString(record, "username"),
        readString(record, "display_name"),
        readString(record, "status"),
        rolesText(record["roles"]),
        isRecord(record) && record["mfa_enabled"] === true ? "Enabled" : "Disabled",
      ]);
    }
    memberBody.appendChild(
      wrapTable(tableEl(["Username", "Display name", "Status", "Roles", "MFA"], rows)),
    );
  }

  function loadMembers(): void {
    showLoading(memberBody, "Loading members...");
    get<unknown>("/members", function (error, data) {
      if (error) {
        setNotice(sectionError, error.message, "error");
        showEmpty(memberBody, "Could not load members.");
        return;
      }
      renderMembers(readItems(data));
    });
  }

  function buildMemberForm(): HTMLElement {
    var wrapper = el("div");
    wrapper.appendChild(heading("Add a member", 3));
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var username = inputEl("username", "text");
    username.setAttribute("autocomplete", "off");
    var displayName = inputEl("display_name", "text");
    var password = inputEl("password", "password");
    password.setAttribute("autocomplete", "new-password");
    var roles = selectEl("roles", roleOptions, true);
    var submit = buttonEl("Create member", "submit", "button-primary");

    form.appendChild(formField("Username", username));
    form.appendChild(formField("Display name", displayName));
    form.appendChild(formField("Temporary password", password));
    form.appendChild(formField("Roles", roles, "Select one or more roles."));
    form.appendChild(submit);
    wrapper.appendChild(feedback);
    wrapper.appendChild(form);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var usernameText = readField(form, "username").trim();
      var usernameError = requireText(usernameText, "a username", 100);
      if (usernameError) {
        setNotice(feedback, usernameError, "error");
        username.focus();
        return;
      }
      var displayText = readField(form, "display_name").trim();
      var displayError = requireText(displayText, "a display name", 200);
      if (displayError) {
        setNotice(feedback, displayError, "error");
        displayName.focus();
        return;
      }
      var passwordText = readField(form, "password");
      if (!passwordText) {
        setNotice(feedback, "Enter a temporary password.", "error");
        password.focus();
        return;
      }
      if (passwordText.length < 12) {
        setNotice(feedback, "The password must be at least 12 characters.", "error");
        password.focus();
        return;
      }
      var selected = selectedValues(roles);
      if (selected.length === 0) {
        setNotice(feedback, "Select at least one role.", "error");
        roles.focus();
        return;
      }

      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Creating...";
      post<unknown>(
        "/members",
        {
          username: usernameText,
          display_name: displayText,
          password: passwordText,
          roles: selected,
        },
        function (error) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(feedback, "Member created.", "success");
          form.reset();
          loadMembers();
        },
      );
    });

    return wrapper;
  }

  function buildDisclosureForm(): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Publish a disclosure", 2));
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var title = inputEl("title", "text");
    var body = textAreaEl("body", 6);
    var effective = inputEl("effective_at", "datetime-local");
    var submit = buttonEl("Publish disclosure", "submit", "button-primary");

    form.appendChild(formField("Title", title));
    form.appendChild(formField("Body", body));
    form.appendChild(
      formField(
        "Effective at",
        effective,
        "Optional local date and time. Defaults to now when omitted.",
      ),
    );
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
      var bodyText = readField(form, "body");
      var bodyError = requireText(bodyText, "body text", 20000);
      if (bodyError) {
        setNotice(feedback, bodyError, "error");
        body.focus();
        return;
      }
      var effectiveResult = parseDateTimeLocal(readField(form, "effective_at"), false);
      if (!effectiveResult.ok) {
        setNotice(feedback, effectiveResult.message, "error");
        effective.focus();
        return;
      }

      var payload: { [key: string]: unknown } = { title: titleText, body: bodyText };
      if (effectiveResult.value) {
        payload["effective_at"] = effectiveResult.value;
      }

      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Publishing...";
      post<{ version?: number }>("/disclosures", payload, function (error, data) {
        submit.disabled = false;
        submit.textContent = originalLabel;
        if (error) {
          setNotice(feedback, error.message, "error");
          return;
        }
        var message = "Disclosure published.";
        if (data && typeof data.version !== "undefined") {
          message += " Version " + String(data.version) + ".";
        }
        setNotice(feedback, message, "success");
        form.reset();
      });
    });

    return panel;
  }

  function renderComplaintDetail(record: unknown): void {
    clearChildren(complaintDetail);
    var id = readString(record, "id");
    var subject = readString(record, "subject");
    var status = readString(record, "status");
    complaintDetail.appendChild(heading(subject ? subject : "Complaint", 3));
    var meta: string[] = [];
    meta.push("Status: " + status);
    meta.push("Created: " + formatUtc(readString(record, "created_at")));
    if (readString(record, "resolved_at")) {
      meta.push("Resolved: " + formatUtc(readString(record, "resolved_at")));
    }
    complaintDetail.appendChild(paragraph(meta.join(" | "), "muted"));
    complaintDetail.appendChild(
      paragraph(readString(record, "body") ? readString(record, "body") : "\u2014", "pre-wrap"),
    );
    if (readString(record, "resolution")) {
      complaintDetail.appendChild(heading("Resolution", 4));
      complaintDetail.appendChild(paragraph(readString(record, "resolution"), "pre-wrap"));
    }

    if (!isAdmin && status === "OPEN") {
      complaintDetail.appendChild(
        paragraph("An administrator must resolve this complaint.", "muted small"),
      );
    }

    if (status === "OPEN" && isAdmin && id) {
      var feedback = alertBox();
      var form = document.createElement("form");
      form.setAttribute("novalidate", "novalidate");
      var resolution = textAreaEl("resolution", 4);
      var submit = buttonEl("Resolve complaint", "submit", "button-primary");
      form.appendChild(formField("Resolution", resolution));
      form.appendChild(submit);
      complaintDetail.appendChild(feedback);
      complaintDetail.appendChild(form);

      form.addEventListener("submit", function (event) {
        event.preventDefault();
        setNotice(feedback, "", "error");
        var resolutionText = readField(form, "resolution");
        var resolutionError = requireText(resolutionText, "a resolution", 5000);
        if (resolutionError) {
          setNotice(feedback, resolutionError, "error");
          resolution.focus();
          return;
        }
        submit.disabled = true;
        post<unknown>(
          "/complaints/" + encodeURIComponent(id) + "/resolve",
          { resolution: resolutionText },
          function (error) {
            submit.disabled = false;
            if (error) {
              setNotice(feedback, error.message, "error");
              return;
            }
            setNotice(complaintNotice, "Complaint resolved.", "success");
            loadComplaints();
          },
        );
      });
    }
  }

  function renderComplaints(records: unknown[]): void {
    clearChildren(complaintBody);
    if (records.length === 0) {
      complaintBody.appendChild(paragraph("No complaints found.", "muted"));
      clearChildren(complaintDetail);
      return;
    }
    var rows: Array<Array<string | HTMLElement>> = [];
    var index: number;
    for (index = 0; index < records.length; index += 1) {
      var record = records[index];
      var id = readString(record, "id");
      if (!id) {
        continue;
      }
      var select = buttonEl("Select", "button");
      select.setAttribute("data-complaint-id", id);
      select.setAttribute("aria-label", "Select complaint " + readString(record, "subject"));
      select.addEventListener("click", function (event) {
        var target = event.currentTarget as HTMLButtonElement;
        var complaintId = target.getAttribute("data-complaint-id");
        if (!complaintId) {
          return;
        }
        selectedComplaintId = complaintId;
        setNotice(complaintNotice, "", "error");
        var recordsIndex: number;
        for (recordsIndex = 0; recordsIndex < records.length; recordsIndex += 1) {
          var candidate = records[recordsIndex];
          if (readString(candidate, "id") === complaintId) {
            renderComplaintDetail(candidate);
            return;
          }
        }
      });
      rows.push([
        readString(record, "subject"),
        readString(record, "member_username"),
        readString(record, "status"),
        formatUtc(readString(record, "created_at")),
        formatUtc(readString(record, "resolved_at")),
        select,
      ]);
    }
    complaintBody.appendChild(
      wrapTable(tableEl(["Subject", "Member", "Status", "Created", "Resolved", "Action"], rows)),
    );
  }

  function loadComplaints(): void {
    showLoading(complaintBody, "Loading complaints...");
    get<unknown>(withQuery("/complaints", [["limit", 100]]), function (error, data) {
      if (error) {
        setNotice(sectionError, error.message, "error");
        showEmpty(complaintBody, "Could not load complaints.");
        return;
      }
      var records = readItems(data);
      renderComplaints(records);
      if (records.length === 0) {
        selectedComplaintId = "";
        return;
      }
      var stillSelected = false;
      var index: number;
      for (index = 0; index < records.length; index += 1) {
        if (readString(records[index], "id") === selectedComplaintId && selectedComplaintId) {
          stillSelected = true;
          renderComplaintDetail(records[index]);
          break;
        }
      }
      if (!stillSelected) {
        var first = records[0];
        var firstId = readString(first, "id");
        if (firstId) {
          selectedComplaintId = firstId;
          renderComplaintDetail(first);
        } else {
          selectedComplaintId = "";
          clearChildren(complaintDetail);
        }
      }
    });
  }

  if (isAdmin) {
    memberPanel.appendChild(buildMemberForm());
    container.appendChild(buildDisclosureForm());
    loadMembers();
  }
  loadComplaints();
}
