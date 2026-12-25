import { defineConfig } from "vitest/config";

export default defineConfig({
  base: process.env.SIGA_BASE ?? "/",
  build: { target: "es2023", outDir: "dist" },
  worker: { format: "es" },
  test: { include: ["test/**/*.test.ts"] },
});
