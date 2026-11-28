import { useSyncExternalStore } from 'react';
import { emptyScreen, uid, type GuiNode, type Pack, type PackPreset, type Screen } from '../../core/model.ts';
import { parse, B, S, type Block } from '../../core/clausewitz.ts';
import { cloneNode, findNode, updateNode, walk } from '../../core/tree.ts';
import { gridPatch } from '../../core/place.ts';
import type { Issue } from '../../core/validate.ts';
import { api, type SheetMeta, type SpriteRow } from './api.ts';
import { absoluteBoxes, computeBoxes, collides, nodeOffset, nodeSize, overlaps, spriteRefOf, type Box, type Lookups } from './layout.ts';

export type Tab = 'components' | 'sprites' | 'icons' | 'blocks' | 'sheets';

export interface AppState {
  ready: boolean;
  error: string | null;
  info: any;
  packs: Pack[];
  spriteRows: SpriteRow[];
  sprites: Map<string, SpriteRow>;
  sheets: Map<string, SheetMeta>;
  sheetVersion: number;
  faIcons: { name: string; styles: string[] }[];
  screen: Screen;
  projectName: string | null;
  dirty: boolean;
  activeRoot: string | null;
  selected: string | null;      // the primary selected element (last clicked)
  selection: string[];          // every selected element (selected is one of them)
  past: Screen[];
  future: Screen[];
  zoom: number;
  showGrid: boolean;
  showOutlines: boolean;
  showRef: boolean;             // draw the project's reference image (e.g. a game capture) over the window, 1:1
  refOpacity: number;
  refX: number;                 // reference image placement over the window (px, window coordinates) and scale
  refY: number;
  refScale: number;
  refMove: boolean;             // drag mode: the image catches the pointer so it can be moved
  refRev: number;               // bumps when the reference image is replaced (cache bust)
  blockOverlap: boolean;        // refuse placements that overlap a sibling (off: overlaps are allowed)
  nestNew: boolean;             // new elements go INSIDE the selected container (off: next to the selected element)
  clipboardFrom: string | null; // parent the copied elements came from
  fixOpen: boolean;
  issues: Issue[];
  tab: Tab;
  status: string;
  clipboard: GuiNode[];
  flash: { id: string; msg: string } | null;
  dialog: Dialog | null;
}

export interface Dialog { kind: 'confirm' | 'prompt' | 'text'; title: string; message?: string; value?: string; resolve: (v: string | boolean | null) => void }

let state: AppState = {
  ready: false, error: null, info: null, packs: [], spriteRows: [], sprites: new Map(), sheets: new Map(), sheetVersion: 0, faIcons: [],
  screen: emptyScreen('untitled'), projectName: null, dirty: false, activeRoot: null, selected: null, selection: [],
  past: [], future: [], zoom: 1, showGrid: true, showOutlines: false, showRef: true, refOpacity: 0.5, refX: 0, refY: 0, refScale: 1, refMove: false, refRev: 0, blockOverlap: false, nestNew: false, clipboardFrom: null, fixOpen: false, issues: [], tab: 'components', status: '', clipboard: [], flash: null, dialog: null,
};
const listeners = new Set<() => void>();
const emit = () => listeners.forEach((l) => l());
export const getState = () => state;
export function setState(patch: Partial<AppState>): void {
  // keeping `selected` and `selection` in step: code that sets only `selected` selects just that element
  if ('selected' in patch && !('selection' in patch)) patch = { ...patch, selection: patch.selected ? [patch.selected] : [] };
  state = { ...state, ...patch };
  emit();
}
export function useStore<T>(sel: (s: AppState) => T): T {
  return useSyncExternalStore((cb) => { listeners.add(cb); return () => listeners.delete(cb); }, () => sel(state));
}

export const lookups = (): Lookups => ({ sprites: state.sprites, sheets: state.sheets, packs: new Map(state.packs.map((p) => [p.id, p])), sheetVersion: state.sheetVersion });

// ---- history -------------------------------------------------------------------
let lastCoalesce: { key: string; t: number } | null = null;
export function commit(fn: (s: Screen) => Screen, coalesceKey?: string): void {
  const next = fn(state.screen);
  if (next === state.screen) return;
  const now = Date.now();
  const merge = coalesceKey && lastCoalesce && lastCoalesce.key === coalesceKey && now - lastCoalesce.t < 1000;
  lastCoalesce = coalesceKey ? { key: coalesceKey, t: now } : null;
  const past = merge ? state.past : [...state.past.slice(-99), state.screen];
  setState({ screen: next, past, future: [], dirty: true });
}
export function undo(): void {
  if (!state.past.length) return;
  const prev = state.past[state.past.length - 1];
  lastCoalesce = null;
  setState({ screen: prev, past: state.past.slice(0, -1), future: [state.screen, ...state.future], dirty: true, ...fixSelection(prev) });
}
export function redo(): void {
  if (!state.future.length) return;
  const nxt = state.future[0];
  lastCoalesce = null;
  setState({ screen: nxt, past: [...state.past, state.screen], future: state.future.slice(1), dirty: true, ...fixSelection(nxt) });
}
function fixSelection(s: Screen): Partial<AppState> {
  const root = state.activeRoot && findNode(s.roots, state.activeRoot) ? state.activeRoot : s.roots[0]?.id ?? null;
  const locked = lockedIds(s);
  const selection = state.selection.filter((id) => findNode(s.roots, id) && !locked.has(id));
  const primary = state.selected && selection.includes(state.selected) ? state.selected : selection[selection.length - 1] ?? null;
  return { activeRoot: root, selected: primary, selection };
}

// ---- locking ---------------------------------------------------------------------
// A locked element cannot be selected, moved or deleted until unlocked. Only that element: its children stay free.
const lockCache = new WeakMap<GuiNode[], Set<string>>();
export function lockedIds(s: Screen = state.screen): Set<string> {
  let set = lockCache.get(s.roots);
  if (!set) {
    set = new Set<string>();
    walk(s.roots, (n) => { if (n.locked) set!.add(n.id); });
    lockCache.set(s.roots, set);
  }
  return set;
}
export const isLocked = (id: string): boolean => lockedIds().has(id);

