import { readFileSync } from "node:fs";
import { gunzipSync } from "node:zlib";
import { beforeAll, expect, test } from "vitest";
import { type Board, CELLS, EACH, EMPTY, count, moves, over, play, result } from "../src/rules.ts";
import { Engine } from "../src/wasm.ts";

const file = (name: string) => readFileSync(new URL(`../public/${name}`, import.meta.url));
let engine: Engine;
beforeAll(async () => {
  engine = await Engine.load(file("engine.wasm"));
  engine.ends(6, gunzipSync(file("endings.bin.gz")));
});

/** The same chance every time. */
function dice(seed: number): (n: number) => number {
  let s = seed;
  return (n) => {
    s = (Math.imul(s, 1664525) + 1013904223) >>> 0;
    return Math.floor((s / 2 ** 32) * n);
  };
}

test("the page and the engine play by the same rules", () => {
  const luck = dice(7);
  for (let g = 0; g < 400; g++) {
    let b: Board = EMPTY;
    while (!over(b)) {
      const can = moves(b);
      expect([...engine.can(b)].sort((x, y) => x - y)).toEqual([...can].sort((x, y) => x - y));
      const move = can[luck(can.length)];
      const next = play(b, move);
      const { over: done, ...same } = engine.after(b, move);
      expect(next).toEqual(same);
      expect(over(next)).toBe(done);
      b = next;
    }
    expect(b.laid).toBe(2 * EACH);
  }
});

test("a search never does what is not allowed, and finds a stone that can be taken for the win", () => {
  const net = new ArrayBuffer(2 * 79915);
  engine.net(net); // knows nothing at all
  // Theirs at 8 stands beside mine at 7. Going from 14 up to 9 takes it, and the last stone alone has lost.
  const b: Board = {
    mine: (1 << 7) | (1 << 14),
    theirs: (1 << 8) | (1 << 24),
    laid: 24,
    chain: -1,
    quiet: 0,
    who: 0,
  };
  engine.start(b, 1);
  engine.think(200);
  const { choices } = engine.choices();
  expect(new Set(choices.map((c) => c.move)).size).toBe(choices.length);
  for (const c of choices) expect(moves(b)).toContain(c.move);
  const best = play(b, choices[0].move);
  expect(over(best)).toBe(true);
  expect(best.who).toBe(1);
  expect(result(best)).toBe(-1);
});

test("the endings are the ones that were worked out", () => {
  // Two against two, side by side: mine at 0 1, theirs at 23 24.
  expect(engine.truth(0b11, (1 << 23) | (1 << 24))).toBe(0);
  // Four against two have always won.
  const luck = dice(3);
  for (let k = 0; k < 2000; k++) {
    let mine = 0;
    let theirs = 0;
    while (count(mine) < 4) mine |= 1 << luck(CELLS);
    while (count(theirs) < 2) theirs |= (1 << luck(CELLS)) & ~mine;
    expect(engine.truth(mine, theirs)).toBe(1);
    expect(engine.truth(theirs, mine)).toBe(-1);
  }
});
