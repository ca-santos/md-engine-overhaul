import type { GuiNode } from './model.ts';

/**
 * Put an element's position on the grid. An exact pixel size from a game file (`raw.size`, for example
 * `size = { x = 26 y = 18 }`) is kept as it is: moving or snapping an element must never change how big it is.
 */
export function gridPatch(n: GuiNode, col: number, row: number): Partial<GuiNode> {
  return { offGrid: false, col, row, raw: n.raw?.size ? { size: n.raw.size } : undefined };
}