export function setLocked(id: string, locked: boolean): void {
  patchNode(id, { locked: locked || undefined });
  if (locked) setState(fixSelection(state.screen));
}
export function lockSelected(locked: boolean): void {
  const ids = new Set(state.selection);
  if (!ids.size) return;
  commit((s) => ({ ...s, roots: [...ids].reduce((roots, id) => updateNode(roots, id, (n) => ({ ...n, locked: locked || undefined })), s.roots) }));
  setState({ ...fixSelection(state.screen), status: locked ? `locked ${ids.size} element(s): unlock them in the layers panel` : `unlocked ${ids.size} element(s)` });
}
export function unlockAll(): number {
  let n = 0;
  walk(state.screen.roots, (x) => { if (x.locked) n++; });
  if (!n) return 0;
  const clear = (x: GuiNode): GuiNode => ({ ...x, locked: undefined, children: x.children.map(clear) });
  commit((s) => ({ ...s, roots: s.roots.map(clear) }));
  return n;
}

// ---- selection --------------------------------------------------------------------
export function setSelection(ids: string[], primary?: string | null): void {
  const locked = lockedIds();
  const valid = [...new Set(ids)].filter((id) => !locked.has(id) && !!findNode(state.screen.roots, id));
  const p = primary && valid.includes(primary) ? primary : valid[valid.length - 1] ?? null;
  setState({ selection: valid, selected: p });
}
export function toggleSelection(id: string): void {
  if (isLocked(id)) return;
  const has = state.selection.includes(id);
  setSelection(has ? state.selection.filter((x) => x !== id) : [...state.selection, id], has ? undefined : id);
}
export function selectedNodes(): GuiNode[] {
  return state.selection.map((id) => findNode(state.screen.roots, id)).filter((n): n is GuiNode => !!n);
}
/** Drop elements whose ancestor is also in the list (moving a container already moves its children). */
export function topMost(ids: string[]): string[] {
  const set = new Set(ids);
  const out: string[] = [];
  walk(state.screen.roots, (n, parent) => {
    if (!set.has(n.id)) return;
    let p = parent, covered = false;
    while (p) { if (set.has(p.id)) { covered = true; break; } p = parentIn(state.screen.roots, p.id); }
    if (!covered) out.push(n.id);
  });
  return out;
}
export function selectAllInActive(): void {
  const root = state.activeRoot ? findNode(state.screen.roots, state.activeRoot) : undefined;
  if (!root) return;
  const ids: string[] = [];
  walk(root.children, (n) => { if (!n.hidden) ids.push(n.id); });
  setSelection(ids);
}

// ---- project -------------------------------------------------------------------
export function openScreen(s: Screen, name: string | null): void {
  lastCoalesce = null;
  const wanted = s.view?.activeRoot;
  const active = (wanted && s.roots.some((r) => r.id === wanted) ? wanted : s.roots[0]?.id) ?? null;
  const rf = s.view?.ref;
  setState({ screen: s, projectName: name, dirty: false, past: [], future: [], activeRoot: active, selected: null, issues: [], refX: rf?.x ?? 0, refY: rf?.y ?? 0, refScale: rf?.scale ?? 1, refOpacity: rf?.opacity ?? 0.5, refMove: false, refRev: Date.now() });
}
export function newProject(name: string, cell = 8): void {
  const s = emptyScreen(name, cell);
  const root = createNode(s, packById('container')!, { col: 0, row: 0 });
  root.name = name;
  root.cols = 60; root.rows = 40;
  s.roots.push(root);
  openScreen(s, null);
  setState({ dirty: true, selected: root.id });
}
const packById = (id: string) => state.packs.find((p) => p.id === id);

export function uniqueName(s: Screen, base: string): string {
  const used = new Set<string>();
  walk(s.roots, (n) => used.add(n.name));
  if (!used.has(base)) return base;
  let i = 2;
  while (used.has(`${base}_${i}`)) i++;
  return `${base}_${i}`;
}

export function createNode(s: Screen, pack: Pack, at: { col: number; row: number }, props?: Record<string, string>, preset?: PackPreset): GuiNode {
  const d = pack.defaults ?? {};
  const sized = pack.sizeMode !== 'none';
  return {
    id: uid(), type: pack.id, name: uniqueName(s, preset?.name ?? d.name ?? pack.id),
    col: at.col, row: at.row,
    cols: sized ? (preset?.cols ?? d.cols) : undefined, rows: sized ? (preset?.rows ?? d.rows) : undefined,
    // a preset replaces the component's default props: it states everything it needs
    props: { ...(preset ? preset.props : d.props ?? {}), ...(props ?? {}) },
    extra: preset?.extra ? parse(preset.extra, `preset:${preset.label}`).e : [],
    children: [],
  };
}

// ---- placement -----------------------------------------------------------------
function boxesOfActive(): Map<string, Box> {
  const root = state.activeRoot ? findNode(state.screen.roots, state.activeRoot) : undefined;
  return root ? computeBoxes(root, state.screen, lookups()) : new Map();
}

export function findParent(id: string): GuiNode | null {
  let found: GuiNode | null = null;
  walk(state.screen.roots, (n, p) => { if (n.id === id) found = p; });
  return found;
}

export function isContainer(n: GuiNode): boolean {
  const p = state.packs.find((x) => x.id === n.type);
  return !!p?.container;
}

/** Where new content goes. By default next to the selected element (same parent); only with `nestNew` (or an explicit parent) inside a selected container. */
export function defaultParent(): GuiNode | null {
  const sel = state.selected ? findNode(state.screen.roots, state.selected) : undefined;
  if (sel) {
    if (state.nestNew && isContainer(sel)) return sel;
    const p = findParent(sel.id);
    if (p) return p;
    if (isContainer(sel)) return sel;                       // a window: content goes into it
  }
  return state.activeRoot ? findNode(state.screen.roots, state.activeRoot) ?? null : state.screen.roots[0] ?? null;
}

