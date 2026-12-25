// The engine thinks here, so that the page never waits for it.
import type { Board } from "./rules.ts";
import { type Choice, Engine } from "./wasm.ts";

export type Ask =
  | { kind: "think"; id: number; net: string; board: Board; looks: number; seed: number }
  | { kind: "truth"; id: number; boards: [mine: number, theirs: number][] }
  | { kind: "stop"; id: number };
export type Answer =
  | { kind: "think"; id: number; choices: Choice[]; value: number }
  | { kind: "truth"; id: number; worth: number[] }
  | { kind: "sorry"; id: number; why: string };

const base = import.meta.env.BASE_URL;
const get = async (name: string): Promise<ArrayBuffer> => {
  const r = await fetch(`${base}${name}`);
  if (!r.ok) throw new Error(`${name}: ${r.status}`);
  return r.arrayBuffer();
};

/** The endings are kept small with gzip. Some servers undo it on the way, and some do not. */
async function whole(bytes: ArrayBuffer): Promise<Uint8Array> {
  const b = new Uint8Array(bytes);
  if (b[0] !== 0x1f || b[1] !== 0x8b) return b;
  return new Uint8Array(
    await new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer(),
  );
}

const engine = (async () => {
  const e = await Engine.load(await get("engine.wasm"));
  e.ends(6, await whole(await get("endings.bin.gz")));
  return e;
})();
const nets = new Map<string, Promise<ArrayBuffer>>();
let now = "";
const stopped = new Set<number>();
const breathe = () => new Promise((r) => setTimeout(r));

// One question after another: the engine holds one tree at a time.
let last: Promise<unknown> = Promise.resolve();

async function answer(q: Exclude<Ask, { kind: "stop" }>): Promise<Answer> {
  const e = await engine;
  if (q.kind === "truth") return { kind: "truth", id: q.id, worth: q.boards.map(([m, t]) => e.truth(m, t)) };
  if (now !== q.net) {
    let net = nets.get(q.net);
    if (!net) nets.set(q.net, (net = get(`nets/${q.net}.bin`)));
    e.net(await net);
    now = q.net;
  }
  e.start(q.board, q.seed);
  for (let left = q.looks; left > 0 && !stopped.has(q.id); left -= 100) {
    e.think(Math.min(100, left));
    await breathe();
  }
  return { kind: "think", id: q.id, ...e.choices() };
}

addEventListener("message", ({ data }: MessageEvent<Ask>) => {
  if (data.kind === "stop") {
    stopped.add(data.id);
    return;
  }
  last = last.then(async () => {
    try {
      postMessage(await answer(data));
    } catch (why) {
      nets.clear();
      postMessage({ kind: "sorry", id: data.id, why: String(why) } satisfies Answer);
    }
    stopped.delete(data.id);
  });
});
