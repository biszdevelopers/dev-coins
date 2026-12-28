import { generateIdempotencyKey, get, post, withQuery } from "../core/api-client";
import type { ApiError } from "../core/api-client";
import {
  alertBox,
  appendAll,
  buttonEl,
  clearChildren,
  el,
  formField,
  heading,
  inputEl,
  linkEl,
  paragraph,
  setHidden,
  setNotice,
  showEmpty,
  showLoading,
  tableEl,
  textAreaEl,
  wrapTable,
} from "../core/dom";
import { confirmAction } from "../core/dialogs";
import {
  addPasswordVisibilityToggles,
  normalizeOneTimeCode,
  safeNextPath,
} from "../core/forms";
import { formatDc, formatUtc, humanize, toNumber } from "../core/format";
import { isRecord } from "../core/json";
import type {
  DisclosureList,
  Transaction,
  TransactionList,
  Wallet,
  WalletList,
} from "../core/models";
import { parseDc, readField, requireText } from "../core/validation";

function mfaRequired(error: ApiError | null, data: unknown): boolean {
  if (isRecord(data) && data["mfa_required"] === true) {
    return true;
  }
  if (!error) {
    return false;
  }
  if (error.code.toUpperCase().indexOf("MFA") !== -1) {
    return true;
  }
  if (isRecord(error.details) && error.details["mfa_required"] === true) {
    return true;
  }
  return false;
}

