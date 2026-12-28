import { get, post, put } from "../core/api-client";
import { getSession, hasAnyRole, hasRole } from "../core/application";
import { confirmAction, promptForText } from "../core/dialogs";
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
  setNotice,
  showLoading,
  tableEl,
  wrapTable,
} from "../core/dom";
import { formatUtc, humanize } from "../core/format";
import { isRecord, jsonText, readNumber, readString } from "../core/json";
import { roleInfo } from "../core/labels";
import { renderTabs } from "../core/tabs";
import type { TabItem } from "../core/tabs";
import { renderAdminOperations } from "./utilities";

var ROLE_CODES = [
  "ADMIN",
  "DMC_MEMBER",
  "EVALUATOR",
  "MARKET_ADMIN",
  "BOUNTY_REVIEWER",
  "AUDITOR",
  "MEMBER",
  "ARCHIVE_ADMIN",
  "TREASURY_ADMIN",
  "APPEAL_REVIEWER",
  "MODERATOR",
];

var ASSIGNABLE_ROLES = ["MARKET_ADMIN", "BOUNTY_REVIEWER", "AUDITOR", "MEMBER"];
var READ_ONLY_ROLES = ROLE_CODES.filter(function (code) {
  return ASSIGNABLE_ROLES.indexOf(code) < 0;
});

interface FeatureRow {
  code: string;
  label: string;
  description: string;
  category: string;
  enabled: boolean;
  can_disable: boolean;
  updated_by: string;
  updated_at: string;
  reason: string;
}

function asRecord(value: unknown): Record<string, unknown> | null {
  return isRecord(value) ? value : null;
}

function bytes(value: number): string {
  if (value >= 1024 * 1024) {
    return (value / (1024 * 1024)).toFixed(1) + " MB";
  }
  if (value >= 1024) {
    return (value / 1024).toFixed(1) + " KB";
  }
  return String(value) + " B";
}

interface PasswordResetResult {
  username: string;
  temporaryPassword: string;
}

function copyTemporaryPassword(
  text: string,
  field: HTMLInputElement,
  done: (copied: boolean) => void,
): void {
  function fallback(): void {
    field.focus();
    field.select();
    var copied = false;
    try {
      copied = document.execCommand("copy");
    } catch (copyError) {
      void copyError;
      copied = false;
    }
    done(copied);
  }
  var nav = navigator as unknown as {
    clipboard?: { writeText?: (value: string) => unknown };
  };
  var clipboard = nav.clipboard;
  if (clipboard && typeof clipboard.writeText === "function") {
    var pending: unknown = null;
    try {
      pending = clipboard.writeText(text);
    } catch (writeError) {
      void writeError;
      pending = null;
    }
    if (pending && typeof (pending as { then?: unknown }).then === "function") {
      (pending as { then: (onOk: () => void, onFail: () => void) => void }).then(
        function () {
          done(true);
        },
        function () {
          fallback();
        },
      );
      return;
    }
  }
  fallback();
}

