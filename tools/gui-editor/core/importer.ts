import { parse, lc, find, type Block, type Entry, type Scalar } from './clausewitz.ts';
import { type GuiNode, type Pack, type Screen, uid, SCHEMA_VERSION } from './model.ts';
import type { Registry } from './registry.ts';

// Several top-level guiTypes blocks in one file are merged into one block; the engine treats them alike.
export function mergeGuiTypes(root: Block): Block {
  const merged: Entry[] = [];
  let target: Block | null = null;
  for (const e of root.e) {
    if (lc(e.k) === 'guitypes' && e.v.t === 'b') {
      if (!target) { target = { t: 'b', e: [...e.v.e] }; merged.push({ k: e.k, v: target }); } else target.e.push(...e.v.e);
    } else merged.push(e);
  }
  return { t: 'b', e: merged };
}

const INT = /^(0|-?[1-9]\d*)$/;

function isNodeEntry(en: Entry, reg: Registry): boolean {
  if (en.k === null || en.v.t !== 'b') return false;
  if (reg.hasGuiKey(en.k)) return true;
  // generic fallback: unknown *Type blocks that look like screen elements
  return lc(en.k).endsWith('type') && !!find(en.v, 'name') && !!find(en.v, 'position');
}

function ints(b: Block, keys: [string, string]): [number, number] | null {
  if (b.e.length !== 2) return null;
  const vals: number[] = [];
  for (const k of keys) {
    const en = find(b, k);
    if (!en || en.v.t !== 's' || !INT.test(en.v.v)) return null;
    vals.push(parseInt(en.v.v, 10));
  }
  return [vals[0], vals[1]];
}

export function importNode(en: Entry, cell: number, reg: Registry): GuiNode {
  const block = en.v as Block;
  const pack: Pack | undefined = reg.byGuiKey(en.k);
  const node: GuiNode = {
    id: uid(), type: pack ? pack.id : 'generic', guiKey: pack ? undefined : en.k!,
    name: '', props: {}, extra: [], children: [],
  };
  const propKeys = new Map<string, string>();
  for (const p of pack?.props ?? []) propKeys.set(p.key.toLowerCase(), p.key);

  let pos: Block | undefined;
  let size: Block | undefined;
  let nameSeen = false;
  for (const e of block.e) {
    const k = lc(e.k);
    if (k === 'name' && e.v.t === 's' && !nameSeen) { node.name = (e.v as Scalar).v; nameSeen = true; continue; }
    if (k === 'position' && e.v.t === 'b' && !pos) { pos = e.v; continue; }
    if (k === 'size' && e.v.t === 'b' && !size) { size = e.v; continue; }
    const pk = propKeys.get(k);
    if (pk && e.v.t === 's' && !(pk in node.props)) { node.props[pk] = e.v.v; continue; }
    if (pack?.container && isNodeEntry(e, reg)) { node.children.push(importNode(e, cell, reg)); continue; }
    node.extra.push(e);
  }

  // ---- grid placement ----
  let onGrid = false;
  if (pos) {
    const p = ints(pos, ['x', 'y']);
    const s = size ? ints(size, ['width', 'height']) : null;
    const sizeOk = !size || (s !== null && s[0] % cell === 0 && s[1] % cell === 0);
    if (p && p[0] % cell === 0 && p[1] % cell === 0) {
      // the position is on the grid; an exact size that is not in whole cells is kept as it is
      onGrid = true;
      node.col = p[0] / cell;
      node.row = p[1] / cell;
      if (size && sizeOk && s) { node.cols = s[0] / cell; node.rows = s[1] / cell; }
      else if (size) node.raw = { size };
    } else { node.offGrid = true; node.raw = { position: pos, ...(size ? { size } : {}) }; }
  } else if (size) {
    // size without position: keep verbatim so nothing is lost
    node.offGrid = true;
    node.raw = { size };
  }
  // text boxes carry their size in maxWidth/maxHeight
  if (onGrid && pack?.sizeMode === 'maxwh' && node.cols === undefined) {
    const w = node.props.maxWidth, h = node.props.maxHeight;
    if (w !== undefined && h !== undefined && INT.test(w) && INT.test(h) && +w % cell === 0 && +h % cell === 0) {
      node.cols = +w / cell; node.rows = +h / cell;
      delete node.props.maxWidth; delete node.props.maxHeight;
    }
  }
  return node;
}

export interface ImportOptions { file: string; cell: number; registry: Registry }

export function importGui(src: string, opts: ImportOptions): Screen {
  const warnings: string[] = [];
  const root = parse(src, opts.file, { warnings });
  const screen: Screen = {
    schema: SCHEMA_VERSION, name: '', grid: { cell: opts.cell }, source: opts.file,
    roots: [], guiExtra: [], fileExtra: [], requiredNames: [], spritePrefix: 'GFX_nfe_',
  };
  for (const e of root.e) {
    if (lc(e.k) === 'guitypes' && e.v.t === 'b') {
      for (const c of e.v.e) {
        if (isNodeEntry(c, opts.registry)) screen.roots.push(importNode(c, opts.cell, opts.registry));
        else screen.guiExtra.push(c);
      }
    } else screen.fileExtra.push(e);
  }
  if (!root.e.some((e) => lc(e.k) === 'guitypes')) screen.noGuiTypes = true;
  screen.name = screen.roots[0]?.name || opts.file.replace(/^.*\//, '').replace(/\.gui$/, '');
  applyPreviewComments(src, screen);
  if (warnings.length) screen.warnings = warnings;
  return screen;
}

// Reads the `# @preview <path> hidden=true | sample="..."` comment lines written by the generator (see previewComments) and sets the preview-only flags of the matching elements.
function applyPreviewComments(src: string, screen: Screen): void {
  for (const line of src.split('\n')) {
    const m = /^#\s*@preview\s+(\S+)\s+(hidden|sample)=(.*)$/.exec(line.trim()); if (!m) continue;
    const names = m[1].split('/'); let level: GuiNode[] = screen.roots; let hit: GuiNode[] = [];
    for (const nm of names) { hit = level.filter((n) => n.name === nm); level = hit.flatMap((n) => n.children); if (!hit.length) break; }
    if (!hit.length) continue;
    if (m[2] === 'hidden') { for (const n of hit) n.hidden = true; }
    else { let v: unknown; try { v = JSON.parse(m[3]); } catch { continue; } if (typeof v === 'string') for (const n of hit) n.sample = v; }
  }
}