export function initLoginPage(): void {
  var form = document.getElementById("login-form") as HTMLFormElement | null;
  var usernameInput = document.getElementById("username") as HTMLInputElement | null;
  var organizationInput = document.getElementById("organization") as HTMLInputElement | null;
  var passwordInput = document.getElementById("password") as HTMLInputElement | null;
  var mfaInput = document.getElementById("mfa-code") as HTMLInputElement | null;
  var mfaRow = document.getElementById("mfa-row");
  var submit = document.getElementById("login-submit") as HTMLButtonElement | null;
  var alert = document.getElementById("login-alert");
  var notice = document.getElementById("login-notice");

  if (
    !form ||
    !usernameInput ||
    !organizationInput ||
    !passwordInput ||
    !mfaInput ||
    !mfaRow ||
    !submit
  ) {
    return;
  }

  var formEl: HTMLFormElement = form;
  var usernameEl: HTMLInputElement = usernameInput;
  var organizationEl: HTMLInputElement = organizationInput;
  var passwordEl: HTMLInputElement = passwordInput;
  var mfaEl: HTMLInputElement = mfaInput;
  var mfaRowEl: HTMLElement = mfaRow;
  var submitEl: HTMLButtonElement = submit;

  addPasswordVisibilityToggles(document);
  var organizationDetails = document.getElementById("organization-details");
  if (notice && window.location.search.indexOf("expired=1") !== -1) {
    notice.textContent = "Your session expired or you need to sign in. Sign in again to continue.";
    setHidden(notice, false);
  }
  var nextPath = safeNextPath(window.location.search);
  var nextDestination = nextPath || "index.html";

  function showAlert(message: string): void {
    if (!alert) {
      return;
    }
    alert.textContent = message;
    setHidden(alert, false);
  }

  function revealMfa(): void {
    setHidden(mfaRowEl, false);
    mfaEl.value = "";
    mfaEl.focus();
  }

  formEl.addEventListener("submit", function (event) {
    event.preventDefault();
    if (alert) {
      setHidden(alert, true);
    }

    var username = usernameEl.value.trim();
    var organization = organizationEl.value.trim();
    var password = passwordEl.value;
    if (!username) {
      showAlert("Enter your username.");
      usernameEl.focus();
      return;
    }
    if (!password) {
      showAlert("Enter your password.");
      passwordEl.focus();
      return;
    }
    var mfaVisible = !mfaRowEl.hasAttribute("hidden");
    var code = mfaEl.value.trim();
    if (mfaVisible && !code) {
      showAlert("Enter the code from your authenticator app.");
      mfaEl.focus();
      return;
    }

    var body: { [key: string]: unknown } = { username: username, password: password };
    if (organization) {
      body["organization_slug"] = organization;
    }
    if (mfaVisible) {
      body["code"] = code;
    }

    var originalLabel = submitEl.textContent;
    submitEl.disabled = true;
    submitEl.textContent = "Signing in...";

    post<unknown>(
      "/auth/login",
      body,
      function (error, data) {
        submitEl.disabled = false;
        submitEl.textContent = originalLabel;
        if (error) {
          if (error.code === "ORGANIZATION_REQUIRED") {
            if (organizationDetails) {
              organizationDetails.setAttribute("open", "open");
            }
            showAlert("Enter the organization or classroom slug, then sign in again.");
            organizationEl.focus();
            return;
          }
          if (mfaRequired(error, null)) {
            revealMfa();
            showAlert("Enter the authenticator code and sign in again.");
            return;
          }
          if (error.code === "INVALID_CREDENTIALS" || error.status === 401) {
            showAlert(
              mfaVisible
                ? "Invalid username, password, or authenticator code."
                : "Invalid username or password.",
            );
            if (mfaVisible) {
              mfaEl.focus();
            } else {
              passwordEl.focus();
            }
            return;
          }
          showAlert(error.message);
          return;
        }
        if (mfaRequired(null, data)) {
          revealMfa();
          showAlert("Enter the authenticator code and sign in again.");
          return;
        }
        if (!isRecord(data) || !data["member"]) {
          showAlert("Sign in failed. The server response was invalid.");
          return;
        }
        var member = isRecord(data["member"]) ? data["member"] : {};
        if (member["password_change_required"] === true) {
          try {
            if (window.sessionStorage) {
              window.sessionStorage.setItem("dcms.nextAfterPasswordChange", nextPath);
            }
          } catch (error) {
            void error;
          }
          window.location.href = "index.html";
          return;
        }
        window.location.href = nextDestination;
      },
      { suppressUnauthorized: true },
    );
  });

  if (window.innerWidth > 760) {
    usernameEl.focus();
  }

  var registerForm = document.getElementById("register-form") as HTMLFormElement | null;
  var registerToken = document.getElementById("register-token") as HTMLInputElement | null;
  var registerUsername = document.getElementById("register-username") as HTMLInputElement | null;
  var registerDisplay = document.getElementById("register-display-name") as HTMLInputElement | null;
  var registerPassword = document.getElementById("register-password") as HTMLInputElement | null;
  var registerConfirm = document.getElementById("register-confirm") as HTMLInputElement | null;
  var registerSubmit = document.getElementById("register-submit") as HTMLButtonElement | null;
  var registerAlert = document.getElementById("register-alert");
  var registerNotice = document.getElementById("register-notice");

  if (
    registerForm &&
    registerToken &&
    registerUsername &&
    registerDisplay &&
    registerPassword &&
    registerConfirm &&
    registerSubmit
  ) {
    var registerFormEl: HTMLFormElement = registerForm;
    var registerTokenEl: HTMLInputElement = registerToken;
    var registerUsernameEl: HTMLInputElement = registerUsername;
    var registerDisplayEl: HTMLInputElement = registerDisplay;
    var registerPasswordEl: HTMLInputElement = registerPassword;
    var registerConfirmEl: HTMLInputElement = registerConfirm;
    var registerSubmitEl: HTMLButtonElement = registerSubmit;

    registerFormEl.addEventListener("submit", function (event) {
      event.preventDefault();
      if (registerAlert) {
        setHidden(registerAlert, true);
      }
      if (registerNotice) {
        setHidden(registerNotice, true);
      }
      var token = normalizeOneTimeCode(registerTokenEl.value);
      var username = registerUsernameEl.value.trim().toLowerCase();
      var displayName = registerDisplayEl.value.trim();
      var password = registerPasswordEl.value;
      var confirm = registerConfirmEl.value;
      if (!/^[0-9a-f]{64}$/.test(token)) {
        registerFail(registerAlert, "Enter the 64-character invitation code.");
        registerTokenEl.focus();
        return;
      }
      if (!/^[a-z0-9_.-]{3,40}$/.test(username)) {
        registerFail(
          registerAlert,
          "Use 3-40 characters: a-z, 0-9, underscore, dot, or dash.",
        );
        registerUsernameEl.focus();
        return;
      }
      if (!displayName) {
        registerFail(registerAlert, "Enter a display name.");
        registerDisplayEl.focus();
        return;
      }
      if (password.length < 12) {
        registerFail(registerAlert, "The password must be at least 12 characters.");
        registerPasswordEl.focus();
        return;
      }
      if (password !== confirm) {
        registerFail(registerAlert, "The passwords do not match.");
        registerConfirmEl.focus();
        return;
      }

      var originalLabel = registerSubmitEl.textContent;
      registerSubmitEl.disabled = true;
      registerSubmitEl.textContent = "Creating account...";
      post<unknown>(
        "/auth/register",
        {
          token: token,
          username: username,
          display_name: displayName,
          password: password,
        },
        function (error) {
          registerSubmitEl.disabled = false;
          registerSubmitEl.textContent = originalLabel;
          if (error) {
            registerFail(registerAlert, error.message);
            return;
          }
          registerFormEl.reset();
          usernameEl.value = username;
          passwordEl.value = "";
          if (registerNotice) {
            registerNotice.textContent =
              "Your account is ready. Sign in with the username and password you chose.";
            setHidden(registerNotice, false);
          }
          passwordEl.focus();
        },
        { suppressUnauthorized: true },
      );
    });
  }

  var recoverForm = document.getElementById("recover-form") as HTMLFormElement | null;
  var recoverToken = document.getElementById("recover-token") as HTMLInputElement | null;
  var recoverPassword = document.getElementById("recover-password") as HTMLInputElement | null;
  var recoverConfirm = document.getElementById("recover-confirm") as HTMLInputElement | null;
  var recoverSubmit = document.getElementById("recover-submit") as HTMLButtonElement | null;
  var recoverAlert = document.getElementById("recover-alert");
  var recoverNotice = document.getElementById("recover-notice");

  if (
    recoverForm &&
    recoverToken &&
    recoverPassword &&
    recoverConfirm &&
    recoverSubmit
  ) {
    var recoverFormEl: HTMLFormElement = recoverForm;
    var recoverTokenEl: HTMLInputElement = recoverToken;
    var recoverPasswordEl: HTMLInputElement = recoverPassword;
    var recoverConfirmEl: HTMLInputElement = recoverConfirm;
    var recoverSubmitEl: HTMLButtonElement = recoverSubmit;

    recoverFormEl.addEventListener("submit", function (event) {
      event.preventDefault();
      if (recoverAlert) {
        setHidden(recoverAlert, true);
      }
      if (recoverNotice) {
        setHidden(recoverNotice, true);
      }
      var token = normalizeOneTimeCode(recoverTokenEl.value);
      var password = recoverPasswordEl.value;
      var confirm = recoverConfirmEl.value;
      if (!/^[0-9a-f]{64}$/.test(token)) {
        registerFail(recoverAlert, "Enter the 64-character recovery code.");
        recoverTokenEl.focus();
        return;
      }
      if (password.length < 12) {
        registerFail(recoverAlert, "The password must be at least 12 characters.");
        recoverPasswordEl.focus();
        return;
      }
      if (password !== confirm) {
        registerFail(recoverAlert, "The passwords do not match.");
        recoverConfirmEl.focus();
        return;
      }

      var originalLabel = recoverSubmitEl.textContent;
      recoverSubmitEl.disabled = true;
      recoverSubmitEl.textContent = "Resetting...";
      post<unknown>(
        "/auth/recover",
        { token: token, new_password: password },
        function (error, data) {
          recoverSubmitEl.disabled = false;
          recoverSubmitEl.textContent = originalLabel;
          if (error) {
            registerFail(recoverAlert, error.message);
            return;
          }
          recoverFormEl.reset();
          if (isRecord(data)) {
            usernameEl.value = String(data["username"] ? data["username"] : "");
          }
          passwordEl.value = "";
          if (recoverNotice) {
            recoverNotice.textContent =
              "Your password was reset. Sign in with the new password.";
            setHidden(recoverNotice, false);
          }
          passwordEl.focus();
        },
        { suppressUnauthorized: true },
      );
    });
  }
}

