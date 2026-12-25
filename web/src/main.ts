import "@fontsource/lalezar/latin-400.css";
import "@fontsource/lalezar/arabic-400.css";
import "@fontsource-variable/mada/wght.css";
import "./style.css";
import { chapters } from "./chapters.ts";
import { h, s } from "./dom.ts";
import { MOST, board as few, outcomes, ready } from "./ending.ts";
import { think } from "./engine.ts";
import { Game } from "./game.ts";
import { levels } from "./levels.json";
import {
  type Board,
  CELLS,
  MIDDLE,
  QUIET,
  STOP,
  count,
  from,
  has,
  laying,
  moves,
  over,
  stones,
  to,
} from "./rules.ts";
import { type Tongue, words } from "./say.ts";
import { type Marks, Scene } from "./scene.ts";

const store = {
  get: (k: string) => {
    try {
      return localStorage.getItem(`siga.${k}`);
    } catch {
      return null;
    }
  },
  set: (k: string, v: string) => {
    try {
      localStorage.setItem(`siga.${k}`, v);
    } catch {
      // Nothing is kept then. The game goes on.
    }
  },
};
const asked = new URLSearchParams(location.search).get("lang") ?? store.get("lang");
let tongue: Tongue = (asked ?? navigator.language).startsWith("ar") ? "ar" : "en";
let say = words[tongue];

const best = levels[levels.length - 1];
const wish = {
  level: Math.min(levels.length - 1, Number(store.get("level") ?? 1) || 0),
  first: (store.get("first") === "1" ? 1 : 0) as 0 | 1,
  red: store.get("red") === "yes",
};

let game = Game.load(store.get("game")) ?? new Game(wish.first);
let chosen: number | undefined;
let note = "";
let advice: Marks["path"];
let busy: AbortController | undefined;
let judged: number[] | "now" | undefined;
let seen: number | undefined;
/** Not a game but a board that is being set up, with your stones, its stones, and who is to move. */
let ending: { yours: number; its: number; you: boolean; told?: Map<number, number>; board?: Board } | undefined;

const scene = new Scene(press);
const status = h("p", { class: "status", role: "status" });
const tools = h("div", { class: "tools" });
const count_ = h("p", { class: "count" });
const review = h("section", { class: "review", "aria-live": "off" });
const wall = h("div", { class: "wall" });
document.querySelector("#siga")?.replaceChildren(scene.root, wall);

const pale = (): 0 | 1 => (wish.red ? (game.you === 0 ? 1 : 0) : game.you);
const pause = (ms: number) => new Promise((r) => setTimeout(r, ms));

/** What can be pressed now. */
function open(): number[] {
  const b = game.now;
  if (!game.yours || busy) return [];
  const can = moves(b);
  if (laying(b)) return can;
  if (chosen !== undefined) return can.filter((m) => from(m) === chosen).map(to);
  return [...new Set(can.map(from))].filter((i) => i >= 0);
}

function draw(): void {
  if (ending) return drawEnding();
  const b = seen === undefined ? game.now : game.boards[seen];
  const [mine, its] = [stones(b, game.you), stones(b, game.you === 0 ? 1 : 0)];
  const can = seen === undefined ? open() : [];
  const last = seen === undefined ? game.done.at(-1) : game.done[seen - 1];
  const path =
    advice ?? (last !== undefined && from(last) >= 0 && !chosen ? [{ from: from(last), to: to(last) }] : []);
  scene.mark({ open: laying(b) ? [] : can, chosen, path });
  scene.name(
    say.board,
    Array.from({ length: CELLS }, (_, i) =>
      say.cell(
        Math.floor(i / 5) + 1,
        (i % 5) + 1,
        has(mine, i) ? say.mine : has(its, i) ? say.its : i === MIDDLE ? say.middle : say.empty,
      ),
    ),
    (i) => can.includes(i) || (chosen !== undefined && has(mine, i)),
  );
  scene.root.classList.toggle("laying", laying(b) && can.length > 0);

  status.textContent = [note, line()].filter(Boolean).join(" ");
  const calm = QUIET - game.now.quiet;
  count_.textContent = laying(game.now)
    ? ""
    : [
        say.left(game.left(game.you), game.left(game.you === 0 ? 1 : 0)),
        !game.over && calm <= 25 ? say.quiet(calm) : "",
      ]
        .filter(Boolean)
        .join(tongue === "ar" ? "، " : ", ");
  tools.replaceChildren(
    ...[
      game.yours && game.now.chain >= 0 && h("button", { class: "main", click: () => void act(STOP) }, say.stop),
      game.over && h("button", { class: "main", click: () => begin() }, say.fresh),
      game.yours && h("button", { click: () => void advise(), disabled: busy !== undefined }, say.hint),
      game.done.length > 0 && !game.over && h("button", { click: back }, say.back),
    ].filter((x) => x !== false),
  );
  drawReview();
}

