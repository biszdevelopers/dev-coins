import { get, post, withQuery } from "../core/api-client";
import { featureEnabled, hasAnyRole, hasRole } from "../core/application";
import { promptForText } from "../core/dialogs";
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
import { readField, parseDateTimeLocal, requireText, selectedValues } from "../core/validation";

var roleOptions = [
  { value: "MARKET_ADMIN", label: "MARKET_ADMIN" },
  { value: "BOUNTY_REVIEWER", label: "BOUNTY_REVIEWER" },
  { value: "AUDITOR", label: "AUDITOR" },
  { value: "MEMBER", label: "MEMBER" },
];

function rolesText(value: unknown): string {
  if (!Array.isArray(value)) {
    return typeof value === "string" && value ? humanize(value) : "\u2014";
  }
  var parts: string[] = [];
  var index: number;
  for (index = 0; index < value.length; index += 1) {
    var role = value[index];
    if (typeof role === "string") {
      parts.push(humanize(role));
    } else if (isRecord(role)) {
      var code = readString(role, "code");
      if (!code) {
        code = readString(role, "name");
      }
      if (code) {
        parts.push(humanize(code));
      }
    }
  }
  return parts.length > 0 ? parts.join(", ") : "\u2014";
}

export function renderAdminOperations(container: HTMLElement): void {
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
        ? "Operations holds the account and oversight tools: the member directory, invitations, recovery codes, sanctions, disclosures, complaints, and automated abuse review. Some actions need a verified second factor."
        : "Review member complaints and automated abuse flags. Only administrators can resolve complaints.",
      "muted",
    ),
  );

  var sectionError = alertBox();
  container.appendChild(sectionError);

  var memberPanel = el("div", "panel");
  memberPanel.appendChild(heading("Members", 2));
  memberPanel.appendChild(
    paragraph(
      "Directory of member accounts with status, roles, and MFA. Administrators can add a member below.",
      "muted small",
    ),
  );
  var memberFeedback = alertBox();
  var memberBody = el("div");
  memberPanel.appendChild(memberFeedback);
  memberPanel.appendChild(memberBody);
  if (isAdmin) {
    container.appendChild(memberPanel);
  }

  var complaintPanel = el("div", "panel");
  complaintPanel.appendChild(heading("Complaints", 2));
  complaintPanel.appendChild(
    paragraph(
      "Complaints are issues raised by members about trades, conduct, or disclosures. Select a complaint to read it; administrators can record a resolution.",
      "muted small",
    ),
  );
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

  var memberCache: unknown[] = [];

  function renderMembers(records: unknown[]): void {
    memberCache = records;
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
        humanize(readString(record, "status")),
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
        showError(memberBody, "Could not load members.", loadMembers);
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

  function buildInvitationPanel(): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Member invitations", 2));
    panel.appendChild(
      paragraph(
        "Invitation codes let a verified person create their own account. Each code works once and grants the opening allocation.",
        "muted small",
      ),
    );
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var roles = selectEl("roles", roleOptions, true);
    var hours = inputEl("expires_in_hours", "number", "168");
    hours.setAttribute("min", "1");
    hours.setAttribute("max", "720");
    var submit = buttonEl("Create invitation", "submit", "button-primary");

    form.appendChild(formField("Roles", roles, "Defaults to MEMBER when none is selected."));
    form.appendChild(formField("Valid for hours", hours, "Between 1 and 720 hours."));
    form.appendChild(submit);

    var issued = el("div", "notice notice-success");
    issued.hidden = true;
    var issuedLabel = paragraph("Give this code to the new member. It is shown once.", "small");
    var issuedCode = inputEl("invitation_token", "text");
    issuedCode.readOnly = true;
    issued.appendChild(issuedLabel);
    issued.appendChild(issuedCode);
    issuedCode.addEventListener("click", function () {
      issuedCode.select();
    });

    var listNotice = alertBox();
    var listBody = el("div");
    panel.appendChild(feedback);
    panel.appendChild(form);
    panel.appendChild(issued);
    panel.appendChild(listNotice);
    panel.appendChild(listBody);

    function loadInvitations(): void {
      showLoading(listBody, "Loading invitations...");
      get<unknown>("/members/invitations", function (error, data) {
        if (error) {
          setNotice(listNotice, error.message, "error");
          showError(listBody, "Could not load invitations.", loadInvitations);
          return;
        }
        var records = readItems(data);
        clearChildren(listBody);
        var rows: Array<Array<string | HTMLElement>> = [];
        var index: number;
        for (index = 0; index < records.length; index += 1) {
          var record = records[index];
          var id = readString(record, "id");
          var action: string | HTMLElement = "\u2014";
          if (id && readString(record, "status") === "ACTIVE") {
            var revoke = buttonEl("Revoke", "button");
            revoke.setAttribute("data-invitation-id", id);
            revoke.addEventListener("click", function (event) {
              var target = event.currentTarget as HTMLButtonElement;
              var invitationId = target.getAttribute("data-invitation-id");
              if (!invitationId) {
                return;
              }
              target.disabled = true;
              post<unknown>(
                "/members/invitations/" + encodeURIComponent(invitationId) + "/revoke",
                {},
                function (revokeError) {
                  target.disabled = false;
                  if (revokeError) {
                    setNotice(listNotice, revokeError.message, "error");
                    return;
                  }
                  setNotice(listNotice, "Invitation revoked.", "success");
                  loadInvitations();
                },
              );
            });
            action = revoke;
          }
          rows.push([
            id,
            rolesText(isRecord(record) ? record["roles"] : null),
            humanize(readString(record, "status")),
            formatUtc(readString(record, "created_at")),
            formatUtc(readString(record, "expires_at")),
            action,
          ]);
        }
        listBody.appendChild(
          wrapTable(
            tableEl(
              ["Code ID", "Roles", "Status", "Created", "Expires", "Action"],
              rows,
            ),
          ),
        );
      });
    }

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var selected = selectedValues(roles);
      if (selected.length === 0) {
        selected = ["MEMBER"];
      }
      var hoursText = readField(form, "expires_in_hours").trim();
      var hoursValue = parseInt(hoursText, 10);
      if (!hoursValue || hoursValue < 1 || hoursValue > 720) {
        setNotice(feedback, "Enter a duration between 1 and 720 hours.", "error");
        hours.focus();
        return;
      }

      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Creating...";
      post<unknown>(
        "/members/invitations",
        { roles: selected, expires_in_hours: hoursValue },
        function (error, data) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          var token = isRecord(data) ? readString(data, "token") : "";
          if (token) {
            issuedCode.value = token;
            issued.hidden = false;
            issuedCode.focus();
          }
          setNotice(feedback, "Invitation created.", "success");
          form.reset();
          hours.value = "168";
          loadInvitations();
        },
      );
    });

    loadInvitations();
    return panel;
  }

  function buildRecoveryForm(): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Issue a recovery code", 2));
    panel.appendChild(
      paragraph(
        "A recovery code is for a member who cannot sign in: it lets them choose their own new password, ends existing sessions, and (when Clear MFA is ticked) removes the old authenticator. This is different from Reset password on the Members tab, which immediately sets a temporary password the member must change at next sign-in. Confirm the member's identity before issuing one.",
        "muted small",
      ),
    );
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var username = inputEl("username", "text");
    username.setAttribute("autocomplete", "off");
    var minutes = inputEl("expires_in_minutes", "number", "60");
    minutes.setAttribute("min", "5");
    minutes.setAttribute("max", "1440");
    var resetMfa = inputEl("reset_mfa", "checkbox", "true");
    resetMfa.checked = true;
    var submit = buttonEl("Issue recovery code", "submit", "button-primary");

    form.appendChild(formField("Username", username));
    form.appendChild(formField("Valid for minutes", minutes, "Between 5 and 1440 minutes."));
    form.appendChild(formField("Clear MFA", resetMfa, "Use when the member lost the authenticator."));
    form.appendChild(submit);

    var issued = el("div", "notice notice-success");
    issued.hidden = true;
    issued.appendChild(paragraph("Give this code to the member. It is shown once.", "small"));
    var issuedCode = inputEl("recovery_token", "text");
    issuedCode.readOnly = true;
    issued.appendChild(issuedCode);
    issuedCode.addEventListener("click", function () {
      issuedCode.select();
    });

    panel.appendChild(feedback);
    panel.appendChild(form);
    panel.appendChild(issued);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(feedback, "", "error");
      var usernameText = readField(form, "username").trim().toLowerCase();
      var usernameError = requireText(usernameText, "a username", 40);
      if (usernameError) {
        setNotice(feedback, usernameError, "error");
        username.focus();
        return;
      }
      var minutesValue = parseInt(readField(form, "expires_in_minutes").trim(), 10);
      if (!minutesValue || minutesValue < 5 || minutesValue > 1440) {
        setNotice(feedback, "Enter a duration between 5 and 1440 minutes.", "error");
        minutes.focus();
        return;
      }
      var memberId = "";
      var index: number;
      for (index = 0; index < memberCache.length; index += 1) {
        var record = memberCache[index];
        if (readString(record, "username").toLowerCase() === usernameText) {
          memberId = readString(record, "id");
          break;
        }
      }
      if (!memberId) {
        setNotice(feedback, "No member with that username was found.", "error");
        username.focus();
        return;
      }

      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Issuing...";
      post<unknown>(
        "/members/" + encodeURIComponent(memberId) + "/recovery",
        { expires_in_minutes: minutesValue, reset_mfa: resetMfa.checked },
        function (error, data) {
          submit.disabled = false;
          submit.textContent = originalLabel;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          var token = isRecord(data) ? readString(data, "token") : "";
          if (token) {
            issuedCode.value = token;
            issued.hidden = false;
            issuedCode.focus();
          }
          setNotice(feedback, "Recovery code issued.", "success");
          form.reset();
          minutes.value = "60";
          resetMfa.checked = true;
          username.value = "";
        },
      );
    });

    return panel;
  }

  function buildDisclosureForm(): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Publish a disclosure", 2));
    panel.appendChild(
      paragraph(
        "Disclosures are official notices shown to members, such as club rules, risk warnings, or changes to how the economy operates. Publishing creates a new version that takes effect at the chosen time.",
        "muted small",
      ),
    );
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
    meta.push("Status: " + humanize(status));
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
        humanize(readString(record, "status")),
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
        showError(complaintBody, "Could not load complaints.", loadComplaints);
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

  function buildSanctionPanel(): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Sanctions", 2));
    panel.appendChild(
      paragraph(
        "Propose a warning, restriction, or suspension with evidence. An administrator with MFA approves it; the subject may appeal within seven days.",
        "muted small",
      ),
    );
    var feedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var username = inputEl("username", "text");
    username.setAttribute("autocomplete", "off");
    var kind = selectEl(
      "kind",
      [
        { value: "WARNING", label: "Warning" },
        { value: "RESTRICTION", label: "Restriction" },
        { value: "SUSPENSION", label: "Suspension" },
      ],
      false,
    );
    var reason = textAreaEl("reason", 3);
    var evidence = textAreaEl("evidence", 2);
    var minutes = inputEl("duration_minutes", "number", "10080");
    var submit = buttonEl("Propose sanction", "submit", "button-primary");
    form.appendChild(formField("Username", username));
    form.appendChild(formField("Kind", kind));
    form.appendChild(formField("Reason", reason, "At least 20 characters."));
    form.appendChild(formField("Evidence", evidence));
    form.appendChild(formField("Duration in minutes", minutes));
    form.appendChild(submit);
    var list = el("div");
    panel.appendChild(feedback);
    panel.appendChild(form);
    panel.appendChild(list);

    function loadSanctions(): void {
      showLoading(list, "Loading sanctions...");
      get<unknown>("/sanctions", function (error, data) {
        if (error) {
          showError(list, "Could not load sanctions.", loadSanctions);
          setNotice(feedback, error.message, "error");
          return;
        }
        var records = readItems(data);
        clearChildren(list);
        var rows: Array<Array<string | HTMLElement>> = [];
        var index: number;
        for (index = 0; index < records.length; index += 1) {
          var record = records[index];
          if (!isRecord(record)) {
            continue;
          }
          var actions = el("div", "table-actions");
          var id = readString(record, "id");
          var status = readString(record, "status");
          if (status === "PROPOSED") {
            var approve = buttonEl("Approve", "button");
            approve.setAttribute("data-sanction-id", id);
            approve.addEventListener("click", function (event) {
              var button = event.currentTarget as HTMLButtonElement;
              var sanctionId = button.getAttribute("data-sanction-id");
              if (!sanctionId) {
                return;
              }
              button.disabled = true;
              post<unknown>(
                "/sanctions/" + encodeURIComponent(sanctionId) + "/approve",
                { note: "Approved after reviewing the evidence." },
                function (error) {
                  button.disabled = false;
                  if (error) {
                    setNotice(feedback, error.message, "error");
                    return;
                  }
                  setNotice(feedback, "Sanction activated.", "success");
                  loadSanctions();
                },
              );
            });
            actions.appendChild(approve);

            var reject = buttonEl("Reject", "button", "button-danger");
            reject.setAttribute("data-sanction-id", id);
            reject.addEventListener("click", function (event) {
              var button = event.currentTarget as HTMLButtonElement;
              var sanctionId = button.getAttribute("data-sanction-id");
              if (!sanctionId) {
                return;
              }
              var rejectId = sanctionId;
              promptForText(
                {
                  title: "Reject sanction proposal",
                  message:
                    "Explain why this proposal is being rejected. The note is saved with the decision.",
                  fields: [
                    {
                      name: "note",
                      label: "Reason",
                      type: "textarea",
                      required: true,
                      minLength: 3,
                    },
                  ],
                  confirmLabel: "Reject proposal",
                  tone: "danger",
                },
                function (note) {
                  if (!note || note.trim().length < 3) {
                    return;
                  }
                  button.disabled = true;
                  post<unknown>(
                    "/sanctions/" +
                      encodeURIComponent(rejectId) +
                      "/reject",
                    { note: note.trim() },
                    function (error) {
                      button.disabled = false;
                      if (error) {
                        setNotice(feedback, error.message, "error");
                        return;
                      }
                      setNotice(
                        feedback,
                        "Sanction proposal rejected.",
                        "success",
                      );
                      loadSanctions();
                    },
                  );
                },
              );
            });
            actions.appendChild(reject);
          }
          if (status === "APPEALED") {
            var uphold = buttonEl("Uphold", "button");
            uphold.setAttribute("data-sanction-id", id);
            uphold.addEventListener("click", function (event) {
              var button = event.currentTarget as HTMLButtonElement;
              var sanctionId = button.getAttribute("data-sanction-id");
              if (!sanctionId) {
                return;
              }
              var upholdId = sanctionId;
              promptForText(
                {
                  title: "Uphold the sanction",
                  message:
                    "Confirm that the original sanction stands and explain why. The note is saved with the appeal decision.",
                  fields: [
                    {
                      name: "note",
                      label: "Note",
                      type: "textarea",
                      required: true,
                      minLength: 3,
                    },
                  ],
                  confirmLabel: "Uphold sanction",
                },
                function (note) {
                  if (!note || note.trim().length < 3) {
                    return;
                  }
                  button.disabled = true;
                  post<unknown>(
                    "/sanctions/" +
                      encodeURIComponent(upholdId) +
                      "/appeal-decide",
                    { decision: "UPHELD", note: note.trim() },
                    function (error) {
                      button.disabled = false;
                      if (error) {
                        setNotice(feedback, error.message, "error");
                        return;
                      }
                      setNotice(feedback, "Appeal upheld.", "success");
                      loadSanctions();
                    },
                  );
                },
              );
            });
            actions.appendChild(uphold);

            var overturn = buttonEl("Overturn", "button", "button-danger");
            overturn.setAttribute("data-sanction-id", id);
            overturn.addEventListener("click", function (event) {
              var button = event.currentTarget as HTMLButtonElement;
              var sanctionId = button.getAttribute("data-sanction-id");
              if (!sanctionId) {
                return;
              }
              var overturnId = sanctionId;
              promptForText(
                {
                  title: "Overturn the sanction",
                  message:
                    "Explain why the original sanction is replaced. The note is saved with the appeal decision.",
                  fields: [
                    {
                      name: "note",
                      label: "Note",
                      type: "textarea",
                      required: true,
                      minLength: 3,
                    },
                  ],
                  confirmLabel: "Overturn sanction",
                  tone: "danger",
                },
                function (note) {
                  if (!note || note.trim().length < 3) {
                    return;
                  }
                  button.disabled = true;
                  post<unknown>(
                    "/sanctions/" +
                      encodeURIComponent(overturnId) +
                      "/appeal-decide",
                    { decision: "OVERTURNED", note: note.trim() },
                    function (error) {
                      button.disabled = false;
                      if (error) {
                        setNotice(feedback, error.message, "error");
                        return;
                      }
                      setNotice(feedback, "Appeal overturned.", "success");
                      loadSanctions();
                    },
                  );
                },
              );
            });
            actions.appendChild(overturn);
          }
          rows.push([
            readString(record, "username"),
            humanize(readString(record, "kind")),
            humanize(readString(record, "status")),
            readString(record, "reason"),
            formatUtc(readString(record, "ends_at")),
            actions,
          ]);
        }
        list.appendChild(
          wrapTable(
            tableEl(
              ["Member", "Kind", "Status", "Reason", "Ends", "Actions"],
              rows,
            ),
          ),
        );
      });
    }

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      var usernameText = username.value.trim().toLowerCase();
      if (!usernameText) {
        setNotice(feedback, "Enter a username.", "error");
        return;
      }
      var reasonText = reason.value.trim();
      if (reasonText.length < 20) {
        setNotice(feedback, "Enter at least 20 characters of reason.", "error");
        return;
      }
      var memberId = "";
      var index: number;
      for (index = 0; index < memberCache.length; index += 1) {
        var record = memberCache[index];
        if (readString(record, "username").toLowerCase() === usernameText) {
          memberId = readString(record, "id");
          break;
        }
      }
      if (!memberId) {
        setNotice(feedback, "No member with that username is loaded.", "error");
        return;
      }
      submit.disabled = true;
      post<unknown>(
        "/sanctions",
        {
          member_id: memberId,
          kind: kind.value,
          reason: reasonText,
          evidence: evidence.value.trim(),
          duration_minutes: parseInt(minutes.value, 10) || 10080,
        },
        function (error) {
          submit.disabled = false;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          setNotice(feedback, "Sanction proposed.", "success");
          form.reset();
          minutes.value = "10080";
          loadSanctions();
        },
      );
    });

    loadSanctions();
    return panel;
  }

  if (isAdmin) {
    memberPanel.appendChild(buildMemberForm());
    container.appendChild(buildInvitationPanel());
    container.appendChild(buildRecoveryForm());
    if (featureEnabled("sanctions")) {
      container.appendChild(buildSanctionPanel());
    }
    container.appendChild(buildDisclosureForm());
    loadMembers();
  }
  container.appendChild(buildAbusePanel());
  loadComplaints();
}