export function findFreeSlot(parent: GuiNode, w: number, h: number, from?: { col: number; row: number }, ignoreId?: string): { col: number; row: number } {
  const cell = state.screen.grid.cell;
  const boxes = boxesOfActive();
  const pb = boxes.get(parent.id);
  const maxCols = Math.max(4, Math.floor((pb?.w ?? 480) / cell));
  const cw = Math.max(1, Math.ceil(w / cell)), ch = Math.max(1, Math.ceil(h / cell));
  const probeFor = (col: number, row: number): [GuiNode, Box] => [{ id: '__probe', type: 'x', name: '', props: {}, extra: [], children: [] }, { x: col * cell, y: row * cell, w: cw * cell, h: ch * cell }];
  const startRow = from?.row ?? 0;
  for (let row = startRow; row < startRow + 200; row++) {
    for (let col = from && row === startRow ? from.col : 0; col + cw <= Math.max(maxCols, cw); col++) {
      const [probe, box] = probeFor(col, row);
      if (!collides(ignoreId ? parent.children.filter((c) => c.id !== ignoreId) : parent.children, boxes, probe, box, cell)) return { col, row };
    }
  }
  return { col: 0, row: 0 };
}

export function addNode(node: GuiNode, parentId?: string, select = true): void {
  const parent = parentId ? findNode(state.screen.roots, parentId) : defaultParent();
  if (!parent) {
    commit((s) => ({ ...s, roots: [...s.roots, node] }));
  } else {
    commit((s) => ({ ...s, roots: updateNode(s.roots, parent.id, (p) => ({ ...p, children: [...p.children, node] })) }));
  }
  if (select) setState({ selected: node.id, activeRoot: parent ? state.activeRoot : node.id });
}

export function addFromPack(packId: string, at?: { col: number; row: number }, parentId?: string, props?: Record<string, string>, preset?: PackPreset): void {
  const pack = packById(packId);
  if (!pack) return;
  const parent = parentId ? findNode(state.screen.roots, parentId) ?? null : defaultParent();
  if (!parent) { newProject(state.screen.name || 'untitled'); }
  const par = parent ?? defaultParent();
  const node = createNode(state.screen, pack, { col: 0, row: 0 }, props, preset);
  const L = lookups();
  const [w, h] = nodeSize(node, state.screen, L, [0, 0], () => [0, 0]);
  const slot = at ?? (par ? findFreeSlot(par, w, h) : { col: 0, row: 0 });
  node.col = slot.col; node.row = slot.row;
  addNode(node, par?.id);
}

// Adds the node a sprite becomes (a button for a framed sprite, an icon otherwise) at a free slot of the parent.
export function addSpriteNode(ref: string, at?: { col: number; row: number }, parentId?: string): void {
  const parent = parentId ? findNode(state.screen.roots, parentId) ?? null : defaultParent();
  if (!parent) { newProject(state.screen.name || 'untitled'); }
  const par = parent ?? defaultParent();
  const node = nodeForSprite(state.screen, { col: 0, row: 0 }, ref);
  const [w, h] = nodeSize(node, state.screen, lookups(), [0, 0], () => [0, 0]);
  const slot = at ?? (par ? findFreeSlot(par, w, h) : { col: 0, row: 0 });
  node.col = slot.col; node.row = slot.row;
  addNode(node, par?.id);
}

// When a change (new sprite, new size) makes an element overlap a sibling, move it to the nearest free cells.
export function resolveCollision(id: string): void {
  const n = findNode(state.screen.roots, id);
  const parent = findParent(id);
  if (!state.blockOverlap || !n || !parent || n.offGrid || n.overlay || n.col === undefined || n.row === undefined) return;
  const boxes = boxesOfActive();
  const b = boxes.get(id);
  if (!b) return;
  const cell = state.screen.grid.cell;
  if (!collides(parent.children, boxes, n, b, cell)) return;
  const slot = findFreeSlot(parent, b.w, b.h, { col: n.col, row: n.row }, id);
  if (slot.col === n.col && slot.row === n.row) return;
  patchNode(id, { col: slot.col, row: slot.row });
  flash(id, 'moved to the nearest free cells');
}

// A sprite whose frame has fixed corners (corneredTileSpriteType) is stretched by the size of the widget: it belongs in `quadTextureSprite` of a button (free size), not in an icon (which only scales, proportionally).
export const isFramedSprite = (ref: string): boolean => state.sprites.get(ref)?.kind === 'corneredTileSpriteType';
// The node a dropped or clicked sprite becomes: a button with the sprite as quad sprite (the size starts at the sprite's own size) for a framed sprite, an icon for anything else.
export function nodeForSprite(s: Screen, at: { col: number; row: number }, ref: string): GuiNode {
  const row = state.sprites.get(ref); const button = packById('button');
  if (isFramedSprite(ref) && button) {
    const n = createNode(s, button, at, { quadTextureSprite: ref }); delete n.props.spriteType;
    const cell = s.grid.cell || 8; if (row?.size) { n.cols = Math.max(1, Math.round(row.size.w / cell)); n.rows = Math.max(1, Math.round(row.size.h / cell)); }
    return n;
  }
  return createNode(s, packById('icon')!, at, { spriteType: ref });
}
// Puts a sprite on an existing node: a framed sprite goes to `quadTextureSprite` when the component has it (and leaves `spriteType`), any other sprite to the key already in use.
export function setSpriteOnNode(id: string, ref: string, fallbackKey: string): void {
  const n = findNode(state.screen.roots, id); const pack = n ? packById(n.type) : undefined; const keys = (pack?.props ?? []).filter((p) => p.kind === 'sprite').map((p) => p.key);
  if (n && isFramedSprite(ref) && keys.includes('quadTextureSprite')) { if (n.props.spriteType) setProp(id, 'spriteType', undefined, false); setProp(id, 'quadTextureSprite', ref, false); return; }
  setProp(id, fallbackKey, ref, false);
}
export function setProp(id: string, key: string, value: string | undefined, coalesce = true): void {
  commit((s) => ({
    ...s,
    roots: updateNode(s.roots, id, (n) => {
      const props = { ...n.props };
      if (value === undefined) delete props[key]; else props[key] = value;
      return { ...n, props };
    }),
  }), coalesce ? `prop:${id}:${key}` : undefined);
  const n = findNode(state.screen.roots, id);
  const kind = state.packs.find((p) => p.id === n?.type)?.props.find((p) => p.key === key)?.kind;
  if (kind === 'sprite' || key === 'scale') resolveCollision(id);
}

