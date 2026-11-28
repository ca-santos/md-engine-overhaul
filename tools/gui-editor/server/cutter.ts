// Sprite sheet cutter: the functions of the owner's script cortar_icones.py that are not the background removal (that one is `removeChroma` in assets.ts), ported to TypeScript (2026-11-27):
//   1. grid detection with the cut lines moved to the emptiest place near the ideal line (`detectGrid`),
//   2. every icon cropped to its real content and centred in a transparent square with a margin (`trimmedTile`), optionally with the size relative to the other icons kept,
//   3. several output sizes, resized with premultiplied alpha (`resizeSquare`),
//   4. a legibility preview at a small size on a dark and a light background with the number of each icon (`legibilityPreview`),
//   5. an icon pack: textures per size and a .gfx file with the spriteTypes (`buildPack`).
import sharp from 'sharp';
import { readSheet, sheetDir, tileRect, pngToDds, type SheetMeta, type SheetCuts, type TrimOpts } from './assets.ts';
import { generateGfx } from '../core/gfx.ts';
import { join } from 'node:path';
import { readFileSync } from 'node:fs';

const ALPHA_THRESHOLD = 40;   // a pixel counts as part of an icon above this alpha (as in the script)

// ---- 1. grid ---------------------------------------------------------------------
export function findRuns(occupied: boolean[]): [number, number][] {
  const runs: [number, number][] = []; let start = -1;
  for (let i = 0; i < occupied.length; i++) {
    if (occupied[i] && start < 0) start = i;
    else if (!occupied[i] && start >= 0) { runs.push([start, i]); start = -1; }
  }
  if (start >= 0) runs.push([start, occupied.length]);
  return runs;
}
// Splits an axis at the empty spaces between icons: the cut goes in the middle of every gap of at least minGap, a run shorter than minSize is dropped.
export function autoBounds(profile: ArrayLike<number>, noise: number, minGap: number, minSize: number): number[] {
  const occ: boolean[] = []; for (let i = 0; i < profile.length; i++) occ.push(profile[i] > noise);
  const runs = findRuns(occ); if (!runs.length) return [];
  const merged: [number, number][] = [[runs[0][0], runs[0][1]]];
  for (const [s, e] of runs.slice(1)) { if (s - merged[merged.length - 1][1] < minGap) merged[merged.length - 1][1] = e; else merged.push([s, e]); }
  const kept = merged.filter((m) => m[1] - m[0] >= minSize);
  const cuts = [0]; for (let i = 0; i + 1 < kept.length; i++) cuts.push(Math.floor((kept[i][1] + kept[i + 1][0]) / 2)); cuts.push(profile.length);
  return cuts;
}
// A uniform grid of n cells, each cut moved to the emptiest place (smallest profile value, the closest to the ideal line) within `search` x cell around it.
export function snappedBounds(profile: ArrayLike<number>, n: number, search = 0.3): number[] {
  const length = profile.length, cell = length / n, cuts = [0];
  for (let i = 1; i < n; i++) {
    const ideal = Math.round(i * cell), r = Math.floor(cell * search);
    const lo = Math.max(1, ideal - r), hi = Math.min(length - 1, ideal + r);
    let best = Infinity; for (let k = lo; k < hi; k++) if (profile[k] < best) best = profile[k];
    let pick = ideal, dist = Infinity;
    for (let k = lo; k < hi; k++) if (profile[k] === best && Math.abs(k - ideal) < dist) { dist = Math.abs(k - ideal); pick = k; }
    cuts.push(pick);
  }
  cuts.push(length);
  return cuts;
}
export async function detectGrid(png: Buffer, cols?: number, rows?: number): Promise<{ xs: number[]; ys: number[]; width: number; height: number; hasAlpha: boolean }> {
  const { data, info } = await sharp(png).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
  const w = info.width, h = info.height; const colP = new Int32Array(w), rowP = new Int32Array(h); let hasAlpha = false;
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const a = data[(y * w + x) * 4 + 3]; if (a !== 255) hasAlpha = true; if (a > ALPHA_THRESHOLD) { colP[x]++; rowP[y]++; } }
  const xs = cols ? snappedBounds(colP, cols) : autoBounds(colP, Math.max(1, h * 0.002), 4, 8);
  const ys = rows ? snappedBounds(rowP, rows) : autoBounds(rowP, Math.max(1, w * 0.002), 4, 8);
  return { xs, ys, width: w, height: h, hasAlpha };
}
// Free grid: the rows are found by the empty horizontal gaps, then the icons of every row by the empty vertical gaps inside that row only, so a tall icon never
// shares a cell with a neighbour of another row and rows may have different columns.
export async function detectFreeGrid(png: Buffer): Promise<{ xs: number[]; ys: number[]; rowXs: number[][]; width: number; height: number; hasAlpha: boolean }> {
  const { data, info } = await sharp(png).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
  const w = info.width, h = info.height; const rowP = new Int32Array(h); let hasAlpha = false;
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const a = data[(y * w + x) * 4 + 3]; if (a !== 255) hasAlpha = true; if (a > ALPHA_THRESHOLD) rowP[y]++; }
  const ys = autoBounds(rowP, Math.max(1, w * 0.002), 4, 8); const rowXs: number[][] = [];
  for (let r = 0; r + 1 < ys.length; r++) {
    const colP = new Int32Array(w);
    for (let y = ys[r]; y < ys[r + 1]; y++) for (let x = 0; x < w; x++) if (data[(y * w + x) * 4 + 3] > ALPHA_THRESHOLD) colP[x]++;
    rowXs.push(autoBounds(colP, Math.max(1, (ys[r + 1] - ys[r]) * 0.002), 4, 8));
  }
  return { xs: [0, w], ys, rowXs, width: w, height: h, hasAlpha };
}
// Empty cells of a detected grid: fewer than minPixels visible pixels (alpha above 40).
export async function analyzeCuts(png: Buffer, cuts: SheetCuts, minPixels: number) {
  const { data, info } = await sharp(png).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
  const rows = cuts.ys.length - 1, cols = cuts.rowXs ? Math.max(1, ...cuts.rowXs.map((x) => x.length - 1)) : cuts.xs.length - 1; const empty: boolean[] = []; let hasAlpha = false;
  for (let i = 3; i < data.length; i += 4) if (data[i] !== 255) { hasAlpha = true; break; }
  for (let r = 0; r < rows; r++) for (let c = 0; c < cols; c++) {
    const xs = cuts.rowXs ? cuts.rowXs[r] ?? [] : cuts.xs; if (c + 1 >= xs.length) { empty.push(true); continue; }
    let n = 0; for (let y = cuts.ys[r]; y < cuts.ys[r + 1]; y++) for (let x = xs[c]; x < xs[c + 1]; x++) if (data[(y * info.width + x) * 4 + 3] > ALPHA_THRESHOLD) n++;
    empty.push(n < minPixels);
  }
  return { width: info.width, height: info.height, cols, rows, leftoverX: 0, leftoverY: 0, empty, hasAlpha };
}