function buildAbusePanel(): HTMLElement {
  var panel = el("div", "panel");
  panel.appendChild(heading("Abuse review", 2));
  panel.appendChild(
    paragraph(
      "Automated checks collect review leads for duplicate evidence, circular transfers, and rapid card resales. A flag is a lead, not a finding of guilt: read it and either mark it reviewed or dismiss it with a note of at least 10 characters.",
      "muted small",
    ),
  );
  var notice = alertBox();
  var listBody = el("div");
  panel.appendChild(notice);
  if (hasRole("ADMIN")) {
    var scan = buttonEl("Run scan now", "button");
    scan.addEventListener("click", function () {
      scan.disabled = true;
      post<unknown>("/abuse/scan", {}, function (error, data) {
        scan.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        var created = isRecord(data) && typeof data["flags_created"] === "number"
          ? (data["flags_created"] as number)
          : 0;
        setNotice(notice, "Scan complete: " + String(created) + " new flags.", "success");
        loadFlags();
      });
    });
    panel.appendChild(scan);
    panel.appendChild(paragraph("", "small"));
  }
  panel.appendChild(listBody);

  function loadFlags(): void {
    showLoading(listBody, "Loading review flags...");
    get<unknown>("/abuse/flags", function (error, data) {
      if (error) {
        showError(listBody, "Could not load review flags.", loadFlags);
        setNotice(notice, error.message, "error");
        return;
      }
      var items = readItems(data);
      clearChildren(listBody);
      if (items.length === 0) {
        listBody.appendChild(paragraph("No review flags are recorded.", "muted"));
        return;
      }
      var rows: Array<Array<string | HTMLElement>> = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item)) {
          continue;
        }
        var status = readString(item, "status");
        var actions = el("div", "table-actions");
        if (status === "OPEN") {
          var reviewed = buttonEl("Mark reviewed", "button");
          reviewed.setAttribute("data-flag-id", readString(item, "id"));
          reviewed.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-flag-id");
            if (!id) {
              return;
            }
            var reviewId = id;
            promptForText(
              {
                title: "Mark flag as reviewed",
                message:
                  "Record what you checked. The review note must be at least 10 characters.",
                fields: [
                  {
                    name: "note",
                    label: "Review note",
                    type: "textarea",
                    required: true,
                    minLength: 10,
                  },
                ],
                confirmLabel: "Mark reviewed",
              },
              function (note) {
                if (!note || note.trim().length < 10) {
                  return;
                }
                button.disabled = true;
                post<unknown>(
                  "/abuse/flags/" + encodeURIComponent(reviewId) + "/review",
                  { status: "REVIEWED", note: note.trim() },
                  function (reviewError) {
                    button.disabled = false;
                    if (reviewError) {
                      setNotice(notice, reviewError.message, "error");
                      return;
                    }
                    setNotice(notice, "Flag marked reviewed.", "success");
                    loadFlags();
                  },
                );
              },
            );
          });
          actions.appendChild(reviewed);

          var dismissed = buttonEl("Dismiss", "button", "button-danger");
          dismissed.setAttribute("data-flag-id", readString(item, "id"));
          dismissed.addEventListener("click", function (event) {
            var button = event.currentTarget as HTMLButtonElement;
            var id = button.getAttribute("data-flag-id");
            if (!id) {
              return;
            }
            var dismissId = id;
            promptForText(
              {
                title: "Dismiss this review flag",
                message:
                  "Give a reason for dismissing the flag. The note is saved and must be at least 10 characters.",
                fields: [
                  {
                    name: "note",
                    label: "Reason",
                    type: "textarea",
                    required: true,
                    minLength: 10,
                  },
                ],
                confirmLabel: "Dismiss flag",
                tone: "danger",
              },
              function (note) {
                if (!note || note.trim().length < 10) {
                  return;
                }
                button.disabled = true;
                post<unknown>(
                  "/abuse/flags/" + encodeURIComponent(dismissId) + "/review",
                  { status: "DISMISSED", note: note.trim() },
                  function (dismissError) {
                    button.disabled = false;
                    if (dismissError) {
                      setNotice(notice, dismissError.message, "error");
                      return;
                    }
                    setNotice(notice, "Flag dismissed.", "success");
                    loadFlags();
                  },
                );
              },
            );
          });
          actions.appendChild(dismissed);
        }
        rows.push([
          humanize(readString(item, "kind")),
          humanize(readString(item, "severity")),
          readString(item, "subject_username") || "Pair or file set",
          readString(item, "details"),
          humanize(status),
          formatUtc(readString(item, "created_at")),
          actions,
        ]);
      }
      listBody.appendChild(
        wrapTable(
          tableEl(
            ["Kind", "Severity", "Subject", "Details", "Status", "Created", "Actions"],
            rows,
          ),
        ),
      );
    });
  }

  loadFlags();
  return panel;
}
