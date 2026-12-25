import AxeBuilder from "@axe-core/playwright";
import { type Page, expect, test } from "@playwright/test";

const eyes = (page: Page) => page.locator(".eyes button");
const status = (page: Page) => page.getByRole("status");
/** The eyes that can be pressed now. */
const open = async (page: Page): Promise<number[]> =>
  eyes(page).evaluateAll((all) => all.flatMap((b, i) => (b.getAttribute("aria-disabled") === "false" ? [i] : [])));
/** Where the chosen stone can go: the empty ones among them. */
const goals = async (page: Page): Promise<number[]> => {
  const all = await open(page);
  const names = await eyes(page).evaluateAll((e) => e.map((b) => b.getAttribute("aria-label") ?? ""));
  return all.filter((i) => names[i].includes("empty"));
};
/** Wait until it is your turn, or the game is over. */
const turn = (page: Page) => expect(status(page)).not.toContainText("It is thinking", { timeout: 60_000 });

async function layAll(page: Page): Promise<void> {
  for (let k = 0; k < 12; k++) {
    await turn(page);
    const can = await open(page);
    await eyes(page)
      .nth(can[(k * 7) % can.length])
      .click();
  }
  await turn(page);
}

test.beforeEach(async ({ page }) => {
  const wrong: string[] = [];
  page.on("pageerror", (e) => wrong.push(String(e)));
  page.on("console", (m) => m.type() === "error" && wrong.push(m.text()));
  page.on("requestfailed", (r) => wrong.push(`${r.url()} ${r.failure()?.errorText}`));
  // Nothing may be asked of anyone else.
  page.on("request", (r) => {
    const { hostname, protocol } = new URL(r.url());
    if (hostname !== "localhost" && protocol !== "blob:" && protocol !== "data:") wrong.push(`asked ${r.url()}`);
  });
  (page as unknown as { wrong: string[] }).wrong = wrong;
  await page.goto("/?lang=en");
});
test.afterEach(({ page }) => {
  expect((page as unknown as { wrong: string[] }).wrong).toEqual([]);
});

test("a game can be begun, played, taken back, and found again", async ({ page }) => {
  await expect(status(page)).toContainText("Lay two stones");
  await layAll(page);
  await expect(page.locator(".stone")).toHaveCount(24);
  await expect(page.locator(".count")).toHaveText(/You have 1?\d, it has 1?\d/);

  const can = await open(page);
  expect(can.length).toBeGreaterThan(0);
  await eyes(page).nth(can[0]).click();
  await expect(status(page)).toContainText("Now choose where it goes");
  const goes = await goals(page);
  await eyes(page).nth(goes[0]).click();
  await turn(page);

  await page.getByRole("button", { name: "Take back" }).click();
  await expect(status(page)).toContainText("Your turn");
  expect(await open(page)).toEqual(can);

  await page.getByRole("button", { name: "Show me a move" }).click();
  await expect(page.locator(".ground .path")).toHaveCount(1, { timeout: 60_000 });

  await page.reload();
  await expect(page.locator(".stone")).toHaveCount(24);
  expect(await open(page)).toEqual(can);
});

test("a game that is over can be looked through again", async ({ page }) => {
  await page.evaluate(() => localStorage.setItem("siga.level", "0"));
  await page.reload();
  await layAll(page);
  for (let k = 0; k < 400; k++) {
    await turn(page);
    if (await page.getByRole("button", { name: "New game" }).isVisible()) break;
    const stop = page.getByRole("button", { name: "Stop here" });
    if (await stop.isVisible()) {
      await stop.click();
      continue;
    }
    const can = await open(page);
    // A stone that may take again is chosen already.
    if ((await goals(page)).length === 0)
      await eyes(page)
        .nth(can[k % can.length])
        .click();
    const goes = await goals(page);
    await eyes(page)
      .nth(goes[k % goes.length])
      .click();
  }
  await expect(status(page)).toContainText(/You won|It won|Even/);
  await expect(page.getByRole("heading", { name: "Where the game turned" })).toBeVisible({ timeout: 60_000 });
  const slide = page.getByRole("slider");
  await slide.focus();
  await page.keyboard.press("Home");
  await expect(page.locator(".moment")).toContainText("Move 0");
  await page.getByRole("button", { name: "New game" }).click();
  await expect(status(page)).toContainText("Lay two stones");
  await expect(page.locator(".stone")).toHaveCount(0);
});

test("endings say what every move comes to", async ({ page }) => {
  await page.getByRole("button", { name: "Set up an ending" }).click();
  await expect(status(page)).toContainText("Played perfectly", { timeout: 60_000 });
  const marks = page.locator(".ground path.path");
  expect(await marks.count()).toBeGreaterThan(1);
  await page.getByRole("button", { name: "Let it move first" }).click();
  await expect(page.getByRole("button", { name: "Let me move first" })).toBeVisible();
  await page.getByRole("button", { name: "Back to the game" }).click();
  await expect(status(page)).toContainText("Lay two stones");
});

test("it can be played with the keyboard alone", async ({ page }) => {
  await eyes(page).nth(12).focus();
  await page.keyboard.press("ArrowUp");
  await expect(eyes(page).nth(7)).toBeFocused();
  await expect(eyes(page).nth(7)).toHaveAccessibleName("Row 2, column 3: empty");
  await page.keyboard.press("Enter");
  await expect(eyes(page).nth(7)).toHaveAccessibleName("Row 2, column 3: your stone");
  await expect(status(page)).toContainText("Lay one more");
});

test("Arabic, and nothing that keeps anyone out", async ({ page }) => {
  await page.getByRole("button", { name: "العربية" }).click();
  await expect(page.locator("html")).toHaveAttribute("dir", "rtl");
  await expect(page.getByRole("heading", { level: 1 })).toHaveText("السيجة");
  expect(await page.evaluate(() => document.documentElement.scrollWidth - innerWidth)).toBeLessThanOrEqual(0);
  for (const lang of ["en", "ar"]) {
    await page.goto(`/?lang=${lang}`);
    await page.evaluate(() => document.fonts.ready);
    const { violations } = await new AxeBuilder({ page }).analyze();
    expect(violations.map((v) => `${v.id}: ${v.nodes[0].target}`)).toEqual([]);
  }
});
