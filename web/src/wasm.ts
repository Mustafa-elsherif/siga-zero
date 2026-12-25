// The engine of core/web.cpp, loaded and spoken to.
import type { Board } from "./rules.ts";

interface Asked {
  memory: WebAssembly.Memory;
  _initialize(): void;
  net_place(): number;
  net_size(): number;
  net_ready(): void;
  ends_place(stones: number): number;
  ends_size(): number;
  ends_ready(stones: number): void;
  truth(mine: number, theirs: number): number;
  start(...board: [...Six, seed: number]): void;
  think(looks: number): void;
  choices(): number;
  said_place(): number;
  value(): number;
  can(...board: Six): number;
  after(...board: [...Six, move: number]): number;
}
type Six = [mine: number, theirs: number, laid: number, chain: number, quiet: number, who: number];
const six = (b: Board): Six => [b.mine, b.theirs, b.laid, b.chain, b.quiet, b.who];

/** A number written in sixteen bits. DataView can read these too, but only in browsers of the last two years. */
function number(bits: number): number {
  const sign = bits & 0x8000 ? -1 : 1;
  const size = (bits >> 10) & 31;
  const rest = bits & 1023;
  return size === 0 ? sign * rest * 2 ** -24 : sign * (1 + rest / 1024) * 2 ** (size - 15);
}

export interface Choice {
  move: number;
  /** How much of the looking went there, from 0 to 1. */
  share: number;
  /** How good it seems to whoever chooses, from -1 to 1. */
  value: number;
}

export class Engine {
  private constructor(private readonly it: Asked) {}

  static async load(code: BufferSource): Promise<Engine> {
    // It writes to nowhere and reads nothing: these are only there because the C++ library asks for them.
    const none = () => 8;
    const { instance } = await WebAssembly.instantiate(code, {
      wasi_snapshot_preview1: { fd_close: none, fd_seek: none, fd_write: none },
    });
    const it = instance.exports as unknown as Asked;
    it._initialize();
    return new Engine(it);
  }

  /** A network, two bytes a number. */
  net(half: ArrayBuffer): void {
    const size = this.it.net_size();
    if (half.byteLength !== 2 * size) throw new Error(`a network of ${half.byteLength / 2} numbers, not ${size}`);
    const place = this.it.net_place();
    const into = new Float32Array(this.it.memory.buffer, place, size);
    const seen = new DataView(half);
    for (let k = 0; k < size; k++) into[k] = number(seen.getUint16(2 * k, true));
    this.it.net_ready();
  }

  /** Every board of so many stones or fewer, as core/solve.cpp writes them. */
  ends(stones: number, bits: Uint8Array): void {
    const place = this.it.ends_place(stones);
    if (bits.length !== this.it.ends_size()) throw new Error("not the endings that were asked for");
    new Uint8Array(this.it.memory.buffer, place, bits.length).set(bits);
    this.it.ends_ready(stones);
  }
  truth(mine: number, theirs: number): number {
    return this.it.truth(mine, theirs);
  }

  start(b: Board, seed: number): void {
    this.it.start(...six(b), seed);
  }
  think(looks: number): void {
    this.it.think(looks);
  }
  choices(): { choices: Choice[]; value: number } {
    const n = this.it.choices();
    const at = this.it.said_place();
    const whole = new Int32Array(this.it.memory.buffer, at, 3 * n);
    const parts = new Float32Array(this.it.memory.buffer, at, 3 * n);
    let all = 0;
    for (let k = 0; k < n; k++) all += whole[3 * k + 1];
    const choices = Array.from({ length: n }, (_, k) => ({
      move: whole[3 * k],
      share: whole[3 * k + 1] / Math.max(1, all),
      value: parts[3 * k + 2],
    }));
    return { choices, value: this.it.value() };
  }

  can(b: Board): number[] {
    const n = this.it.can(...six(b));
    const said = new Int32Array(this.it.memory.buffer, this.it.said_place(), 3 * n);
    return Array.from({ length: n }, (_, k) => said[3 * k]);
  }
  after(b: Board, move: number): Board & { over: boolean } {
    const [mine, theirs, laid, chain, quiet, who, over] = new Int32Array(
      this.it.memory.buffer,
      this.it.after(...six(b), move),
      7,
    );
    return { mine, theirs, laid, chain, quiet, who: who === 0 ? 0 : 1, over: over === 1 };
  }
}
