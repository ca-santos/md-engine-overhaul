import { execFile } from 'node:child_process';
import { promisify } from 'node:util';
import { createHash } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, writeFileSync, readdirSync, statSync, unlinkSync, openSync, readSync, closeSync } from 'node:fs';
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

// DDS with a DX10 extension header (4 757 textures of Millennium Dawn, mostly B8G8R8A8_UNORM_SRGB): ImageMagick cannot
// read them ("no decode delegate"). 32 bit formats are decoded here from the raw bytes; BC1/BC2/BC3 are rewritten as
// a legacy DXT1/3/5 file that ImageMagick reads. Other DXGI formats (BC7...) are not supported and throw.
const DXGI_RGBA = new Set([28, 29]);                 // R8G8B8A8 UNORM / SRGB
const DXGI_BGRA = new Set([87, 91]);                 // B8G8R8A8 UNORM / SRGB
const DXGI_BC: Record<number, string> = { 70: 'DXT1', 71: 'DXT1', 72: 'DXT1', 73: 'DXT3', 74: 'DXT3', 75: 'DXT3', 76: 'DXT5', 77: 'DXT5', 78: 'DXT5' };
export function isDx10Dds(b: Buffer): boolean { return b.length >= 148 && b.toString('latin1', 0, 4) === 'DDS ' && b.toString('latin1', 84, 88) === 'DX10'; }
async function dx10ToPng(b: Buffer, outPng: string): Promise<void> {
  const h = b.readUInt32LE(12), w = b.readUInt32LE(16), fmt = b.readUInt32LE(128);
  if (DXGI_RGBA.has(fmt) || DXGI_BGRA.has(fmt)) {
    const px = Buffer.from(b.subarray(148, 148 + w * h * 4));
    if (px.length < w * h * 4) throw new Error('truncated DX10 DDS');
    if (DXGI_BGRA.has(fmt)) for (let i = 0; i < px.length; i += 4) { const t = px[i]; px[i] = px[i + 2]; px[i + 2] = t; }
    await sharp(px, { raw: { width: w, height: h, channels: 4 } }).png().toFile(outPng);
    return;
  }
  const cc = DXGI_BC[fmt];
  if (!cc) throw new Error(`unsupported DXGI format ${fmt}`);
  const legacy = Buffer.concat([b.subarray(0, 128), b.subarray(148)]);   // drop the 20 byte DX10 extension
  legacy.write(cc, 84, 'latin1');
  const tmpDds = `${outPng}.dx10.dds`;
  writeFileSync(tmpDds, legacy);
  try { await run('magick', [`${tmpDds}[0]`, `PNG32:${outPng}`], { timeout: 30000 }); }
  finally { try { unlinkSync(tmpDds); } catch { /* ignore */ } }
}

