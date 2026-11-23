import { execFile } from 'node:child_process';
import { promisify } from 'node:util';
import { createHash } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, writeFileSync, readdirSync, statSync, openSync, readSync, closeSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import sharp from 'sharp';

const run = promisify(execFile);
const here = dirname(fileURLToPath(import.meta.url));
export const TOOL_ROOT = join(here, '..');
export const CACHE_DIR = join(TOOL_ROOT, '.cache');
export const SHEETS_DIR = join(TOOL_ROOT, 'icons', 'sheets');
const FA_DIR = join(TOOL_ROOT, 'node_modules', '@fortawesome', 'fontawesome-free');

const ensure = (d: string) => { if (!existsSync(d)) mkdirSync(d, { recursive: true }); return d; };

export function walkFiles(dir: string, ext: string): string[] {
  if (!existsSync(dir)) return [];
  const out: string[] = [];
  for (const f of readdirSync(dir)) {
    const p = join(dir, f);
    if (statSync(p).isDirectory()) out.push(...walkFiles(p, ext));
    else if (f.toLowerCase().endsWith(ext)) out.push(p);
  }
  return out;
}

// ---- DDS -------------------------------------------------------------------
export function ddsSize(file: string): { w: number; h: number } | null {
  try {
    const fd = openSync(file, 'r');
    const b = Buffer.alloc(32);
    readSync(fd, b, 0, 32, 0);
    closeSync(fd);
    if (b.toString('latin1', 0, 4) !== 'DDS ') return null;
    return { h: b.readUInt32LE(12), w: b.readUInt32LE(16) };
  } catch { return null; }
}

// Pixel size of a DDS, TGA or PNG from its header (no decoding).
export function imageSize(file: string): { w: number; h: number } | null {
  const lower = file.toLowerCase();
  if (lower.endsWith('.dds')) return ddsSize(file);
  try {
    const fd = openSync(file, 'r');
    const b = Buffer.alloc(32);
    const n = readSync(fd, b, 0, 32, 0);
    closeSync(fd);
    if (lower.endsWith('.png') && n >= 24 && b.toString('latin1', 1, 4) === 'PNG') return { w: b.readUInt32BE(16), h: b.readUInt32BE(20) };
    if (lower.endsWith('.tga') && n >= 18) {
      const w = b.readUInt16LE(12), h = b.readUInt16LE(14);
      return w > 0 && h > 0 ? { w, h } : null;
    }
  } catch { /* unreadable */ }
  return null;
}

// Any image the game uses -> PNG (cached by path + mtime).
export async function toPng(file: string): Promise<Buffer> {
  const st = statSync(file);
  const key = createHash('sha1').update(`${file}:${st.mtimeMs}:${st.size}`).digest('hex');
  const out = join(ensure(join(CACHE_DIR, 'tex')), `${key}.png`);
  if (existsSync(out)) return readFileSync(out);
  const tmp = `${out}.${process.pid}.tmp.png`;
  // [0] = first image of the file (DDS may carry mipmaps)
  await run('magick', [`${file}[0]`, `PNG32:${tmp}`], { timeout: 30000 });
  const buf = readFileSync(tmp);
  writeFileSync(out, buf);
  try { (await import('node:fs')).unlinkSync(tmp); } catch { /* ignore */ }
  return buf;
}

// PNG -> uncompressed 32 bit DDS without mipmaps, the format most vanilla interface textures use.
export async function pngToDds(png: Buffer): Promise<Buffer> {
  const dir = ensure(join(CACHE_DIR, 'tmp'));
  const id = createHash('sha1').update(png).digest('hex');
  const inFile = join(dir, `${id}.png`);
  const outFile = join(dir, `${id}.dds`);
  writeFileSync(inFile, png);
  await run('magick', [inFile, '-define', 'dds:compression=none', '-define', 'dds:mipmaps=0', `DDS:${outFile}`], { timeout: 30000 });
  return readFileSync(outFile);
}

// ---- Font Awesome ------------------------------------------------------------
export interface FaIcon { name: string; styles: string[] }
let faCache: FaIcon[] | null = null;

export function faAvailable(): boolean { return existsSync(join(FA_DIR, 'svgs')); }

export function faIndex(): FaIcon[] {
  if (faCache) return faCache;
  const map = new Map<string, string[]>();
  for (const style of ['solid', 'regular', 'brands']) {
    const d = join(FA_DIR, 'svgs', style);
    if (!existsSync(d)) continue;
    for (const f of readdirSync(d)) if (f.endsWith('.svg')) {
      const n = f.slice(0, -4);
      map.set(n, [...(map.get(n) ?? []), style]);
    }
  }
  faCache = [...map].map(([name, styles]) => ({ name, styles })).sort((a, b) => (a.name < b.name ? -1 : 1));
  return faCache;
}

const FA_NAME = /^[a-z0-9-]+$/;
export function faSvg(style: string, icon: string): string | null {
  if (!['solid', 'regular', 'brands'].includes(style) || !FA_NAME.test(icon)) return null;
  const p = join(FA_DIR, 'svgs', style, `${icon}.svg`);
  return existsSync(p) ? readFileSync(p, 'utf8') : null;
}

