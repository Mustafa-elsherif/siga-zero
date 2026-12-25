// The ground: a picture, the stones on it, marks in blue powder, and twenty-five buttons over the eyes.
import { CELLS, EACH, count } from "./rules.ts";
import { HIGH, type Place, WIDE, aside, eye, place, round } from "./place.ts";

const SVG = "http://www.w3.org/2000/svg";
const base = import.meta.env.BASE_URL;
const calm = matchMedia("(prefers-reduced-motion: reduce)");

interface Stone {
  who: 0 | 1;
  /** The cell it stands on, -1 beside the board, -2 not laid yet. */
  at: number;
  body: HTMLElement;
  place: Place;
}
export interface Marks {
  /** Eyes that something can be done with now. */
  open?: number[];
  chosen?: number;
  /** The last move, or a move that is being advised. */
  path?: { from: number; to: number; worth?: number }[];
}

export class Scene {
  readonly root = document.createElement("div");
  private readonly sheet = document.createElement("div");
  private readonly marks = document.createElementNS(SVG, "svg");
  private readonly buttons: HTMLButtonElement[] = [];
  private stones: Stone[] = [];
  private pale: 0 | 1 = 0;

  constructor(press: (cell: number) => void) {
    this.root.className = "ground";
    this.sheet.className = "sheet";
    // On a slow line the board is there at once, coarse, until the whole picture has come.
    this.sheet.style.background = `url("${base}ground-first.webp") 0 0 / 100% 100% no-repeat`;
    const picture = new Image(WIDE, HIGH);
    picture.src = `${base}ground.webp`;
    picture.alt = "";
    picture.fetchPriority = "high";
    this.marks.setAttribute("viewBox", `0 0 ${WIDE} ${HIGH}`);
    this.marks.setAttribute("aria-hidden", "true");
    const eyes = document.createElement("div");
    eyes.className = "eyes";
    eyes.setAttribute("role", "group");
    for (let i = 0; i < CELLS; i++) {
      const b = document.createElement("button");
      b.type = "button";
      const at = eye(i);
      const [w, h] = round(at, 0.47);
      put(b, at);
      b.style.width = `${(200 * w) / WIDE}%`;
      b.style.height = `${(200 * h) / HIGH}%`;
      b.tabIndex = i === 12 ? 0 : -1;
      b.addEventListener("click", () => press(i));
      this.buttons.push(b);
      eyes.append(b);
    }
    eyes.addEventListener("keydown", (e) => {
      const i = this.buttons.indexOf(document.activeElement as HTMLButtonElement);
      const by = { ArrowUp: -5, ArrowDown: 5, ArrowLeft: -1, ArrowRight: 1 }[e.key];
      if (i < 0 || by === undefined) return;
      e.preventDefault();
      const j = i + by;
      if (j < 0 || j >= CELLS || (Math.abs(by) === 1 && Math.floor(i / 5) !== Math.floor(j / 5))) return;
      for (const b of this.buttons) b.tabIndex = -1;
      this.buttons[j].tabIndex = 0;
      this.buttons[j].focus();
    });
    this.sheet.append(picture, this.marks, eyes);
    this.root.append(this.sheet);
    new ResizeObserver(() => this.fit()).observe(this.root);
  }

  /** As large as the eyes allow, and never so small that the picture ends before the page does. */
  private fit(): void {
    const { clientWidth: w, clientHeight: h } = this.root;
    if (!w || !h) return;
    // On a narrow screen the board fills the width, and the stones that were taken lie beyond the edge.
    const needs = w < 620 ? 1290 : 1720;
    const k = Math.max(Math.min(w / needs, h / 1080), w / WIDE, h / HIGH);
    this.sheet.style.width = `${WIDE * k}px`;
    this.sheet.style.height = `${HIGH * k}px`;
    // The board is a little below the middle of its picture.
    const drop = Math.min(HIGH * k - h, Math.max(0, 905 * k - h / 2));
    this.sheet.style.transform = `translate(${(w - WIDE * k) / 2}px, ${-drop}px)`;
  }

  /** Which of the two has the pale pebbles. */
  colours(pale: 0 | 1): void {
    this.pale = pale;
    this.clear();
  }
  clear(): void {
    for (const s of this.stones) s.body.remove();
    this.stones = [];
  }

