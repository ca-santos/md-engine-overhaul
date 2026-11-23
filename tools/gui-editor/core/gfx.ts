import { parse, lc, scalarOf, find, serializeEntries, S, B, type Block, type Entry } from './clausewitz.ts';

export interface SpriteDef {
  name: string;
  kind: string;               // spriteType, textSpriteType, ...
  texture?: string;           // normalised, forward slashes
  noOfFrames?: number;
  size?: { w: number; h: number };
  border?: { w: number; h: number };
  tilingCenter?: boolean;
  file: string;               // .gfx file it came from (relative to its root)
}

const SPRITE_KINDS = new Set(['spritetype', 'textspritetype', 'frameanimatedspritetype', 'corneredtilespritetype', 'maskedshieldtype', 'progressbartype']);

const xy = (b: Block | undefined, a: string, c: string) => {
  if (!b) return undefined;
  const x = Number(scalarOf(b, a)), y = Number(scalarOf(b, c));
  return Number.isFinite(x) && Number.isFinite(y) ? { w: x, h: y } : undefined;
};

export function normalizeTexturePath(p: string): string {
  return p.replace(/\\/g, '/').replace(/\/{2,}/g, '/').replace(/^\//, '');
}

export function parseGfx(src: string, file: string): SpriteDef[] {
  const root = parse(src, file);
  const out: SpriteDef[] = [];
  for (const top of root.e) {
    if (lc(top.k) !== 'spritetypes' || top.v.t !== 'b') continue;
    for (const e of top.v.e) {
      if (e.v.t !== 'b' || !SPRITE_KINDS.has(lc(e.k))) continue;
      const name = scalarOf(e.v, 'name');
      if (!name) continue;
      const tex = scalarOf(e.v, 'texturefile') ?? scalarOf(e.v, 'texturefile1');
      const frames = scalarOf(e.v, 'noofframes');
      const sz = find(e.v, 'size');
      const bs = find(e.v, 'bordersize');
      out.push({
        name, kind: e.k!, file,
        texture: tex ? normalizeTexturePath(tex) : undefined,
        noOfFrames: frames ? parseInt(frames, 10) : undefined,
        size: sz && sz.v.t === 'b' ? xy(sz.v, 'x', 'y') : undefined,
        border: bs && bs.v.t === 'b' ? xy(bs.v, 'x', 'y') : undefined,
        tilingCenter: scalarOf(e.v, 'tilingcenter') === 'yes' ? true : undefined,
      });
    }
  }
  return out;
}

// Generated sprite definitions for the exported mod.
export function generateGfx(sprites: { name: string; texture: string }[]): string {
  const entries: Entry[] = sprites.map((s) => ({
    k: 'spriteType',
    v: B([{ k: 'name', v: S(s.name, true) }, { k: 'texturefile', v: S(s.texture, true) }]),
  }));
  return serializeEntries([{ k: 'spriteTypes', v: B(entries) }], 0);
}
