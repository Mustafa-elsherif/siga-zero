import type { Board } from "./rules.ts";
import type { Answer, Ask } from "./worker.ts";
import type { Choice } from "./wasm.ts";

export interface Thought {
  choices: Choice[];
  value: number;
}

let worker: Worker | undefined;
let id = 0;
const waiting = new Map<number, { yes: (a: Answer) => void; no: (e: Error) => void }>();

type Question = Ask extends infer A
  ? A extends { kind: "stop" }
    ? never
    : A extends Ask
      ? Omit<A, "id">
      : never
  : never;

function ask(q: Question, stop?: AbortSignal): Promise<Answer> {
  worker ??= start();
  const mine = ++id;
  stop?.addEventListener("abort", () => worker?.postMessage({ kind: "stop", id: mine } satisfies Ask));
  return new Promise((yes, no) => {
    waiting.set(mine, { yes, no });
    worker?.postMessage({ ...q, id: mine });
  });
}
function start(): Worker {
  const w = new Worker(new URL("./worker.ts", import.meta.url), { type: "module" });
  w.addEventListener("message", ({ data }: MessageEvent<Answer>) => {
    const who = waiting.get(data.id);
    waiting.delete(data.id);
    if (data.kind === "sorry") who?.no(new Error(data.why));
    else who?.yes(data);
  });
  return w;
}

export async function think(net: string, board: Board, looks: number, stop?: AbortSignal): Promise<Thought> {
  const a = await ask({ kind: "think", net, board, looks, seed: 1 + Math.floor(Math.random() * 1e6) }, stop);
  if (a.kind !== "think") throw new Error("answered something else");
  return a;
}
/** What perfect play makes of each board, for the player whose stones come first: 1, 0 or -1. */
export async function truth(boards: [mine: number, theirs: number][]): Promise<number[]> {
  const a = await ask({ kind: "truth", boards });
  if (a.kind !== "truth") throw new Error("answered something else");
  return a.worth;
}