export function patchNode(id: string, patch: Partial<GuiNode>, coalesceKey?: string): void {
  commit((s) => ({ ...s, roots: updateNode(s.roots, id, (n) => ({ ...n, ...patch })) }), coalesceKey);
}

export function deleteNode(id: string): void {
  if (isLocked(id)) return;
  const parent = findParent(id);
  commit((s) => ({ ...s, roots: updateNode(s.roots, id, () => null) }));
  const remainingRoot = state.screen.roots.find((r) => r.id === state.activeRoot)?.id ?? state.screen.roots[0]?.id ?? null;
  setState({ selected: parent?.id ?? null, activeRoot: remainingRoot });
}

export function duplicateNode(id: string): void {
  setSelection([id]);
  duplicateSelected();
}

export function moveInTree(id: string, targetId: string, where: 'before' | 'after' | 'inside'): void {
  if (id === targetId || isLocked(id) || (where === 'inside' && isLocked(targetId))) return;
  const node = findNode(state.screen.roots, id);
  const target = findNode(state.screen.roots, targetId);
  if (!node || !target) return;
  if (findNode(node.children, targetId)) return;            // cannot drop into own subtree
  if (where === 'inside' && !isContainer(target)) return;
  commit((s) => {
    let roots = updateNode(s.roots, id, () => null);
    if (where === 'inside') {
      roots = updateNode(roots, targetId, (t) => ({ ...t, children: [...t.children, node] }));
    } else {
      const insertInto = (list: GuiNode[]): GuiNode[] => {
        const i = list.findIndex((x) => x.id === targetId);
        if (i >= 0) { const c = [...list]; c.splice(where === 'before' ? i : i + 1, 0, node); return c; }
        let changed = false;
        const out = list.map((x) => { const k = insertInto(x.children); if (k !== x.children) { changed = true; return { ...x, children: k }; } return x; });
        return changed ? out : list;
      };
      roots = insertInto(roots);
    }
    return { ...s, roots };
  });
}

export function reorder(id: string, dir: -1 | 1): void {
  const parent = findParent(id);
  const list = parent ? parent.children : state.screen.roots;
  const i = list.findIndex((x) => x.id === id);
  const j = i + dir;
  if (i < 0 || j < 0 || j >= list.length) return;
  moveInTree(id, list[j].id, dir < 0 ? 'before' : 'after');
}

// An off-grid node joins the grid at the nearest cells (its original pixels are dropped).
function snapPatch(n: GuiNode, boxes: Map<string, Box>, cell: number): Partial<GuiNode> | null {
  const box = boxes.get(n.id);
  if (!n.offGrid || !box) return null;
  const pack = state.packs.find((p) => p.id === n.type);
  const [ox, oy] = nodeOffset(n, cell, [0, 0]);          // offsets, so Orientation keeps working
  void pack; void box;
  return gridPatch(n, Math.round(ox / cell), Math.round(oy / cell));     // position only: the exact size stays
}

export function snapToGrid(id: string): void {
  const n = findNode(state.screen.roots, id);
  if (!n) return;
  const patch = snapPatch(n, boxesOfActive(), state.screen.grid.cell);
  if (patch) patchNode(id, patch);
}

/** Snap an element and everything inside it. Returns how many elements moved onto the grid. */
export function snapSubtree(id: string): number {
  const start = findNode(state.screen.roots, id);
  if (!start) return 0;
  const boxes = boxesOfActive();
  const cell = state.screen.grid.cell;
  const patches = new Map<string, Partial<GuiNode>>();
  walk([start], (n) => { const p = snapPatch(n, boxes, cell); if (p) patches.set(n.id, p); });
  if (!patches.size) return 0;
  const apply = (n: GuiNode): GuiNode => ({ ...n, ...(patches.get(n.id) ?? {}), children: n.children.map(apply) });
  commit((s) => ({ ...s, roots: updateNode(s.roots, id, apply) }));
  return patches.size;
}

/** Sibling overlaps among on-grid elements of the window on the stage (client-side check, needs sprite sizes). */
export function overlapIssues(): Issue[] {
  if (!state.blockOverlap) return [];                    // overlaps are allowed unless the toolbar option is on
  const root = state.activeRoot ? findNode(state.screen.roots, state.activeRoot) : undefined;
  if (!root) return [];
  const boxes = boxesOfActive();
  const cell = state.screen.grid.cell;
  const out: Issue[] = [];
  walk([root], (n) => {
    const kids = n.children.filter((c) => !c.offGrid && !c.overlay);
    for (let i = 0; i < kids.length; i++) {
      const a = boxes.get(kids[i].id); if (!a) continue;
      for (let j = i + 1; j < kids.length; j++) {
        const b = boxes.get(kids[j].id);
        if (b && overlaps(a, b, cell)) out.push({ level: 'warning', nodeId: kids[j].id, message: `'${kids[j].name}' overlaps '${kids[i].name}' (use "overlay" if intended)` });
      }
    }
  });
  return out;
}

// Change the cell size, keeping pixel positions as close as possible.
export function rescaleGrid(newCell: number): { moved: number } {
  const old = state.screen.grid.cell;
  let moved = 0;
  const fix = (n: GuiNode): GuiNode => {
    const r = (v: number | undefined, up = false) => (v === undefined ? undefined : up ? Math.max(1, Math.ceil((v * old) / newCell)) : Math.round((v * old) / newCell));
    const col = r(n.col), row = r(n.row), cols = r(n.cols, true), rows = r(n.rows, true);
    if (!n.offGrid && ((col !== undefined && col * newCell !== n.col! * old) || (cols !== undefined && cols * newCell !== n.cols! * old))) moved++;
    return { ...n, col, row, cols, rows, children: n.children.map(fix) };
  };
  commit((s) => ({ ...s, grid: { cell: newCell }, roots: s.roots.map(fix) }));
  return { moved };
}

