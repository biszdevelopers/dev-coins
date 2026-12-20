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
  showLoading,
  tableEl,
  wrapTable,
} from "../core/dom";
import { formatDc, formatInteger, formatUtc, toNumber } from "../core/format";
import type { Numeric } from "../core/format";
import type { IndexResponse, IndexSnapshot } from "../core/models";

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
      : formatInteger(snapshot.fisher_index_bps) + " bps";
  var rows: string[][] = [
    ["Observation count", formatInteger(snapshot.observation_count)],
    ["Category count", formatInteger(snapshot.category_count)],
    ["Member count", formatInteger(snapshot.member_count)],
    ["Stale", snapshot.stale ? "Yes" : "No"],
    ["Computed at", formatUtc(snapshot.computed_at)],
    ["USD per DC", usdPerDc(snapshot.dcpi_usd_cents_per_dc)],
    ["Fisher index", fisher],
    ["VWAP", formatDc(snapshot.vwap_minor)],
    ["TWAP", formatDc(snapshot.twap_minor)],
  ];
  container.appendChild(wrapTable(tableEl(["Measure", "Value"], rows)));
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
  showLoading(body, "Loading report...");
  get<unknown>(path, function (error, data) {
    if (error) {
      setNotice(feedback, error.message, "error");
      showEmpty(body, "Could not load this report.");
      return;
    }
    if (!data) {
      showEmpty(body, "No report data available.");
      return;
    }
    renderData(body, data);
  });
  return panel;
}

export function renderReports(container: HTMLElement): void {
  container.appendChild(heading("Analytics", 1));
  container.appendChild(
    paragraph("DevCoin price index, supply reports, and audit history.", "muted"),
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
        showEmpty(indexBody, "Could not load the index.");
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

    showLoading(auditBody, "Loading audit events...");
    get<unknown>(
      withQuery("/reports/audit", [
        ["limit", 50],
        ["offset", 0],
      ]),
      function (error, data) {
        if (error) {
          setNotice(auditFeedback, error.message, "error");
          showEmpty(auditBody, "Could not load audit events.");
          return;
        }
        if (!data) {
          showEmpty(auditBody, "No audit events available.");
          return;
        }
        renderData(auditBody, data);
      },
    );
  }

  loadIndex();
}
