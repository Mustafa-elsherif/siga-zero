// Boards of six stones or fewer, where nothing is left to opinion.
import { truth } from "./engine.ts";
import { type Board, EACH, count, moves, over, play, result } from "./rules.ts";

export const MOST = 6;
export const board = (mine: number, theirs: number, who: 0 | 1): Board => ({
  mine,
  theirs,
  who,
  laid: 2 * EACH,
  chain: -1,
  quiet: 0,
});

/** What each thing that can be done comes to in the end, for whoever does it. */
export async function outcomes(b: Board): Promise<Map<number, number>> {
  const asked: [number, number][] = [];
  type Worth = (told: number[]) => number;
  // A stone that took may go on, so a move can lead to several boards. All of them are asked about together.
  const worth = (at: Board): Worth => {
    if (over(at)) return () => result(at);
    if (at.chain < 0) {
      const k = asked.push([at.mine, at.theirs]) - 1;
      return (told) => told[k];
    }
    const next = moves(at).map((m) => after(at, m));
    return (told) => Math.max(...next.map((f) => f(told)));
  };
  const after = (at: Board, move: number): Worth => {
    const c = play(at, move);
    const f = worth(c);
    // Adding nought makes nought of what would be less than nought.
    return (told) => (c.who === at.who ? f(told) : -f(told)) + 0;
  };
  const all = moves(b).map((m) => [m, after(b, m)] as const);
  const told = await truth(asked);
  return new Map(all.map(([m, f]) => [m, f(told)]));
}
export const ready = (b: Board): boolean =>
  count(b.mine) >= 2 && count(b.theirs) >= 2 && count(b.mine | b.theirs) <= MOST;
