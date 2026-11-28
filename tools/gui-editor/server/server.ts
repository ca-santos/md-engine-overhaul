// Local server for the GUI editor. Binds to 127.0.0.1 only.
import http from 'node:http';
import { gzipSync } from 'node:zlib';
import { readFileSync, writeFileSync, existsSync, mkdirSync, readdirSync, copyFileSync, statSync, unlinkSync, rmSync } from 'node:fs';
import { join, dirname, extname, relative, resolve, sep } from 'node:path';
import { loadConfig } from './config.ts';
import { loadRegistry } from '../core/registry.ts';
import { importGui } from '../core/importer.ts';
import { generateGui } from '../core/generator.ts';
import { validateScreen } from '../core/validate.ts';
import { walk } from '../core/tree.ts';
import type { Screen } from '../core/model.ts';
import { SpriteIndex } from './spriteindex.ts';
import { buildExport, MARKER, defaultGuiPath } from './export.ts';
import * as A from './assets.ts';
import sharp from 'sharp';
import * as C from './cutter.ts';
import { TextResources } from './textres.ts';

const cfg = loadConfig();
const registry = () => loadRegistry([
  { dir: join(A.TOOL_ROOT, 'components', 'builtin'), source: 'builtin' },
  { dir: join(A.TOOL_ROOT, 'components', 'user'), source: 'user' },
]);
let reg = registry();
const labels = cfg.sources.map((x) => x.label);
let sprites = new SpriteIndex(cfg.roots, labels);
// The sprite index is rebuilt by itself when a .gfx file of the mod or of a user mod changes (the game folder and the workshop copies are left out: they do not change while the editor runs). `spriteRev` goes up on every rebuild
// and is sent by /api/info, so the browser can fetch the list again.
let spriteRev = 0, spriteSig = '', spriteChecked = 0;
const gfxSignature = (): string => { const parts: string[] = []; for (const [i, root] of cfg.roots.entries()) { if (i === 0 || root.includes('/workshop/')) continue; for (const f of A.walkFiles(join(root, 'interface'), '.gfx')) { try { parts.push(f + ':' + statSync(f).mtimeMs); } catch { /* removed */ } } } return parts.join('|'); };
spriteSig = gfxSignature();
function refreshSprites(): void {
  const now = Date.now(); if (now - spriteChecked < 1000) return; spriteChecked = now;
  const sig = gfxSignature(); if (sig === spriteSig) return;
  spriteSig = sig; sprites = new SpriteIndex(cfg.roots, labels); spriteRev++; console.log(`sprite index rebuilt (${sprites.sprites.size} sprites)`);
}
const text = new TextResources(cfg.roots);
const PROJECTS = join(A.TOOL_ROOT, 'projects');
const WEB = join(A.TOOL_ROOT, 'web', 'dist');
const NAME = /^[A-Za-z0-9_-]{1,60}$/;

class HttpError extends Error {
  status: number;
  constructor(status: number, msg: string) { super(msg); this.status = status; }
}

let acceptsGzip = false;                                   // set per request in the handler
const send = (res: http.ServerResponse, status: number, body: Buffer | string, type: string) => {
  const big = acceptsGzip && /json|text|svg|javascript|css/.test(type) && Buffer.byteLength(body) > 100_000;
  res.writeHead(status, { 'Content-Type': type, 'Cache-Control': 'no-store', ...(big ? { 'Content-Encoding': 'gzip' } : {}) });
  res.end(big ? gzipSync(body) : body);
};
const json = (res: http.ServerResponse, obj: unknown, status = 200) => send(res, status, JSON.stringify(obj), 'application/json');

async function body(req: http.IncomingMessage, limit = 96 * 1024 * 1024): Promise<Buffer> {
  const chunks: Buffer[] = [];
  let n = 0;
  for await (const c of req) {
    n += (c as Buffer).length;
    if (n > limit) throw new HttpError(413, 'body too large');
    chunks.push(c as Buffer);
  }
  return Buffer.concat(chunks);
}
const jsonBody = async (req: http.IncomingMessage) => {
  try { return JSON.parse((await body(req)).toString('utf8')); } catch { throw new HttpError(400, 'invalid JSON body'); }
};