// Any image the game uses -> PNG (cached by path + mtime).
export async function toPng(file: string): Promise<Buffer> {
  const st = statSync(file);
  const key = createHash('sha1').update(`${file}:${st.mtimeMs}:${st.size}`).digest('hex');
  const out = join(ensure(join(CACHE_DIR, 'tex')), `${key}.png`);
  if (existsSync(out)) return readFileSync(out);
  const tmp = `${out}.${process.pid}.tmp.png`;
  const raw = readFileSync(file);
  if (isDx10Dds(raw)) await dx10ToPng(raw, tmp);
  else await run('magick', [`${file}[0]`, `PNG32:${tmp}`], { timeout: 30000 });   // [0] = first image (DDS may carry mipmaps)
  const buf = readFileSync(tmp);
  writeFileSync(out, buf);
  try { unlinkSync(tmp); } catch { /* ignore */ }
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
// Options of the tile processing of a sheet (port of cortar_icones.py, see server/cutter.ts): crop every tile to its content and centre it in a transparent square with a margin.
export interface TrimOpts {
  enabled: boolean;
  margin: number;        // fraction of the side kept empty around the icon (0 .. 0.45), script default 0.06
  keepScale: boolean;    // all icons of the sheet use the side of the biggest one (the relative sizes are kept)
  minPixels: number;     // a cell with fewer visible pixels is empty (script default 150)
  size?: number;         // side in px of the sprites made for the GUI (absent: the natural side)
  sharpen?: boolean;     // a little extra sharpness for sizes up to 32 px
}
// Cut lines of an automatically detected grid (pixels, increasing, first 0 and last = image size); tile (col,row) = [xs[col], xs[col+1]) x [ys[row], ys[row+1]).
// `rowXs` (free grid): every row band has its own column cuts, so rows may have different numbers of icons and different widths; tile (col,row) = [rowXs[row][col], rowXs[row][col+1]).
export interface SheetCuts { xs: number[]; ys: number[]; rowXs?: number[][] }
export interface SheetMeta {
  name: string;
  tile: { w: number; h: number };
  margin: number; spacing: number; offset: { x: number; y: number };
  tiles: SheetTile[];
  cuts?: SheetCuts;
  trim?: TrimOpts;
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
  if (m.cuts) {
    const xs = m.cuts.rowXs ? m.cuts.rowXs[row] ?? [] : m.cuts.xs;
    if (col + 1 >= xs.length) return { left: 0, top: m.cuts.ys[row], width: 0, height: 0 };   // no such tile in this row
    return { left: xs[col], top: m.cuts.ys[row], width: xs[col + 1] - xs[col], height: m.cuts.ys[row + 1] - m.cuts.ys[row] };
  }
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

// ---- chroma key background removal -----------------------------------------------
// Port of remove_chroma() of the sprite cutter script cortar_icones.py (owner, 2026-11-27): the key colour becomes transparency with soft edges, and the key colour that
// leaks into the semi transparent edge pixels is taken out again ("unmixing"), so a magenta background leaves no pink fringe.
//   strength = how much a pixel looks like the key colour (0 nothing, 255 pure key). Magenta (FF00FF): min(R,B) - G; green: G - max(R,B); blue: B - max(R,G);
//   any other colour: 255 - distance * (255 / 200).  alpha = clamp((high - strength) / (high - low)): `low` = strength up to which a pixel stays fully opaque,
//   `high` = strength from which it is fully transparent.  foreground = (rgb - (1 - alpha) * key) / alpha.  For a magenta key the remaining magenta excess min(R,B) - G is cut.
// A transparency the image already has is kept (the result alpha is multiplied by it).
export interface ChromaOpts { key: [number, number, number]; low: number; high: number }
export function parseChromaKey(hex: string): [number, number, number] | null {
  const m = /^#?([0-9a-fA-F]{6})$/.exec(hex.trim());
  return m ? [parseInt(m[1].slice(0, 2), 16), parseInt(m[1].slice(2, 4), 16), parseInt(m[1].slice(4, 6), 16)] : null;
}
export async function removeChroma(png: Buffer, o: ChromaOpts): Promise<Buffer> {
  if (!(o.high > o.low) || o.low < 0 || o.high > 255) throw new Error('chroma: need 0 <= low < high <= 255');
  const { data, info } = await sharp(png).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
  const [kr, kg, kb] = o.key; const span = o.high - o.low;
  const magenta = kr === 255 && kg === 0 && kb === 255, green = kr === 0 && kg === 255 && kb === 0, blue = kr === 0 && kg === 0 && kb === 255;
  const clamp = (v: number, a: number, b: number) => (v < a ? a : v > b ? b : v);
  const out = Buffer.alloc(data.length);
  for (let i = 0; i < data.length; i += 4) {
    const r = data[i], g = data[i + 1], b = data[i + 2], a0 = data[i + 3] / 255;
    const s = magenta ? clamp(Math.min(r, b) - g, 0, 255) : green ? clamp(g - Math.max(r, b), 0, 255) : blue ? clamp(b - Math.max(r, g), 0, 255)
      : clamp(255 - Math.hypot(r - kr, g - kg, b - kb) * (255 / 200), 0, 255);
    const alpha = clamp((o.high - s) / span, 0, 1);
    let fr = 0, fg = 0, fb = 0;
    if (alpha > 0.004) { const d = Math.max(alpha, 1e-3); fr = clamp((r - (1 - alpha) * kr) / d, 0, 255); fg = clamp((g - (1 - alpha) * kg) / d, 0, 255); fb = clamp((b - (1 - alpha) * kb) / d, 0, 255); }
    if (magenta) { const ex = Math.max(Math.min(fr, fb) - fg, 0); fr -= ex; fb -= ex; }
    out[i] = Math.round(fr); out[i + 1] = Math.round(fg); out[i + 2] = Math.round(fb); out[i + 3] = Math.round(alpha * a0 * 255);
  }
  return sharp(out, { raw: { width: info.width, height: info.height, channels: 4 } }).png().toBuffer();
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
