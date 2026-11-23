// Icons are resized through their `scale` property: the sprite keeps its aspect ratio.

export interface Size { w: number; h: number }

const round3 = (v: number) => Math.round(v * 1000) / 1000;

/** Scale that makes a sprite `natural` px wide / high span `cells` cells. With both, the larger scale wins. */
export function scaleForCells(natural: Size, cell: number, cells: { w?: number; h?: number }): number {
  const sw = cells.w !== undefined ? (cells.w * cell) / natural.w : 0;
  const sh = cells.h !== undefined ? (cells.h * cell) / natural.h : 0;
  return Math.max(0.01, round3(Math.max(sw, sh)));
}

/** Text of the `scale` property, or undefined when it is 1 (the property is then left out). */
export function formatScale(s: number): string | undefined {
  const r = round3(s);
  return Math.abs(r - 1) < 0.0005 ? undefined : String(r);
}