  private stone(who: 0 | 1): Stone {
    const k = this.stones.filter((s) => s.who === who).length;
    const body = document.createElement("div");
    body.className = "stone";
    body.style.backgroundImage = `url(${base}stones.webp)`;
    body.style.backgroundPosition = `${(k % 4) * (100 / 3)}% ${who === this.pale ? 0 : 100}%`;
    this.sheet.insertBefore(body, this.marks);
    const s: Stone = { who, at: -2, body, place: place(0, 0) };
    this.stones.push(s);
    return s;
  }
  private send(s: Stone, to: Place, from?: Place, wait = 0): number {
    const start = from ?? s.place;
    s.place = to;
    put(s.body, to);
    s.body.style.width = `${(280 * to.size * 100) / WIDE}%`;
    s.body.style.zIndex = String(Math.round(to.y));
    if (calm.matches) return 0;
    const k = this.sheet.clientWidth / WIDE;
    const dx = (start.x - to.x) * k;
    const dy = (start.y - to.y) * k;
    const far = Math.hypot(dx, dy);
    if (far < 1) return 0;
    const time = 200 + Math.min(260, far * 0.7);
    s.body.animate(
      [
        { transform: `translate(-50%, -50%) translate(${dx}px, ${dy}px) scale(${start.size / to.size})` },
        {
          transform: `translate(-50%, -50%) translate(${dx / 2}px, ${dy / 2 - Math.min(26, far * 0.3)}px) scale(1.1)`,
        },
        { transform: "translate(-50%, -50%)" },
      ],
      { duration: time, delay: wait, fill: "backwards", easing: "cubic-bezier(.4, .1, .4, 1)" },
    );
    return wait + time;
  }

  /** Make the stones stand as given, moving the ones that have to. Gives the time that it takes. */
  show(sides: [number, number], laid: number, moved?: [from: number, to: number]): number {
    let time = 0;
    // A game that was kept and is opened again has stones that were taken before.
    if (laid === 2 * EACH && this.stones.length === 0)
      for (const who of [0, 1] as const)
        for (let k = count(sides[who]); k < EACH; k++) {
          const s = this.stone(who);
          s.at = -1;
          s.place = aside(who === 0 ? 1 : -1, k - count(sides[who]));
        }
    if (moved) {
      const s = this.stones.find((x) => x.at === moved[0]);
      if (s) {
        s.at = moved[1];
        time = this.send(s, eye(moved[1]));
      }
    }
    for (const who of [0, 1] as const) {
      const wants = Array.from({ length: CELLS }, (_, i) => i).filter((i) => (sides[who] >> i) & 1);
      const own = this.stones.filter((s) => s.who === who);
      const free = own.filter((s) => s.at < 0 || !wants.includes(s.at));
      const need = wants.filter((i) => !own.some((s) => s.at === i));
      for (const i of need) {
        const s =
          this.stones.filter((x) => x.who === who).length < EACH ? this.stone(who) : (free.shift() as Stone);
        const fresh = s.at === -2;
        const up = eye(i);
        s.at = i;
        this.send(s, up, fresh ? { ...up, y: up.y - 90, size: up.size * 1.12 } : undefined);
      }
      if (laid < 2 * EACH) {
        // Nothing is taken while stones are laid. These were taken back.
        for (const s of free) s.body.remove();
        this.stones = this.stones.filter((s) => !free.includes(s));
        continue;
      }
      // What is taken goes to the side, after those that lie there already.
      free.sort((a, b) => Number(b.at === -1) - Number(a.at === -1));
      for (const [k, s] of free.entries()) {
        this.send(s, aside(who === 0 ? 1 : -1, k), undefined, s.at === -1 ? 0 : time);
        s.at = -1;
      }
    }
    if (this.stones.length > 2 * EACH) throw new Error("more stones than there are");
    return time;
  }

  mark({ open = [], chosen, path = [] }: Marks): void {
    this.marks.replaceChildren();
    const ring = (i: number, name: string, radius: number) => {
      const at = eye(i);
      const [rx, ry] = round(at, radius);
      const e = document.createElementNS(SVG, "ellipse");
      e.setAttribute("class", name);
      for (const [k, v] of Object.entries({ cx: at.x, cy: at.y, rx, ry })) e.setAttribute(k, v.toFixed(1));
      this.marks.append(e);
    };
    for (const i of open) ring(i, "open", 0.41);
    if (chosen !== undefined) ring(chosen, "chosen", 0.44);
    for (const { from, to, worth } of path) {
      const [p, q] = [eye(from), eye(to)];
      const l = document.createElementNS(SVG, "path");
      l.setAttribute("class", worth === undefined ? "path" : `path w${worth}`);
      const [mx, my] = [(p.x + q.x) / 2 + (q.y - p.y) * 0.1, (p.y + q.y) / 2 - (q.x - p.x) * 0.1];
      const t = Math.atan2(q.y - my, q.x - mx);
      const tip = (d: number) => `${q.x - 34 * Math.cos(t + d)} ${q.y - 34 * Math.sin(t + d)}`;
      l.setAttribute("d", `M${p.x} ${p.y}Q${mx} ${my} ${q.x} ${q.y}M${tip(0.55)}L${q.x} ${q.y}L${tip(-0.55)}`);
      this.marks.append(l);
    }
  }

  name(group: string, names: string[], able: (cell: number) => boolean): void {
    this.sheet.querySelector(".eyes")?.setAttribute("aria-label", group);
    this.buttons.forEach((b, i) => {
      b.setAttribute("aria-label", names[i]);
      b.setAttribute("aria-disabled", String(!able(i)));
    });
  }
}

function put(e: HTMLElement, at: Place): void {
  e.style.left = `${(100 * at.x) / WIDE}%`;
  e.style.top = `${(100 * at.y) / HIGH}%`;
}
