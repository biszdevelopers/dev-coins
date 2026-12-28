import { get, withQuery } from "../core/api-client";
import { hasAnyRole } from "../core/application";
import { renderData } from "../core/data-view";
import {
  alertBox,
  clearChildren,
  el,
  heading,
  paragraph,
  setNotice,
  showEmpty,
  showError,
  showLoading,
  tableEl,
  wrapTable,
} from "../core/dom";
import { formatBps, formatDc, formatInteger, formatUtc, toNumber } from "../core/format";
import type { Numeric } from "../core/format";
import { termInfo } from "../core/labels";
import type { IndexResponse, IndexSnapshot } from "../core/models";

function termDescription(term: string, fallback: string): string {
  var info = termInfo(term);
  return info ? info.description : fallback;
}

function usdPerDc(value: Numeric | null): string {
  if (value === null || typeof value === "undefined" || value === "") {
    return "\u2014";
  }
  var numeric = toNumber(value);
  return "$" + (numeric / 100).toFixed(4);
}

function renderSnapshot(container: HTMLElement, snapshot: IndexSnapshot): void {
  var fisher =
    snapshot.fisher_index_bps === null || typeof snapshot.fisher_index_bps === "undefined"
      ? "\u2014"
      : formatBps(snapshot.fisher_index_bps);
  var rows: string[][] = [
    ["Observation count", formatInteger(snapshot.observation_count)],
    ["Category count", formatInteger(snapshot.category_count)],
    ["Member count", formatInteger(snapshot.member_count)],
    ["Stale", snapshot.stale ? "Yes" : "No"],
    ["Computed at", formatUtc(snapshot.computed_at)],
    ["USD per DC", usdPerDc(snapshot.dcpi_usd_cents_per_dc)],
    ["Fisher index", fisher],
    ["Average traded price (VWAP)", formatDc(snapshot.vwap_minor)],
    ["Time-weighted average price (TWAP)", formatDc(snapshot.twap_minor)],
  ];
  container.appendChild(wrapTable(tableEl(["Measure", "Value"], rows)));
  container.appendChild(
    paragraph(
      "The Fisher index summarizes the overall price level for the basket and is shown in basis points (100 bps = 1%). " +
        "Average traded price (VWAP): " +
        termDescription("VWAP", "the average traded price, weighted by how much was traded.") +
        " Time-weighted average price (TWAP): " +
        termDescription("TWAP", "the average price over time, reducing the effect of single trades.") +
        " Basis points (bps): " +
        termDescription("BPS", "a share of 10,000; 100 bps = 1% and 1,000 bps = 10%."),
      "muted small",
    ),
  );
  if (snapshot.stale === true) {
    var warning = el("div", "alert alert-warning");
    warning.setAttribute("role", "status");
    warning.textContent =
      "Index data is stale. The observation window or minimum participation requirements were not met.";
    container.appendChild(warning);
  }
}

function buildReportPanel(title: string, path: string): HTMLElement {
  var panel = el("div", "panel");
  panel.appendChild(heading(title, 2));
  var feedback = alertBox();
  var body = el("div");
  panel.appendChild(feedback);
  panel.appendChild(body);

  function loadReport(): void {
    showLoading(body, "Loading report...");
    get<unknown>(path, function (error, data) {
      if (error) {
        setNotice(feedback, error.message, "error");
        showError(body, "Could not load this report.", loadReport, "/guide/analytics.html");
        return;
      }
      if (!data) {
        showEmpty(body, "No report data available.");
        return;
      }
      setNotice(feedback, "", "error");
      renderData(body, data);
    });
  }

  loadReport();
  return panel;
}

export function renderReports(container: HTMLElement): void {
  container.appendChild(heading("Analytics", 1));
  container.appendChild(
    paragraph("DevCoin price index, supply reports, and audit history.", "muted"),
  );
  container.appendChild(
    paragraph(
      "Read the price index snapshot, supply and analytics reports, and recent audit events. Index measures are shown in DC unless noted.",
      "muted small",
    ),
  );

  var sectionError = alertBox();
  container.appendChild(sectionError);

  var indexPanel = el("div", "panel");
  indexPanel.appendChild(heading("Price index", 2));
  var indexBody = el("div");
  indexPanel.appendChild(indexBody);
  container.appendChild(indexPanel);

  function loadIndex(): void {
    showLoading(indexBody, "Loading index...");
    get<IndexResponse>("/index", function (error, data) {
      if (error) {
        setNotice(sectionError, error.message, "error");
        showError(indexBody, "Could not load the index.", loadIndex, "/guide/analytics.html");
        return;
      }
      if (!data) {
        showEmpty(indexBody, "No index data available.");
        return;
      }
      if (!data.snapshot) {
        var reason = data.reason ? data.reason : "The index has not been computed yet.";
        showEmpty(indexBody, reason);
        return;
      }
      clearChildren(indexBody);
      setNotice(sectionError, "", "error");
      indexBody.appendChild(heading("Snapshot", 3));
      renderSnapshot(indexBody, data.snapshot);
      if (typeof data.basket !== "undefined") {
        indexBody.appendChild(heading("Basket", 3));
        var basketBody = el("div");
        indexBody.appendChild(basketBody);
        renderData(basketBody, data.basket);
      }
      if (data.observations) {
        indexBody.appendChild(heading("Observations", 3));
        var observationBody = el("div");
        indexBody.appendChild(observationBody);
        renderData(observationBody, data.observations);
      }
    });
  }

  if (hasAnyRole(["ADMIN", "DMC_MEMBER", "AUDITOR", "EVALUATOR"])) {
    container.appendChild(buildReportPanel("Supply report", "/reports/supply"));
    container.appendChild(buildReportPanel("Analytics report", "/reports/analytics"));
  }

  if (hasAnyRole(["ADMIN", "DMC_MEMBER", "AUDITOR", "EVALUATOR"])) {
    var auditPanel = el("div", "panel");
    auditPanel.appendChild(heading("Audit events", 2));
    var auditFeedback = alertBox();
    var auditBody = el("div");
    auditPanel.appendChild(auditFeedback);
    auditPanel.appendChild(auditBody);
    container.appendChild(auditPanel);

    var loadAudit: () => void = function (): void {
      showLoading(auditBody, "Loading audit events...");
      get<unknown>(
        withQuery("/reports/audit", [
          ["limit", 50],
          ["offset", 0],
        ]),
        function (error, data) {
          if (error) {
            setNotice(auditFeedback, error.message, "error");
            showError(
              auditBody,
              "Could not load audit events.",
              loadAudit,
              "/guide/analytics.html",
            );
            return;
          }
          if (!data) {
            showEmpty(auditBody, "No audit events available.");
            return;
          }
          setNotice(auditFeedback, "", "error");
          renderData(auditBody, data);
        },
      );
    };

    loadAudit();
  }

  loadIndex();
}
