import { get, post } from "../core/api-client";
import type { ApiError } from "../core/api-client";
import { featureEnabled, getSession, refreshSession } from "../core/application";
import {
  alertBox,
  buttonEl,
  clearChildren,
  el,
  formField,
  heading,
  inputEl,
  linkEl,
  paragraph,
  selectEl,
  setNotice,
  showEmpty,
  showLoading,
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { isRecord, readString } from "../core/json";
import { formatUtc, humanize } from "../core/format";
import type { PrivacyDeletionResponse } from "../core/models";
import { readField, requireText } from "../core/validation";

export function renderSecurity(container: HTMLElement): void {
  clearChildren(container);
  container.appendChild(heading("Security and privacy", 1));
  container.appendChild(
    paragraph(
      "Manage multi-factor authentication, your password, and your personal data.",
      "muted",
    ),
  );

  var feedback = alertBox();
  container.appendChild(feedback);

  var session = getSession();
  if (!session) {
    container.appendChild(paragraph("Your session is unavailable. Reload the page.", "muted"));
    return;
  }

  var accountPanel = el("div", "panel");
  accountPanel.appendChild(heading("Account security", 2));
  accountPanel.appendChild(
    paragraph(
      "Signed in as " +
        (session.member.display_name ? session.member.display_name : session.member.username) +
        (session.organization.name ? " at " + session.organization.name : "") +
        ".",
      "muted",
    ),
  );
  var mfaBody = el("div");
  accountPanel.appendChild(mfaBody);
  var enrollHost = el("div");
  accountPanel.appendChild(enrollHost);
  container.appendChild(accountPanel);

  container.appendChild(
    paragraph(
      "DevCoin Monetary Council monetary actions, including creating proposals and voting, require MFA. Enable MFA here before performing those actions.",
      "alert alert-info",
    ),
  );

  function refreshAfterMfa(message: string): void {
    refreshSession(function (error: ApiError | null) {
      if (error) {
        setNotice(feedback, error.message, "error");
        return;
      }
      renderMfaState();
      syncPasswordMfaField();
      setNotice(feedback, message, "success");
    });
  }

  function showEnrollment(data: unknown): void {
    var secret = isRecord(data) ? readString(data, "secret") : "";
    var uri = isRecord(data) ? readString(data, "otpauth_uri") : "";
    if (!secret && !uri) {
      setNotice(feedback, "The server did not return an MFA enrollment.", "error");
      return;
    }
    clearChildren(enrollHost);
    var panel = el("div", "report-block");
    panel.appendChild(heading("Complete MFA enrollment", 3));
    panel.appendChild(
      paragraph(
        "Add this secret to your authenticator app, then enter the current code to confirm.",
        "muted small",
      ),
    );
    if (secret) {
      panel.appendChild(paragraph("Secret:", "field-label"));
      panel.appendChild(paragraph(secret, "pre-wrap"));
    }
    if (uri) {
      panel.appendChild(paragraph("Authenticator URI:", "field-label"));
      panel.appendChild(paragraph(uri, "pre-wrap"));
      if (uri.indexOf("otpauth://totp/") === 0) {
        panel.appendChild(linkEl(uri, "Open authenticator link"));
      }
    }

    var confirmFeedback = alertBox();
    var form = document.createElement("form");
    form.setAttribute("novalidate", "novalidate");
    var code = inputEl("code", "text");
    code.setAttribute("inputmode", "numeric");
    code.setAttribute("autocomplete", "one-time-code");
    var submit = buttonEl("Confirm MFA", "submit", "button-primary");
    form.appendChild(formField("Authenticator code", code));
    form.appendChild(submit);
    panel.appendChild(confirmFeedback);
    panel.appendChild(form);
    enrollHost.appendChild(panel);

    form.addEventListener("submit", function (event) {
      event.preventDefault();
      setNotice(confirmFeedback, "", "error");
      var codeText = readField(form, "code").trim();
      if (!codeText) {
        setNotice(confirmFeedback, "Enter the authenticator code.", "error");
        code.focus();
        return;
      }
      var originalLabel = submit.textContent;
      submit.disabled = true;
      submit.textContent = "Confirming...";
      post<unknown>("/auth/mfa/confirm", { code: codeText }, function (error) {
        submit.disabled = false;
        submit.textContent = originalLabel;
        if (error) {
          setNotice(confirmFeedback, error.message, "error");
          return;
        }
        refreshAfterMfa("MFA enabled.");
      });
    });
  }

  function renderMfaState(): void {
    clearChildren(mfaBody);
    clearChildren(enrollHost);
    var current = getSession();
    if (!current) {
      mfaBody.appendChild(paragraph("Session unavailable.", "muted"));
      return;
    }
    var enabled = current.member.mfa_enabled === true;
    mfaBody.appendChild(
      paragraph(
        "Multi-factor authentication: " + (enabled ? "Enabled" : "Disabled"),
        enabled ? "muted" : "alert alert-warning",
      ),
    );

    if (enabled) {
      var disableFeedback = alertBox();
      var disableForm = document.createElement("form");
      disableForm.setAttribute("novalidate", "novalidate");
      var disableCode = inputEl("code", "text");
      disableCode.setAttribute("inputmode", "numeric");
      disableCode.setAttribute("autocomplete", "one-time-code");
      var disablePassword = inputEl("current_password", "password");
      disablePassword.setAttribute("autocomplete", "current-password");
      var disableSubmit = buttonEl("Disable MFA", "submit", "button-danger");
      disableForm.appendChild(
        formField("Current password", disablePassword, "Required to disable MFA."),
      );
      disableForm.appendChild(
        formField("Authenticator code", disableCode, "Required to disable MFA."),
      );
      disableForm.appendChild(disableSubmit);
      mfaBody.appendChild(disableFeedback);
      mfaBody.appendChild(disableForm);

      disableForm.addEventListener("submit", function (event) {
        event.preventDefault();
        setNotice(disableFeedback, "", "error");
        var codeText = readField(disableForm, "code").trim();
        var passwordText = readField(disableForm, "current_password");
        if (!passwordText) {
          setNotice(disableFeedback, "Enter your current password.", "error");
          disablePassword.focus();
          return;
        }
        if (!codeText) {
          setNotice(disableFeedback, "Enter the authenticator code.", "error");
          disableCode.focus();
          return;
        }
        var originalLabel = disableSubmit.textContent;
        disableSubmit.disabled = true;
        disableSubmit.textContent = "Disabling...";
        post<unknown>(
          "/auth/mfa/disable",
          { code: codeText, current_password: passwordText },
          function (error) {
          disableSubmit.disabled = false;
          disableSubmit.textContent = originalLabel;
          if (error) {
            setNotice(disableFeedback, error.message, "error");
            return;
          }
          refreshAfterMfa("MFA disabled.");
        });
      });
      return;
    }

    mfaBody.appendChild(
      paragraph(
        "Enable MFA to protect your account. DMC monetary actions require it.",
        "muted small",
      ),
    );
    var enrollPassword = inputEl("current_password", "password");
    enrollPassword.setAttribute("autocomplete", "current-password");
    mfaBody.appendChild(
      formField(
        "Current password",
        enrollPassword,
        "Required before enrolling a new authenticator.",
      ),
    );
    var enroll = buttonEl("Start MFA enrollment", "button", "button-primary");
    mfaBody.appendChild(enroll);
    enroll.addEventListener("click", function () {
      var passwordText = enrollPassword.value;
      if (!passwordText) {
        setNotice(feedback, "Enter your current password.", "error");
        enrollPassword.focus();
        return;
      }
      enroll.disabled = true;
      post<unknown>(
        "/auth/mfa/enroll",
        { current_password: passwordText },
        function (error, data) {
          enroll.disabled = false;
          if (error) {
            setNotice(feedback, error.message, "error");
            return;
          }
          enrollPassword.value = "";
          showEnrollment(data);
        },
      );
    });
  }

  renderMfaState();

  var passwordPanel = el("div", "panel");
  passwordPanel.appendChild(heading("Change password", 2));
  var passwordFeedback = alertBox();
  var passwordForm = document.createElement("form");
  passwordForm.setAttribute("novalidate", "novalidate");
  var currentPassword = inputEl("current_password", "password");
  currentPassword.setAttribute("autocomplete", "current-password");
  var newPassword = inputEl("new_password", "password");
  newPassword.setAttribute("autocomplete", "new-password");
  var confirmPassword = inputEl("confirm_password", "password");
  confirmPassword.setAttribute("autocomplete", "new-password");
  var passwordCode: HTMLInputElement | null = null;
  var passwordCodeRow: HTMLElement | null = null;
  var passwordSubmit = buttonEl("Change password", "submit", "button-primary");

  function syncPasswordMfaField(): void {
    var current = getSession();
    var enabled = !!(current && current.member && current.member.mfa_enabled);
    if (enabled && !passwordCode) {
      passwordCode = inputEl("code", "text");
      passwordCode.setAttribute("inputmode", "numeric");
      passwordCode.setAttribute("autocomplete", "one-time-code");
      passwordCodeRow = formField(
        "Authenticator code",
        passwordCode,
        "Required because MFA is enabled on this account.",
      );
      passwordForm.insertBefore(passwordCodeRow, passwordSubmit);
    } else if (!enabled && passwordCode) {
      if (passwordCodeRow && passwordCodeRow.parentNode) {
        passwordCodeRow.parentNode.removeChild(passwordCodeRow);
      }
      passwordCode = null;
      passwordCodeRow = null;
    }
  }

  passwordForm.appendChild(formField("Current password", currentPassword));
  passwordForm.appendChild(formField("New password", newPassword, "At least 12 characters."));
  passwordForm.appendChild(formField("Confirm new password", confirmPassword));
  passwordForm.appendChild(passwordSubmit);
  syncPasswordMfaField();
  passwordPanel.appendChild(passwordFeedback);
  passwordPanel.appendChild(passwordForm);
  container.appendChild(passwordPanel);

  passwordForm.addEventListener("submit", function (event) {
    event.preventDefault();
    setNotice(passwordFeedback, "", "error");
    var currentText = readField(passwordForm, "current_password");
    var newText = readField(passwordForm, "new_password");
    var confirmText = readField(passwordForm, "confirm_password");
    if (!currentText) {
      setNotice(passwordFeedback, "Enter your current password.", "error");
      currentPassword.focus();
      return;
    }
    if (newText.length < 12) {
      setNotice(passwordFeedback, "New password must be at least 12 characters.", "error");
      newPassword.focus();
      return;
    }
    if (newText !== confirmText) {
      setNotice(passwordFeedback, "New passwords do not match.", "error");
      confirmPassword.focus();
      return;
    }
    var codeText = "";
    if (passwordCode) {
      codeText = readField(passwordForm, "code").trim();
      if (!codeText) {
        setNotice(passwordFeedback, "Enter your authenticator code.", "error");
        passwordCode.focus();
        return;
      }
    }

    var originalLabel = passwordSubmit.textContent;
    passwordSubmit.disabled = true;
    passwordSubmit.textContent = "Changing...";
    post<unknown>(
      "/auth/password",
      { current_password: currentText, new_password: newText, code: codeText },
      function (error: ApiError | null) {
        passwordSubmit.disabled = false;
        passwordSubmit.textContent = originalLabel;
        if (error) {
          setNotice(passwordFeedback, error.message, "error");
          return;
        }
        setNotice(passwordFeedback, "Password changed.", "success");
        passwordForm.reset();
      },
    );
  });

  var exportPanel = el("div", "panel");
  exportPanel.appendChild(heading("Export your data", 2));
  exportPanel.appendChild(
    paragraph(
      "Download or preview the JSON export of your member records and ledger activity.",
      "muted small",
    ),
  );
  var exportFeedback = alertBox();
  exportPanel.appendChild(exportFeedback);
  var exportToolbar = el("div", "toolbar");
  var downloadLink = linkEl("/api/v1/privacy/export", "Download my data (JSON)");
  downloadLink.setAttribute("download", "dcms-export.json");
  var previewButton = buttonEl("Preview export", "button");
  exportToolbar.appendChild(downloadLink);
  exportToolbar.appendChild(document.createTextNode(" "));
  exportToolbar.appendChild(previewButton);
  exportPanel.appendChild(exportToolbar);
  var exportPreview = el("div");
  exportPanel.appendChild(exportPreview);
  container.appendChild(exportPanel);

  previewButton.addEventListener("click", function () {
    setNotice(exportFeedback, "", "error");
    previewButton.disabled = true;
    previewButton.textContent = "Loading...";
    get<unknown>("/privacy/export", function (error, data) {
      previewButton.disabled = false;
      previewButton.textContent = "Preview export";
      if (error) {
        setNotice(exportFeedback, error.message, "error");
        return;
      }
      clearChildren(exportPreview);
      if (!data) {
        exportPreview.appendChild(paragraph("The export was empty.", "muted"));
        return;
      }
      var pre = el("pre", "pre-wrap");
      pre.textContent = JSON.stringify(data, null, 2);
      exportPreview.appendChild(pre);
    });
  });

  var deletionPanel = el("div", "panel");
  deletionPanel.appendChild(heading("Account deletion request", 2));
  deletionPanel.appendChild(
    paragraph(
      "Submit a deletion request for review. Financial and audit records may be retained where legally required.",
      "muted small",
    ),
  );
  var deletionFeedback = alertBox();
  var deletionForm = document.createElement("form");
  deletionForm.setAttribute("novalidate", "novalidate");
  var reason = textAreaEl("reason", 3);
  var deletionSubmit = buttonEl("Request account deletion", "submit", "button-danger");
  deletionForm.appendChild(formField("Reason", reason));
  deletionForm.appendChild(deletionSubmit);
  deletionPanel.appendChild(deletionFeedback);
  deletionPanel.appendChild(deletionForm);
  container.appendChild(deletionPanel);

  deletionForm.addEventListener("submit", function (event) {
    event.preventDefault();
    setNotice(deletionFeedback, "", "error");
    var reasonText = readField(deletionForm, "reason");
    var reasonError = requireText(reasonText, "a reason", 2000);
    if (reasonError) {
      setNotice(deletionFeedback, reasonError, "error");
      reason.focus();
      return;
    }
    var originalLabel = deletionSubmit.textContent;
    deletionSubmit.disabled = true;
    deletionSubmit.textContent = "Submitting...";
    post<PrivacyDeletionResponse>(
      "/privacy/deletion-request",
      { reason: reasonText },
      function (error, data) {
        deletionSubmit.disabled = false;
        deletionSubmit.textContent = originalLabel;
        if (error) {
          setNotice(deletionFeedback, error.message, "error");
          return;
        }
        var notice = data && data.notice ? data.notice : "Your request has been recorded.";
        if (data && data.complaint_id) {
          notice += " Reference: " + data.complaint_id + ".";
        }
        if (data && data.status) {
          notice += " Status: " + humanize(data.status) + ".";
        }
        setNotice(deletionFeedback, notice, "success");
        deletionForm.reset();
      },
    );
  });

  renderSanctions(container);
}

function renderSanctions(container: HTMLElement): void {
  if (!featureEnabled("sanctions")) {
    return;
  }
  var panel = el("div", "panel");
  panel.appendChild(heading("Sanctions", 2));
  panel.appendChild(
    paragraph(
      "A warning, restriction, or suspension is proposed with evidence and approved by an administrator. An active sanction can be appealed within seven days.",
      "muted small",
    ),
  );
  var notice = alertBox();
  var list = el("div");
  panel.appendChild(notice);
  panel.appendChild(list);
  container.appendChild(panel);

  var sanctionSelect = selectEl("sanction_id", [], false);
  var reason = textAreaEl("reason", 3);
  var evidence = textAreaEl("evidence", 2);
  var submit = buttonEl("Appeal", "submit", "button-primary");
  var form = document.createElement("form");
  form.setAttribute("novalidate", "novalidate");
  form.appendChild(formField("Sanction", sanctionSelect));
  form.appendChild(formField("Reason", reason));
  form.appendChild(formField("Evidence", evidence, "Optional."));
  form.appendChild(submit);
  panel.appendChild(form);

  form.addEventListener("submit", function (event) {
    event.preventDefault();
    if (!sanctionSelect.value) {
      setNotice(notice, "No active sanction can be appealed.", "error");
      return;
    }
    submit.disabled = true;
    post<unknown>(
      "/sanctions/" + encodeURIComponent(sanctionSelect.value) + "/appeal",
      { reason: reason.value.trim(), evidence: evidence.value.trim() },
      function (error) {
        submit.disabled = false;
        if (error) {
          setNotice(notice, error.message, "error");
          return;
        }
        setNotice(notice, "Appeal recorded.", "success");
        form.reset();
        loadSanctions();
      },
    );
  });

  function loadSanctions(): void {
    showLoading(list, "Loading sanctions...");
    get<unknown>("/sanctions", function (error, data) {
      if (error) {
        showEmpty(list, "Could not load sanctions.");
        setNotice(notice, error.message, "error");
        return;
      }
      var items = isRecord(data) && Array.isArray(data["items"]) ? data["items"] : [];
      clearChildren(list);
      clearChildren(sanctionSelect);
      var rows: string[][] = [];
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!isRecord(item)) {
          continue;
        }
        rows.push([
          humanize(readString(item, "kind")),
          humanize(readString(item, "status")),
          readString(item, "reason"),
          formatUtc(readString(item, "starts_at")),
          formatUtc(readString(item, "ends_at")),
        ]);
        if (readString(item, "status") === "ACTIVE") {
          var option = document.createElement("option");
          option.value = readString(item, "id");
          option.textContent =
            humanize(readString(item, "kind")) + ": " + readString(item, "reason");
          sanctionSelect.appendChild(option);
        }
      }
      if (rows.length === 0) {
        list.appendChild(paragraph("No sanctions on this account.", "muted"));
      } else {
        list.appendChild(
          wrapTable(tableEl(["Kind", "Status", "Reason", "Starts", "Ends"], rows)),
        );
      }
    });
  }

  loadSanctions();
}