function line(): string {
  const b = game.now;
  if (game.over) {
    const alone = count(b.mine) < 2 || count(b.theirs) < 2;
    return `${game.end > 0 ? say.won : game.end < 0 ? say.lost : say.even} ${alone ? say.why.alone : say.why.quiet}`;
  }
  if (!game.yours) return say.thinking;
  if (laying(b)) return b.laid % 2 === 0 ? say.lay2 : say.lay1;
  if (b.chain >= 0) return say.again;
  return chosen === undefined ? say.move : say.chosen;
}

/** Put the stones as they stand, moving the one that moved. */
function stand(move?: number): number {
  const b = game.now;
  return scene.show(
    [stones(b, 0), stones(b, 1)],
    b.laid,
    move !== undefined && from(move) >= 0 ? [from(move), to(move)] : undefined,
  );
}

function press(i: number): void {
  if (ending) return pressEnding(i);
  if (seen !== undefined || !game.yours || busy) return;
  const b = game.now;
  if (laying(b)) {
    if (moves(b).includes(i)) void act(i);
    return;
  }
  if (chosen !== undefined) {
    const m = moves(b).find((x) => from(x) === chosen && to(x) === i);
    if (m !== undefined) return void act(m);
  }
  if (b.chain < 0) chosen = has(b.mine, i) && chosen !== i ? i : undefined;
  draw();
}

async function act(move: number): Promise<void> {
  const before = game.now;
  game.do(move);
  advice = undefined;
  note = "";
  chosen = game.now.chain >= 0 && game.yours ? game.now.chain : undefined;
  if (game.yours && !laying(before) && game.now.chain < 0) note = say.passed;
  store.set("game", game.save());
  stand(move);
  draw();
  if (!game.yours && !game.over) await reply();
  if (game.over) void judge();
}

/** The other player's turn, all of it. */
async function reply(): Promise<void> {
  const stop = new AbortController();
  busy = stop;
  const mine = game;
  const level = levels[wish.level];
  let took = 0;
  let passed = false;
  draw();
  try {
    while (!game.over && !game.yours) {
      const [thought] = await Promise.all([think(level.net, game.now, level.looks, stop.signal), pause(520)]);
      if (stop.signal.aborted || game !== mine) return;
      const before = game.now;
      const m = pick(thought.choices, level.heat);
      game.do(m);
      took += count(before.theirs) - count(stones(game.now, game.you));
      passed = !game.over && !game.yours && game.now.chain < 0 && !laying(before);
      store.set("game", game.save());
      const time = stand(m);
      busy = game.yours || game.over ? undefined : stop;
      note = [took > 0 ? say.took(took) : "", passed ? say.passedYou : ""].filter(Boolean).join(" ");
      draw();
      // The turn is yours, and you may be quicker than the stones.
      if (!busy) return;
      await pause(time + (took ? 250 : 0));
    }
  } catch (why) {
    console.error(why);
    if (game === mine) status.textContent = say.sorry;
  } finally {
    if (busy === stop) busy = undefined;
  }
}

/** The most looked at, or by chance among them for a player that is meant to err. */
function pick(choices: { move: number; share: number }[], heat: number): number {
  if (heat <= 0) return choices[0].move;
  const w = choices.map((c) => c.share ** (1 / heat));
  let r = Math.random() * w.reduce((a, b) => a + b, 0);
  for (const [k, x] of w.entries()) if ((r -= x) <= 0) return choices[k].move;
  return choices[0].move;
}

async function advise(): Promise<void> {
  const stop = new AbortController();
  busy = stop;
  const mine = game.now;
  draw();
  try {
    const { choices } = await think(best.net, mine, best.looks, stop.signal);
    if (game.now !== mine || stop.signal.aborted) return;
    const m = choices[0].move;
    if (m === STOP) note = say.stop;
    else if (from(m) >= 0) advice = [{ from: from(m), to: to(m) }];
    busy = undefined;
    draw();
    if (laying(mine)) scene.mark({ chosen: m });
  } catch (why) {
    console.error(why);
    status.textContent = say.sorry;
  } finally {
    if (busy === stop) busy = undefined;
  }
}