function roleEditor(
  memberId: string,
  username: string,
  current: string[],
  onSaved: () => void,
  feedback: HTMLElement,
): HTMLElement {
  var panel = el("div", "panel");
  panel.appendChild(heading("Roles for " + username, 3));
  panel.appendChild(
    paragraph(
      "MEMBER is the base role for everyday club use. MARKET_ADMIN manages market reference data, BOUNTY_REVIEWER judges bounty work, and AUDITOR reads operational and audit records. Choose the roles this member should have and save to apply them.",
      "muted small",
    ),
  );

  var assignable = el("div");
  assignable.appendChild(heading("Assignable roles", 4));
  ASSIGNABLE_ROLES.forEach(function (code) {
    var info = roleInfo(code);
    var row = el("div");
    row.appendChild(
      checkboxField(
        info.label + " (" + code + ")",
        code,
        current.indexOf(code) >= 0,
      ),
    );
    row.appendChild(paragraph(info.description, "muted small"));
    assignable.appendChild(row);
  });
  panel.appendChild(assignable);

  var preserved: string[] = [];
  READ_ONLY_ROLES.forEach(function (code) {
    if (current.indexOf(code) < 0) {
      return;
    }
    preserved.push(code);
  });
  var fixed = el("div");
  fixed.appendChild(heading("Privileged roles", 4));
  fixed.appendChild(
    paragraph(
      "Privileged roles such as Administrator, Evaluator, and Auditor are assigned by the operator or bootstrap process. They are kept unchanged here and cannot be added or removed on this screen.",
      "muted small",
    ),
  );
  if (preserved.length > 0) {
    preserved.forEach(function (code) {
      var info = roleInfo(code);
      var row = el("div");
      var field = checkboxField(info.label + " (" + code + ")", code, true);
      var input = field.querySelector(
        'input[name="' + code + '"]',
      ) as HTMLInputElement | null;
      if (input) {
        input.disabled = true;
      }
      row.appendChild(field);
      row.appendChild(paragraph(info.description, "muted small"));
      fixed.appendChild(row);
    });
  } else {
    fixed.appendChild(
      paragraph("This member currently has no privileged roles.", "muted small"),
    );
  }
  panel.appendChild(fixed);

  var save = buttonEl("Save roles", "button");
  save.addEventListener("click", function () {
    var selected: string[] = preserved.slice();
    ASSIGNABLE_ROLES.forEach(function (code) {
      var input = assignable.querySelector(
        'input[name="' + code + '"]',
      ) as HTMLInputElement | null;
      if (input && input.checked) {
        selected.push(code);
      }
    });
    save.disabled = true;
    put<unknown>(
      "/admin/members/" + encodeURIComponent(memberId) + "/roles",
      { roles: selected },
      function (error) {
        save.disabled = false;
        if (error) {
          setNotice(feedback, error.message, "error");
          return;
        }
        setNotice(feedback, "Roles updated.", "success");
        onSaved();
      },
    );
  });
  panel.appendChild(save);
  return panel;
}

