import measured from "../../docs/measured.json";
import { h, s } from "./dom.ts";
import { type Tongue, words } from "./say.ts";
import { type Story, stories } from "./story.ts";

type Age = (typeof measured.ages)[number];
const base = import.meta.env.BASE_URL;
const last = measured.ages[measured.ages.length - 1];

/** Strength against the games that it had played, with the players that learned nothing as lines to pass. */
function rise(t: Story, tongue: Tongue): SVGElement {
  const [w, tall, left, right, foot] = [460, 300, 8, 8, 46];
  const most = last.games;
  const all = [...measured.ages.map((a) => a.rating), ...Object.values(measured.plain)];
  const [low, high] = [Math.min(0, ...all) - 40, Math.max(...all) + 90];
  // Most is learned in the first games, so they are given more room.
  const x = (g: number) => left + (w - left - right) * Math.sqrt(g / most);
  const y = (r: number) => (tall - foot) * (1 - (r - low) / (high - low));
  const number = (n: number) => n.toLocaleString(tongue === "ar" ? "ar-EG-u-nu-latn" : "en");
  const ticks = [0, 500, 2000, 5000, 10000, 20000, 40000].filter((g) => g < most * 0.8).concat(most);
  const rtl = tongue === "ar";
  const levels = Object.entries(measured.plain).toSorted(([, a], [, b]) => a - b);
  return s(
    "svg",
    { viewBox: `0 0 ${w} ${tall}`, class: "rise", role: "img", "aria-label": t.rise.label(measured.ages) },
    ...levels.flatMap(([who, r], k) => [
      s("path", { class: "level", d: `M${left} ${y(r)}H${w - right}` }),
      // The names stand where the line has not come yet. Of two levels close together one is named above, one below.
      s(
        "text",
        {
          x: k === 0 ? w - right : left,
          y: y(r) + (k === 1 && y(r) - y(levels[2][1]) < 24 ? 17 : -7),
          class: "who",
          "text-anchor": (k === 0) === rtl ? "start" : "end",
        },
        t.rise.plain[who as keyof typeof measured.plain],
      ),
    ]),
    s("path", {
      class: "climb",
      d: measured.ages.map((a, k) => `${k ? "L" : "M"}${x(a.games).toFixed(1)} ${y(a.rating).toFixed(1)}`).join(""),
    }),
    ...measured.ages.map((a) =>
      s("path", {
        class: "spread",
        d: `M${x(a.games)} ${y(a.rating - 2 * a.unsure)}V${y(a.rating + 2 * a.unsure)}`,
      }),
    ),
    ...measured.ages.map((a) => s("circle", { cx: x(a.games), cy: y(a.rating), r: 5.5 })),
    s("path", { class: "level", d: `M${left} ${tall - foot}H${w - right}` }),
    ...ticks.map((g, k) =>
      s(
        "text",
        {
          x: x(g),
          y: tall - foot + 20,
          "text-anchor":
            k === 0 ? (rtl ? "end" : "start") : k === ticks.length - 1 ? (rtl ? "start" : "end") : "middle",
        },
        number(g),
      ),
    ),
    s("text", { x: w / 2, y: tall - 4, "text-anchor": "middle", class: "who" }, t.rise.games),
  );
}

/** Where the first stone goes, for one age: the more of the choice an eye has, the larger. */
function wish(a: Age, t: Story): HTMLElement {
  const top = Math.max(...measured.ages.flatMap((b) => b.first));
  return h(
    "figure",
    {},
    s(
      "svg",
      { viewBox: "0 0 100 100", role: "img", "aria-label": t.first.label(a) },
      ...a.first.map((p, i) =>
        s("circle", {
          cx: 10 + 20 * (i % 5),
          cy: 10 + 20 * Math.floor(i / 5),
          r: i === 12 ? 1.6 : (1.6 + 8 * Math.sqrt(p / top)).toFixed(2),
          class: i === 12 ? "none" : "",
        }),
      ),
    ),
    h("figcaption", {}, t.first.age(a.games)),
  );
}

export function chapters(tongue: Tongue, ending: () => void): HTMLElement[] {
  const say = words[tongue];
  const t = stories[tongue];
  const some = measured.ages.filter(
    (_, k, all) => k === 0 || k === all.length - 1 || k === Math.ceil(all.length / 2),
  );
  const p = (x: string) => h("p", {}, x);
  const to = (url: string, name: string) => h("a", { href: url }, name);
  return [
    h("section", {}, h("h2", {}, say.rules), h("ol", {}, ...say.rulesList.map((x) => h("li", {}, x)))),
    h("section", {}, h("h2", {}, t.rise.title), ...t.rise.text(measured).map(p), rise(t, tongue), p(t.rise.note)),
    h(
      "section",
      {},
      h("h2", {}, t.first.title),
      ...t.first.text().map(p),
      h("div", { class: "wishes" }, ...some.map((a) => wish(a, t))),
      ...t.first.after(measured).map(p),
    ),
    h(
      "section",
      {},
      h("h2", {}, t.ends.title),
      ...t.ends.text(measured).map(p),
      h("div", {}, h("button", { click: ending }, t.ends.go)),
    ),
    h(
      "section",
      {},
      h("h2", {}, t.old.title),
      h(
        "figure",
        { class: "lane" },
        h("img", { src: `${base}lane.webp`, alt: t.old.alt, width: 690, height: 789, loading: "lazy" }),
        h("figcaption", {}, t.old.caption),
      ),
      ...t.old.text.map(p),
    ),
    h(
      "section",
      {},
      h("h2", {}, t.limits.title),
      h("ul", {}, ...t.limits.list(measured).map((x) => h("li", {}, x))),
    ),
    h(
      "section",
      { class: "credits" },
      p(t.credits),
      h(
        "p",
        {},
        to("https://github.com/Mustafa-elsherif/siga-zero", t.code),
        " ",
        to("https://commons.wikimedia.org/wiki/File:Sand_ripples,_Dakhla_Oasis,_Egypt.jpg", t.sand),
        " ",
        to("https://commons.wikimedia.org/wiki/File:See%27ga._(1836)_-_TIMEA.jpg", t.book),
      ),
    ),
  ];
}
