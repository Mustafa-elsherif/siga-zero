import { defineConfig, devices } from "@playwright/test";

const ci = process.env.CI !== undefined;
export default defineConfig({
  testDir: "e2e",
  timeout: 180_000,
  retries: ci ? 1 : 0,
  workers: 1,
  reporter: ci ? [["github"], ["list"]] : "list",
  use: { baseURL: "http://localhost:4185", trace: "retain-on-failure", navigationTimeout: 30_000 },
  projects: [
    { name: "computer", use: { ...devices["Desktop Chrome"], channel: "chrome" } },
    { name: "phone", use: { ...devices["Pixel 7"], channel: "chrome" } },
    ...(ci ? [{ name: "iphone", use: { ...devices["iPhone 15"] } }] : []),
  ],
  webServer: { command: "npm run preview", url: "http://localhost:4185", reuseExistingServer: !ci },
});
