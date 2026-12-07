#!/usr/bin/env node
// Interactive database administration for DCMS members and roles.
// Every mutation goes through dcms-server so validation, wallet creation and
// audit-chain writes stay in one place.

import { spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import path from "node:path";
import process from "node:process";
import readline from "node:readline/promises";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const binary = process.env.DCMS_SERVER_BIN
  ? path.resolve(root, process.env.DCMS_SERVER_BIN)
  : path.join(root, "build", "dev", `dcms-server${process.platform === "win32" ? ".exe" : ""}`);

const color = Boolean(process.stdout.isTTY) && !process.env.NO_COLOR;
const paint = (code, text) => (color ? `\x1b[${code}m${text}\x1b[0m` : text);
const bold = (text) => paint("1", text);
const dim = (text) => paint("2", text);
const cyan = (text) => paint("36", text);
const green = (text) => paint("32", text);
const red = (text) => paint("31", text);
const yellow = (text) => paint("33", text);

const ADMIN_ROLES = ["ADMIN", "DMC_MEMBER", "MARKET_ADMIN", "BOUNTY_REVIEWER"];
const COUNCIL_ROLES = ["DMC_MEMBER", "EVALUATOR"];
const MEMBER_ROLES = ["MEMBER"];
const ALL_ROLES = [
  "ADMIN",
  "AUDITOR",
  "BOUNTY_REVIEWER",
  "DMC_MEMBER",
  "EVALUATOR",
  "MARKET_ADMIN",
  "MEMBER",
];

let rl = null;
const pipedLines = process.stdin.isTTY
  ? null
  : readFileSync(0, "utf8").split(/\r?\n/);
let pipedIndex = 0;

function input() {
  if (!rl) {
    rl = readline.createInterface({ input: process.stdin, output: process.stdout });
  }
  return rl;
}

async function ask(label) {
  if (pipedLines) {
    process.stdout.write(label);
    if (pipedIndex >= pipedLines.length) {
      throw new Error("Input ended.");
    }
    return pipedLines[pipedIndex++].trim();
  }
  return (await input().question(label)).trim();
}

async function pause() {
  await ask(dim("\nPress Enter to continue..."));
}

async function hidden(label) {
  if (!process.stdin.isTTY) {
    return ask(label);
  }
  if (rl) {
    rl.close();
    rl = null;
  }
  process.stdout.write(label);
  const stdin = process.stdin;
  stdin.setRawMode(true);
  stdin.resume();
  stdin.setEncoding("utf8");
  let value = "";
  return new Promise((resolve) => {
    const finish = (result) => {
      stdin.removeListener("data", onData);
      stdin.setRawMode(false);
      stdin.pause();
      process.stdout.write("\n");
      resolve(result);
    };
    const onData = (chunk) => {
      for (const char of chunk) {
        if (char === "\u0003") {
          stdin.setRawMode(false);
          process.stdout.write("\n");
          process.exit(130);
        }
        if (char === "\r" || char === "\n") {
          finish(value);
          return;
        }
        if (char === "\u007f" || char === "\b") {
          if (value.length > 0) {
            value = value.slice(0, -1);
            process.stdout.write("\b \b");
          }
        } else if (char >= " " && char !== "\u001b") {
          value += char;
          process.stdout.write("*");
        }
      }
    };
    stdin.on("data", onData);
  });
}

async function askPassword() {
  const first = await hidden("Password (12+ characters, hidden): ");
  if (first.length < 12) {
    throw new Error("Password must be at least 12 characters.");
  }
  const second = await hidden("Confirm password: ");
  if (first !== second) {
    throw new Error("Passwords do not match.");
  }
  return first;
}

function clear() {
  if (process.stdout.isTTY && !process.env.NO_CLEAR) {
    process.stdout.write("\x1b[2J\x1b[3J\x1b[H");
  }
}

function execute(args, password) {
  const env = { ...process.env };
  if (password !== undefined) {
    env.DCMS_ADMIN_PASSWORD = password;
  }
  const result = spawnSync(binary, args, {
    cwd: root,
    env,
    encoding: "utf8",
    windowsHide: true,
  });
  if (result.error) {
    throw result.error;
  }
  if (result.status !== 0) {
    const stderr = (result.stderr || "").replace(/^\d{8}.*\n?/gm, "").trim();
    const stdout = (result.stdout || "").replace(/^\d{8}.*\n?/gm, "").trim();
    throw new Error(stderr || stdout || `dcms-server exited with code ${result.status}`);
  }
  return result.stdout || "";
}

function parseJson(text) {
  const start = text.indexOf("{");
  const end = text.lastIndexOf("}");
  if (start < 0 || end <= start) {
    throw new Error(`Unexpected dcms-server output: ${text.trim()}`);
  }
  return JSON.parse(text.slice(start, end + 1));
}

function listMembers() {
  return parseJson(execute(["--list-members"]));
}

function validateUsername(username) {
  const normalized = username.toLowerCase();
  if (!/^[a-z0-9_.-]{3,40}$/.test(normalized)) {
    throw new Error("Username must be 3-40 characters using a-z, 0-9, _, . or -.");
  }
  return normalized;
}

async function askUsername() {
  return validateUsername(await ask("Username: "));
}

async function askDisplayName() {
  const displayName = await ask("Display name: ");
  if (displayName.length < 1 || displayName.length > 200) {
    throw new Error("Display name must be 1-200 characters.");
  }
  return displayName;
}

function formatRoles(roles) {
  return roles.length > 0 ? roles.join(", ") : dim("none");
}

function renderMembers(data) {
  if (!data.items || data.items.length === 0) {
    return "No members found.";
  }
  const rows = data.items.map((member) => [
    member.username,
    member.display_name,
    member.status,
    (member.roles || []).join(","),
    member.mfa_enabled ? "on" : "off",
  ]);
  const headers = ["USERNAME", "DISPLAY NAME", "STATUS", "ROLES", "MFA"];
  const widths = headers.map((header, index) =>
    Math.max(header.length, ...rows.map((row) => row[index].length)),
  );
  const line = (cells) =>
    cells.map((cell, index) => cell.padEnd(widths[index])).join("  ").trimEnd();
  return [
    dim(line(headers)),
    dim(widths.map((width) => "-".repeat(width)).join("  ")),
    ...rows.map((row) => line(row)),
  ].join("\n");
}

function showResult(parsed, successText) {
  console.log(green(`\n${successText}`));
  if (parsed.organization_slug) {
    console.log(dim(`Organisation: ${parsed.organization_slug}`));
  }
  if (parsed.roles) {
    console.log(`Roles: ${formatRoles(parsed.roles)}`);
  }
}

async function createMember(kind) {
  const presets = {
    admin: { label: "administrator", roles: ADMIN_ROLES },
    council: { label: "council/evaluator seat", roles: COUNCIL_ROLES },
    member: { label: "member", roles: MEMBER_ROLES },
  };
  let roles;
  if (kind === "custom") {
    console.log(dim(`Available roles: ${ALL_ROLES.join(", ")}`));
    const text = await ask("Roles (comma separated): ");
    roles = text
      .split(",")
      .map((role) => role.trim().toUpperCase())
      .filter(Boolean);
    if (roles.length === 0) {
      throw new Error("At least one role is required.");
    }
  } else {
    roles = presets[kind].roles;
  }

  const username = await askUsername();
  const displayName = await askDisplayName();
  console.log(dim(`Creating ${presets[kind]?.label ?? "member"} ${username}...`));
  const password = await askPassword();
  const parsed = parseJson(
    execute(["--bootstrap-member", username, displayName, roles.join(",")], password),
  );
  showResult(
    parsed,
    `Created ${parsed.username} with roles: ${formatRoles(parsed.roles || [])}.`,
  );
  console.log(yellow("Next: sign in, change the password, and enroll MFA."));
  return parsed.organization_slug;
}

async function listAndMaybeReturnOrganization() {
  const data = listMembers();
  console.log(
    `\n${bold("Organisation")}: ${cyan(data.organization_slug)}  ` +
      dim(`(${(data.items || []).length} members)`),
  );
  console.log(`\n${renderMembers(data)}\n`);
  return data.organization_slug;
}

async function changeRoles() {
  const data = listMembers();
  console.log(`\n${renderMembers(data)}\n`);
  const username = await askUsername();
  console.log(dim(`Available roles: ${ALL_ROLES.join(", ")}`));
  const text = await ask("New roles (comma separated): ");
  const roles = text
    .split(",")
    .map((role) => role.trim().toUpperCase())
    .filter(Boolean);
  if (roles.length === 0) {
    throw new Error("At least one role is required.");
  }
  const parsed = parseJson(
    execute(["--set-member-roles", username, roles.join(",")]),
  );
  showResult(parsed, `Updated roles for ${parsed.username}.`);
  return parsed.organization_slug;
}

async function changeStatus() {
  const data = listMembers();
  console.log(`\n${renderMembers(data)}\n`);
  const username = await askUsername();
  const action = (await ask("Action [s]uspend / [a]ctivate: ")).toLowerCase();
  if (action !== "s" && action !== "a") {
    throw new Error("Choose s or a.");
  }
  const status = action === "s" ? "SUSPENDED" : "ACTIVE";
  const parsed = parseJson(
    execute(["--set-member-status", username, status]),
  );
  showResult(
    parsed,
    parsed.changed === false
      ? `${parsed.username} is already ${parsed.status}.`
      : `${parsed.username} is now ${parsed.status}.`,
  );
  if (parsed.changed !== false && status === "SUSPENDED") {
    console.log(dim("All active sessions for that member were revoked."));
  }
  return parsed.organization_slug;
}

async function resetPassword() {
  const data = listMembers();
  console.log(`\n${renderMembers(data)}\n`);
  const username = await askUsername();
  const password = await askPassword();
  const parsed = parseJson(
    execute(["--reset-member-password", username], password),
  );
  showResult(parsed, `Password reset for ${parsed.username}.`);
  console.log(dim("All active sessions for that member were revoked."));
}

function header(organization) {
  console.log(bold("DCMS database TUI"));
  console.log(
    dim("Members, administrators, council seats, roles and passwords."),
  );
  if (organization) {
    console.log(`${dim("Organisation:")} ${cyan(organization)}`);
  }
  console.log(dim(`Server: ${path.relative(root, binary)}`));
  console.log("");
}

function menu() {
  console.log(`${cyan("1")}  List members`);
  console.log(`${cyan("2")}  Add administrator`);
  console.log(`${cyan("3")}  Add council / evaluator seat`);
  console.log(`${cyan("4")}  Add normal member`);
  console.log(`${cyan("5")}  Add member with custom roles`);
  console.log(`${cyan("6")}  Change member roles`);
  console.log(`${cyan("7")}  Suspend or reactivate member`);
  console.log(`${cyan("8")}  Reset member password`);
  console.log(`${cyan("9")}  Role reference`);
  console.log(`${cyan("0")}  Exit`);
  console.log("");
}

function roleReference() {
  clear();
  console.log(bold("Role reference\n"));
  const descriptions = {
    ADMIN: "Membership and operational administration.",
    DMC_MEMBER: "DevCoin Monetary Council voting member.",
    EVALUATOR: "Independent evaluator and audit reviewer.",
    MARKET_ADMIN: "Marketplace moderation and listing administration.",
    BOUNTY_REVIEWER: "Educational submission reviewer.",
    AUDITOR: "Read-only access to full financial and governance history.",
    MEMBER: "Ordinary member.",
  };
  for (const role of ALL_ROLES) {
    console.log(`${cyan(role.padEnd(16))} ${descriptions[role]}`);
  }
  console.log(
    "\n" +
      dim(
        "The HTTP admin API cannot mint DMC_MEMBER or EVALUATOR. Use this TUI\n" +
          "or the CLI for council seats. Never remove the last active ADMIN.",
      ),
  );
}

async function main() {
  if (!existsSync(binary)) {
    console.error(red(`Server binary not found: ${binary}`));
    console.error("Build it first: make compile");
    process.exit(1);
  }

  let organization = "";
  try {
    organization = listMembers().organization_slug;
  } catch {
    // The database may not be initialised yet; the menu still explains how.
    organization = "";
  }

  for (;;) {
    clear();
    header(organization);
    menu();
    const choice = await ask("Select an option: ");
    if (choice === "0" || choice.toLowerCase() === "q") {
      break;
    }
    try {
      if (choice === "1") {
        organization = await listAndMaybeReturnOrganization();
      } else if (choice === "2") {
        organization = (await createMember("admin")) || organization;
      } else if (choice === "3") {
        organization = (await createMember("council")) || organization;
      } else if (choice === "4") {
        organization = (await createMember("member")) || organization;
      } else if (choice === "5") {
        organization = (await createMember("custom")) || organization;
      } else if (choice === "6") {
        organization = (await changeRoles()) || organization;
      } else if (choice === "7") {
        organization = (await changeStatus()) || organization;
      } else if (choice === "8") {
        await resetPassword();
      } else if (choice === "9") {
        roleReference();
      } else {
        console.log(red("Unknown option."));
      }
    } catch (error) {
      console.error(`\n${red("Error:")} ${error.message}`);
    }
    await pause();
  }

  if (rl) {
    rl.close();
  }
  console.log(dim("Bye."));
}

process.on("SIGINT", () => {
  if (rl) {
    rl.close();
  }
  process.stdout.write("\n");
  process.exit(0);
});

main().catch((error) => {
  console.error(red(`Fatal: ${error.message}`));
  process.exit(1);
});
