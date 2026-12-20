import { spawn, spawnSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..", "..");
const isWindows = process.platform === "win32";
const serverBinary =
  process.env.DCMS_SERVER_BIN ||
  path.join(root, "build", "dev", isWindows ? "dcms-server.exe" : "dcms-server");

if (!fs.existsSync(serverBinary)) {
  console.error(
    `DCMS server binary not found at ${serverBinary}. Build the server or set DCMS_SERVER_BIN.`,
  );
  process.exit(1);
}

const port = process.env.DCMS_LISTEN_PORT || "8080";
const tempDir = path.join(os.tmpdir(), "dcms-playwright-" + port);
const databasePath = path.join(tempDir, "dcms.db");

fs.rmSync(tempDir, { recursive: true, force: true });
fs.mkdirSync(tempDir, { recursive: true });

const env = {
  ...process.env,
  DCMS_ENV: "test",
  DCMS_DATABASE_PATH: databasePath,
  DCMS_DATABASE_URL: "",
  DCMS_MFA_KEY: "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
  DCMS_LISTEN_ADDRESS: "127.0.0.1",
  DCMS_LISTEN_PORT: port,
  DCMS_PUBLIC_ORG_SLUG: "developers-club",
  DCMS_DISABLE_RATE_LIMIT: "1",
  DCMS_MIGRATIONS_DIR: path.join(root, "database", "migrations-sqlite"),
  DCMS_STATIC_DIR: path.join(root, "frontend", "public"),
  DCMS_CONTENT_DIR: path.join(root, "content"),
  DCMS_EVIDENCE_ROOT: path.join(tempDir, "runtime-data"),
  DCMS_COOKIE_SECURE: "false",
  DCMS_DATABASE_POOL_SIZE: "4",
};

function run(commandArgs, label) {
  const result = spawnSync(serverBinary, commandArgs, {
    cwd: root,
    env,
    stdio: "inherit",
  });
  if (result.error || result.status !== 0) {
    console.error(`${label} failed: ${result.error ? result.error.message : result.status}`);
    process.exit(result.status || 1);
  }
}

function cleanup() {
  try {
    fs.rmSync(tempDir, { recursive: true, force: true });
  } catch {
    // Best effort; the next run removes the temp directory at startup.
  }
}

run(["--migrate"], "migration");
run(["--seed-dev"], "development seed");

const server = spawn(serverBinary, [], {
  cwd: root,
  env,
  stdio: "inherit",
});

let shuttingDown = false;
function shutdown() {
  if (shuttingDown) {
    return;
  }
  shuttingDown = true;
  if (server.exitCode !== null) {
    cleanup();
    process.exit(0);
  }
  server.once("exit", function () {
    cleanup();
    process.exit(0);
  });
  server.kill();
  setTimeout(function () {
    cleanup();
    process.exit(0);
  }, 3000).unref();
}

process.on("SIGINT", shutdown);
process.on("SIGTERM", shutdown);
process.on("exit", cleanup);

server.on("exit", function (code) {
  cleanup();
  process.exit(code === null ? 1 : code);
});