// ---- 2. crop to the content and centre in a square -------------------------------------
export interface Rgba { data: Buffer; width: number; height: number }
export function contentBBox(img: Rgba, threshold = ALPHA_THRESHOLD, minCount = 2): { x0: number; y0: number; x1: number; y1: number } | null {
  const colN = new Int32Array(img.width), rowN = new Int32Array(img.height);
  for (let y = 0; y < img.height; y++) for (let x = 0; x < img.width; x++) if (img.data[(y * img.width + x) * 4 + 3] > threshold) { colN[x]++; rowN[y]++; }
  let x0 = -1, x1 = -1, y0 = -1, y1 = -1;
  for (let x = 0; x < img.width; x++) if (colN[x] >= minCount) { if (x0 < 0) x0 = x; x1 = x + 1; }
  for (let y = 0; y < img.height; y++) if (rowN[y] >= minCount) { if (y0 < 0) y0 = y; y1 = y + 1; }
  return x0 < 0 || y0 < 0 ? null : { x0, y0, x1, y1 };
}
export function visiblePixels(img: Rgba, threshold = ALPHA_THRESHOLD): number { let n = 0; for (let i = 3; i < img.data.length; i += 4) if (img.data[i] > threshold) n++; return n; }
// Centres the icon in a transparent square. side = the side the icon is measured by (default its longer side); the canvas is side / (1 - 2 x margin) so the margin is a fraction of the canvas.
export async function makeSquare(img: Rgba, margin: number, side?: number): Promise<Buffer> {
  const w = img.width, h = img.height, s = side ?? Math.max(w, h); const cs = Math.round(s / (1 - 2 * margin));
  const left = Math.floor((cs - w) / 2), top = Math.floor((cs - h) / 2);
  return sharp(img.data, { raw: { width: w, height: h, channels: 4 } }).extend({ top, bottom: cs - h - top, left, right: cs - w - left, background: { r: 0, g: 0, b: 0, alpha: 0 } }).png().toBuffer();
}
export async function resizeSquare(png: Buffer, size: number, sharpen: boolean): Promise<Buffer> {
  let p = sharp(png).resize(size, size, { kernel: 'lanczos3', fit: 'fill' });   // libvips resizes with premultiplied alpha: no dark halo on the edges
  if (sharpen && size <= 32) p = p.sharpen({ sigma: 0.8, m1: 0, m2: 0.6 });   // close to the UnsharpMask(radius 0.8, percent 60) of the script, not identical
  return p.png().toBuffer();
}