export async function faPng(style: string, icon: string, tint: string, size = 64): Promise<Buffer> {
  const svg = faSvg(style, icon);
  if (!svg) throw new Error(`Font Awesome icon not found: ${style}/${icon}`);
  // FA 7 paths use fill="currentColor", which the rasteriser renders black: set the colour explicitly
  const colored = svg.replace(/currentColor/g, `#${tint}`).replace('<svg ', `<svg fill="#${tint}" `);
  // render large then fit into size x size, centred, transparent background
  return sharp(Buffer.from(colored), { density: 600 })
    .resize(size, size, { fit: 'contain', background: { r: 0, g: 0, b: 0, alpha: 0 } })
    .png()
    .toBuffer();
}

export function faLicenseText(): string {
  const p = join(FA_DIR, 'LICENSE.txt');
  const ver = (() => { try { return JSON.parse(readFileSync(join(FA_DIR, 'package.json'), 'utf8')).version; } catch { return '?'; } })();
  const head = `Some sprites in this folder were generated from Font Awesome Free ${ver} (https://fontawesome.com).\nIcons: CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/). Attribution: Font Awesome by Fonticons, Inc.\n\n--- Font Awesome Free licence text ---\n`;
  return head + (existsSync(p) ? readFileSync(p, 'utf8') : '(licence file missing from the package)');
}

// ---- sprite sheets -------------------------------------------------------------
export interface SheetTile { col: number; row: number; name: string; tags?: string[] }
export interface SheetMeta {
  name: string;
  tile: { w: number; h: number };
  margin: number; spacing: number; offset: { x: number; y: number };
  tiles: SheetTile[];
}
export const SHEET_NAME = /^[A-Za-z0-9_-]{1,40}$/;

export function sheetDir(name: string): string {
  if (!SHEET_NAME.test(name)) throw new Error('invalid sheet name');
  return join(SHEETS_DIR, name);
}
export function listSheets(): SheetMeta[] {
  if (!existsSync(SHEETS_DIR)) return [];
  const out: SheetMeta[] = [];
  for (const n of readdirSync(SHEETS_DIR)) {
    const j = join(SHEETS_DIR, n, 'sheet.json');
    if (existsSync(j)) { try { out.push(JSON.parse(readFileSync(j, 'utf8'))); } catch { /* skip broken */ } }
  }
  return out;
}
export function readSheet(name: string): SheetMeta | null {
  const j = join(sheetDir(name), 'sheet.json');
  return existsSync(j) ? JSON.parse(readFileSync(j, 'utf8')) : null;
}
export function tileRect(m: SheetMeta, col: number, row: number) {
  return {
    left: m.offset.x + m.margin + col * (m.tile.w + m.spacing),
    top: m.offset.y + m.margin + row * (m.tile.h + m.spacing),
    width: m.tile.w, height: m.tile.h,
  };
}
export async function sheetTilePng(name: string, tileName: string): Promise<Buffer> {
  const m = readSheet(name);
  if (!m) throw new Error(`sheet '${name}' not found`);
  const t = m.tiles.find((x) => x.name === tileName);
  if (!t) throw new Error(`tile '${tileName}' not found in sheet '${name}'`);
  return sharp(join(sheetDir(name), 'sheet.png')).extract(tileRect(m, t.col, t.row)).png().toBuffer();
}

// Analyse a sheet: size, grid dimensions and which tiles are empty. With an alpha channel a tile is
// empty when it is fully transparent. An opaque sheet (JPEG, or a PNG without transparency) has no
// alpha to look at, so a tile counts as empty when it is one flat colour (within a small tolerance).
export async function analyzeSheet(png: Buffer, tile: { w: number; h: number }, margin: number, spacing: number, offset: { x: number; y: number }) {
  const meta = await sharp(png).metadata();
  const W = meta.width ?? 0, H = meta.height ?? 0;
  const stepX = tile.w + spacing, stepY = tile.h + spacing;
  const cols = Math.max(0, Math.floor((W - offset.x - margin * 2 + spacing) / stepX));
  const rows = Math.max(0, Math.floor((H - offset.y - margin * 2 + spacing) / stepY));
  const usedW = offset.x + margin * 2 + cols * stepX - spacing;
  const usedH = offset.y + margin * 2 + rows * stepY - spacing;
  const { data, info } = await sharp(png).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
  let hasAlpha = false;
  for (let i = 3; i < data.length; i += 4) if (data[i] !== 255) { hasAlpha = true; break; }
  const TOL = 12;
  const empty: boolean[] = [];
  for (let r = 0; r < rows; r++) for (let c = 0; c < cols; c++) {
    const x0 = offset.x + margin + c * stepX, y0 = offset.y + margin + r * stepY;
    let flat = true;
    const first = (y0 * info.width + x0) * 4;
    for (let y = y0; y < y0 + tile.h && flat; y++) {
      const base = (y * info.width + x0) * 4;
      for (let x = 0; x < tile.w; x++) {
        const p = base + x * 4;
        if (hasAlpha) { if (data[p + 3] !== 0) { flat = false; break; } }
        else if (Math.abs(data[p] - data[first]) > TOL || Math.abs(data[p + 1] - data[first + 1]) > TOL || Math.abs(data[p + 2] - data[first + 2]) > TOL) { flat = false; break; }
      }
    }
    empty.push(flat);
  }
  return { width: W, height: H, cols, rows, leftoverX: W - usedW, leftoverY: H - usedH, empty, hasAlpha };
}