export function renderAdmin(container: HTMLElement): void {
  container.appendChild(heading("Administration", 1));

  var isAdmin = hasRole("ADMIN");
  var canControlPlane = hasAnyRole(["ADMIN", "AUDITOR"]);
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
      "Check deployment health, turn optional features on or off, manage members and their roles, change organization settings, and read the audit trail. Administrative actions are recorded in the audit trail; some changes need a verified second factor.",
      "muted",
    ),
  );

  var feedback = alertBox();
  var tabBar = el("div", "tab-bar");
  tabBar.setAttribute("role", "tablist");
  var body = el("div");
  container.appendChild(feedback);
  container.appendChild(tabBar);
  container.appendChild(body);

  function loadOverview(): void {
    clearChildren(body);
    showLoading(body, "Loading deployment overview...");
    get<unknown>("/admin/overview", function (error, data) {
      clearChildren(body);
      if (error) {
        setNotice(feedback, error.message, "error");
        return;
      }
      var overview = asRecord(data) || {};
      var stats: Array<[string, string]> = [
        ["Engine", readString(overview, "engine")],
        ["Database size", bytes(readNumber(overview, "database_bytes"))],
        [
          "Members",
          String(readNumber(overview, "members")) +
            " (" +
            String(readNumber(overview, "active_members")) +
            " active)",
        ],
        ["Wallets", String(readNumber(overview, "wallets"))],
        ["Ledger transactions", String(readNumber(overview, "ledger_transactions"))],
        ["Active sessions", String(readNumber(overview, "active_sessions"))],
        ["Audit events", String(readNumber(overview, "audit_events"))],
        ["Migrations applied", String(readNumber(overview, "migrations_applied"))],
        ["Integrity", readString(overview, "integrity")],
        ["Disabled features", String(readNumber(overview, "disabled_features"))],
        [
          "Maintenance mode",
          overview["maintenance_mode"] === true ? "on" : "off",
        ],
      ];
      var rows: Array<Array<Node | string>> = [];
      stats.forEach(function (pair) {
        rows.push([pair[0], pair[1]]);
      });
      var panel = el("div", "panel");
      panel.appendChild(heading("Deployment", 2));
      panel.appendChild(wrapTable(tableEl(["Property", "Value"], rows)));
      body.appendChild(panel);

      var items = Array.isArray(overview["recent_audit"])
        ? (overview["recent_audit"] as unknown[])
        : [];
      var auditPanel = el("div", "panel");
      auditPanel.appendChild(heading("Recent activity", 2));
      if (items.length === 0) {
        auditPanel.appendChild(paragraph("No audit events yet.", "muted"));
      } else {
        var auditRows: Array<Array<Node | string>> = [];
        items.forEach(function (raw) {
          var item = asRecord(raw) || {};
          auditRows.push([
            formatUtc(readString(item, "created_at")),
            readString(item, "actor_username") || "system",
            humanize(readString(item, "event_type")),
            readString(item, "reference_type"),
          ]);
        });
        auditPanel.appendChild(
          wrapTable(tableEl(["When", "Actor", "Event", "Reference"], auditRows)),
        );
      }
      body.appendChild(auditPanel);
    });
  }

  function loadFeatures(): void {
    clearChildren(body);
    showLoading(body, "Loading features...");
    get<unknown>("/admin/features", function (error, data) {
      clearChildren(body);
      if (error) {
        setNotice(feedback, error.message, "error");
        return;
      }
      var rows = Array.isArray(data) ? (data as unknown[]) : [];
      var grouped: Record<string, FeatureRow[]> = {};
      rows.forEach(function (raw) {
        var item = asRecord(raw);
        if (!item) {
          return;
        }
        var feature: FeatureRow = {
          code: readString(item, "code"),
          label: readString(item, "label"),
          description: readString(item, "description"),
          category: readString(item, "category"),
          enabled: item["enabled"] === true,
          can_disable: item["can_disable"] !== false,
          updated_by: readString(item, "updated_by"),
          updated_at: readString(item, "updated_at"),
          reason: readString(item, "reason"),
        };
        var group = grouped[feature.category];
        if (!group) {
          group = [];
          grouped[feature.category] = group;
        }
        group.push(feature);
      });

      Object.keys(grouped).forEach(function (category) {
        var panel = el("div", "panel");
        panel.appendChild(heading(category, 2));
        var tableRows: Array<Array<Node | string>> = [];
        var group: FeatureRow[] = grouped[category] || [];
        group.forEach(function (feature) {
          var toggle = document.createElement("input");
          toggle.type = "checkbox";
          toggle.checked = feature.enabled;
          toggle.disabled = !isAdmin || !feature.can_disable;
          toggle.title = feature.can_disable
            ? ""
            : "This feature is required and cannot be disabled.";
          toggle.setAttribute("aria-label", feature.label + " enabled");
          toggle.addEventListener("change", function () {
            if (!isAdmin || !feature.can_disable) {
              toggle.checked = feature.enabled;
              return;
            }
            var desired = toggle.checked;
            promptForText(
              {
                title: (desired ? "Enable " : "Disable ") + feature.label + "?",
                message:
                  "Give a short reason. It is recorded in the audit trail with your name.",
                fields: [
                  {
                    name: "reason",
                    label: "Reason",
                    type: "textarea",
                    required: false,
                    placeholder: "Why this change is needed",
                  },
                ],
                confirmLabel: desired ? "Enable feature" : "Disable feature",
                tone: desired ? "primary" : "danger",
              },
              function (reason) {
                if (reason === null) {
                  toggle.checked = !desired;
                  return;
                }
                toggle.disabled = true;
                put<unknown>(
                  "/admin/features/" + encodeURIComponent(feature.code),
                  { enabled: desired, reason: reason },
                  function (putError) {
                    toggle.disabled = false;
                    if (putError) {
                      toggle.checked = !desired;
                      setNotice(feedback, putError.message, "error");
                      return;
                    }
                    setNotice(
                      feedback,
                      feature.label + (desired ? " enabled." : " disabled."),
                      "success",
                    );
                    loadFeatures();
                  },
                );
              },
            );
          });
          var details = el("div");
          var featureName = document.createElement("strong");
          featureName.textContent = feature.label;
          details.appendChild(featureName);
          details.appendChild(paragraph(feature.description, "muted small"));
          if (!feature.can_disable) {
            details.appendChild(
              paragraph("Required feature; cannot be disabled.", "muted small"),
            );
          }
          if (feature.updated_at) {
            details.appendChild(
              paragraph(
                "Last changed by " +
                  (feature.updated_by || "unknown") +
                  " at " +
                  formatUtc(feature.updated_at) +
                  (feature.reason ? ": " + feature.reason : ""),
                "muted small",
              ),
            );
          }
          tableRows.push([
            details,
            toggle,
            feature.code === "maintenance_mode" ? "operational" : feature.category,
          ]);
        });
        panel.appendChild(
          wrapTable(tableEl(["Feature", "Enabled", "Scope"], tableRows)),
        );
        body.appendChild(panel);
      });
      if (!isAdmin) {
        body.appendChild(
          paragraph("Auditors have read-only access to feature state.", "muted"),
        );
      }
    });
  }

  var memberQuery = "";
  var memberStatus = "";
  var memberRole = "";
  var selectedMemberId = "";
  var selectedMemberName = "";
  var selectedMemberRoles: string[] = [];
  var passwordResetResult: PasswordResetResult | null = null;

  function buildPasswordResetPanel(result: PasswordResetResult): HTMLElement {
    var panel = el("div", "panel");
    panel.appendChild(heading("Temporary password for " + result.username, 3));
    panel.appendChild(
      paragraph(
        "Shown once. Share it privately; the member must choose a new password at next sign-in.",
        "muted small",
      ),
    );
    var field = inputEl("temporary_password", "text", result.temporaryPassword);
    field.readOnly = true;
    field.setAttribute("autocomplete", "off");
    field.setAttribute("spellcheck", "false");
    field.addEventListener("click", function () {
      field.select();
    });
    panel.appendChild(formField("Temporary password", field));
    var copyStatus = paragraph("", "muted small");
    copyStatus.setAttribute("role", "status");
    var copy = buttonEl("Copy temporary password", "button", "button-primary");
    copy.addEventListener("click", function () {
      copyTemporaryPassword(
        result.temporaryPassword,
        field,
        function (copied) {
          copyStatus.textContent = copied
            ? "Copied to clipboard."
            : "Password selected. Press Ctrl+C to copy.";
        },
      );
    });
    var close = buttonEl("Close", "button");
    close.addEventListener("click", function () {
      passwordResetResult = null;
      loadMembers();
    });
    var actions = el("div", "table-actions");
    actions.appendChild(copy);
    actions.appendChild(close);
    panel.appendChild(actions);
    panel.appendChild(copyStatus);
    return panel;
  }

  function loadMembers(): void {
    clearChildren(body);
    if (passwordResetResult) {
      var resetPanel = buildPasswordResetPanel(passwordResetResult);
      body.appendChild(resetPanel);
      var resetField = resetPanel.querySelector(
        'input[name="temporary_password"]',
      ) as HTMLInputElement | null;
      if (resetField) {
        resetField.focus();
      }
    }
    var panel = el("div", "panel");
    panel.appendChild(heading("Members", 2));
    panel.appendChild(
      paragraph(
        "Search for members and manage their access: suspend or reactivate, edit roles, reset a password, revoke sessions, or anonymize an account. Reset password sets a one-time temporary password, ends existing sessions, and clears MFA.",
        "muted small",
      ),
    );

    var filters = el("div", "filters");
    var query = inputEl("query", "search", memberQuery);
    query.placeholder = "Username or display name";
    filters.appendChild(formField("Search", query));
    var status = document.createElement("select");
    ([
      ["", "Any status"],
      ["ACTIVE", "Active"],
      ["SUSPENDED", "Suspended"],
    ] as Array<[string, string]>).forEach(function (option) {
      var item = document.createElement("option");
      item.value = option[0];
      item.textContent = option[1];
      status.appendChild(item);
    });
    status.value = memberStatus;
    filters.appendChild(formField("Status", status));
    var role = document.createElement("select");
    var anyRole = document.createElement("option");
    anyRole.value = "";
    anyRole.textContent = "Any role";
    role.appendChild(anyRole);
    ROLE_CODES.forEach(function (code) {
      var item = document.createElement("option");
      item.value = code;
      item.textContent = code;
      role.appendChild(item);
    });
    role.value = memberRole;
    filters.appendChild(formField("Role", role));
    var apply = buttonEl("Apply", "button");
    apply.addEventListener("click", function () {
      memberQuery = query.value;
      memberStatus = status.value;
      memberRole = role.value;
      loadMembers();
    });
    filters.appendChild(apply);
    panel.appendChild(filters);

    var listBody = el("div");
    panel.appendChild(listBody);
    body.appendChild(panel);
    showLoading(listBody, "Loading members...");

    var path =
      "/admin/members?query=" +
      encodeURIComponent(memberQuery) +
      "&status=" +
      encodeURIComponent(memberStatus) +
      "&role=" +
      encodeURIComponent(memberRole) +
      "&limit=100";
    get<unknown>(path, function (error, data) {
      clearChildren(listBody);
      if (error) {
        setNotice(feedback, error.message, "error");
        return;
      }
      var payload = asRecord(data) || {};
      var items = Array.isArray(payload["items"])
        ? (payload["items"] as unknown[])
        : [];
      listBody.appendChild(
        paragraph(
          String(readNumber(payload, "total")) + " member(s) matched.",
          "muted",
        ),
      );
      var rows: Array<Array<Node | string>> = [];
      items.forEach(function (raw) {
        var item = asRecord(raw) || {};
        var roles = Array.isArray(item["roles"])
          ? (item["roles"] as unknown[]).map(String).join(", ")
          : "";
        var actions = el("div", "table-actions");
        var session = getSession();
        var selfUsername =
          session && session.member && session.member.username
            ? session.member.username
            : "";
        var isSelf = !!selfUsername && readString(item, "username") === selfUsername;
        if (isAdmin && !isSelf) {
          var suspend = buttonEl(
            readString(item, "status") === "ACTIVE" ? "Suspend" : "Reactivate",
            "button",
          );
          suspend.addEventListener("click", function () {
            var action =
              readString(item, "status") === "ACTIVE" ? "suspend" : "reactivate";
            post<unknown>(
              "/members/" + encodeURIComponent(readString(item, "id")) + "/" + action,
              {},
              function (postError) {
                if (postError) {
                  setNotice(feedback, postError.message, "error");
                  return;
                }
                setNotice(feedback, "Member updated.", "success");
                loadMembers();
              },
            );
          });
          actions.appendChild(suspend);
          var edit = buttonEl("Roles", "button");
          edit.addEventListener("click", function () {
            selectedMemberId = readString(item, "id");
            selectedMemberName = readString(item, "username");
            selectedMemberRoles = Array.isArray(item["roles"])
              ? (item["roles"] as unknown[]).map(String)
              : [];
            loadMembers();
          });
          actions.appendChild(edit);

          var memberIdValue = readString(item, "id");
          var memberNameValue = readString(item, "username");
          if (item["is_system"] !== true) {
            var resetPassword = buttonEl("Reset password", "button");
            resetPassword.addEventListener("click", function () {
              confirmAction(
                {
                  title: "Reset password for " + memberNameValue,
                  details: [
                    "A temporary password will be shown once.",
                    "Existing sessions end.",
                    "MFA will be cleared so the member can set up a new authenticator.",
                  ],
                  confirmLabel: "Reset password and MFA",
                  tone: "danger",
                },
                function () {
                  post<unknown>(
                    "/members/" +
                      encodeURIComponent(memberIdValue) +
                      "/password-reset",
                    { reset_mfa: true },
                    function (resetError, data) {
                      if (resetError) {
                        setNotice(feedback, resetError.message, "error");
                        return;
                      }
                      var payload = asRecord(data) || {};
                      var temporaryPassword = readString(
                        payload,
                        "temporary_password",
                      );
                      if (!temporaryPassword) {
                        setNotice(
                          feedback,
                          "The password was reset, but no temporary password was returned. Reset again to get a new one.",
                          "error",
                        );
                        loadMembers();
                        return;
                      }
                      setNotice(feedback, "", "muted");
                      passwordResetResult = {
                        username:
                          readString(payload, "username") || memberNameValue,
                        temporaryPassword: temporaryPassword,
                      };
                      loadMembers();
                    },
                  );
                },
              );
            });
            actions.appendChild(resetPassword);
          }

          var revoke = buttonEl("Revoke sessions", "button");
          revoke.addEventListener("click", function () {
            confirmAction(
              {
                title: "Revoke sessions for " + memberNameValue + "?",
                message:
                  "Every active session for this member will be signed out.",
                details: ["They can sign in again with their current password."],
                confirmLabel: "Revoke sessions",
                tone: "danger",
              },
              function () {
                revoke.disabled = true;
                post<unknown>(
                  "/members/" +
                    encodeURIComponent(memberIdValue) +
                    "/revoke-sessions",
                  {},
                  function (revokeError) {
                    revoke.disabled = false;
                    if (revokeError) {
                      setNotice(feedback, revokeError.message, "error");
                      return;
                    }
                    setNotice(feedback, "Member sessions revoked.", "success");
                  },
                );
              },
            );
          });
          actions.appendChild(revoke);

          var anonymize = buttonEl("Anonymize", "button", "button-danger");
          anonymize.addEventListener("click", function () {
            promptForText(
              {
                title: "Anonymize " + memberNameValue + "?",
                message:
                  "This permanently removes personal details from the account and cannot be undone.",
                fields: [
                  {
                    name: "confirmation",
                    label: "Type ANONYMIZE to confirm",
                    type: "text",
                    required: true,
                    autocomplete: "off",
                  },
                ],
                confirmLabel: "Anonymize member",
                tone: "danger",
              },
              function (confirmation) {
                if (confirmation !== "ANONYMIZE") {
                  return;
                }
                anonymize.disabled = true;
                post<unknown>(
                  "/members/" +
                    encodeURIComponent(memberIdValue) +
                    "/anonymize",
                  { confirmation: "ANONYMIZE" },
                  function (anonymizeError) {
                    anonymize.disabled = false;
                    if (anonymizeError) {
                      setNotice(feedback, anonymizeError.message, "error");
                      return;
                    }
                    setNotice(feedback, "Member anonymized.", "success");
                    loadMembers();
                  },
                );
              },
            );
          });
          actions.appendChild(anonymize);
        }
        if (isAdmin && isSelf) {
          actions.appendChild(paragraph("Current account", "muted small"));
        }
        rows.push([
          readString(item, "username"),
          readString(item, "display_name"),
          humanize(readString(item, "status")),
          item["mfa_enabled"] === true ? "on" : "off",
          roles,
          actions,
        ]);
      });
      listBody.appendChild(
        wrapTable(
          tableEl(
            ["Username", "Name", "Status", "MFA", "Roles", "Actions"],
            rows,
          ),
        ),
      );
      if (selectedMemberId) {
        listBody.appendChild(
          roleEditor(
            selectedMemberId,
            selectedMemberName,
            selectedMemberRoles,
            function () {
              selectedMemberId = "";
              loadMembers();
            },
            feedback,
          ),
        );
      }
    });
  }

  var settingFields: Array<[string, string, number]> = [
    ["procurement_budget_usd_cents", "Procurement budget (USD cents)", 0],
    ["index_window_days", "Index window (days)", 1],
    ["index_min_trades", "Index minimum trades", 1],
    ["index_min_categories", "Index minimum categories", 1],
    ["index_min_members", "Index minimum members", 1],
    ["quorum_bps", "Quorum (bps)", 1],
    ["issuance_threshold_bps", "Issuance threshold (bps)", 1],
    ["extraordinary_threshold_bps", "Extraordinary threshold (bps)", 1],
    ["retirement_threshold_bps", "Retirement threshold (bps)", 1],
    ["xp_rate_milli", "XP rate (milli)", 1],
  ];

  function loadSettings(): void {
    clearChildren(body);
    showLoading(body, "Loading settings...");
    get<unknown>("/admin/settings", function (error, data) {
      clearChildren(body);
      if (error) {
        setNotice(feedback, error.message, "error");
        return;
      }
      var settings = asRecord(data) || {};
      var panel = el("div", "panel");
      panel.appendChild(heading("Organization settings", 2));
      panel.appendChild(
        paragraph(
          "Changes are audited and require a verified second factor.",
          "muted small",
        ),
      );
      var inputs: Record<string, HTMLInputElement> = {};
      settingFields.forEach(function (field) {
        var input = inputEl(field[0], "number", String(readNumber(settings, field[0])));
        input.min = String(field[2]);
        inputs[field[0]] = input;
        panel.appendChild(formField(field[1], input));
      });
      var save = buttonEl("Save settings", "button");
      save.disabled = !isAdmin;
      save.addEventListener("click", function () {
        var bodyValue: Record<string, number> = {};
        settingFields.forEach(function (field) {
          var control = inputs[field[0]];
          if (control) {
            bodyValue[field[0]] = Number(control.value);
          }
        });
        save.disabled = true;
        put<unknown>("/admin/settings", bodyValue, function (putError) {
          save.disabled = false;
          if (putError) {
            setNotice(feedback, putError.message, "error");
            return;
          }
          setNotice(feedback, "Settings saved.", "success");
        });
      });
      panel.appendChild(save);
      body.appendChild(panel);
    });
  }

  function loadAudit(): void {
    clearChildren(body);
    showLoading(body, "Loading audit trail...");
    get<unknown>("/admin/audit?limit=100", function (error, data) {
      clearChildren(body);
      if (error) {
        setNotice(feedback, error.message, "error");
        return;
      }
      var items = Array.isArray(data) ? (data as unknown[]) : [];
      var panel = el("div", "panel");
      panel.appendChild(heading("Audit trail", 2));
      var refresh = buttonEl("Refresh", "button");
      refresh.addEventListener("click", function () {
        loadAudit();
      });
      panel.appendChild(refresh);
      var rows: Array<Array<Node | string>> = [];
      items.forEach(function (raw) {
        var item = asRecord(raw) || {};
        var details = el("div", "audit-event");
        details.appendChild(paragraph(humanize(readString(item, "event_type"))));
        var payload = item["payload"];
        if (payload && typeof payload === "object") {
          var text = jsonText(payload);
          if (text.length > 160) {
            text = text.substring(0, 160) + "...";
          }
          details.appendChild(paragraph(text, "muted small"));
        }
        rows.push([
          formatUtc(readString(item, "created_at")),
          readString(item, "actor_username") || "system",
          details,
          readString(item, "reference_type") +
            (readString(item, "reference_id")
              ? " #" + readString(item, "reference_id")
              : ""),
        ]);
      });
      panel.appendChild(
        wrapTable(tableEl(["When", "Actor", "Event", "Reference"], rows)),
      );
      body.appendChild(panel);
    });
  }

  function setTab(name: string): void {
    clearChildren(body);
    passwordResetResult = null;
    setNotice(feedback, "", "muted");
    var names: Array<[string, string]> = [
      ["overview", "Overview"],
      ["features", "Features"],
      ["members", "Members"],
      ["settings", "Settings"],
      ["audit", "Audit"],
      ["operations", "Operations"],
    ];
    var tabs: TabItem[] = [];
    names.forEach(function (pair) {
      if (pair[0] !== "operations" && !canControlPlane) {
        return;
      }
      tabs.push({ id: pair[0], label: pair[1] });
    });
    renderTabs(tabBar, body, "admin", tabs, name, setTab);
    if (name === "overview" && canControlPlane) {
      loadOverview();
    } else if (name === "features" && canControlPlane) {
      loadFeatures();
    } else if (name === "members" && canControlPlane) {
      loadMembers();
    } else if (name === "settings" && canControlPlane) {
      loadSettings();
    } else if (name === "audit" && canControlPlane) {
      loadAudit();
    } else {
      renderAdminOperations(body);
    }
  }

  setTab(canControlPlane ? "overview" : "operations");
}