function safeRel(rel: string): string {
  if (!rel || rel.startsWith('/') || rel.includes('\0') || rel.split(/[\\/]/).includes('..')) throw new HttpError(400, `unsafe path: ${rel}`);
  return rel.replace(/\\/g, '/');
}

function validationContext() {
  return {
    hasSprite: (n: string) => sprites.has(n),
    hasFa: (style: string, icon: string) => !!A.faSvg(style, icon),
    hasSheetTile: (sheet: string, tile: string) => { try { return !!A.readSheet(sheet)?.tiles.some((t) => t.name === tile); } catch { return false; } },
  };
}

// Elements owned by a native plugin are locked so the editor cannot rename or delete them by accident.
function lockRequired(screen: Screen): void {
  const names = new Set<string>();
  walk(screen.roots, (n) => {
    if (n.name && cfg.requiredPrefixes.some((p) => n.name.startsWith(p))) { n.required = true; names.add(n.name); }
  });
  screen.requiredNames = [...names];
}

function findGuiFile(rel: string): string | null {
  for (let i = cfg.roots.length - 1; i >= 0; i--) {
    const p = join(cfg.roots[i], rel);
    if (existsSync(p)) return p;
  }
  return null;
}

const MIME: Record<string, string> = {
  '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.css': 'text/css', '.svg': 'image/svg+xml',
  '.png': 'image/png', '.json': 'application/json', '.woff2': 'font/woff2', '.ico': 'image/x-icon',
};