function back(): void {
  busy?.abort();
  busy = undefined;
  if (!game.back()) return;
  chosen = undefined;
  advice = undefined;
  note = "";
  store.set("game", game.save());
  stand();
  draw();
}

/** Bring the board, and what is said of it, into view. Beside the board on a wide screen, that is the top of the wall. */
function show(): void {
  (matchMedia("(min-width: 62rem)").matches ? wall : scene.root).scrollIntoView({ block: "start" });
}

function begin(): void {
  busy?.abort();
  busy = undefined;
  ending = undefined;
  chosen = undefined;
  advice = undefined;
  judged = undefined;
  seen = undefined;
  note = "";
  game = new Game(wish.first);
  store.set("game", game.save());
  scene.colours(pale());
  draw();
  show();
  if (!game.yours) void reply();
}

/** How likely you were to win at each moment, as the strongest player sees it. */
async function judge(): Promise<void> {
  const mine = game;
  if (judged !== undefined) return;
  judged = "now";
  draw();
  const all: number[] = [];
  try {
    for (const b of mine.boards) {
      const v = over(b)
        ? (b.who === mine.you ? 1 : -1) * Math.sign(count(b.mine) - count(b.theirs))
        : (b.who === mine.you ? 1 : -1) * (await think(best.net, b, 120)).value;
      if (game !== mine) return;
      all.push(Math.round(50 + 50 * v));
    }
    judged = all;
  } catch (why) {
    console.error(why);
    judged = undefined;
  }
  draw();
}

function drawReview(): void {
  if (judged === undefined || !game.over) return void review.replaceChildren();
  if (judged === "now") return void review.replaceChildren(h("p", {}, say.judging));
  const all = judged;
  const n = all.length - 1;
  const [w, tall] = [400, 110];
  const x = (k: number) => (w * k) / Math.max(1, n);
  const y = (p: number) => 5 + ((tall - 10) * (100 - p)) / 100;
  const at = seen ?? n;
  const slide = h("input", {
    type: "range",
    min: 0,
    max: n,
    value: at,
    "aria-label": say.turned,
  }) as HTMLInputElement;
  const label = h("p", { class: "moment" });
  const dot = s("circle", { r: 5, class: "dot" });
  const tell = (k: number) => {
    label.textContent = `${say.moment(k, n)}${tongue === "ar" ? "، " : ", "}${say.chance(all[k])}`;
    slide.setAttribute("aria-valuetext", label.textContent);
    dot.setAttribute("cx", String(x(k)));
    dot.setAttribute("cy", String(y(all[k])));
  };
  slide.addEventListener("input", () => {
    const k = Number(slide.value);
    seen = k === n ? undefined : k;
    const b = game.boards[k];
    scene.show([stones(b, 0), stones(b, 1)], b.laid);
    tell(k);
    const m = game.done[k - 1];
    scene.mark({ path: m !== undefined && from(m) >= 0 ? [{ from: from(m), to: to(m) }] : [] });
  });
  tell(at);
  const line = all.map((p, k) => `${k ? "L" : "M"}${x(k).toFixed(1)} ${y(p).toFixed(1)}`).join("");
  review.replaceChildren(
    h("h2", {}, say.turned),
    h("p", {}, say.turnedWhat),
    s(
      "svg",
      { viewBox: `-6 0 ${w + 12} ${tall}`, class: "tide", "aria-hidden": "true" },
      s("path", { class: "half", d: `M0 ${y(50)}H${w}` }),
      s("path", { class: "line", d: line }),
      dot,
    ),
    slide,
    label,
  );
}

