import { clearChildren, el, heading, paragraph, tableEl, wrapTable } from "./dom";
import { formatDc, formatUsd, formatUtc, humanize, truncate } from "./format";
import { isRecord, jsonText, readString } from "./json";

export interface RecordFormatters {
  [key: string]: ((value: unknown) => string) | undefined;
}

function jsonify(value: unknown): string {
  var text = jsonText(value);
  return text ? truncate(text, 400) : "";
}

function isDcKey(key: string): boolean {
  return (
    key.indexOf("_minor") !== -1 ||
    key === "amount" ||
    key === "balance" ||
    key === "total_supply" ||
    key === "reserve_price" ||
    key === "winning_bid" ||
    key === "dc_amount"
  );
}

function cellText(key: string, value: unknown): string {
  if (value === null || typeof value === "undefined") {
    return "\u2014";
  }
  if (typeof value === "string") {
    if (key.indexOf("_cents") !== -1 && /^-?[0-9]+$/.test(value)) {
      return formatUsd(value);
    }
    if (isDcKey(key) && /^-?[0-9]+$/.test(value)) {
      return formatDc(value);
    }
    if (key.indexOf("_at") !== -1 || key.indexOf("date") !== -1) {
      return formatUtc(value);
    }
    return truncate(value, 400);
  }
  if (typeof value === "number") {
    if (key.indexOf("_cents") !== -1) {
      return formatUsd(value);
    }
    if (isDcKey(key)) {
      return formatDc(value);
    }
    return isFinite(value) ? String(value) : "\u2014";
  }
  if (typeof value === "boolean") {
    return value ? "Yes" : "No";
  }
  return jsonify(value);
}

export function renderRecords(
  container: HTMLElement,
  records: unknown[],
  formatters?: RecordFormatters,
): void {
  clearChildren(container);
  if (records.length === 0) {
    container.appendChild(paragraph("No records.", "muted"));
    return;
  }
  var first = records[0];
  if (!isRecord(first)) {
    var list = document.createElement("ul");
    var listIndex: number;
    for (listIndex = 0; listIndex < records.length; listIndex += 1) {
      var item = document.createElement("li");
      item.textContent = String(records[listIndex]);
      list.appendChild(item);
    }
    container.appendChild(list);
    return;
  }

  var keys = Object.keys(first);
  if (keys.length > 8) {
    keys = keys.slice(0, 8);
  }
  var headers: string[] = [];
  var keyIndex: number;
  for (keyIndex = 0; keyIndex < keys.length; keyIndex += 1) {
    var key = keys[keyIndex];
    headers.push(key ? humanize(key) : "");
  }

  var rows: string[][] = [];
  var limit = records.length > 100 ? 100 : records.length;
  var rowIndex: number;
  for (rowIndex = 0; rowIndex < limit; rowIndex += 1) {
    var record = records[rowIndex];
    var cells: string[] = [];
    for (keyIndex = 0; keyIndex < keys.length; keyIndex += 1) {
      var column = keys[keyIndex];
      if (!column) {
        cells.push("");
        continue;
      }
      var value = isRecord(record) ? record[column] : undefined;
      var formatter = formatters ? formatters[column] : undefined;
      cells.push(formatter ? formatter(value) : cellText(column, value));
    }
    rows.push(cells);
  }

  container.appendChild(wrapTable(tableEl(headers, rows)));
  if (records.length > limit) {
    container.appendChild(
      paragraph("Showing " + limit + " of " + records.length + " records.", "muted small"),
    );
  }
}

function renderKeyValues(container: HTMLElement, entries: Array<[string, unknown]>): void {
  var rows: string[][] = [];
  var index: number;
  for (index = 0; index < entries.length; index += 1) {
    var entry = entries[index];
    if (!entry) {
      continue;
    }
    rows.push([humanize(entry[0]), cellText(entry[0], entry[1])]);
  }
  container.appendChild(wrapTable(tableEl(["Field", "Value"], rows)));
}

function renderValue(container: HTMLElement, value: unknown, depth: number): void {
  if (value === null || typeof value === "undefined" || value === "") {
    container.appendChild(paragraph("No data available.", "muted"));
    return;
  }
  if (Array.isArray(value)) {
    renderRecords(container, value);
    return;
  }
  if (!isRecord(value)) {
    container.appendChild(paragraph(String(value)));
    return;
  }

  if (depth >= 3) {
    container.appendChild(paragraph(jsonify(value), "pre-wrap"));
    return;
  }

  var items = value["items"];
  if (Array.isArray(items)) {
    renderRecords(container, items);
    var total = value["total"];
    if (typeof total !== "undefined") {
      container.appendChild(paragraph("Total: " + cellText("total", total), "muted small"));
    }
    return;
  }

  var keys = Object.keys(value);
  if (keys.length === 0) {
    container.appendChild(paragraph("No data available.", "muted"));
    return;
  }

  var scalars: Array<[string, unknown]> = [];
  var nested: string[] = [];
  var index: number;
  for (index = 0; index < keys.length; index += 1) {
    var key = keys[index];
    if (!key) {
      continue;
    }
    var child = value[key];
    if (isRecord(child) || Array.isArray(child)) {
      nested.push(key);
    } else {
      scalars.push([key, child]);
    }
  }

  if (scalars.length > 0) {
    renderKeyValues(container, scalars);
  }

  for (index = 0; index < nested.length; index += 1) {
    var nestedKey = nested[index];
    if (!nestedKey) {
      continue;
    }
    var block = el("div", "report-block");
    block.appendChild(heading(humanize(nestedKey), 3));
    var target = el("div");
    block.appendChild(target);
    container.appendChild(block);
    renderValue(target, value[nestedKey], depth + 1);
  }
}

export function renderData(container: HTMLElement, data: unknown): void {
  clearChildren(container);
  renderValue(container, data, 0);
}

export function renderRewards(container: HTMLElement, records: unknown[]): void {
  clearChildren(container);
  if (records.length === 0) {
    container.appendChild(paragraph("No rewards yet.", "muted"));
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
      formatDc(record["amount"] as number | string | null | undefined),
      readString(record, "member_username") || "\u2014",
      readString(record, "approved_by_username") || "\u2014",
      readString(record, "bounty_title") || "\u2014",
      readString(record, "envelope_title") || "\u2014",
      formatUtc(readString(record, "created_at")),
    ]);
  }
  container.appendChild(
    wrapTable(
      tableEl(
        ["Amount", "Member", "Approved by", "Bounty", "Envelope", "Created"],
        rows,
      ),
    ),
  );
}
