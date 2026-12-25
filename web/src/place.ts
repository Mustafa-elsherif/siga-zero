// Where things of the ground are in its picture. The same eye as in ground/ground.cpp and ground/blend.py.
export const WIDE = 2000;
export const HIGH = 1700;
const PITCH = Math.PI / 4;
const UP = 8.7;
const FOCAL = HIGH / 2 / Math.tan(0.30543);
const S = Math.sin(PITCH);
const C = Math.cos(PITCH);
const FAR = UP * S + UP * C;

export interface Place {
  x: number;
  y: number;
  /** How large something is there, next to the same thing in the middle. */
  size: number;
}

/** x to the right and y away, from the middle eye, in steps from eye to eye. */
export function place(x: number, y: number): Place {
  const depth = C * y + FAR;
  return { x: WIDE / 2 + (FOCAL * x) / depth, y: HIGH / 2 - (FOCAL * S * y) / depth, size: FAR / depth };
}
export const eye = (cell: number): Place => place((cell % 5) - 2, 2 - Math.floor(cell / 5));
/** The two half widths of a round thing on the ground. */
export const round = (at: Place, radius: number): [number, number] => {
  const r = (FOCAL * radius * at.size) / FAR;
  return [r, r * S * at.size ** 0.5];
};
/** Beside the board, where the stones that were taken are put down. */
export const aside = (side: -1 | 1, k: number): Place =>
  place(side * (2.76 + 0.34 * (k % 2)) + 0.04 * Math.sin(k * 5), 1.9 - 0.66 * Math.floor(k / 2) - 0.24 * (k % 2));
