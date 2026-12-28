import { isRecord, readString } from "./json";
import { roleInfo, statusInfo } from "./labels";

export type Numeric = number | string | null | undefined;

export function toNumber(value: Numeric): number {
  if (typeof value === "number") {
    return isFinite(value) ? value : 0;
  }
  if (typeof value === "string") {
    var parsed = Number(value);
    return isFinite(parsed) ? parsed : 0;
  }
  return 0;
}

function groupThousands(value: number): string {
  var text = String(value);
  var out = "";
  var count = 0;
  var index: number;
  for (index = text.length - 1; index >= 0; index -= 1) {
    out = text.charAt(index) + out;
    count += 1;
    if (count % 3 === 0 && index > 0) {
      out = "," + out;
    }
  }
  return out;
}

function padTwo(value: number): string {
  return value < 10 ? "0" + value : String(value);
}

function hasValue(value: Numeric): boolean {
  return value !== null && typeof value !== "undefined" && value !== "";
}

function formatMinor(value: Numeric, suffix: string): string {
  if (!hasValue(value)) {
    return "\u2014";
  }
  var numeric = toNumber(value);
  if (!isFinite(numeric)) {
    return "\u2014";
  }
  var negative = numeric < 0;
  var absolute = Math.abs(Math.round(numeric));
  var whole = Math.floor(absolute / 100);
  var cents = absolute - whole * 100;
  return (negative ? "-" : "") + groupThousands(whole) + "." + padTwo(cents) + suffix;
}

export function formatDc(value: Numeric): string {
  return formatMinor(value, " DC");
}

export function formatUsd(value: Numeric): string {
  var formatted = formatMinor(value, "");
  if (formatted === "\u2014") {
    return formatted;
  }
  if (formatted.charAt(0) === "-") {
    return "-$" + formatted.substring(1);
  }
  return "$" + formatted;
}

export function formatInteger(value: Numeric): string {
  if (!hasValue(value)) {
    return "\u2014";
  }
  var numeric = toNumber(value);
  if (!isFinite(numeric)) {
    return "\u2014";
  }
  var rounded = Math.round(numeric);
  return rounded < 0 ? "-" + groupThousands(Math.abs(rounded)) : groupThousands(rounded);
}

export function formatBps(value: Numeric): string {
  if (!hasValue(value)) {
    return "\u2014";
  }
  var numeric = toNumber(value);
  if (!isFinite(numeric)) {
    return "\u2014";
  }
  return formatInteger(numeric) + " bps (" + (numeric / 100).toFixed(2) + "%)";
}

export function formatUtc(value: string | number | null | undefined): string {
  if (value === null || typeof value === "undefined" || value === "") {
    return "\u2014";
  }
  var input: string | number = value;
  if (typeof value === "string") {
    // Trim sub-millisecond precision that older Date parsers reject.
    input = value.replace(/\.(\d{3})\d+/, ".$1");
  }
  var date = new Date(input);
  if (isNaN(date.getTime())) {
    return typeof value === "string" ? value : "\u2014";
  }
  return (
    date.getUTCFullYear() +
    "-" +
    padTwo(date.getUTCMonth() + 1) +
    "-" +
    padTwo(date.getUTCDate()) +
    " " +
    padTwo(date.getUTCHours()) +
    ":" +
    padTwo(date.getUTCMinutes()) +
    " UTC"
  );
}

export function formatCounterparty(value: unknown): string {
  if (typeof value === "string") {
    return value;
  }
  if (isRecord(value)) {
    var displayName = readString(value, "display_name");
    if (displayName) {
      return displayName;
    }
    var username = readString(value, "username");
    if (username) {
      return username;
    }
  }
  return "";
}

var acronyms: { [key: string]: string } = {
  id: "ID",
  usd: "USD",
  dc: "DC",
  xp: "XP",
  dmc: "DMC",
  dcx: "DCX",
  ai: "AI",
  vwap: "VWAP",
  twap: "TWAP",
  dcpi: "DCPI",
  bps: "bps",
  mfa: "MFA",
  csrf: "CSRF",
  api: "API",
  url: "URL",
  dcms: "DCMS",
};

export function humanize(key: string): string {
  if (!key) {
    return "";
  }
  var status = statusInfo(key);
  if (status) {
    return status.label;
  }
  var role = roleInfo(key);
  if (role && role.label !== key) {
    return role.label;
  }
  var parts = key.split("_");
  var out: string[] = [];
  var index: number;
  for (index = 0; index < parts.length; index += 1) {
    var part = parts[index];
    if (!part) {
      continue;
    }
    var acronym = acronyms[part.toLowerCase()];
    if (acronym) {
      out.push(acronym);
    } else {
      out.push(part.charAt(0).toUpperCase() + part.substring(1).toLowerCase());
    }
  }
  return out.length > 0 ? out.join(" ") : key;
}

export function formatLocalWithUtc(value: string | number | null | undefined): string {
  if (value === null || typeof value === "undefined" || value === "") {
    return "\u2014";
  }
  var input: string | number = value;
  if (typeof value === "string") {
    input = value.replace(/\.(\d{3})\d+/, ".$1");
  }
  var date = new Date(input);
  if (isNaN(date.getTime())) {
    return formatUtc(value);
  }
  return (
    date.getFullYear() +
    "-" +
    padTwo(date.getMonth() + 1) +
    "-" +
    padTwo(date.getDate()) +
    " " +
    padTwo(date.getHours()) +
    ":" +
    padTwo(date.getMinutes()) +
    " local (" +
    formatUtc(value) +
    ")"
  );
}

export function truncate(text: string, max: number): string {
  if (text.length <= max) {
    return text;
  }
  return text.substring(0, max) + "...";
}

export function countLabel(
  value: number,
  singular: string,
  pluralForm: string,
): string {
  return value + " " + (value === 1 ? singular : pluralForm);
}
