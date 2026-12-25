type Child = Node | string | undefined | false;
/** An element, with what it is given and what is in it. */
export function h<K extends keyof HTMLElementTagNameMap>(
  name: K,
  given: Record<string, string | number | boolean | EventListener | undefined> = {},
  ...inside: Child[]
): HTMLElementTagNameMap[K] {
  const e = document.createElement(name);
  for (const [k, v] of Object.entries(given)) {
    if (v === undefined || v === false) continue;
    if (typeof v === "function") e.addEventListener(k, v);
    else e.setAttribute(k, v === true ? "" : String(v));
  }
  e.append(...inside.filter((c) => c !== undefined && c !== false));
  return e;
}
export function s(name: string, given: Record<string, string | number>, ...inside: (Node | string)[]): SVGElement {
  const e = document.createElementNS("http://www.w3.org/2000/svg", name);
  for (const [k, v] of Object.entries(given)) e.setAttribute(k, String(v));
  e.append(...inside);
  return e;
}