async function route(req: http.IncomingMessage, res: http.ServerResponse, url: URL): Promise<void> {
  const p = url.pathname;
  const m = req.method ?? 'GET';

  if (p === '/api/info') {
    refreshSprites();
    return json(res, {
      gameRoot: cfg.gameRoot, roots: cfg.roots, sources: cfg.sources, modRoot: cfg.modRoot, outDir: cfg.outDir,
      componentErrors: reg.errors, spriteCount: sprites.sprites.size, spriteErrors: sprites.errors, spriteRev,
      fa: A.faAvailable(),
    });
  }
  if (p === '/api/reload' && m === 'POST') { reg = registry(); sprites = new SpriteIndex(cfg.roots, labels); text.reset(); return json(res, { ok: true, errors: reg.errors }); }

  // bitmap fonts and English texts, so the preview draws text like the game
  const fm0 = /^\/api\/font\/([^/]+)$/.exec(p);
  if (fm0) {
    const f = text.font(decodeURIComponent(fm0[1]));
    if (!f) throw new HttpError(404, 'font not found');
    return json(res, f);
  }
  if (p === '/api/loc' && m === 'POST') {
    const { keys } = await jsonBody(req);
    if (!Array.isArray(keys)) throw new HttpError(400, 'keys must be an array');
    return json(res, text.lookup(keys.filter((k: unknown) => typeof k === 'string')));
  }
  if (p === '/api/components') return json(res, { packs: reg.packs, errors: reg.errors });

  if (p === '/api/sprites') {
    refreshSprites();
    return json(res, [...sprites.sprites.values()].map((s) => ({
      name: s.name, kind: s.kind, texture: s.texture, frames: s.noOfFrames, size: s.size, border: s.border, tiling: s.tilingCenter, tw: s.tw, th: s.th, src: s.src,
    })));
  }
  if (p === '/api/texture') {
    refreshSprites();
    const t = safeRel(url.searchParams.get('path') ?? '');
    if (!/\.(dds|tga|png)$/i.test(t)) throw new HttpError(400, 'not an image');
    const file = sprites.resolveTexture(t);
    if (!file) throw new HttpError(404, `texture not found: ${t}`);
    try { return send(res, 200, await A.toPng(file), 'image/png'); }
    catch (e) { throw new HttpError(415, `cannot decode ${t}: ${(e as Error).message.split('\n')[0]}`); }
  }

  if (p === '/api/guifiles') {
    const seen = new Map<string, string>();           // the file the game would use: a later root wins
    for (const [i, root] of cfg.roots.entries()) for (const f of A.walkFiles(join(root, 'interface'), '.gui')) seen.set(relative(root, f), labels[i]);
    return json(res, [...seen].map(([file, origin]) => ({ file, origin })).sort((a, b) => (a.file < b.file ? -1 : 1)));
  }
  if (p === '/api/import' && m === 'POST') {
    const { file, cell } = await jsonBody(req);
    const rel = safeRel(String(file));
    if (!rel.toLowerCase().endsWith('.gui')) throw new HttpError(400, 'only .gui files can be imported');
    const abs = findGuiFile(rel);
    if (!abs) throw new HttpError(404, `not found: ${rel}`);
    const screen = importGui(readFileSync(abs, 'utf8'), { file: rel, cell: Number(cell) > 0 ? Number(cell) : 8, registry: reg });
    lockRequired(screen);
    return json(res, screen);
  }

  // reference image of a project (for example a capture of the game window, 1:1 with the root window), stored as projects/<name>.ref.png
  const rm = /^\/api\/projects\/([^/]+)\/ref$/.exec(p);
  if (rm) {
    const name = decodeURIComponent(rm[1]);
    if (!NAME.test(name)) throw new HttpError(400, 'invalid project name');
    const f = join(PROJECTS, `${name}.ref.png`);
    if (m === 'GET') { if (!existsSync(f)) throw new HttpError(404, 'no reference image'); return send(res, 200, readFileSync(f), 'image/png'); }
    if (m === 'PUT') { mkdirSync(PROJECTS, { recursive: true }); writeFileSync(f, await toPngBuffer(await body(req))); return json(res, { ok: true }); }
    if (m === 'DELETE') { if (existsSync(f)) rmSync(f); return json(res, { ok: true }); }
  }
  // ---- projects ----
  if (p === '/api/projects' && m === 'GET') {
    mkdirSync(PROJECTS, { recursive: true });
    return json(res, readdirSync(PROJECTS).filter((f) => f.endsWith('.json')).map((f) => ({ name: f.slice(0, -5), mtime: statSync(join(PROJECTS, f)).mtimeMs })));
  }
  const pm = /^\/api\/projects\/([^/]+)$/.exec(p);
  if (pm) {
    const name = decodeURIComponent(pm[1]);
    if (!NAME.test(name)) throw new HttpError(400, 'invalid project name');
    const file = join(PROJECTS, `${name}.json`);
    if (m === 'GET') {
      if (!existsSync(file)) throw new HttpError(404, 'project not found');
      return send(res, 200, readFileSync(file), 'application/json');
    }
    if (m === 'PUT') {
      const screen = await jsonBody(req) as Screen;
      if (screen?.schema !== 1) throw new HttpError(400, 'unsupported schema version');
      mkdirSync(PROJECTS, { recursive: true });
      if (existsSync(file)) copyFileSync(file, `${file}.bak`);   // recovery copy, one generation
      writeFileSync(file, JSON.stringify(screen, null, 1));
      return json(res, { ok: true });
    }
  }

  // ---- generate / validate / export ----
  if (p === '/api/validate' && m === 'POST') {
    const screen = await jsonBody(req) as Screen;
    return json(res, validateScreen(screen, reg, validationContext()));
  }
  if (p === '/api/generate' && m === 'POST') {
    const screen = await jsonBody(req) as Screen;
    const g = generateGui(screen, reg);
    return json(res, { gui: g.gui, guiPath: defaultGuiPath(screen), assets: [...g.assets], errors: g.errors, issues: validateScreen(screen, reg, validationContext()) });
  }
  if (p === '/api/export' && m === 'POST') {
    const { screen, target, force } = await jsonBody(req) as { screen: Screen; target: 'out' | 'mod'; force?: boolean };
    if (!NAME.test(screen?.name ?? '')) throw new HttpError(400, 'screen name must match [A-Za-z0-9_-]');
    const issues = validateScreen(screen, reg, validationContext());
    const blocking = issues.filter((i) => i.level === 'error');
    if (blocking.length) return json(res, { ok: false, reason: 'validation', issues }, 422);
    const ex = await buildExport(screen, reg);
    if (ex.errors.length) return json(res, { ok: false, reason: 'export', errors: ex.errors }, 422);
    const root = target === 'mod' ? cfg.modRoot : join(cfg.outDir, screen.name);
    if (target === 'mod' && !existsSync(root)) throw new HttpError(404, `mod folder not found: ${root}`);
    const conflicts: string[] = [];
    for (const rel of ex.files.keys()) {
      safeRel(rel);
      const dest = join(root, rel);
      if (!resolve(dest).startsWith(resolve(root) + sep)) throw new HttpError(400, `path escapes the target: ${rel}`);
      if (target === 'mod' && /\.(gui|gfx)$/.test(rel) && existsSync(dest) && !readFileSync(dest, 'utf8').startsWith(MARKER.slice(0, 30))) conflicts.push(rel);
    }
    if (conflicts.length && !force) return json(res, { ok: false, reason: 'conflict', conflicts }, 409);
    const stamp = new Date().toISOString().replace(/[:.]/g, '-');
    const written: string[] = [];
    for (const [rel, data] of ex.files) {
      const dest = join(root, rel);
      if (existsSync(dest)) {
        const bak = join(cfg.outDir, 'backup', stamp, target, rel);
        mkdirSync(dirname(bak), { recursive: true });
        copyFileSync(dest, bak);
      }
      mkdirSync(dirname(dest), { recursive: true });
      writeFileSync(dest, data);
      written.push(rel);
    }
    return json(res, { ok: true, root, written, backup: join(cfg.outDir, 'backup', stamp), warnings: issues.filter((i) => i.level === 'warning') });
  }

  // ---- Font Awesome ----
  if (p === '/api/fa/index') return json(res, { available: A.faAvailable(), icons: A.faIndex() });
  if (p === '/api/fa/license') return send(res, 200, A.faLicenseText(), 'text/plain; charset=utf-8');
  const fm = /^\/api\/fa\/(solid|regular|brands)\/([a-z0-9-]+)\.svg$/.exec(p);
  if (fm) {
    const svg = A.faSvg(fm[1], fm[2]);
    if (!svg) throw new HttpError(404, 'icon not found');
    return send(res, 200, svg, 'image/svg+xml');
  }

  // ---- sprite sheets ----
  if (p === '/api/sheets' && m === 'GET') return json(res, A.listSheets());
  if (p === '/api/sheets/analyze' && m === 'POST') {
    const q = url.searchParams;
    const raw = await body(req);
    const png = await toPngBuffer(raw);
    const tile = { w: Number(q.get('tw') ?? 64), h: Number(q.get('th') ?? 64) };
    if (!(tile.w > 0 && tile.h > 0 && tile.w <= 1024 && tile.h <= 1024)) throw new HttpError(400, 'bad tile size');
    return json(res, await A.analyzeSheet(png, tile, Number(q.get('margin') ?? 0), Number(q.get('spacing') ?? 0), { x: Number(q.get('ox') ?? 0), y: Number(q.get('oy') ?? 0) }));
  }
  if (p === '/api/sheets/chroma' && m === 'POST') {   // background removal of a sheet (chroma key); the result is a PNG with alpha
    const q = url.searchParams; const key = A.parseChromaKey(q.get('key') ?? 'FF00FF'); const low = Number(q.get('low') ?? 40), high = Number(q.get('high') ?? 200);
    if (!key) throw new HttpError(400, 'bad key colour (6 hex digits)');
    if (!(Number.isFinite(low) && Number.isFinite(high) && low >= 0 && high <= 255 && high > low)) throw new HttpError(400, 'need 0 <= low < high <= 255');
    return send(res, 200, await A.removeChroma(await toPngBuffer(await body(req)), { key, low, high }), 'image/png');
  }
  if (p === '/api/sheets/grid' && m === 'POST') {   // automatic grid: cut lines at the empty spaces, or snapped to the emptiest place near a uniform grid
    const q = url.searchParams; const cols = q.get('cols') ? Number(q.get('cols')) : undefined, rows = q.get('rows') ? Number(q.get('rows')) : undefined;
    for (const v of [cols, rows]) if (v !== undefined && !(Number.isInteger(v) && v >= 1 && v <= 200)) throw new HttpError(400, 'cols and rows: whole numbers 1 to 200');
    const png = await toPngBuffer(await body(req));
    const lst = (k: string) => (q.get(k) ?? '').split(',').filter(Boolean).map(Number);   // xs, ys: known cut lines (a saved sheet), only analysed
    const rowXs = q.get('rowxs') ? (JSON.parse(q.get('rowxs')!) as number[][]) : undefined;
    const g = rowXs ? { ...(await sharp(png).metadata().then((m) => ({ width: m.width!, height: m.height!, hasAlpha: true }))), xs: lst('xs'), ys: lst('ys'), rowXs } : q.get('free') === '1' ? await C.detectFreeGrid(png) : q.get('xs') && q.get('ys') ? { ...(await sharp(png).metadata().then((m) => ({ width: m.width!, height: m.height!, hasAlpha: true }))), xs: lst('xs'), ys: lst('ys') } : await C.detectGrid(png, cols, rows);
    if (g.xs.length < 2 || g.ys.length < 2) throw new HttpError(422, 'no icons found in this image');
    if ([...g.xs, ...g.ys].some((v) => !Number.isInteger(v)) || g.xs[g.xs.length - 1] > g.width || g.ys[g.ys.length - 1] > g.height) throw new HttpError(400, 'bad cut lines');
    return json(res, { ...g, ...(await C.analyzeCuts(png, { xs: g.xs, ys: g.ys, rowXs: (g as { rowXs?: number[][] }).rowXs }, Number(q.get('minpx') ?? 150))) });
  }
  const pkm = /^\/api\/sheets\/([^/]+)\/(preview\.png|pack)$/.exec(p);
  if (pkm) {
    const name = decodeURIComponent(pkm[1]);
    try {
      if (pkm[2] === 'preview.png' && m === 'GET') { const size = Number(url.searchParams.get('size') ?? 24); if (!(size >= 8 && size <= 128)) throw new HttpError(400, 'size 8 to 128'); return send(res, 200, await C.previewOf(name, size), 'image/png'); }
      if (pkm[2] === 'pack' && m === 'POST') {
        const o = await jsonBody(req) as C.PackOpts; const err = C.validatePack(o); if (err) throw new HttpError(400, err);
        const r = await C.buildPack(name, o); const root = join(cfg.outDir, 'packs', name); const written: string[] = [];
        for (const [rel, data] of r.files) { const f = resolve(root, rel); if (!f.startsWith(resolve(root) + sep)) throw new HttpError(400, 'bad path'); mkdirSync(dirname(f), { recursive: true }); writeFileSync(f, data); written.push(rel); }
        writeFileSync(join(root, 'preview.png'), r.preview);
        return json(res, { ok: true, root, count: r.count, written });
      }
    } catch (e) { if (e instanceof HttpError) throw e; throw new HttpError(400, (e as Error).message); }
  }
  const sm = /^\/api\/sheets\/([^/]+)\/(image|meta)$/.exec(p);
  if (sm) {
    const name = decodeURIComponent(sm[1]);
    const dir = A.sheetDir(name);
    if (sm[2] === 'image') {
      const f = join(dir, 'sheet.png');
      if (m === 'GET') { if (!existsSync(f)) throw new HttpError(404, 'sheet not found'); return send(res, 200, readFileSync(f), 'image/png'); }
      if (m === 'PUT') { mkdirSync(dir, { recursive: true }); writeFileSync(f, await toPngBuffer(await body(req))); return json(res, { ok: true }); }
    } else {
      const f = join(dir, 'sheet.json');
      if (m === 'GET') { if (!existsSync(f)) throw new HttpError(404, 'sheet not found'); return send(res, 200, readFileSync(f), 'application/json'); }
      if (m === 'PUT') {
        const meta = await jsonBody(req) as A.SheetMeta;
        validateSheetMeta(meta, name);
        mkdirSync(dir, { recursive: true });
        writeFileSync(f, JSON.stringify(meta, null, 1));
        return json(res, { ok: true });
      }
    }
  }
  const tm = /^\/api\/sheets\/([^/]+)\/tile\/(.+)\.png$/.exec(p);
  if (tm) {
    try { return send(res, 200, await C.trimmedTile(decodeURIComponent(tm[1]), decodeURIComponent(tm[2])), 'image/png'); }
    catch (e) { throw new HttpError(404, (e as Error).message); }
  }
  if (/^\/api\/sheets\/([^/]+)$/.test(p) && m === 'DELETE') {
    const name = decodeURIComponent(p.split('/')[3]);
    const dir = A.sheetDir(name);
    for (const f of ['sheet.png', 'sheet.json']) { const fp = join(dir, f); if (existsSync(fp)) unlinkSync(fp); }
    return json(res, { ok: true });
  }

  if (p.startsWith('/api/')) throw new HttpError(404, `no such endpoint: ${p}`);

  // ---- static web app ----
  let rel = p === '/' ? 'index.html' : decodeURIComponent(p.slice(1));
  let file = resolve(WEB, rel);
  if (!file.startsWith(resolve(WEB) + sep) && file !== resolve(WEB)) throw new HttpError(400, 'bad path');
  if (!existsSync(file) || statSync(file).isDirectory()) file = join(WEB, 'index.html');
  if (!existsSync(file)) return send(res, 200, 'GUI editor: web app not built. Run: npm run build:web', 'text/plain');
  return send(res, 200, readFileSync(file), MIME[extname(file)] ?? 'application/octet-stream');
}

