import type { Pack, Screen } from '../../core/model.ts';
import type { Issue } from '../../core/validate.ts';

async function j<T>(r: Response): Promise<T> {
  const text = await r.text();
  let data: any;
  try { data = JSON.parse(text); } catch { data = { error: text.slice(0, 200) }; }
  if (!r.ok) { const e: any = new Error(data?.error ?? `HTTP ${r.status}`); e.status = r.status; e.data = data; throw e; }
  return data as T;
}
const post = (u: string, body: unknown) => fetch(u, { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify(body) });

export interface SpriteRow { src?: string; name: string; kind: string; texture?: string; frames?: number; size?: { w: number; h: number }; border?: { w: number; h: number }; tiling?: boolean; tw?: number; th?: number }
export interface SheetTile { col: number; row: number; name: string; tags?: string[] }
export interface TrimOpts { enabled: boolean; margin: number; keepScale: boolean; minPixels: number; size?: number; sharpen?: boolean }
export interface SheetCuts { xs: number[]; ys: number[]; rowXs?: number[][] }
export interface SheetMeta { name: string; tile: { w: number; h: number }; margin: number; spacing: number; offset: { x: number; y: number }; tiles: SheetTile[]; cuts?: SheetCuts; trim?: TrimOpts }
export interface PackOpts { sizes: number[]; prefix: string; dir: string; gfxFile: string; gfxSize?: number }
export interface SheetAnalysis { width: number; height: number; cols: number; rows: number; leftoverX: number; leftoverY: number; empty: boolean[]; hasAlpha: boolean }
export interface ExportOk { ok: true; root: string; written: string[]; backup: string; warnings: Issue[] }

export const api = {
  info: () => fetch('/api/info').then(j<any>),
  components: () => fetch('/api/components').then(j<{ packs: Pack[]; errors: string[] }>),
  sprites: () => fetch('/api/sprites').then(j<SpriteRow[]>),
  guiFiles: () => fetch('/api/guifiles').then(j<{ file: string; origin: string }[]>),
  importGui: (file: string, cell: number) => post('/api/import', { file, cell }).then(j<Screen>),
  projects: () => fetch('/api/projects').then(j<{ name: string; mtime: number }[]>),
  loadProject: (name: string) => fetch(`/api/projects/${encodeURIComponent(name)}`).then(j<Screen>),
  refUrl: (name: string, rev: number) => `/api/projects/${encodeURIComponent(name)}/ref?v=${rev}`,
  putRef: (name: string, f: Blob) => fetch(`/api/projects/${encodeURIComponent(name)}/ref`, { method: 'PUT', body: f }).then(j<{ ok: true }>),
  saveProject: (name: string, s: Screen) => fetch(`/api/projects/${encodeURIComponent(name)}`, { method: 'PUT', body: JSON.stringify(s) }).then(j<{ ok: true }>),
  validate: (s: Screen) => post('/api/validate', s).then(j<Issue[]>),
  generate: (s: Screen) => post('/api/generate', s).then(j<{ gui: string; guiPath: string; assets: [string, unknown][]; errors: string[]; issues: Issue[] }>),
  exportTo: (s: Screen, target: 'out' | 'mod', force = false) => post('/api/export', { screen: s, target, force }).then(j<ExportOk>),
  faIndex: () => fetch('/api/fa/index').then(j<{ available: boolean; icons: { name: string; styles: string[] }[] }>),
  sheets: () => fetch('/api/sheets').then(j<SheetMeta[]>),
  analyzeSheet: (file: Blob, q: Record<string, number>) =>
    fetch(`/api/sheets/analyze?${new URLSearchParams(Object.entries(q).map(([k, v]) => [k, String(v)]))}`, { method: 'POST', body: file }).then(j<SheetAnalysis>),
  chromaSheet: (file: Blob, q: { key: string; low: number; high: number }) =>
    fetch(`/api/sheets/chroma?${new URLSearchParams({ key: q.key, low: String(q.low), high: String(q.high) })}`, { method: 'POST', body: file }).then(async (r) => { if (!r.ok) throw new Error((await r.json().catch(() => ({ error: r.statusText }))).error ?? r.statusText); return r.blob(); }),
  gridSheet: (file: Blob, q: { cols?: number; rows?: number; minpx: number; cuts?: SheetCuts; free?: boolean }) =>
    fetch(`/api/sheets/grid?${new URLSearchParams({ ...(q.cuts ? { xs: q.cuts.xs.join(','), ys: q.cuts.ys.join(','), ...(q.cuts.rowXs ? { rowxs: JSON.stringify(q.cuts.rowXs) } : {}) } : {}), ...(q.free ? { free: '1' } : {}), ...(q.cols ? { cols: String(q.cols) } : {}), ...(q.rows ? { rows: String(q.rows) } : {}), minpx: String(q.minpx) })}`, { method: 'POST', body: file }).then(j<SheetAnalysis & SheetCuts>),
  packSheet: (name: string, o: PackOpts) => fetch(`/api/sheets/${encodeURIComponent(name)}/pack`, { method: 'POST', body: JSON.stringify(o) }).then(j<{ ok: true; root: string; count: number; written: string[] }>),
  putSheetImage: (name: string, file: Blob) => fetch(`/api/sheets/${encodeURIComponent(name)}/image`, { method: 'PUT', body: file }).then(j<{ ok: true }>),
  putSheetMeta: (m: SheetMeta) => fetch(`/api/sheets/${encodeURIComponent(m.name)}/meta`, { method: 'PUT', body: JSON.stringify(m) }).then(j<{ ok: true }>),
  deleteSheet: (name: string) => fetch(`/api/sheets/${encodeURIComponent(name)}`, { method: 'DELETE' }).then(j<{ ok: true }>),
};

export const textureUrl = (path: string) => `/api/texture?path=${encodeURIComponent(path)}`;
export const faUrl = (style: string, name: string) => `/api/fa/${style}/${name}.svg`;
export const sheetImageUrl = (name: string, v = 0) => `/api/sheets/${encodeURIComponent(name)}/image?v=${v}`;
export const sheetTileUrl = (sheet: string, tile: string, v = 0) => `/api/sheets/${encodeURIComponent(sheet)}/tile/${encodeURIComponent(tile)}.png?v=${v}`;