function registerFail(element: HTMLElement | null, message: string): void {
  if (!element) {
    return;
  }
  element.textContent = message;
  setHidden(element, false);
}

function transactionAmount(transaction: Transaction, walletId: string): number | null {
  var entries = transaction.entries ? transaction.entries : [];
  var index: number;
  for (index = 0; index < entries.length; index += 1) {
    var entry = entries[index];
    if (entry && entry.wallet_id === walletId) {
      return toNumber(entry.amount);
    }
  }
  return null;
}

function renderTransactions(container: HTMLElement, data: TransactionList, walletId: string): void {
  clearChildren(container);
  var items = data.items ? data.items : [];
  if (items.length === 0) {
    showEmpty(container, "No transactions yet.");
    return;
  }
  var rows: string[][] = [];
  var index: number;
  for (index = 0; index < items.length; index += 1) {
    var transaction = items[index];
    if (!transaction) {
      continue;
    }
    var amount = transactionAmount(transaction, walletId);
    rows.push([
      formatUtc(transaction.created_at),
      humanize(transaction.kind ? transaction.kind : ""),
      transaction.description ? transaction.description : "\u2014",
      amount === null ? "\u2014" : formatDc(amount),
    ]);
  }
  container.appendChild(
    wrapTable(tableEl(["Date", "Type", "Description", "Amount"], rows)),
  );
  var total = typeof data.total === "undefined" ? items.length : toNumber(data.total);
  container.appendChild(
    paragraph(
      "Showing " + items.length + " of " + total + " transactions.",
      "muted small",
    ),
  );
}

