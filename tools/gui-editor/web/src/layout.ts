import type { GuiNode, Pack, Screen } from '../../core/model.ts';
import { parseSpriteRef } from '../../core/sprites.ts';
import { lc, find, type Block } from '../../core/clausewitz.ts';
import { faUrl, sheetTileUrl, textureUrl, type SheetMeta, type SpriteRow } from './api.ts';

export interface Box { x: number; y: number; w: number; h: number }

export interface SpriteView {
  url: string;
  w: number; h: number;           // natural size of ONE frame
  frames: number;
  border?: { w: number; h: number };      // corner size in element pixels
  slice?: { w: number; h: number };       // the same corners in texture pixels (the texture can differ from the sprite size)
  tile?: boolean;                         // tilingCenter
  stretch?: boolean;              // draw the whole texture stretched to the sprite size (progress bars)
  mask?: boolean;                 // glyph tinted with CSS (Font Awesome)
  tint?: string;
}

export interface Lookups {
  sprites: Map<string, SpriteRow>;
  sheets: Map<string, SheetMeta>;
  packs: Map<string, Pack>;
  sheetVersion: number;
}

export function spriteView(ref: string | undefined, L: Lookups): SpriteView | null {
  if (!ref) return null;
  const a = parseSpriteRef(ref);
  if (a?.kind === 'fa') return { url: faUrl(a.style, a.icon), w: 64, h: 64, frames: 1, mask: true, tint: `#${a.tint}` };
  if (a?.kind === 'sheet') {
    const m = L.sheets.get(a.sheet);
    if (!m) return null;
    return { url: sheetTileUrl(a.sheet, a.tile, L.sheetVersion), w: m.tile.w, h: m.tile.h, frames: 1 };
  }
  const s = L.sprites.get(ref);
  if (!s || !s.texture) return null;
  if (s.kind.toLowerCase() === 'progressbartype') {
    const w = s.size?.w ?? s.tw, h = s.size?.h ?? s.th;
    return w && h ? { url: textureUrl(s.texture), w, h, frames: 1, stretch: true } : null;
  }
  if (!s.tw || !s.th) return null;
  const frames = Math.max(1, s.frames ?? 1);
  if (s.kind.toLowerCase() === 'corneredtilespritetype' && s.tw && s.th) {
    const sw = s.size?.w ?? s.tw, sh = s.size?.h ?? s.th;
    const slice = s.border ? { w: Math.round(s.border.w * (s.tw / sw)), h: Math.round(s.border.h * (s.th / sh)) } : undefined;
    return { url: textureUrl(s.texture), w: sw, h: sh, frames: 1, border: s.border, slice, tile: s.tiling };
  }
  return { url: textureUrl(s.texture), w: Math.floor(s.tw / frames), h: s.th, frames };
}

export const spriteRefOf = (n: GuiNode, pack?: Pack): string | undefined => {
  const keys = (pack?.props ?? []).filter((p) => p.kind === 'sprite').map((p) => p.key);
  for (const k of keys) { const v = n.props[k]; if (v) return v; }
  return undefined;
};

// Sprite named by a `background = { ... }` entry of a container (first one found), and the key that named it.
export function backgroundInfo(n: GuiNode): { ref: string; quad: boolean } | undefined {
  for (const e of n.extra) {
    if (lc(e.k) !== 'background' || e.v.t !== 'b') continue;
    for (const key of ['spriteType', 'quadTextureSprite']) {
      const f = find(e.v as Block, key);
      if (f && f.v.t === 's') return { ref: f.v.v, quad: key === 'quadTextureSprite' };
    }
  }
  return undefined;
}
export function backgroundSprite(n: GuiNode): string | undefined { return backgroundInfo(n)?.ref; }