export function flash(id: string, msg: string): void {
  setState({ flash: { id, msg } });
  setTimeout(() => { if (state.flash?.id === id) setState({ flash: null }); }, 1200);
}

export function selectedNode(): GuiNode | undefined {
  return state.selected ? findNode(state.screen.roots, state.selected) : undefined;
}
export { spriteRefOf };

// ---- init -----------------------------------------------------------------------
export async function init(): Promise<void> {
  try {
    const [info, comps, sprites, sheets, fa] = await Promise.all([api.info(), api.components(), api.sprites(), api.sheets(), api.faIndex()]);
    setState({
      ready: true, info, packs: comps.packs, spriteRows: sprites, sprites: new Map(sprites.map((s) => [s.name, s])),
      sheets: new Map(sheets.map((s) => [s.name, s])), faIcons: fa.icons,
      status: comps.errors.length ? `component pack errors: ${comps.errors.length}` : '',
    });
    newProject('untitled');
    setState({ dirty: false });
    // ?project=<name> opens a saved project
    const wanted = new URLSearchParams(location.search).get('project');
    if (wanted) {
      try { openScreen(await api.loadProject(wanted), wanted); setState({ status: `opened ${wanted}` }); }
      catch (e) { setState({ status: `could not open '${wanted}': ${(e as Error).message}` }); }
    }
  } catch (e) {
    setState({ error: (e as Error).message });
  }
}

// The server rebuilds its sprite index when a .gfx file changes (a sprite pointing to a new texture); the list is fetched again when the tab gets the focus.
export async function refreshSprites(): Promise<void> {
  try {
    const info = await api.info(); const rev = (info as { spriteRev?: number }).spriteRev ?? 0; if (rev === lastSpriteRev) return; lastSpriteRev = rev;
    const sprites = await api.sprites(); setState({ info, spriteRows: sprites, sprites: new Map(sprites.map((s) => [s.name, s])), sheetVersion: state.sheetVersion + 1 });
  } catch { /* offline */ }
}
let lastSpriteRev = 0;
export async function refreshSheets(): Promise<void> {
  const sheets = await api.sheets();
  setState({ sheets: new Map(sheets.map((s) => [s.name, s])), sheetVersion: state.sheetVersion + 1 });
}

// ---- in-app dialogs (no window.alert/confirm: they block automation and look foreign) ----
export function askConfirm(title: string, message?: string): Promise<boolean> {
  return new Promise((resolve) => setState({ dialog: { kind: 'confirm', title, message, resolve: (v) => { setState({ dialog: null }); resolve(v === true); } } }));
}
export function askText(title: string, value = '', message?: string): Promise<string | null> {
  return new Promise((resolve) => setState({ dialog: { kind: 'prompt', title, message, value, resolve: (v) => { setState({ dialog: null }); resolve(typeof v === 'string' ? v : null); } } }));
}
export function showText(title: string, text: string): void {
  setState({ dialog: { kind: 'text', title, value: text, resolve: () => setState({ dialog: null }) } });
}

export function copySelected(): void {
  const ids = topMost(state.selection);
  const nodes = ids.map((id) => findNode(state.screen.roots, id)).filter((n): n is GuiNode => !!n);
  if (!nodes.length) return;
  setState({ clipboard: structuredClone(nodes), clipboardFrom: ids.length ? findParent(ids[0])?.id ?? null : null, status: `copied ${nodes.length} element(s)` });
}

const INT = /^-?\d+$/;

/** Shift an element by whole cells. An element at its exact game pixels is shifted in pixels, so a group keeps its exact arrangement. */
function shiftPatch(n: GuiNode, dc: number, dr: number, cell: number): Partial<GuiNode> {
  const pos = n.raw?.position;
  if (pos) {
    const gx = pos.e.find((e) => (e.k ?? '').toLowerCase() === 'x'), gy = pos.e.find((e) => (e.k ?? '').toLowerCase() === 'y');
    if (gx?.v.t === 's' && gy?.v.t === 's' && INT.test(gx.v.v) && INT.test(gy.v.v)) {
      return { raw: { ...n.raw, position: B([{ k: 'x', v: S(parseInt(gx.v.v, 10) + dc * cell) }, { k: 'y', v: S(parseInt(gy.v.v, 10) + dr * cell) }]) } };
    }
  }
  const [ox, oy] = nodeOffset(n, cell, [0, 0]);
  const base = n.offGrid ? { col: Math.round(ox / cell), row: Math.round(oy / cell) } : { col: n.col ?? 0, row: n.row ?? 0 };
  return gridPatch(n, base.col + dc, base.row + dr);
}

/**
 * Add copies of `nodes` (all meant for the same parent) as ONE block: every copy is shifted by the same amount, so the
 * arrangement of the group is kept. With "block overlaps" on, the block moves as a whole to the nearest free place.
 */
function placeCopies(nodes: GuiNode[], parent: GuiNode | null, base: { dc: number; dr: number }, taken: Set<string>): string[] {
  const cell = state.screen.grid.cell;
  const L = lookups();
  const copies = nodes.map((n) => {
    const c = cloneNode(n, uid);
    walk([c], (x) => {
      let nn = x.name, i = 2;
      while (nn && taken.has(nn)) nn = `${x.name}_${i++}`;
      x.name = nn; if (nn) taken.add(nn);
      x.required = false; x.locked = undefined;
    });
    return c;
  });
  let { dc, dr } = base;
  if (state.blockOverlap && parent) {
    const boxes = boxesOfActive();
    const rects = copies.map((c) => { const [ox, oy] = nodeOffset(c, cell, [0, 0]); const [w, h] = nodeSize(c, state.screen, L, [0, 0], () => [0, 0]); return { x: ox, y: oy, w, h }; });
    const hit = (sx: number, sy: number) => rects.some((r) => parent.children.some((sib) => { const sb = boxes.get(sib.id); return !!sb && !sib.overlay && overlaps({ ...r, x: r.x + sx * cell, y: r.y + sy * cell }, sb, cell); }));
    if (hit(dc, dr)) {
      let found = false;
      for (let d = 1; d <= 40 && !found; d++) {
        const cands: [number, number][] = [];
        for (let y = -d; y <= d; y++) for (let x = -d; x <= d; x++) if (Math.max(Math.abs(x), Math.abs(y)) === d) cands.push([dc + x, dr + y]);
        cands.sort((a, z) => Math.abs(a[0] - dc) + Math.abs(a[1] - dr) - (Math.abs(z[0] - dc) + Math.abs(z[1] - dr)));
        for (const [cx, cy] of cands) if (!hit(cx, cy)) { dc = cx; dr = cy; found = true; break; }
      }
    }
  }
  for (const c of copies) Object.assign(c, shiftPatch(c, dc, dr, cell));
  commit((s) => parent
    ? { ...s, roots: updateNode(s.roots, parent.id, (p) => ({ ...p, children: [...p.children, ...copies] })) }
    : { ...s, roots: [...s.roots, ...copies] });
  return copies.map((c) => c.id);
}

