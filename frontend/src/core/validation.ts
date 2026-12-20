import { isRecord } from "./json";

export interface ParseSuccess {
  ok: true;
  value: number;
}

export interface ParseFailure {
  ok: false;
  message: string;
}

export type ParseResult = ParseSuccess | ParseFailure;

export interface DateTimeSuccess {
  ok: true;
  value: string | null;
}

export interface DateTimeFailure {
  ok: false;
  message: string;
}

export type DateTimeResult = DateTimeSuccess | DateTimeFailure;

function failure(message: string): ParseFailure {
  return { ok: false, message: message };
}

function parseMinorUnits(text: string, allowZero: boolean, unit: string): ParseResult {
  var trimmed = text.trim();
  if (!trimmed) {
    return failure("Enter an amount in " + unit + ".");
  }
  if (!/^[0-9]+(\.[0-9]{1,2})?$/.test(trimmed)) {
    return failure("Enter " + unit + " with at most two decimal places, for example 125.50.");
  }
  var parts = trimmed.split(".");
  var wholeText = parts[0];
  if (!wholeText) {
    return failure("Enter a valid amount.");
  }
  var whole = parseInt(wholeText, 10);
  if (!isFinite(whole) || whole < 0 || whole > 90071992547409) {
    return failure("Amount is too large.");
  }
  var cents = 0;
  if (parts.length > 1) {
    var fraction = parts[1];
    if (fraction) {
      var padded = fraction.length === 1 ? fraction + "0" : fraction;
      cents = parseInt(padded, 10);
    }
  }
  if (!isFinite(cents) || cents < 0 || cents > 99) {
    return failure("Enter a valid amount.");
  }
  var total = whole * 100 + cents;
  if (!isFinite(total) || total > 9007199254740991) {
    return failure("Amount is too large.");
  }
  if (!allowZero && total <= 0) {
    return failure("Amount must be greater than zero.");
  }
  return { ok: true, value: total };
}

export function parseDc(text: string, allowZero: boolean): ParseResult {
  return parseMinorUnits(text, allowZero, "DC");
}

export function parseUsd(text: string, allowZero: boolean): ParseResult {
  var trimmed = text.trim();
  if (!trimmed && allowZero) {
    return { ok: true, value: 0 };
  }
  return parseMinorUnits(text, allowZero, "USD");
}

export function parsePositiveInteger(text: string): ParseResult {
  var trimmed = text.trim();
  if (!trimmed) {
    return failure("Enter a whole number.");
  }
  if (!/^[0-9]+$/.test(trimmed)) {
    return failure("Enter a whole number with no decimals.");
  }
  var value = parseInt(trimmed, 10);
  if (!isFinite(value) || value < 1 || value > 9007199254740991) {
    return failure("Enter a whole number greater than zero.");
  }
  return { ok: true, value: value };
}

export function parseNonNegativeInteger(text: string): ParseResult {
  var trimmed = text.trim();
  if (!trimmed) {
    return { ok: true, value: 0 };
  }
  if (!/^[0-9]+$/.test(trimmed)) {
    return failure("Enter a whole number with no decimals.");
  }
  var value = parseInt(trimmed, 10);
  if (!isFinite(value) || value < 0 || value > 9007199254740991) {
    return failure("Enter a valid whole number.");
  }
  return { ok: true, value: value };
}

export function parseDateTimeLocal(text: string, required: boolean): DateTimeResult {
  var trimmed = text.trim();
  if (!trimmed) {
    if (required) {
      return { ok: false, message: "Enter a date and time." };
    }
    return { ok: true, value: null };
  }
  var local = /^(\d{4})-(\d{2})-(\d{2})[T ](\d{2}):(\d{2})(?::(\d{2})(?:\.(\d{1,9}))?)?$/.exec(
    trimmed,
  );
  if (local) {
    var year = parseInt(local[1] || "", 10);
    var month = parseInt(local[2] || "", 10);
    var day = parseInt(local[3] || "", 10);
    var hour = parseInt(local[4] || "", 10);
    var minute = parseInt(local[5] || "", 10);
    var second = local[6] ? parseInt(local[6], 10) : 0;
    var fraction = local[7] ? local[7] : "";
    while (fraction.length < 3) {
      fraction += "0";
    }
    var millisecond = parseInt(fraction.substring(0, 3), 10);
    var localDate = new Date(year, month - 1, day, hour, minute, second, millisecond);
    if (
      localDate.getFullYear() !== year ||
      localDate.getMonth() !== month - 1 ||
      localDate.getDate() !== day ||
      localDate.getHours() !== hour ||
      localDate.getMinutes() !== minute ||
      localDate.getSeconds() !== second
    ) {
      return { ok: false, message: "Enter a valid date and time." };
    }
    try {
      return { ok: true, value: localDate.toISOString() };
    } catch (error) {
      void error;
      return { ok: false, message: "Enter a valid date and time." };
    }
  }
  var date = new Date(trimmed);
  if (isNaN(date.getTime())) {
    return { ok: false, message: "Enter a valid date and time." };
  }
  try {
    return { ok: true, value: date.toISOString() };
  } catch (error) {
    void error;
    return { ok: false, message: "Enter a valid date and time." };
  }
}

export function requireText(value: string, label: string, maxLength: number): string | null {
  if (!value.trim()) {
    return "Enter " + label + ".";
  }
  if (value.length > maxLength) {
    return label + " must be " + maxLength + " characters or fewer.";
  }
  return null;
}

export function readField(form: HTMLFormElement, name: string): string {
  var element = form.elements.namedItem(name);
  if (!element) {
    return "";
  }
  var control = element as { value?: string };
  return typeof control.value === "string" ? control.value : "";
}

export function readChecked(form: HTMLFormElement, name: string): boolean {
  var element = form.elements.namedItem(name);
  if (!element) {
    return false;
  }
  var control = element as { checked?: boolean };
  return control.checked === true;
}

export function selectedValues(select: HTMLSelectElement): string[] {
  var values: string[] = [];
  var index: number;
  for (index = 0; index < select.options.length; index += 1) {
    var option = select.options[index];
    if (option && option.selected) {
      values.push(option.value);
    }
  }
  return values;
}

export interface JsonObjectSuccess {
  ok: true;
  value: unknown;
}

export interface JsonObjectFailure {
  ok: false;
  message: string;
}

export type JsonObjectResult = JsonObjectSuccess | JsonObjectFailure;

export function parseJsonObject(text: string): JsonObjectResult {
  var trimmed = text.trim();
  if (!trimmed) {
    return { ok: true, value: {} };
  }
  var parsed: unknown;
  try {
    parsed = JSON.parse(trimmed);
  } catch (error) {
    void error;
    return { ok: false, message: "Scores must be valid JSON." };
  }
  if (!isRecord(parsed)) {
    return { ok: false, message: "Scores must be a JSON object." };
  }
  return { ok: true, value: parsed };
}