function pressEnding(i: number): void {
  if (!ending) return;
  const bit = 1 << i;
  const all = count(ending.yours | ending.its);
  if (ending.yours & bit) [ending.yours, ending.its] = [ending.yours & ~bit, ending.its | bit];
  else if (ending.its & bit) ending.its &= ~bit;
  else if (all < MOST) ending.yours |= bit;
  void tell();
}
/** Ask what the board that was set up comes to. */
async function tell(): Promise<void> {
  if (!ending) return;
  const mine = ending;
  const sides: [number, number] = game.you === 0 ? [mine.yours, mine.its] : [mine.its, mine.yours];
  scene.show(sides, 0);
  const b = mine.you ? few(mine.yours, mine.its, game.you) : few(mine.its, mine.yours, game.you === 0 ? 1 : 0);
  mine.board = b;
  mine.told = undefined;
  drawEnding();
  if (!ready(b)) return;
  try {
    const told = await outcomes(b);
    if (ending !== mine || mine.board !== b) return;
    mine.told = told;
    drawEnding();
  } catch (why) {
    console.error(why);
    status.textContent = say.sorry;
  }
}
function drawEnding(): void {
  if (!ending) return;
  const { yours, its, told, you } = ending;
  scene.root.classList.add("laying");
  scene.name(
    say.board,
    Array.from({ length: CELLS }, (_, i) =>
      say.cell(Math.floor(i / 5) + 1, (i % 5) + 1, has(yours, i) ? say.mine : has(its, i) ? say.its : say.empty),
    ),
    () => true,
  );
  scene.mark({ path: [...(told ?? [])].map(([m, worth]) => ({ from: from(m), to: to(m), worth })) });
  const best = told?.size ? Math.max(...told.values()) : undefined;
  const outcome =
    best === undefined
      ? told
        ? say.ends.shut
        : say.ends.how
      : best === 0
        ? say.ends.even
        : best > 0 === you
          ? say.ends.you
          : say.ends.it;
  status.textContent = `${you ? say.ends.yours : say.ends.its} ${outcome}`;
  count_.textContent = "";
  tools.replaceChildren(
    h(
      "button",
      {
        click: () => {
          if (ending) ending.you = !ending.you;
          void tell();
        },
      },
      you ? say.ends.toIt : say.ends.toYou,
    ),
    h("button", { click: () => void showEnding() }, say.ends.another),
    h("button", { class: "main", click: leaveEnding }, say.ends.leave),
  );
  review.replaceChildren();
}
/** A board by chance where it matters what is done. */
async function showEnding(): Promise<void> {
  busy?.abort();
  busy = undefined;
  chosen = undefined;
  seen = undefined;
  for (let tries = 0; tries < 200; tries++) {
    const cells = new Set<number>();
    const n = 4 + Math.floor(Math.random() * 3);
    while (cells.size < n) cells.add(Math.floor(Math.random() * CELLS));
    const mine = Math.floor(n / 2) + (n % 2 && Math.random() < 0.5 ? 1 : 0);
    const bits = (c: number[]) => c.reduce((a, i) => a | (1 << i), 0);
    const [yours, its] = [bits([...cells].slice(0, mine)), bits([...cells].slice(mine))];
    const told = await outcomes(few(yours, its, game.you));
    if (new Set(told.values()).size < 2) continue;
    ending = { yours, its, you: true };
    break;
  }
  show();
  await tell();
}
function leaveEnding(): void {
  ending = undefined;
  scene.root.classList.remove("laying");
  scene.clear();
  stand();
  draw();
  if (!game.yours && !game.over) void reply();
}

/** One choice among a few. */
function choice(title: string, name: string, all: string[], on: number, set: (k: number) => void): HTMLElement {
  return h(
    "fieldset",
    {},
    h("legend", {}, title),
    ...all.map((label, k) =>
      h(
        "label",
        {},
        h("input", { type: "radio", name, value: k, checked: k === on, change: () => set(k) }),
        h("span", {}, label),
      ),
    ),
  );
}

function build(): void {
  say = words[tongue];
  document.documentElement.lang = tongue;
  document.documentElement.dir = tongue === "ar" ? "rtl" : "ltr";
  document.title = say.page;
  const keep = (k: string, v: string) => store.set(k, v);
  wall.replaceChildren(
    h(
      "header",
      {},
      h("h1", {}, say.title),
      h(
        "button",
        {
          class: "tongue",
          lang: tongue === "ar" ? "en" : "ar",
          click: () => {
            tongue = tongue === "ar" ? "en" : "ar";
            keep("lang", tongue);
            note = "";
            build();
            draw();
          },
        },
        say.other,
      ),
    ),
    h("p", { class: "what" }, say.what),
    h(
      "section",
      { class: "play" },
      status,
      count_,
      tools,
      review,
      h(
        "form",
        {
          submit: (e) => {
            e.preventDefault();
            begin();
          },
        },
        choice(say.opponent, "level", say.levels, wish.level, (k) => {
          wish.level = k;
          keep("level", String(k));
        }),
        choice(say.first, "first", [say.you, say.it], wish.first, (k) => {
          wish.first = k === 1 ? 1 : 0;
          keep("first", String(k));
        }),
        choice(say.playWith, "stones", [say.pale, say.red], wish.red ? 1 : 0, (k) => {
          wish.red = k === 1;
          keep("red", k === 1 ? "yes" : "no");
        }),
        h("button", { class: "main" }, say.start),
      ),
    ),
    ...chapters(tongue, () => void showEnding()),
  );
}

build();
scene.colours(pale());
stand();
draw();
if (!game.yours && !game.over) void reply();
else if (game.over) void judge();
