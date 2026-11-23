// "Fix screen": tidy a layout automatically. Pure functions over a Screen so they can be previewed and tested.
import type { GuiNode, Screen } from '../../core/model.ts';
import { walk } from '../../core/tree.ts';
import { gridPatch } from '../../core/place.ts';
import { computeBoxes, nodeOffset, overlaps, type Box, type Lookups } from './layout.ts';

export interface FixOptions {
  snap: boolean;       // elements left off the grid by the game files join the grid (their exact sizes stay)
  roundSizes: boolean; // exact pixel sizes from the game files become whole cells (changes how big things are)
  sizes: boolean;      // containers without a size get one from their content; sizes below one cell become one cell
  inside: boolean;     // elements sticking out of their window move back in (when they fit)
  names: boolean;      // sibling elements with the same name get a numeric suffix
  overlaps: boolean;   // overlapping siblings are moved apart (off by default: overlaps are allowed)
}
export const DEFAULT_FIX: FixOptions = { snap: true, roundSizes: false, sizes: true, inside: true, names: true, overlaps: false };

export interface FixReport { snapped: number; sized: number; inside: number; farOutside: number; renamed: number; separated: number; lockedSkipped: number }

/** Elements sticking out by more than this many cells were put there on purpose: they are reported, not moved. */
const NEAR_CELLS = 4;

type Patch = Partial<GuiNode>;

function applyPatches(roots: GuiNode[], patches: Map<string, Patch>): GuiNode[] {
  if (!patches.size) return roots;
  const go = (n: GuiNode): GuiNode => {
    const kids = n.children.map(go);
    const p = patches.get(n.id);
    const changedKids = kids.some((k, i) => k !== n.children[i]);
    return p || changedKids ? { ...n, ...(p ?? {}), children: changedKids ? kids : n.children } : n;
  };
  return roots.map(go);
}

function rootOf(roots: GuiNode[], id: string): GuiNode | undefined { return roots.find((r) => r.id === id); }