const allNames = (): Set<string> => { const t = new Set<string>(); walk(state.screen.roots, (n) => { if (n.name) t.add(n.name); }); return t; };

/** Paste next to the selected element (or where the copy came from); only into a container when "nest" is on. */
export function cloneForPaste(): void {
  if (!state.clipboard.length) return;
  const sel = state.selected ? findNode(state.screen.roots, state.selected) : undefined;
  let parent: GuiNode | null = null;
  if (sel) parent = state.nestNew && isContainer(sel) ? sel : findParent(sel.id) ?? (isContainer(sel) ? sel : null);
  if (!parent && state.clipboardFrom) parent = findNode(state.screen.roots, state.clipboardFrom) ?? null;
  if (!parent) parent = state.activeRoot ? findNode(state.screen.roots, state.activeRoot) ?? null : null;
  const sameSpot = !!parent && parent.id === state.clipboardFrom;           // a second copy in the same place would hide the first: nudge it
  setSelection(placeCopies(state.clipboard, parent, sameSpot ? { dc: 1, dr: 1 } : { dc: 0, dr: 0 }, allNames()));
}

export function duplicateSelected(): void {
  const ids = topMost(state.selection).filter((id) => !isLocked(id));
  const byParent = new Map<string | null, GuiNode[]>();
  for (const id of ids) {
    const n = findNode(state.screen.roots, id);
    if (!n) continue;
    const pid = findParent(id)?.id ?? null;
    byParent.set(pid, [...(byParent.get(pid) ?? []), n]);
  }
  const taken = allNames();
  const made: string[] = [];
  for (const [pid, nodes] of byParent) made.push(...placeCopies(nodes, pid ? findNode(state.screen.roots, pid) ?? null : null, { dc: 1, dr: 1 }, taken));
  if (made.length) setSelection(made);
}

/** Delete every selected element except locked ones, plugin-owned ones and the last window. */
export function deleteSelected(): { deleted: number; kept: number } {
  const locked = lockedIds();
  const ids = topMost(state.selection);
  let kept = 0;
  const doomed: string[] = [];
  for (const id of ids) {
    const n = findNode(state.screen.roots, id);
    const onlyWindow = state.screen.roots.some((r) => r.id === id) && state.screen.roots.length - doomed.filter((d) => state.screen.roots.some((r) => r.id === d)).length <= 1;
    // anything inside a deleted element goes too, so a plugin-owned child blocks the deletion of its parent
    let hasRequired = false, hasLocked = false;
    if (n) walk([n], (c) => { if (c.required) hasRequired = true; if (locked.has(c.id)) hasLocked = true; });
    if (!n || hasLocked || hasRequired || onlyWindow) { kept++; continue; }
    doomed.push(id);
  }
  if (doomed.length) {
    commit((s) => ({ ...s, roots: doomed.reduce((roots, id) => updateNode(roots, id, () => null), s.roots) }));
    const keepRoot = state.screen.roots.find((r) => r.id === state.activeRoot)?.id ?? state.screen.roots[0]?.id ?? null;
    setState({ ...fixSelection(state.screen), activeRoot: keepRoot });
  }
  setState({ status: `deleted ${doomed.length} element(s)${kept ? `, kept ${kept} (locked or holding locked elements, required by a plugin, or the only window)` : ''}` });
  return { deleted: doomed.length, kept };
}

/** Move elements by whole cells as one undo step. Returns false when blocked (overlap rule on, or nothing movable). */
export function moveNodes(ids: string[], dc: number, dr: number): boolean {
  if (!dc && !dr) return true;
  const locked = lockedIds();
  const cell = state.screen.grid.cell;
  const rootIds = new Set(state.screen.roots.map((r) => r.id));
  const movable = topMost(ids).filter((id) => !locked.has(id) && !rootIds.has(id));
  if (!movable.length) return false;
  const patches = new Map<string, Partial<GuiNode>>();
  for (const id of movable) {
    const n = findNode(state.screen.roots, id)!;
    if (movable.length > 1) { patches.set(id, shiftPatch(n, dc, dr, cell)); continue; }      // a group keeps its exact arrangement
    const [ox, oy] = nodeOffset(n, cell, [0, 0]);
    const base = n.offGrid ? { col: Math.round(ox / cell), row: Math.round(oy / cell) } : { col: n.col ?? 0, row: n.row ?? 0 };
    patches.set(id, gridPatch(n, base.col + dc, base.row + dr));                              // one element lands on the grid
  }
  const apply = (roots: GuiNode[]) => [...patches].reduce((r, [id, p]) => updateNode(r, id, (n) => ({ ...n, ...p })), roots);
  if (state.blockOverlap) {
    const next = { ...state.screen, roots: apply(state.screen.roots) };
    const root = state.activeRoot ? findNode(next.roots, state.activeRoot) : undefined;
    if (root) {
      const boxes = computeBoxes(root, next, lookups());
      for (const id of movable) {
        const parent = parentIn(next.roots, id);
        const n = findNode(next.roots, id);
        const b = boxes.get(id);
        if (!parent || !n || !b) continue;
        const others = parent.children.filter((c) => !patches.has(c.id));
        if (collides(others, boxes, n, b, cell)) { flash(id, 'blocked: overlaps another element'); return false; }
      }
    }
  }
  commit((s) => ({ ...s, roots: apply(s.roots) }), movable.length === 1 ? `move:${movable[0]}` : undefined);
  return true;
}

