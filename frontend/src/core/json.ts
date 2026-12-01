export interface JsonRecord {
  [key: string]: unknown;
}

export function isRecord(value: unknown): value is JsonRecord {
  return typeof value === "object" && value !== null && !Array.isArray(value);
}

export function scalarText(value: unknown): string {
  if (typeof value === "string") {
    return value;
  }
  if (typeof value === "number") {
    return isFinite(value) ? String(value) : "";
  }
  if (typeof value === "boolean") {
    return value ? "true" : "false";
  }
  return "";
}

export function readString(source: unknown, key: string): string {
  if (!isRecord(source)) {
    return "";
  }
  return scalarText(source[key]);
}

export function readNumber(source: unknown, key: string): number {
  if (!isRecord(source)) {
    return 0;
  }
  var value = source[key];
  if (typeof value === "number") {
    return isFinite(value) ? value : 0;
  }
  if (typeof value === "string") {
    var parsed = Number(value);
    return isFinite(parsed) ? parsed : 0;
  }
  return 0;
}

export function readBoolean(source: unknown, key: string): boolean {
  if (!isRecord(source)) {
    return false;
  }
  var value = source[key];
  if (typeof value === "boolean") {
    return value;
  }
  if (typeof value === "number") {
    return value !== 0;
  }
  if (typeof value === "string") {
    return value === "true" || value === "1";
  }
  return false;
}

export function readItems(data: unknown): unknown[] {
  if (Array.isArray(data)) {
    return data;
  }
  if (isRecord(data)) {
    var items = data["items"];
    if (Array.isArray(items)) {
      return items;
    }
  }
  return [];
}

export function jsonText(value: unknown): string {
  if (typeof value === "string") {
    return value;
  }
  try {
    var result = JSON.stringify(value);
    return typeof result === "string" ? result : "";
  } catch (error) {
    void error;
    return "";
  }
}