/** Run the selected fixes on the given windows (all windows when `rootIds` is empty). */
export function autoFix(screen: Screen, rootIds: string[], opts: FixOptions, L: Lookups, locked: Set<string>): { screen: Screen; report: FixReport } {
  const report: FixReport = { snapped: 0, sized: 0, inside: 0, farOutside: 0, renamed: 0, separated: 0, lockedSkipped: 0 };
  const cell = screen.grid.cell;
  let cur: Screen = screen;
  const targets = rootIds.length ? rootIds : screen.roots.map((r) => r.id);
  walk(screen.roots.filter((r) => targets.includes(r.id)), (n) => { if (locked.has(n.id)) report.lockedSkipped++; });

  const step = (rootId: string, fn: (root: GuiNode, boxes: Map<string, Box>) => Map<string, Patch>) => {
    const root = rootOf(cur.roots, rootId);
    if (!root) return;
    const boxes = computeBoxes(root, cur, L);
    const patches = fn(root, boxes);
    if (patches.size) cur = { ...cur, roots: applyPatches(cur.roots, patches) };
  };
  const visit = (root: GuiNode, fn: (n: GuiNode, parent: GuiNode | null) => void) => {
    walk([root], (n, parent) => { if (!locked.has(n.id)) fn(n, parent); });
  };

  for (const rootId of targets) {
    if (opts.snap) step(rootId, (root, boxes) => {
      const out = new Map<string, Patch>();
      visit(root, (n) => {
        const b = boxes.get(n.id);
        if (!n.offGrid || !b) return;
        const [ox, oy] = nodeOffset(n, cell, [0, 0]);
        out.set(n.id, gridPatch(n, Math.round(ox / cell), Math.round(oy / cell)));      // position only: exact sizes stay
        report.snapped++;
      });
      return out;
    });

    if (opts.roundSizes) step(rootId, (root, boxes) => {
      const out = new Map<string, Patch>();
      visit(root, (n) => {
        const b = boxes.get(n.id);
        if (!n.raw?.size || !b) return;
        out.set(n.id, { cols: Math.max(1, Math.round(b.w / cell)), rows: Math.max(1, Math.round(b.h / cell)), raw: n.raw.position ? { position: n.raw.position } : undefined });
        report.sized++;
      });
      return out;
    });

    if (opts.sizes) step(rootId, (root, boxes) => {
      const out = new Map<string, Patch>();
      visit(root, (n) => {
        if (n.offGrid) return;
        const pack = L.packs.get(n.type);
        if (pack?.sizeMode === 'required' && n.col !== undefined && !n.raw?.size && (n.cols === undefined || n.rows === undefined)) {
          let mw = 0, mh = 0;
          for (const c of n.children) { const cb = boxes.get(c.id); if (cb) { mw = Math.max(mw, cb.x + cb.w); mh = Math.max(mh, cb.y + cb.h); } }
          out.set(n.id, { cols: Math.max(2, Math.ceil(mw / cell)), rows: Math.max(2, Math.ceil(mh / cell)) });
          report.sized++;
        } else if ((n.cols !== undefined && n.cols < 1) || (n.rows !== undefined && n.rows < 1)) {
          out.set(n.id, { cols: Math.max(1, n.cols ?? 1), rows: Math.max(1, n.rows ?? 1) });
          report.sized++;
        }
      });
      return out;
    });

    if (opts.inside) step(rootId, (root, boxes) => {
      const out = new Map<string, Patch>();
      visit(root, (n, parent) => {
        if (!parent || n.offGrid || n.overlay || n.col === undefined || n.row === undefined) return;
        const orient = (n.props.Orientation ?? n.props.orientation ?? 'UPPER_LEFT').toUpperCase();
        if (orient !== 'UPPER_LEFT') return;                          // anchored elements are placed on purpose
        const b = boxes.get(n.id), pb = boxes.get(parent.id);
        if (!b || !pb || b.w > pb.w || b.h > pb.h) return;
        const nx = Math.min(Math.max(b.x, 0), pb.w - b.w), ny = Math.min(Math.max(b.y, 0), pb.h - b.h);
        const dc = Math.round((nx - b.x) / cell), dr = Math.round((ny - b.y) / cell);
        if (!dc && !dr) return;
        if (Math.abs(dc) > NEAR_CELLS || Math.abs(dr) > NEAR_CELLS) { report.farOutside++; return; }
        out.set(n.id, { col: n.col + dc, row: n.row + dr });
        report.inside++;
      });
      return out;
    });

    if (opts.overlaps) step(rootId, (root, boxes) => {
      const out = new Map<string, Patch>();
      visit(root, (parent) => {
        const pb = boxes.get(parent.id);
        if (!pb) return;
        const rects = new Map<string, Box>();
        for (const c of parent.children) { const b = boxes.get(c.id); if (b) rects.set(c.id, b); }
        const subject = (c: GuiNode) => !locked.has(c.id) && !c.offGrid && !c.overlay && c.col !== undefined && c.row !== undefined;
        const obstacles = (self: string) => parent.children.filter((c) => c.id !== self && !c.overlay && rects.has(c.id) && (!subject(c) || placed.has(c.id)));
        const placed = new Set<string>();
        for (const c of parent.children) {
          if (!subject(c)) continue;
          const b = rects.get(c.id)!;
          const hit = (box: Box) => obstacles(c.id).some((o) => overlaps(box, rects.get(o.id)!, cell));
          if (!hit(b)) { placed.add(c.id); continue; }
          let found: Box | null = null;
          for (let d = 1; d <= 60 && !found; d++) {
            const cands: [number, number][] = [];
            for (let dy = -d; dy <= d; dy++) for (let dx = -d; dx <= d; dx++) if (Math.max(Math.abs(dx), Math.abs(dy)) === d) cands.push([dx, dy]);
            cands.sort((a, z) => Math.abs(a[0]) + Math.abs(a[1]) - (Math.abs(z[0]) + Math.abs(z[1])));
            for (const [dx, dy] of cands) {
              const t: Box = { ...b, x: b.x + dx * cell, y: b.y + dy * cell };
              if (t.x < 0 || t.y < 0 || t.x + t.w > pb.w + cell * 40 || t.y + t.h > pb.h + cell * 200) continue;
              if (!hit(t)) { found = t; out.set(c.id, { col: c.col! + dx, row: c.row! + dy }); break; }
            }
          }
          if (found) { rects.set(c.id, found); report.separated++; }
          placed.add(c.id);
        }
      });
      return out;
    });

    if (opts.names) step(rootId, (root) => {
      const out = new Map<string, Patch>();
      visit(root, (parent) => {
        const seen = new Map<string, number>();
        const taken = new Set(parent.children.map((c) => c.name));
        for (const c of parent.children) {
          if (!c.name) continue;
          const k = seen.get(c.name) ?? 0;
          seen.set(c.name, k + 1);
          if (k === 0 || c.required || locked.has(c.id)) continue;
          let i = k + 1, nn = `${c.name}_${i}`;
          while (taken.has(nn)) nn = `${c.name}_${++i}`;
          taken.add(nn);
          out.set(c.id, { name: nn });
          report.renamed++;
        }
      });
      return out;
    });
  }
  return { screen: cur, report };
}
