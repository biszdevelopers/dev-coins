import { defineConfig } from "@playwright/test";

const port = process.env.DCMS_LISTEN_PORT || "8080";
const externalBaseUrl = process.env.DCMS_BASE_URL || "";
const baseURL = externalBaseUrl || `http://127.0.0.1:${port}`;

export default defineConfig({
  testDir: "tests/browser",
  timeout: 30000,
  fullyParallel: false,
  workers: 1,
  reporter: [["list"]],
  webServer: externalBaseUrl
    ? undefined
    : {
        command: "node tests/browser/start-server.mjs",
        url: `http://127.0.0.1:${port}/api/v1/health`,
        reuseExistingServer: false,
        timeout: 120000,
        stdout: "pipe",
        stderr: "pipe",
      },
  use: {
    baseURL: baseURL,
    headless: true,
    ignoreHTTPSErrors: false,
    trace: "retain-on-failure",
    screenshot: "only-on-failure",
  },
});