// Uploads may be PNG, JPEG or DDS; everything is stored as PNG.
async function toPngBuffer(raw: Buffer): Promise<Buffer> {
  if (raw.length < 16) throw new HttpError(400, 'empty or invalid image');
  if (raw.toString('latin1', 0, 4) === 'DDS ') {
    const tmp = join(A.CACHE_DIR, 'tmp');
    mkdirSync(tmp, { recursive: true });
    const f = join(tmp, `upload-${process.pid}-${Date.now()}.dds`);
    writeFileSync(f, raw);
    try { return await A.toPng(f); } finally { try { unlinkSync(f); } catch { /* ignore */ } }
  }
  if (raw[0] === 0xff && raw[1] === 0xd8 && raw[2] === 0xff) {
    try { return await sharp(raw).png().toBuffer(); }
    catch (e) { throw new HttpError(415, `cannot read this JPEG: ${(e as Error).message}`); }
  }
  if (raw.toString('latin1', 1, 4) !== 'PNG') throw new HttpError(415, 'only PNG, JPG and DDS images are accepted');
  return raw;
}

function validateSheetMeta(meta: A.SheetMeta, name: string): void {
  if (!meta || meta.name !== name) throw new HttpError(400, 'sheet name mismatch');
  if (!(meta.tile?.w > 0 && meta.tile?.h > 0)) throw new HttpError(400, 'bad tile size');
  const c = meta.cuts;
  if (c) {
    const okAxis = (a: unknown) => Array.isArray(a) && a.length >= 2 && a.length <= 202 && a.every((v, i) => Number.isInteger(v) && v >= 0 && (i === 0 || v > a[i - 1]));
    if (!okAxis(c.xs) || !okAxis(c.ys)) throw new HttpError(400, 'bad cut lines');
    if (c.rowXs && (!Array.isArray(c.rowXs) || c.rowXs.length !== c.ys.length - 1 || !c.rowXs.every(okAxis))) throw new HttpError(400, 'bad row cut lines');
  }
  const tr = meta.trim;
  if (tr && !(typeof tr.margin === 'number' && tr.margin >= 0 && tr.margin <= 0.45 && Number.isFinite(tr.minPixels) && (tr.size === undefined || (Number.isInteger(tr.size) && tr.size >= 8 && tr.size <= 512)))) throw new HttpError(400, 'bad trim options');
  const seen = new Set<string>();
  for (const t of meta.tiles ?? []) {
    if (!/^[A-Za-z0-9_-]{1,60}$/.test(t.name)) throw new HttpError(400, `bad tile name '${t.name}'`);
    if (seen.has(t.name)) throw new HttpError(400, `duplicate tile name '${t.name}'`);
    seen.add(t.name);
  }
}

const server = http.createServer(async (req, res) => {
  try {
    const host = (req.headers.host ?? '').split(':')[0];
    if (host !== 'localhost' && host !== '127.0.0.1') throw new HttpError(403, 'forbidden host');
    acceptsGzip = /\bgzip\b/.test(String(req.headers['accept-encoding'] ?? ''));
    await route(req, res, new URL(req.url ?? '/', 'http://localhost'));
  } catch (e) {
    const status = e instanceof HttpError ? e.status : 500;
    if (status === 500) console.error(e);
    json(res, { error: (e as Error).message }, status);
  }
});
server.listen(cfg.port, '127.0.0.1', () => {
  console.log(`GUI editor server: http://localhost:${cfg.port}`);
  console.log(`game: ${cfg.gameRoot}\nmod: ${cfg.modRoot}\nsprites: ${sprites.sprites.size}, component errors: ${reg.errors.length}`);
});