const PIVOT: Record<string, [number, number]> = {
  UPPER_LEFT: [0, 0], UPPER_RIGHT: [1, 0], LOWER_LEFT: [0, 1], LOWER_RIGHT: [1, 1],
  CENTER: [0.5, 0.5], CENTER_UP: [0.5, 0], CENTER_DOWN: [0.5, 1], CENTER_LEFT: [0, 0.5], CENTER_RIGHT: [1, 0.5],
};
const pivotOf = (s: string | undefined): [number, number] => PIVOT[(s ?? 'UPPER_LEFT').toUpperCase().replace(/"/g, '')] ?? [0, 0];

const num = (s: string | undefined) => (s !== undefined && /^-?\d+(\.\d+)?$/.test(s) ? Number(s) : undefined);

function rawNumbers(b: Block | undefined, k1: string, k2: string, parent: [number, number], alt?: [string, string]): [number | undefined, number | undefined] {
  if (!b) return [undefined, undefined];
  const val = (k: string, ref: number) => {
    const e = find(b, k) ?? (alt ? find(b, k === k1 ? alt[0] : alt[1]) : undefined);   // size = { x y } is accepted like { width height }
    if (!e || e.v.t !== 's') return undefined;
    const m = /^(-?\d+(?:\.\d+)?)%+$/.exec(e.v.v);
    if (m) return (Number(m[1]) / 100) * ref;
    return num(e.v.v);
  };
  return [val(k1, parent[0]), val(k2, parent[1])];
}

export function nodeOffset(n: GuiNode, cell: number, parent: [number, number]): [number, number] {
  if (n.raw?.position) {
    const [x, y] = rawNumbers(n.raw.position, 'x', 'y', parent);
    return [x ?? 0, y ?? 0];
  }
  return [(n.col ?? 0) * cell, (n.row ?? 0) * cell];
}

const MIN_TEXT = 8;

export function nodeSize(n: GuiNode, screen: Screen, L: Lookups, parent: [number, number], content: () => [number, number]): [number, number] {
  const cell = screen.grid.cell;
  const pack = L.packs.get(n.type);
  if (n.raw?.size) {
    const [w, h] = rawNumbers(n.raw.size, 'width', 'height', parent, ['x', 'y']);
    if (w !== undefined && h !== undefined) return [w, h];
  }
  if (n.cols !== undefined && n.rows !== undefined && pack?.sizeMode !== 'none') return [n.cols * cell, n.rows * cell];
  if (pack?.sizeMode === 'maxwh') {
    const w = num(n.props.maxWidth), h = num(n.props.maxHeight);
    if (w !== undefined) return [w, h ?? 20];
  }
  const sv = spriteView(spriteRefOf(n, pack), L);
  if (sv) {
    const sc = num(n.props.scale) ?? 1;
    return [sv.w * sc, sv.h * sc];
  }
  if (pack?.container || n.type === 'generic') {
    const [cw, ch] = content();
    return [Math.max(cw, cell * 2), Math.max(ch, cell * 2)];
  }
  const ps = pack?.previewSize;
  return ps ? [ps.cols * cell, ps.rows * cell] : [cell * 4, cell * 2];
}

// Boxes relative to the parent; the root is placed at 0,0.
export function computeBoxes(root: GuiNode, screen: Screen, L: Lookups, viewport: [number, number] = [1280, 720]): Map<string, Box> {
  const out = new Map<string, Box>();
  const cell = screen.grid.cell;
  const place = (n: GuiNode, parent: [number, number], isRoot: boolean): [number, number] => {
    // children first when the size depends on content
    let content: [number, number] | null = null;
    const contentSize = (): [number, number] => {
      if (content) return content;
      let mw = 0, mh = 0;
      for (const c of n.children) {
        const [cw, ch] = nodeSize(c, screen, L, [0, 0], () => [0, 0]);
        const [ox, oy] = nodeOffset(c, cell, [0, 0]);
        mw = Math.max(mw, ox + cw); mh = Math.max(mh, oy + ch);
      }
      content = [mw, mh];
      return content;
    };
    const [w, h] = nodeSize(n, screen, L, parent, contentSize);
    const [ox, oy] = nodeOffset(n, cell, parent);
    const pack = L.packs.get(n.type);
    const orientProp = n.props.Orientation ?? n.props.orientation;
    const [ax, ay] = pivotOf(orientProp);
    const centerPos = lc(n.props.centerPosition) === 'yes';
    const [px, py] = centerPos ? [0.5, 0.5] : pivotOf(n.props.origo);
    void pack;
    let x = isRoot ? 0 : ax * parent[0] + ox - px * w;
    let y = isRoot ? 0 : ay * parent[1] + oy - py * h;
    out.set(n.id, { x, y, w, h });
    for (const c of n.children) place(c, [w, h], false);
    return [w, h];
  };
  place(root, viewport, true);
  return out;
}

// ---- collisions (cells) -------------------------------------------------------
export function occupiedCells(b: Box, cell: number) {
  return { x0: Math.round(b.x / cell), y0: Math.round(b.y / cell), x1: Math.round(b.x / cell) + Math.max(1, Math.ceil(b.w / cell)), y1: Math.round(b.y / cell) + Math.max(1, Math.ceil(b.h / cell)) };
}
export function overlaps(a: Box, b: Box, cell: number): boolean {
  const A = occupiedCells(a, cell), B = occupiedCells(b, cell);
  return A.x0 < B.x1 && B.x0 < A.x1 && A.y0 < B.y1 && B.y0 < A.y1;
}

export function collides(siblings: GuiNode[], boxes: Map<string, Box>, probe: GuiNode, probeBox: Box, cell: number): GuiNode | null {
  if (probe.overlay) return null;
  for (const s of siblings) {
    if (s.id === probe.id || s.overlay || s.offGrid) continue;
    const b = boxes.get(s.id);
    if (b && overlaps(probeBox, b, cell)) return s;
  }
  return null;
}
export { MIN_TEXT };

/** Boxes of every element relative to the window frame (the stage), built from the parent-relative boxes. */
export function absoluteBoxes(root: GuiNode, boxes: Map<string, Box>): Map<string, Box> {
  const out = new Map<string, Box>();
  const walkN = (n: GuiNode, ox: number, oy: number) => {
    const b = boxes.get(n.id);
    if (!b) return;
    const a = { x: ox + b.x, y: oy + b.y, w: b.w, h: b.h };
    out.set(n.id, a);
    for (const c of n.children) walkN(c, a.x, a.y);
  };
  walkN(root, 0, 0);
  return out;
}
