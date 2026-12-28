import { generateIdempotencyKey, get, post, withQuery } from "../core/api-client";
import type { ApiError } from "../core/api-client";
import { featureEnabled } from "../core/application";
import {
  alertBox,
  buttonEl,
  clearChildren,
  el,
  formField,
  heading,
  inputEl,
  paragraph,
  setNotice,
  showEmpty,
  showError,
  showLoading,
  tableEl,
  wrapTable,
} from "../core/dom";
import {
  formatDc,
  formatInteger,
  formatUtc,
  humanize,
  toNumber,
} from "../core/format";
import { isRecord, readString } from "../core/json";
import { parseDc, readField } from "../core/validation";

interface XpSummary {
  earned: number;
  deterministic: number;
  spendable: number;
  pull_eligible: number;
  verified: number;
  level: number;
  next_level_xp: number;
  rate_milli: number;
  xp_per_dc: number;
  vouchers: number;
  fragments: number;
  ordinary_pulls: number;
}

interface XpEvent {
  id: number;
  earned_delta: number;
  deterministic_delta: number;
  kind: string;
  description: string;
  created_at: string;
}

interface Quote {
  rate_milli: number;
  xp_per_dc: number;
  dc_amount: number;
  xp_amount: number | null;
  deterministic: number;
  deterministic_after: number | null;
}

function asNumber(value: unknown): number {
  return typeof value === "number" || typeof value === "string"
    ? toNumber(value)
    : 0;
}

function parseSummary(data: unknown): XpSummary | null {
  if (!isRecord(data)) {
    return null;
  }
  return {
    earned: asNumber(data["earned"]),
    deterministic: asNumber(data["deterministic"]),
    spendable: asNumber(data["spendable"]),
    pull_eligible: asNumber(data["pull_eligible"]),
    verified: asNumber(data["verified"]),
    level: asNumber(data["level"]),
    next_level_xp: asNumber(data["next_level_xp"]),
    rate_milli: asNumber(data["rate_milli"]),
    xp_per_dc: asNumber(data["xp_per_dc"]),
    vouchers: asNumber(data["vouchers"]),
    fragments: asNumber(data["fragments"]),
    ordinary_pulls: asNumber(data["ordinary_pulls"]),
  };
}

function parseQuote(data: unknown): Quote | null {
  if (!isRecord(data)) {
    return null;
  }
  var xp = data["xp_amount"];
  var after = data["deterministic_after"];
  return {
    rate_milli: asNumber(data["rate_milli"]),
    xp_per_dc: asNumber(data["xp_per_dc"]),
    dc_amount: asNumber(data["dc_amount"]),
    xp_amount:
      xp === null || typeof xp === "undefined" ? null : asNumber(xp),
    deterministic: asNumber(data["deterministic"]),
    deterministic_after:
      after === null || typeof after === "undefined" ? null : asNumber(after),
  };
}

function xpEventRows(items: XpEvent[]): string[][] {
  var rows: string[][] = [];
  var index: number;
  for (index = 0; index < items.length; index += 1) {
    var item = items[index];
    if (!item) {
      continue;
    }
    rows.push([
      formatUtc(item.created_at),
      humanize(item.kind ? item.kind : ""),
      item.description ? item.description : "\u2014",
      (item.earned_delta > 0 ? "+" : "") + formatInteger(item.earned_delta),
      (item.deterministic_delta > 0 ? "+" : "") +
        formatInteger(item.deterministic_delta),
    ]);
  }
  return rows;
}