export function renderDashboard(container: HTMLElement): void {
  container.appendChild(heading("Dashboard", 1));
  container.appendChild(
    paragraph("Your member wallet, recent ledger activity, and direct transfers.", "muted"),
  );

  var sectionError = alertBox();
  container.appendChild(sectionError);

  var quickPanel = el("div", "panel quick-panel");
  quickPanel.appendChild(heading("Start here", 2));
  quickPanel.appendChild(
    paragraph(
      "Choose what you want to do. Each link opens the right screen, and the guide explains the steps.",
      "muted",
    ),
  );
  var quickLinks = el("div", "quick-links");
  var quickItems: Array<[string, string, string]> = [
    ["#wallet", "Check my DC and XP", "See balances and recent wallet entries."],
    ["#bounties", "Find work to earn DC", "Browse open bounties and submit completed work."],
    ["#markets", "Buy or sell items", "Place a market order or review your holdings."],
    ["/guide/dashboard.html", "Open the guide", "See step-by-step help with pictures and videos."],
  ];
  var quickIndex: number;
  for (quickIndex = 0; quickIndex < quickItems.length; quickIndex += 1) {
    var quickItem = quickItems[quickIndex];
    if (!quickItem) {
      continue;
    }
    var quickLink = linkEl(quickItem[0], quickItem[1]);
    quickLink.className = "quick-link";
    if (quickItem[0].indexOf("/guide/") === 0) {
      quickLink.setAttribute("target", "_blank");
      quickLink.setAttribute("rel", "noopener");
    }
    var quickHint = paragraph(quickItem[2], "hint");
    var quickCard = el("div", "quick-card");
    quickCard.appendChild(quickLink);
    quickCard.appendChild(quickHint);
    quickLinks.appendChild(quickCard);
  }
  quickPanel.appendChild(quickLinks);
  container.appendChild(quickPanel);

  var summaryPanel = el("div", "panel");
  summaryPanel.appendChild(heading("Wallets", 2));
  var summaryBody = el("div");
  summaryPanel.appendChild(summaryBody);
  container.appendChild(summaryPanel);

  var split = el("div", "split dashboard-split");

  var transferPanel = el("div", "panel");
  transferPanel.appendChild(heading("Send DC", 2));

  var transferFeedback = alertBox();
  transferPanel.appendChild(transferFeedback);

  var transferForm = document.createElement("form");
  transferForm.setAttribute("novalidate", "novalidate");

  var recipientInput = inputEl("recipient_username", "text");
  recipientInput.setAttribute("autocomplete", "off");
  var amountInput = inputEl("amount", "text");
  amountInput.setAttribute("inputmode", "decimal");
  var descriptionInput = inputEl("description", "text");
  descriptionInput.setAttribute("maxlength", "200");

  var transferButton = buttonEl("Send DC", "submit", "button-primary");
  transferForm.appendChild(formField("Recipient username", recipientInput));
  transferForm.appendChild(formField("Amount", amountInput, "DC amount, for example 125.50."));
  transferForm.appendChild(
    formField("Description", descriptionInput, "Optional. Shown on the ledger."),
  );
  transferForm.appendChild(transferButton);
  transferPanel.appendChild(transferForm);

  var activityPanel = el("div", "panel last");
  activityPanel.appendChild(heading("Recent activity", 2));
  var refreshButton = buttonEl("Refresh", "button");
  refreshButton.className = "small";
  var activityToolbar = el("div", "toolbar");
  activityToolbar.appendChild(refreshButton);
  activityPanel.appendChild(activityToolbar);
  var activityBody = el("div");
  activityPanel.appendChild(activityBody);

  appendAll(split, [transferPanel, activityPanel]);
  container.appendChild(split);

  var disclosuresPanel = el("div", "panel");
  disclosuresPanel.appendChild(heading("Disclosures", 2));
  disclosuresPanel.appendChild(
    paragraph("Published organizational and financial disclosures.", "muted small"),
  );
  var disclosuresBody = el("div");
  disclosuresPanel.appendChild(disclosuresBody);
  container.appendChild(disclosuresPanel);

  var complaintPanel = el("div", "panel");
  complaintPanel.appendChild(heading("File a complaint", 2));
  complaintPanel.appendChild(
    paragraph(
      "Complaints are visible only to administrators, evaluators, and auditors. You will see a reference number after submitting.",
      "muted small",
    ),
  );
  var complaintFeedback = alertBox();
  var complaintForm = document.createElement("form");
  complaintForm.setAttribute("novalidate", "novalidate");
  var complaintSubject = inputEl("subject", "text");
  var complaintBody = textAreaEl("body", 5);
  var complaintSubmit = buttonEl("Submit complaint", "submit", "button-primary");
  complaintForm.appendChild(formField("Subject", complaintSubject));
  complaintForm.appendChild(formField("Complaint", complaintBody));
  complaintForm.appendChild(complaintSubmit);
  complaintPanel.appendChild(complaintFeedback);
  complaintPanel.appendChild(complaintForm);
  container.appendChild(complaintPanel);

  function loadDisclosures(): void {
    showLoading(disclosuresBody, "Loading disclosures...");
    get<DisclosureList>("/disclosures", function (error, data) {
      if (error) {
        showEmpty(disclosuresBody, "Could not load disclosures: " + error.message);
        return;
      }
      var items = data && data.items ? data.items : [];
      clearChildren(disclosuresBody);
      if (items.length === 0) {
        disclosuresBody.appendChild(paragraph("No disclosures have been published.", "muted"));
        return;
      }
      var index: number;
      for (index = 0; index < items.length; index += 1) {
        var item = items[index];
        if (!item) {
          continue;
        }
        var block = el("div", "report-block");
        block.appendChild(heading(item.title ? item.title : "Disclosure", 3));
        var versionText = typeof item.version !== "undefined" ? String(item.version) : "\u2014";
        var meta = "Version " + versionText + " | Effective " + formatUtc(item.effective_at);
        block.appendChild(paragraph(meta, "muted small"));
        block.appendChild(paragraph(item.body ? item.body : "\u2014", "pre-wrap"));
        disclosuresBody.appendChild(block);
      }
    });
  }

  loadDisclosures();

  complaintForm.addEventListener("submit", function (event) {
    event.preventDefault();
    setNotice(complaintFeedback, "", "error");
    var subject = readField(complaintForm, "subject").trim();
    var body = readField(complaintForm, "body");
    var subjectError = requireText(subject, "a subject", 200);
    if (subjectError) {
      setNotice(complaintFeedback, subjectError, "error");
      complaintSubject.focus();
      return;
    }
    var bodyError = requireText(body, "complaint details", 20000);
    if (bodyError) {
      setNotice(complaintFeedback, bodyError, "error");
      complaintBody.focus();
      return;
    }

    var originalLabel = complaintSubmit.textContent;
    complaintSubmit.disabled = true;
    complaintSubmit.textContent = "Submitting...";
    post<{ id?: string; status?: string }>(
      "/complaints",
      { subject: subject, body: body },
      function (error, data) {
        complaintSubmit.disabled = false;
        complaintSubmit.textContent = originalLabel;
        if (error) {
          setNotice(complaintFeedback, error.message, "error");
          return;
        }
        var confirmation = "Complaint filed.";
        if (data && data.id) {
          confirmation += " Reference: " + data.id + ".";
        }
        if (data && data.status) {
          confirmation += " Status: " + humanize(data.status) + ".";
        }
        setNotice(complaintFeedback, confirmation, "success");
        complaintForm.reset();
      },
    );
  });

  function loadTransactions(walletId: string): void {
    showLoading(activityBody, "Loading recent transactions...");
    get<TransactionList>(
      withQuery("/wallets/" + encodeURIComponent(walletId) + "/transactions", [
        ["limit", 10],
        ["offset", 0],
      ]),
      function (error, data) {
        if (error) {
          setNotice(sectionError, error.message, "error");
          showEmpty(activityBody, "Could not load recent transactions.");
          return;
        }
        if (!data) {
          showEmpty(activityBody, "No transactions yet.");
          return;
        }
        renderTransactions(activityBody, data, walletId);
      },
    );
  }

  function renderWallets(wallets: Wallet[], total: number): void {
    clearChildren(summaryBody);
    if (wallets.length === 0) {
      showEmpty(summaryBody, "No wallets are available for this member.");
      showEmpty(activityBody, "No transactions yet.");
      return;
    }
    summaryBody.appendChild(paragraph("Total balance: " + formatDc(total), "balance"));
    var rows: string[][] = [];
    var index: number;
    var transactionWallet: Wallet | null = null;
    for (index = 0; index < wallets.length; index += 1) {
      var wallet = wallets[index];
      if (!wallet) {
        continue;
      }
      rows.push([humanize(wallet.kind), formatDc(wallet.balance)]);
      if (!transactionWallet || wallet.kind === "MEMBER") {
        transactionWallet = wallet;
      }
    }
    summaryBody.appendChild(wrapTable(tableEl(["Wallet", "Balance"], rows)));
    if (transactionWallet) {
      loadTransactions(transactionWallet.id);
    } else {
      showEmpty(activityBody, "No transactions yet.");
    }
  }

  function loadWallets(): void {
    showLoading(summaryBody, "Loading wallets...");
    showLoading(activityBody, "Loading recent transactions...");
    get<WalletList>("/wallets", function (error, data) {
      if (error) {
        setNotice(sectionError, error.message, "error");
        showEmpty(summaryBody, "Could not load wallets.");
        showEmpty(activityBody, "Could not load recent transactions.");
        return;
      }
      if (!data || !data.items) {
        showEmpty(summaryBody, "No wallets are available for this member.");
        showEmpty(activityBody, "No transactions yet.");
        return;
      }
      var computedTotal = 0;
      var index: number;
      for (index = 0; index < data.items.length; index += 1) {
        var wallet = data.items[index];
        if (wallet) {
          computedTotal += toNumber(wallet.balance);
        }
      }
      var total = typeof data.total === "undefined" ? computedTotal : toNumber(data.total);
      renderWallets(data.items, total);
    });
  }

  refreshButton.addEventListener("click", function () {
    loadWallets();
  });

  transferForm.addEventListener("submit", function (event) {
    event.preventDefault();
    setNotice(transferFeedback, "", "error");
    var recipient = readField(transferForm, "recipient_username").trim();
    var amountText = readField(transferForm, "amount");
    var description = readField(transferForm, "description").trim();

    var recipientError = requireText(recipient, "a recipient username", 100);
    if (recipientError) {
      setNotice(transferFeedback, recipientError, "error");
      recipientInput.focus();
      return;
    }
    var parsed = parseDc(amountText, false);
    if (!parsed.ok) {
      setNotice(transferFeedback, parsed.message, "error");
      amountInput.focus();
      return;
    }
    var transferAmount = parsed.value;
    if (description.length > 200) {
      setNotice(transferFeedback, "Description must be 200 characters or fewer.", "error");
      descriptionInput.focus();
      return;
    }

    confirmAction(
      {
        title: "Send DC",
        message: "Check the details before sending. Transfers cannot be undone.",
        details: [
          "Recipient: " + recipient,
          "Amount: " + formatDc(transferAmount) +
            (description ? " | Note: " + description : ""),
        ],
        confirmLabel: "Send " + formatDc(transferAmount),
        cancelLabel: "Go back",
      },
      function () {
        var originalLabel = transferButton.textContent;
        transferButton.disabled = true;
        transferButton.textContent = "Sending...";

        post<{ transaction_id?: string; amount?: number; recipient_username?: string }>(
          "/transfers",
          {
            recipient_username: recipient,
            amount: transferAmount,
            description: description,
          },
          function (error, data) {
            transferButton.disabled = false;
            transferButton.textContent = originalLabel;
            if (error) {
              setNotice(transferFeedback, error.message, "error");
              return;
            }
            var confirmation = "Sent " + formatDc(transferAmount) + " to " + recipient + ".";
            if (data && data.transaction_id) {
              confirmation += " Transaction ID: " + data.transaction_id + ".";
            }
            setNotice(transferFeedback, confirmation, "success");
            transferForm.reset();
            loadWallets();
          },
          { idempotencyKey: generateIdempotencyKey() },
        );
      },
    );
  });

  loadWallets();
}
