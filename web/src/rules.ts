// The rules, as core/board.hpp has them. test/rules.test.ts plays thousands of games through both.

export const N = 5;
export const CELLS = 25;
export const MIDDLE = 12;
export const EACH = 12;
export const QUIET = 50;
export const STOP = 125;

export interface Board {
  /** Stones of the player whose turn it is, one bit for each cell. */
  readonly mine: number;
  readonly theirs: number;
  /** Stones laid so far, by both. */
  readonly laid: number;
  /** The stone that has just taken and may take again, or -1. */
  readonly chain: number;
  /** Moves since a stone was last taken. */
  readonly quiet: number;
  /** Whose turn it is: 0 laid the first two. */
  readonly who: 0 | 1;
}

export const EMPTY: Board = { mine: 0, theirs: 0, laid: 0, chain: -1, quiet: 0, who: 0 };

const ROW = [-1, 0, 1, 0];
const COL = [0, 1, 0, -1];

export function step(cell: number, way: number, far = 1): number {
  const r = Math.floor(cell / N) + ROW[way] * far;
  const c = (cell % N) + COL[way] * far;
  return r < 0 || r >= N || c < 0 || c >= N ? -1 : r * N + c;
}

export const has = (stones: number, cell: number): boolean => ((stones >> cell) & 1) === 1;
export function count(stones: number): number {
  let n = 0;
  for (let b = stones; b; b &= b - 1) n++;
  return n;
}
export const laying = (b: Board): boolean => b.laid < 2 * EACH;
export const stones = (b: Board, who: 0 | 1): number => (b.who === who ? b.mine : b.theirs);

/** What the stone arriving at `cell` would take. */
export function taken(b: Board, cell: number, friends: number): number {
  let out = 0;
  for (let w = 0; w < 4; w++) {
    const a = step(cell, w);
    const c = step(cell, w, 2);
    if (c >= 0 && a !== MIDDLE && has(b.theirs, a) && has(friends, c)) out |= 1 << a;
  }
  return out;
}

/** Laying is the cell itself, moving is 25 + 4 × cell + way, and 125 is to stop after taking. */
export function moves(b: Board): number[] {
  const out: number[] = [];
  const full = b.mine | b.theirs;
  if (laying(b)) {
    for (let i = 0; i < CELLS; i++) if (i !== MIDDLE && !has(full, i)) out.push(i);
    return out;
  }
  for (let i = 0; i < CELLS; i++) {
    if (!has(b.mine, i) || (b.chain >= 0 && i !== b.chain)) continue;
    for (let w = 0; w < 4; w++) {
      const j = step(i, w);
      if (j < 0 || has(full, j)) continue;
      if (b.chain >= 0 && taken(b, j, b.mine & ~(1 << i)) === 0) continue;
      out.push(CELLS + 4 * i + w);
    }
  }
  if (b.chain >= 0) out.push(STOP);
  return out;
}

export const from = (move: number): number => (move >= CELLS && move < STOP ? (move - CELLS) >> 2 : -1);
export const to = (move: number): number =>
  move < CELLS ? move : move < STOP ? step(from(move), (move - CELLS) & 3) : -1;

function stuck(b: Board): boolean {
  const full = b.mine | b.theirs;
  for (let i = 0; i < CELLS; i++) {
    if (!has(b.mine, i)) continue;
    for (let w = 0; w < 4; w++) {
      const j = step(i, w);
      if (j >= 0 && !has(full, j)) return false;
    }
  }
  return true;
}
const turn = (b: Board): Board => ({
  ...b,
  mine: b.theirs,
  theirs: b.mine,
  who: b.who === 0 ? 1 : 0,
  chain: -1,
});
/** The turn goes over, and comes back at once if the other player cannot move. */
const pass = (b: Board): Board => {
  const n = turn(b);
  return !over(n) && stuck(n) ? turn(n) : n;
};

export function over(b: Board): boolean {
  return !laying(b) && (count(b.mine) < 2 || count(b.theirs) < 2 || b.quiet >= QUIET);
}
/** 1 when the player whose turn it is has won, -1 when lost, 0 when even. */
export const result = (b: Board): number => Math.sign(count(b.mine) - count(b.theirs));

export function play(b: Board, move: number): Board {
  if (move < CELLS) {
    const n = { ...b, mine: b.mine | (1 << move), laid: b.laid + 1 };
    if (n.laid === 2 * EACH) return stuck(n) ? turn(n) : n;
    return n.laid % 2 === 0 ? turn(n) : n;
  }
  if (move === STOP) return pass(b);
  const i = from(move);
  const j = to(move);
  const rest = b.mine & ~(1 << i);
  const gone = taken(b, j, rest);
  const n: Board = {
    ...b,
    mine: rest | (1 << j),
    theirs: b.theirs & ~gone,
    quiet: gone ? 0 : b.quiet + 1,
    chain: -1,
  };
  if (gone && !over(n)) {
    const on = { ...n, chain: j };
    if (moves(on).length > 1) return on;
  }
  return pass(n);
}