export type AlignEdge = 'left' | 'right' | 'top' | 'bottom' | 'hcenter' | 'vcenter';

/** Line selected siblings up on the grid. Off-grid ones join the grid first. */
export function alignSelected(edge: AlignEdge): void {
  const cell = state.screen.grid.cell;
  const boxes = boxesOfActive();
  const ids = topMost(state.selection).filter((id) => !isLocked(id) && !state.screen.roots.some((r) => r.id === id));
  const items = ids.map((id) => {
    const n = findNode(state.screen.roots, id)!;
    const b = boxes.get(id);
    if (!b) return null;
    const [ox, oy] = nodeOffset(n, cell, [0, 0]);
    const col = n.offGrid ? Math.round(ox / cell) : n.col ?? 0;
    const row = n.offGrid ? Math.round(oy / cell) : n.row ?? 0;
    return { id, col, row, wc: Math.max(1, Math.ceil(b.w / cell)), hc: Math.max(1, Math.ceil(b.h / cell)) };
  }).filter((x): x is NonNullable<typeof x> => !!x);
  if (items.length < 2) { setState({ status: 'select two or more elements to align' }); return; }
  const left = Math.min(...items.map((i) => i.col)), right = Math.max(...items.map((i) => i.col + i.wc));
  const top = Math.min(...items.map((i) => i.row)), bottom = Math.max(...items.map((i) => i.row + i.hc));
  const patches = new Map<string, Partial<GuiNode>>();
  for (const i of items) {
    let col = i.col, row = i.row;
    if (edge === 'left') col = left;
    if (edge === 'right') col = right - i.wc;
    if (edge === 'hcenter') col = Math.round((left + right - i.wc) / 2);
    if (edge === 'top') row = top;
    if (edge === 'bottom') row = bottom - i.hc;
    if (edge === 'vcenter') row = Math.round((top + bottom - i.hc) / 2);
    patches.set(i.id, gridPatch(findNode(state.screen.roots, i.id)!, col, row));
  }
  commit((s) => ({ ...s, roots: [...patches].reduce((r, [id, p]) => updateNode(r, id, (n) => ({ ...n, ...p })), s.roots) }));
  setState({ status: `aligned ${items.length} elements (${edge})` });
}

function parentIn(roots: GuiNode[], id: string): GuiNode | null {
  let found: GuiNode | null = null;
  walk(roots, (n, p) => { if (n.id === id) found = p; });
  return found;
}

/** Apply a placement change unless it would overlap a sibling (the grid rule). Returns false when blocked. */
export function tryPatch(id: string, patch: Partial<GuiNode>, coalesceKey?: string): boolean {
  const next = { ...state.screen, roots: updateNode(state.screen.roots, id, (n) => ({ ...n, ...patch })) };
  const n = findNode(next.roots, id);
  const parent = parentIn(next.roots, id);
  const root = state.activeRoot ? findNode(next.roots, state.activeRoot) : undefined;
  if (state.blockOverlap && n && parent && root && !n.offGrid) {
    const boxes = computeBoxes(root, next, lookups());
    const b = boxes.get(id);
    if (b && b.w >= next.grid.cell / 2 && collides(parent.children, boxes, n, b, next.grid.cell)) {
      flash(id, 'blocked: overlaps another element');
      return false;
    }
  }
  patchNode(id, patch, coalesceKey);
  return true;
}

/** Apply the same change to every selected element as one undo step. */
export function patchSelected(patch: Partial<GuiNode>, coalesceKey?: string): void {
  const ids = state.selection.filter((id) => !isLocked(id));
  if (!ids.length) return;
  commit((s) => ({ ...s, roots: ids.reduce((roots, id) => updateNode(roots, id, (n) => ({ ...n, ...patch })), s.roots) }), coalesceKey);
}

/** Replace an exact pixel size kept from a game file by the nearest whole cells. */
export function roundSizeToCells(id: string): void {
  const n = findNode(state.screen.roots, id);
  const box = boxesOfActive().get(id);
  if (!n || !box || !n.raw?.size) return;
  const cell = state.screen.grid.cell;
  patchNode(id, { cols: Math.max(1, Math.round(box.w / cell)), rows: Math.max(1, Math.round(box.h / cell)), raw: n.raw.position ? { position: n.raw.position } : undefined });
}

/** Set (or clear) one property on every selected element that has it, as one undo step. */
export function setPropSelected(key: string, value: string | undefined): void {
  const ids = state.selection.filter((id) => !isLocked(id));
  if (!ids.length) return;
  commit((s) => ({
    ...s,
    roots: ids.reduce((roots, id) => updateNode(roots, id, (n) => {
      const pack = state.packs.find((p) => p.id === n.type);
      if (!pack?.props.some((p) => p.key === key)) return n;
      const props = { ...n.props };
      if (value === undefined) delete props[key]; else props[key] = value;
      return { ...n, props };
    }), s.roots),
  }), `multi:${key}`);
}

/** The sprite of a container's `background = { ... }` block (it lives in the kept-verbatim entries). */
export function setBackground(id: string, ref: string | undefined): void {
  commit((s) => ({
    ...s,
    roots: updateNode(s.roots, id, (n) => {
      const idx = n.extra.findIndex((e) => (e.k ?? '').toLowerCase() === 'background' && e.v.t === 'b');
      const extra = [...n.extra];
      if (!ref) { if (idx >= 0) extra.splice(idx, 1); return { ...n, extra }; }
      const old = idx >= 0 && n.extra[idx].v.t === 'b' ? (n.extra[idx].v as Block) : B([{ k: 'name', v: S('Background', true) }]);
      const entries = old.e.filter((x) => !['spritetype', 'quadtexturesprite'].includes((x.k ?? '').toLowerCase()));
      entries.push({ k: 'spriteType', v: S(ref, true) });
      const entry = { k: 'background', v: B(entries) };
      if (idx >= 0) extra[idx] = entry; else extra.push(entry);
      return { ...n, extra };
    }),
  }), `bg:${id}`);
}

