import { get, post, setCsrfToken, setUnauthorizedHandler } from "./api-client";
import type { ApiError } from "./api-client";
import { setHidden } from "./dom";
import { isRecord } from "./json";
import type { MeResponse, Member, Organization } from "./models";

export interface AppSession {
  member: Member;
  roles: string[];
  organization: Organization;
  csrfToken: string;
}

var session: AppSession | null = null;
var redirecting = false;

export function getSession(): AppSession | null {
  return session;
}

export function hasRole(role: string): boolean {
  if (!session) {
    return false;
  }
  return session.roles.indexOf(role) !== -1;
}

export function hasAnyRole(roles: string[]): boolean {
  var index: number;
  for (index = 0; index < roles.length; index += 1) {
    var role = roles[index];
    if (role && hasRole(role)) {
      return true;
    }
  }
  return false;
}

export function showAppError(message: string): void {
  var box = document.getElementById("app-error");
  if (!box) {
    return;
  }
  box.textContent = message;
  setHidden(box, false);
}

function displayMember(member: Member): string {
  var name = member.display_name ? member.display_name : "";
  if (name && member.username) {
    return name + " (" + member.username + ")";
  }
  return name || member.username || "Member";
}

function rolesFrom(value: unknown): string[] {
  var roles: string[] = [];
  if (!Array.isArray(value)) {
    return roles;
  }
  var index: number;
  for (index = 0; index < value.length; index += 1) {
    var role = value[index];
    if (typeof role === "string" && role) {
      roles.push(role);
    }
  }
  return roles;
}

function organizationFrom(data: MeResponse): Organization {
  if (data.organization) {
    return data.organization;
  }
  if (data.member.organization) {
    return data.member.organization;
  }
  return {};
}

function applyOrganizationName(organization: Organization): void {
  var node = document.getElementById("org-name");
  if (node) {
    node.textContent = organization.name ? organization.name : "DCMS";
  }
}

function applyBanner(profile: string): void {
  if (profile !== "GAME_SIMULATION") {
    return;
  }
  var banner = document.getElementById("app-banner");
  if (!banner) {
    return;
  }
  banner.textContent =
    "Game simulation environment. Balances, trades, bounties, and governance activity are simulated.";
  setHidden(banner, false);
}

function profileFrom(value: unknown): string {
  if (!isRecord(value)) {
    return "";
  }
  var direct = value["deployment_profile"];
  if (typeof direct === "string") {
    return direct;
  }
  var nested = value["organization"];
  if (isRecord(nested)) {
    var nestedProfile = nested["deployment_profile"];
    if (typeof nestedProfile === "string") {
      return nestedProfile;
    }
  }
  var stats = value["stats"];
  if (isRecord(stats)) {
    var statsProfile = stats["deployment_profile"];
    if (typeof statsProfile === "string") {
      return statsProfile;
    }
  }
  return "";
}

function loadBannerFallback(): void {
  get<unknown>("/public/stats", function (error, data) {
    if (error || !data) {
      return;
    }
    applyBanner(profileFrom(data));
  });
}

function applySession(data: MeResponse): AppSession | null {
  if (!data.member) {
    return null;
  }
  var topLevelRoles = rolesFrom(data.roles);
  var roles = topLevelRoles.length > 0 ? topLevelRoles : rolesFrom(data.member.roles);
  var organization = organizationFrom(data);
  var token = data.csrf_token ? data.csrf_token : session ? session.csrfToken : "";

  setCsrfToken(token);
  session = {
    member: data.member,
    roles: roles,
    organization: organization,
    csrfToken: token,
  };

  applyOrganizationName(organization);
  var memberNode = document.getElementById("member-name");
  if (memberNode) {
    memberNode.textContent = displayMember(data.member);
  }

  var profile = organization.deployment_profile ? organization.deployment_profile : "";
  if (profile) {
    applyBanner(profile);
  } else {
    loadBannerFallback();
  }

  return session;
}

function loadSession(callback: (error: ApiError | null, value: AppSession | null) => void): void {
  get<MeResponse>("/auth/me", function (error, data) {
    if (error) {
      callback(error, null);
      return;
    }
    if (!data || !data.member) {
      callback(
        {
          status: 0,
          code: "INVALID_SESSION",
          message: "The server returned an invalid session.",
        },
        null,
      );
      return;
    }
    callback(null, applySession(data));
  });
}

export function refreshSession(
  callback?: (error: ApiError | null, value: AppSession | null) => void,
): void {
  loadSession(function (error, value) {
    if (callback) {
      callback(error, value);
    }
  });
}

function bindLogout(): void {
  var button = document.getElementById("logout-button");
  if (!button) {
    return;
  }
  button.addEventListener("click", function () {
    var target = button as HTMLButtonElement;
    target.disabled = true;
    post<unknown>(
      "/auth/logout",
      null,
      function (error) {
        if (!error || error.status === 401) {
          window.location.href = "login.html";
          return;
        }
        target.disabled = false;
        showAppError(error.message);
      },
      { suppressUnauthorized: true },
    );
  });
}

export function setCurrentSessionMember(member: Member): void {
  if (session) {
    session.member = member;
  }
}

export function initApplication(onReady: (session: AppSession) => void): void {
  setUnauthorizedHandler(function () {
    if (redirecting) {
      return;
    }
    redirecting = true;
    var next =
      window.location.pathname +
      window.location.search +
      window.location.hash;
    var target = "login.html?expired=1";
    if (next.indexOf("/login.html") !== 0 && next.charAt(0) === "/") {
      target += "&next=" + encodeURIComponent(next);
    }
    window.location.href = target;
  });

  bindLogout();

  loadSession(function (error, value) {
    if (error) {
      if (error.status === 401) {
        return;
      }
      showAppError(error.message + " Reload the page to try again.");
      return;
    }
    if (!value) {
      showAppError("The server returned an invalid session. Reload the page to try again.");
      return;
    }
    onReady(value);
  });
}

var enabledFeatures: Record<string, boolean> = {};

export function setEnabledFeatures(source: unknown): void {
  enabledFeatures = {};
  if (!source || typeof source !== "object") {
    return;
  }
  var map = source as Record<string, unknown>;
  Object.keys(map).forEach(function (code) {
    enabledFeatures[code] = map[code] !== false;
  });
}

export function featureEnabled(code: string): boolean {
  return enabledFeatures[code] !== false;
}