async function loadSheet(name: string): Promise<{ meta: SheetMeta; png: Buffer }> {
  const meta = readSheet(name); if (!meta) throw new Error(`sheet '${name}' not found`);
  return { meta, png: readFileSync(join(sheetDir(name), 'sheet.png')) };
}
async function cropRgba(png: Buffer, meta: SheetMeta, col: number, row: number): Promise<Rgba> {
  const { data, info } = await sharp(png).extract(tileRect(meta, col, row)).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
  return { data, width: info.width, height: info.height };
}
// The side of the biggest icon of the sheet (all its selected tiles), for `keepScale`.
async function maxContentSide(png: Buffer, meta: SheetMeta): Promise<number> {
  let m = 0;
  for (const t of meta.tiles) { const c = await cropRgba(png, meta, t.col, t.row); const b = contentBBox(c); if (b) m = Math.max(m, b.x1 - b.x0, b.y1 - b.y0); }
  return m;
}
async function squareOf(png: Buffer, meta: SheetMeta, col: number, row: number, trim: TrimOpts, side?: number): Promise<Buffer | null> {
  const c = await cropRgba(png, meta, col, row); const b = contentBBox(c); if (!b) return null;
  const cut = await sharp(c.data, { raw: { width: c.width, height: c.height, channels: 4 } }).extract({ left: b.x0, top: b.y0, width: b.x1 - b.x0, height: b.y1 - b.y0 }).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
  return makeSquare({ data: cut.data, width: cut.info.width, height: cut.info.height }, trim.margin, side);
}
// The PNG of one tile as the GUI sprite: the plain tile, or (trim enabled) cropped to its content, centred in a square and scaled to trim.size when it is set.
export async function trimmedTile(name: string, tile: string): Promise<Buffer> {
  const { meta, png } = await loadSheet(name); const t = meta.tiles.find((x) => x.name === tile);
  if (!t) throw new Error(`tile '${tile}' not found in sheet '${name}'`);
  if (!meta.trim?.enabled) return sharp(png).extract(tileRect(meta, t.col, t.row)).png().toBuffer();
  const side = meta.trim.keepScale ? await maxContentSide(png, meta) : undefined;
  const sq = await squareOf(png, meta, t.col, t.row, meta.trim, side);
  if (!sq) return sharp(png).extract(tileRect(meta, t.col, t.row)).png().toBuffer();   // an empty tile stays as it is
  return meta.trim.size ? resizeSquare(sq, meta.trim.size, !!meta.trim.sharpen) : sq;
}

// ---- 4. legibility preview ------------------------------------------------------------
export async function legibilityPreview(icons: { name: string; square: Buffer }[], size: number, zoom = 3): Promise<Buffer> {
  if (!icons.length) throw new Error('no icons to preview');
  const perRow = Math.min(16, icons.length), nRows = Math.ceil(icons.length / perRow), pad = 6, labelH = 12;
  const tileW = size * zoom + pad, blockH = size + pad + size * zoom + labelH + pad; const W = perRow * tileW + pad, H = nRows * blockH * 2 + pad;
  const base = await sharp({ create: { width: W, height: H, channels: 4, background: { r: 60, g: 60, b: 60, alpha: 1 } } }).png().toBuffer();
  const bgs = [{ r: 30, g: 33, b: 38 }, { r: 200, g: 200, b: 200 }]; const comps: sharp.OverlayOptions[] = []; let labels = '';
  for (let band = 0; band < 2; band++) {
    const y0 = band * nRows * blockH;
    comps.push({ input: await sharp({ create: { width: W, height: nRows * blockH, channels: 4, background: { ...bgs[band], alpha: 1 } } }).png().toBuffer(), left: 0, top: y0 });
    for (let i = 0; i < icons.length; i++) {
      const r = Math.floor(i / perRow), c = i % perRow, x = pad + c * tileW, y = y0 + pad + r * blockH;
      const small = await resizeSquare(icons[i].square, size, false); const big = await sharp(small).resize(size * zoom, size * zoom, { kernel: 'nearest' }).png().toBuffer();
      comps.push({ input: small, left: x, top: y }, { input: big, left: x, top: y + size + Math.floor(pad / 2) });
      labels += `<text x="${x}" y="${y + size + Math.floor(pad / 2) + size * zoom + 10}" font-size="10" font-family="sans-serif" fill="${band === 0 ? '#e6e6e6' : '#141414'}">${i + 1}</text>`;
    }
  }
  comps.push({ input: Buffer.from(`<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}">${labels}</svg>`), left: 0, top: 0 });
  return sharp(base).composite(comps).png().toBuffer();
}

