import { isRecord, readString } from "./json";

export interface ApiError {
  status: number;
  code: string;
  message: string;
  details?: unknown;
}

export type ApiCallback<T> = (error: ApiError | null, data: T | null) => void;

export interface RequestOptions {
  idempotencyKey?: string;
  suppressUnauthorized?: boolean;
}

var csrfToken = "";
var unauthorizedHandler: (() => void) | null = null;

export function setCsrfToken(token: string): void {
  csrfToken = token;
}

export function setUnauthorizedHandler(handler: () => void): void {
  unauthorizedHandler = handler;
}

export function generateIdempotencyKey(): string {
  var value = "";
  var counter: number;
  for (counter = 0; counter < 32; counter += 1) {
    value += Math.floor(Math.random() * 16).toString(16);
  }
  return Date.now().toString(36) + "-" + value;
}

export function withQuery(
  path: string,
  params: Array<[string, string | number | undefined]>,
): string {
  var parts: string[] = [];
  var index: number;
  for (index = 0; index < params.length; index += 1) {
    var pair = params[index];
    if (!pair) {
      continue;
    }
    var value = pair[1];
    if (typeof value === "undefined" || value === "") {
      continue;
    }
    parts.push(encodeURIComponent(pair[0]) + "=" + encodeURIComponent(String(value)));
  }
  return parts.length > 0 ? path + "?" + parts.join("&") : path;
}

function buildError(status: number, payload: unknown): ApiError {
  var code = "";
  var message = "";
  var details: unknown;
  if (isRecord(payload)) {
    var error = payload["error"];
    if (isRecord(error)) {
      code = readString(error, "code");
      message = readString(error, "message");
      details = error["details"];
    }
  }
  if (!code) {
    code = "HTTP_" + status;
  }
  if (!message) {
    message = status > 0 ? "Request failed with status " + status + "." : "Request failed.";
  }
  var result: ApiError = { status: status, code: code, message: message };
  if (typeof details !== "undefined") {
    result.details = details;
  }
  return result;
}

export function messageOf(error: ApiError | null): string {
  return error ? error.message : "Unknown error.";
}

export function request<T>(
  method: string,
  path: string,
  body: unknown,
  callback: ApiCallback<T>,
  options?: RequestOptions,
): void {
  var xhr = new XMLHttpRequest();
  var suppressUnauthorized = !!(options && options.suppressUnauthorized);
  var finished = false;

  function complete(error: ApiError | null, data: T | null): void {
    if (finished) {
      return;
    }
    finished = true;
    callback(error, data);
  }

  xhr.open(method, "/api/v1" + path, true);
  xhr.withCredentials = true;
  xhr.setRequestHeader("Accept", "application/json");
  xhr.timeout = 30000;

  if (body !== null && typeof body !== "undefined") {
    xhr.setRequestHeader("Content-Type", "application/json");
  }
  if (csrfToken && method !== "GET" && method !== "HEAD") {
    // The API contract does not name the CSRF header; send both common spellings.
    xhr.setRequestHeader("X-CSRF-Token", csrfToken);
    xhr.setRequestHeader("X-CSRFToken", csrfToken);
  }
  if (options && options.idempotencyKey) {
    xhr.setRequestHeader("Idempotency-Key", options.idempotencyKey);
  }

  xhr.onload = function (): void {
    var payload: unknown = null;
    if (xhr.responseText) {
      try {
        payload = JSON.parse(xhr.responseText);
      } catch (error) {
        void error;
        payload = null;
      }
    }
    if (xhr.status >= 200 && xhr.status < 300) {
      complete(null, payload as T);
      return;
    }
    if (xhr.status === 401 && !suppressUnauthorized) {
      var unauthorized = buildError(xhr.status, payload);
      if (unauthorized.code === "UNAUTHENTICATED") {
        csrfToken = "";
        if (unauthorizedHandler) {
          unauthorizedHandler();
        }
      }
      complete(unauthorized, null);
      return;
    }
    complete(buildError(xhr.status, payload), null);
  };

  xhr.onerror = function (): void {
    complete(
      {
        status: 0,
        code: "NETWORK_ERROR",
        message: "Could not reach the server. Check your connection and try again.",
      },
      null,
    );
  };

  xhr.ontimeout = function (): void {
    complete(
      {
        status: 0,
        code: "REQUEST_TIMEOUT",
        message: "The server took too long to respond. Try again.",
      },
      null,
    );
  };

  var serialized: string | null = null;
  if (body !== null && typeof body !== "undefined") {
    serialized = JSON.stringify(body);
  }
  xhr.send(serialized);
}

export function get<T>(path: string, callback: ApiCallback<T>): void {
  request<T>("GET", path, null, callback);
}

export function post<T>(
  path: string,
  body: unknown,
  callback: ApiCallback<T>,
  options?: RequestOptions,
): void {
  request<T>("POST", path, body, callback, options);
}

export function put<T>(
  path: string,
  body: unknown,
  callback: ApiCallback<T>,
  options?: RequestOptions,
): void {
  request<T>("PUT", path, body, callback, options);
}

export function putBinary<T>(
  path: string,
  body: Blob | ArrayBuffer,
  contentType: string,
  callback: ApiCallback<T>,
  chunkIndex?: string,
): void {
  var xhr = new XMLHttpRequest();
  var finished = false;

  function complete(error: ApiError | null, data: T | null): void {
    if (finished) {
      return;
    }
    finished = true;
    callback(error, data);
  }

  xhr.open("PUT", "/api/v1" + path, true);
  xhr.withCredentials = true;
  xhr.setRequestHeader("Accept", "application/json");
  xhr.setRequestHeader("Content-Type", contentType);
  xhr.setRequestHeader("X-CSRF-Token", csrfToken);
  xhr.setRequestHeader("X-CSRFToken", csrfToken);
  if (typeof chunkIndex !== "undefined") {
    xhr.setRequestHeader("X-DCMS-Chunk-Index", chunkIndex);
  }
  xhr.timeout = 120000;
  xhr.onload = function (): void {
    var payload: unknown = null;
    if (xhr.responseText) {
      try {
        payload = JSON.parse(xhr.responseText);
      } catch (error) {
        void error;
        payload = null;
      }
    }
    if (xhr.status >= 200 && xhr.status < 300) {
      complete(null, payload as T);
      return;
    }
    complete(buildError(xhr.status, payload), null);
  };
  xhr.onerror = function (): void {
    complete(
      {
        status: 0,
        code: "NETWORK_ERROR",
        message: "Could not reach the server. Check your connection and try again.",
      },
      null,
    );
  };
  xhr.ontimeout = function (): void {
    complete(
      {
        status: 0,
        code: "REQUEST_TIMEOUT",
        message: "The upload timed out. Try again.",
      },
      null,
    );
  };
  xhr.send(body);
}

export function del<T>(path: string, callback: ApiCallback<T>): void {
  request<T>("DELETE", path, null, callback);
}
