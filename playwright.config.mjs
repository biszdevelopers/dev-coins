import { defineConfig } from "@playwright/test";

const serverCommand =
  process.platform === "win32"
    ? ".build\\dev\\dcms-server.exe"
    : ".build/dev/dcms-server";

export default defineConfig({
  testDir: "tests/browser",
  timeout: 30000,
  fullyParallel: false,
  workers: 1,
  reporter: [["list"]],
  webServer: {
    command: serverCommand,
    url: "http://127.0.0.1:8080/api/v1/health",
    reuseExistingServer: true,
    timeout: 60000,
    stdout: "pipe",
    stderr: "pipe",
  },
  use: {
    baseURL: process.env.DCMS_BASE_URL || "http://127.0.0.1:8080",
    headless: true,
    ignoreHTTPSErrors: false,
    trace: "retain-on-failure",
    screenshot: "only-on-failure",
  },
});