// ---- 5. icon pack: textures per size + a .gfx ------------------------------------------
export interface PackOpts { sizes: number[]; prefix: string; dir: string; gfxFile: string; gfxSize?: number; previewSize?: number }
export const PACK_PREFIX = /^GFX_[A-Za-z0-9_]*$/, PACK_DIR = /^gfx(\/[A-Za-z0-9_-]+)+$/, PACK_GFX = /^[A-Za-z0-9_-]{1,60}\.gfx$/;
export function validatePack(o: PackOpts): string | null {
  if (!Array.isArray(o.sizes) || !o.sizes.length || o.sizes.length > 6 || o.sizes.some((s) => !Number.isInteger(s) || s < 8 || s > 512)) return 'sizes: 1 to 6 whole numbers between 8 and 512';
  if (!PACK_PREFIX.test(o.prefix ?? '')) return 'prefix must start with GFX_ (letters, digits, _)';
  if (!PACK_DIR.test(o.dir ?? '')) return 'texture folder must start with gfx/ (letters, digits, _ and -)';
  if (!PACK_GFX.test(o.gfxFile ?? '')) return '.gfx file name: letters, digits, _ and - plus .gfx';
  if (o.gfxSize !== undefined && !o.sizes.includes(o.gfxSize)) return 'the size used in the .gfx must be one of the sizes';
  return null;
}
export async function buildPack(name: string, o: PackOpts): Promise<{ files: Map<string, Buffer | string>; preview: Buffer; count: number }> {
  const err = validatePack(o); if (err) throw new Error(err);
  const { meta, png } = await loadSheet(name); const trim: TrimOpts = meta.trim?.enabled ? meta.trim : { enabled: true, margin: 0.06, keepScale: false, minPixels: 150 };
  const side = trim.keepScale ? await maxContentSide(png, meta) : undefined;
  const squares: { name: string; square: Buffer }[] = [];
  for (const t of meta.tiles) { const sq = await squareOf(png, meta, t.col, t.row, trim, side); if (sq) squares.push({ name: t.name, square: sq }); }
  if (!squares.length) throw new Error('no tile has visible content');
  const files = new Map<string, Buffer | string>();
  for (const size of o.sizes) for (const s of squares) files.set(`${o.dir}/${size}px/${s.name}.dds`, await pngToDds(await resizeSquare(s.square, size, !!trim.sharpen)));
  const gs = o.gfxSize ?? Math.max(...o.sizes);
  files.set(`interface/${o.gfxFile}`, '# Generated by hoi4nf gui-editor (icon pack). Edit the sheet in the editor, not this file.\n' + generateGfx(squares.map((s) => ({ name: o.prefix + s.name, texture: `${o.dir}/${gs}px/${s.name}.dds` }))));
  return { files, preview: await legibilityPreview(squares, o.previewSize ?? Math.min(...o.sizes), 3), count: squares.length };
}
export async function previewOf(name: string, size: number): Promise<Buffer> {
  const { meta, png } = await loadSheet(name); const trim: TrimOpts = meta.trim?.enabled ? meta.trim : { enabled: true, margin: 0.06, keepScale: false, minPixels: 150 };
  const side = trim.keepScale ? await maxContentSide(png, meta) : undefined; const squares: { name: string; square: Buffer }[] = [];
  for (const t of meta.tiles) { const sq = await squareOf(png, meta, t.col, t.row, trim, side); if (sq) squares.push({ name: t.name, square: sq }); }
  return legibilityPreview(squares, size, 3);
}