export function renderWallet(container: HTMLElement): void {
  var xpEnabled = featureEnabled("profiles");
  container.appendChild(heading("Wallet", 1));
  container.appendChild(
    paragraph(
      xpEnabled
        ? "DC pays for physical goods and services. Earned XP funds randomized pulls. Deterministic-use XP funds direct purchases, crafting, and trading. Verified experience records learning and cannot be spent."
        : "DC pays for physical goods and services. The XP and profile features are currently disabled by an administrator.",
      "muted",
    ),
  );

  var sectionError = alertBox();
  container.appendChild(sectionError);

  var summaryPanel = el("div", "panel");
  summaryPanel.appendChild(heading("Balances", 2));
  var summaryBody = el("div");
  var dcLine = paragraph("Available balance: \u2014", "balance");
  summaryPanel.appendChild(summaryBody);
  container.appendChild(summaryPanel);

  var conversionPanel = el("div", "panel");
  conversionPanel.appendChild(heading("Convert DC to XP", 2));
  conversionPanel.appendChild(
    paragraph(
      "Conversion is one way: DC transfers to the Club Treasury and you receive deterministic-use XP at the published rate. XP never converts back to DC or cash, so only convert what you plan to spend.",
      "muted small",
    ),
  );
  var conversionFeedback = alertBox();
  conversionPanel.appendChild(conversionFeedback);
  var conversionForm = document.createElement("form");
  conversionForm.setAttribute("novalidate", "novalidate");
  var amountInput = inputEl("dc_amount", "text");
  amountInput.setAttribute("inputmode", "decimal");
  conversionForm.appendChild(
    formField(
      "DC amount",
      amountInput,
      "Whole DC only, for example 25. Get a quote to see how much XP you would receive before you confirm.",
    ),
  );
  var quoteButton = buttonEl("Get quote", "submit", "button-primary");
  conversionForm.appendChild(quoteButton);
  conversionPanel.appendChild(conversionForm);
  var quoteBody = el("div", "quote-panel");
  conversionPanel.appendChild(quoteBody);
  if (xpEnabled) {
    container.appendChild(conversionPanel);
  }

  var historyPanel = el("div", "panel");
  historyPanel.appendChild(heading("XP history", 2));
  var historyToolbar = el("div", "toolbar");
  var refreshButton = buttonEl("Refresh", "button");
  refreshButton.className = "small";
  historyToolbar.appendChild(refreshButton);
  historyPanel.appendChild(historyToolbar);
  var historyBody = el("div");
  historyPanel.appendChild(historyBody);
  if (xpEnabled) {
    container.appendChild(historyPanel);
  }

  var pendingQuote: Quote | null = null;

  function renderSummary(summary: XpSummary): void {
    clearChildren(summaryBody);
    var rows: string[][] = [
      ["Earned XP", formatInteger(summary.earned)],
      ["Deterministic-use XP", formatInteger(summary.deterministic)],
      ["Total spendable XP", formatInteger(summary.spendable)],
      ["Pull-eligible earned XP", formatInteger(summary.pull_eligible)],
      ["Verified experience", formatInteger(summary.verified)],
      ["Verified level", formatInteger(summary.level)],
      ["Next level at", formatInteger(summary.next_level_xp) + " verified XP"],
      ["Archive Fragments", formatInteger(summary.fragments)],
      ["Selection vouchers", formatInteger(summary.vouchers)],
      ["Ordinary pulls completed", formatInteger(summary.ordinary_pulls)],
      [
        "Current conversion rate",
        (summary.xp_per_dc ? summary.xp_per_dc.toFixed(3) : "0") + " XP per DC",
      ],
    ];
    summaryBody.appendChild(dcLine);
    summaryBody.appendChild(
      wrapTable(tableEl(["XP resource", "Balance"], rows, "wallet-table")),
    );
  }

  function loadDcBalance(): void {
    get<unknown>("/wallets", function (error, data) {
      if (error || !isRecord(data) || !Array.isArray(data["items"])) {
        dcLine.textContent = "Available balance: unavailable. Use Refresh to try again.";
        return;
      }
      var total = asNumber(data["total"]);
      dcLine.textContent = "Available balance: " + formatDc(total);
    });
  }

  function renderDcOnly(): void {
    clearChildren(summaryBody);
    summaryBody.appendChild(dcLine);
  }

  function loadSummary(): void {
    if (!xpEnabled) {
      renderDcOnly();
      return;
    }
    showLoading(summaryBody, "Loading balances...");
    get<unknown>("/xp", function (error, data) {
      if (error) {
        setNotice(sectionError, error.message, "error");
        showError(
          summaryBody,
          "Could not load XP balances.",
          function () {
            setNotice(sectionError, "", "error");
            loadSummary();
          },
          "/guide/wallet.html",
        );
        return;
      }
      var summary = parseSummary(data);
      if (!summary) {
        showEmpty(summaryBody, "No XP balances are available.");
        return;
      }
      renderSummary(summary);
    });
  }

  function loadHistory(): void {
    if (!xpEnabled) {
      return;
    }
    showLoading(historyBody, "Loading XP history...");
    get<unknown>(
      withQuery("/xp/history", [
        ["limit", 30],
        ["offset", 0],
      ]),
      function (error, data) {
        if (error) {
          setNotice(sectionError, error.message, "error");
          showError(
            historyBody,
            "Could not load XP history.",
            function () {
              setNotice(sectionError, "", "error");
              loadHistory();
            },
            "/guide/wallet.html",
          );
          return;
        }
        var items: XpEvent[] = [];
        if (isRecord(data) && Array.isArray(data["items"])) {
          var source = data["items"] as unknown[];
          var index: number;
          for (index = 0; index < source.length; index += 1) {
            var raw = source[index];
            if (!isRecord(raw)) {
              continue;
            }
            items.push({
              id: asNumber(raw["id"]),
              earned_delta: asNumber(raw["earned_delta"]),
              deterministic_delta: asNumber(raw["deterministic_delta"]),
              kind: readString(raw, "kind"),
              description: readString(raw, "description"),
              created_at: readString(raw, "created_at"),
            });
          }
        }
        if (items.length === 0) {
          showEmpty(historyBody, "No XP activity yet.");
          return;
        }
        clearChildren(historyBody);
        historyBody.appendChild(
          wrapTable(
            tableEl(
              ["Date", "Type", "Description", "Earned XP", "Deterministic XP"],
              xpEventRows(items),
            ),
          ),
        );
        historyBody.appendChild(
          paragraph(
            "Negative entries are expenditures. Randomized pulls never consume deterministic-use XP.",
            "muted small",
          ),
        );
      },
    );
  }

  function showQuote(quote: Quote): void {
    clearChildren(quoteBody);
    pendingQuote = quote;
    var rows: string[][] = [
      ["Conversion rate", quote.xp_per_dc.toFixed(3) + " XP per DC"],
      ["DC spent", formatDc(quote.dc_amount)],
      [
        "XP received",
        quote.xp_amount === null ? "\u2014" : formatInteger(quote.xp_amount),
      ],
      [
        "Deterministic-use XP after",
        quote.deterministic_after === null
          ? "\u2014"
          : formatInteger(quote.deterministic_after),
      ],
    ];
    quoteBody.appendChild(wrapTable(tableEl(["Quote", "Value"], rows)));
    var confirm = buttonEl("Confirm conversion", "button", "button-primary");
    quoteBody.appendChild(confirm);
    var warning = paragraph(
      "This conversion is final and one way: XP cannot be returned to DC or cash. The quoted rate is locked only after you confirm.",
      "muted small",
    );
    quoteBody.appendChild(warning);
    confirm.addEventListener("click", function () {
      if (!pendingQuote) {
        return;
      }
      confirm.disabled = true;
      confirm.textContent = "Converting...";
      post<unknown>(
        "/xp/conversions",
        {
          dc_amount: pendingQuote.dc_amount,
          rate_milli: pendingQuote.rate_milli,
        },
        function (error: ApiError | null, data) {
          confirm.disabled = false;
          confirm.textContent = "Confirm conversion";
          if (error) {
            setNotice(conversionFeedback, error.message, "error");
            if (error.code === "RATE_CHANGED") {
              pendingQuote = null;
              showEmpty(quoteBody, "Get a new quote before confirming.");
            }
            return;
          }
          var received = isRecord(data) ? asNumber(data["xp_amount"]) : 0;
          setNotice(
            conversionFeedback,
            "Converted " + formatDc(quote.dc_amount) + " to " +
              formatInteger(received) + " deterministic-use XP.",
            "success",
          );
          pendingQuote = null;
          clearChildren(quoteBody);
          loadSummary();
          loadDcBalance();
          loadHistory();
        },
        { idempotencyKey: generateIdempotencyKey() },
      );
    });
  }

  conversionForm.addEventListener("submit", function (event) {
    event.preventDefault();
    setNotice(conversionFeedback, "", "error");
    pendingQuote = null;
    var parsed = parseDc(readField(conversionForm, "dc_amount"), false);
    if (!parsed.ok) {
      setNotice(conversionFeedback, parsed.message, "error");
      amountInput.focus();
      return;
    }
    if (parsed.value % 100 !== 0) {
      setNotice(
        conversionFeedback,
        "Enter a whole DC amount, for example 25.",
        "error",
      );
      amountInput.focus();
      return;
    }
    showLoading(quoteBody, "Getting a quote...");
    get<unknown>(
      withQuery("/xp/conversion/quote", [["dc_amount", parsed.value]]),
      function (error, data) {
        if (error) {
          setNotice(conversionFeedback, error.message, "error");
          showEmpty(quoteBody, "No quote available. Check the amount and select Get quote to try again.");
          return;
        }
        var quote = parseQuote(data);
        if (!quote || quote.xp_amount === null) {
          showEmpty(quoteBody, "No XP would be produced by this conversion.");
          return;
        }
        showQuote(quote);
      },
    );
  });

  refreshButton.addEventListener("click", function () {
    loadSummary();
    loadDcBalance();
    loadHistory();
  });

  if (xpEnabled) {
    loadSummary();
    loadHistory();
  } else {
    renderDcOnly();
  }
  loadDcBalance();
}
