// One game, from the first two stones to the end, with everything that was done in it.
import { type Board, EMPTY, count, laying, moves, over, play, result, stones } from "./rules.ts";

export class Game {
  readonly boards: Board[] = [EMPTY];
  readonly done: number[] = [];

  /** `you` is 0 when you lay the first two stones. */
  constructor(readonly you: 0 | 1) {}

  get now(): Board {
    return this.boards[this.boards.length - 1];
  }
  get yours(): boolean {
    return !over(this.now) && this.now.who === this.you;
  }
  get over(): boolean {
    return over(this.now);
  }
  /** 1 when you have won, -1 when you have lost, 0 when even. */
  get end(): number {
    return this.now.who === this.you ? result(this.now) : -result(this.now);
  }
  do(move: number): void {
    this.boards.push(play(this.now, move));
    this.done.push(move);
  }
  /** Back to the last time that it was your turn to choose. */
  back(): boolean {
    let k = this.boards.length - 2;
    while (k >= 0 && this.boards[k].who !== this.you) k--;
    // Two stones are laid at a time, and a stone that takes may take again: those go back together.
    while (
      k > 0 &&
      this.boards[k - 1].who === this.you &&
      (laying(this.boards[k - 1]) || this.boards[k].chain >= 0)
    )
      k--;
    if (k < 0) return false;
    this.boards.length = k + 1;
    this.done.length = k;
    return true;
  }
  left(who: 0 | 1): number {
    return count(stones(this.now, who));
  }

  /** The game in a word, to keep it when the page is closed. */
  save(): string {
    return JSON.stringify([this.you, ...this.done]);
  }
  static load(word: string | null): Game | undefined {
    try {
      const [you, ...done] = JSON.parse(word ?? "") as number[];
      const g = new Game(you === 1 ? 1 : 0);
      for (const m of done) {
        if (!Number.isInteger(m) || over(g.now) || !moves(g.now).includes(m)) return undefined;
        g.do(m);
      }
      return g;
    } catch {
      return undefined;
    }
  }
}