// ---- layer order (draw order: later = on top) -------------------------------------------------------
export type OrderMode = 'forward' | 'backward' | 'front' | 'back';

/** Move every selected element in the draw order of its parent; the relative order of the selected ones is kept. */
export function reorderSelected(mode: OrderMode): void {
  const ids = new Set(state.selection.filter((id) => !isLocked(id)));
  if (!ids.size) return;
  const order = (list: GuiNode[]): GuiNode[] => {
    if (!list.some((n) => ids.has(n.id))) return list;
    let a = list.map((n) => ({ n, sel: ids.has(n.id) }));
    if (mode === 'front') a = [...a.filter((x) => !x.sel), ...a.filter((x) => x.sel)];
    else if (mode === 'back') a = [...a.filter((x) => x.sel), ...a.filter((x) => !x.sel)];
    else if (mode === 'forward') { for (let i = a.length - 2; i >= 0; i--) if (a[i].sel && !a[i + 1].sel) [a[i], a[i + 1]] = [a[i + 1], a[i]]; }
    else { for (let i = 1; i < a.length; i++) if (a[i].sel && !a[i - 1].sel) [a[i], a[i - 1]] = [a[i - 1], a[i]]; }
    return a.every((x, i) => x.n === list[i]) ? list : a.map((x) => x.n);
  };
  const go = (list: GuiNode[]): GuiNode[] => {
    const ordered = order(list);
    let changed = ordered !== list;
    const out = ordered.map((n) => { const kids = go(n.children); if (kids !== n.children) { changed = true; return { ...n, children: kids }; } return n; });
    return changed ? out : list;
  };
  commit((s) => { const roots = go(s.roots); return roots === s.roots ? s : { ...s, roots }; });
}

// ---- grouping: take elements out of a container / put them into one, keeping where they are ---------
const POSITION_PROPS = ['Orientation', 'orientation', 'origo', 'centerPosition'];

/** Place `n` so its top-left corner is at (x, y) pixels inside its new parent. */
function placeAtPx(n: GuiNode, x: number, y: number, cell: number): GuiNode {
  const props = { ...n.props };
  for (const k of POSITION_PROPS) delete props[k];                          // the new position is absolute, anchors would move it
  const base = { ...n, props };
  if (x % cell === 0 && y % cell === 0) return { ...base, ...gridPatch(base, x / cell, y / cell) };
  return { ...base, offGrid: true, col: undefined, row: undefined, raw: { ...n.raw, position: B([{ k: 'x', v: S(Math.round(x)) }, { k: 'y', v: S(Math.round(y)) }]) } };
}

/** Move elements into another parent (inserted after `after`, or last), without moving them on screen. */
function reparent(ids: string[], targetId: string, after?: string, removeAfter?: string): number {
  const root = state.activeRoot ? findNode(state.screen.roots, state.activeRoot) : undefined;
  if (!root) return 0;
  const abs = absoluteBoxes(root, computeBoxes(root, state.screen, lookups()));
  const target = abs.get(targetId);
  const cell = state.screen.grid.cell;
  if (!target) return 0;
  const moving = ids.filter((id) => {
    const n = findNode(state.screen.roots, id);
    return !!n && !isLocked(id) && id !== targetId && !findNode(n.children, targetId) && abs.has(id);
  });
  if (!moving.length) return 0;
  commit((s) => {
    let roots = s.roots;
    const placed: GuiNode[] = [];
    for (const id of moving) {
      const n = findNode(roots, id)!;
      const a = abs.get(id)!;
      placed.push(placeAtPx(n, a.x - target.x, a.y - target.y, cell));
      roots = updateNode(roots, id, () => null);
    }
    roots = updateNode(roots, targetId, (t) => {
      const kids = [...t.children];
      const at = after ? kids.findIndex((k) => k.id === after) : -1;
      kids.splice(at >= 0 ? at + 1 : kids.length, 0, ...placed);
      return { ...t, children: kids };
    });
    if (removeAfter) roots = updateNode(roots, removeAfter, () => null);
    return { ...s, roots };
  });
  return moving.length;
}

/** Take the selected elements out of their container, into the container's parent, right where they are. */
export function moveOutOfParent(): number {
  const groups = new Map<string, string[]>();
  for (const id of topMost(state.selection)) {
    const parent = findParent(id);
    const grand = parent ? findParent(parent.id) : null;
    if (parent && grand) groups.set(parent.id, [...(groups.get(parent.id) ?? []), id]);
  }
  let moved = 0;
  for (const [pid, ids] of groups) { const grand = findParent(pid)!; moved += reparent(ids, grand.id, pid); }
  setState({ status: moved ? `moved ${moved} element(s) out of their container` : 'nothing to move out: the selection is not inside a container that is itself inside another' });
  return moved;
}

/** Put the selected elements into the container drawn just before them (their previous sibling), where they are. */
export function moveIntoPreviousContainer(): number {
  let moved = 0;
  const bySibling = new Map<string, string[]>();
  for (const id of topMost(state.selection)) {
    const parent = findParent(id);
    const list = parent ? parent.children : state.screen.roots;
    const i = list.findIndex((x) => x.id === id);
    const prev = [...list.slice(0, Math.max(i, 0))].reverse().find((x) => isContainer(x) && !state.selection.includes(x.id) && !x.locked);
    if (prev) bySibling.set(prev.id, [...(bySibling.get(prev.id) ?? []), id]);
  }
  for (const [target, ids] of bySibling) moved += reparent(ids, target);
  setState({ status: moved ? `moved ${moved} element(s) into the container before them` : 'no container before the selection to move into' });
  return moved;
}

/** Remove a container but keep what is inside it, in the same places. */
export function ungroup(id: string): number {
  const n = findNode(state.screen.roots, id);
  const parent = findParent(id);
  if (!n || !parent || n.required || isLocked(id) || !n.children.length) return 0;
  const moved = reparent(n.children.map((c) => c.id), parent.id, id, id);
  setSelection(n.children.map((c) => c.id));
  setState({ status: `ungrouped '${n.name}': ${moved} element(s) kept` });
  return moved;
}
