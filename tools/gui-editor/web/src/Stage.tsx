import { useMemo, useRef, useState, type CSSProperties, type DragEvent, type PointerEvent as RPE, type ReactElement } from 'react';
import type { GuiNode, PackPreset } from '../../core/model.ts';
import { findNode } from '../../core/tree.ts';
import { absoluteBoxes, collides, computeBoxes, nodeOffset, spriteRefOf, spriteView, type Box, type Lookups } from './layout.ts';
import { formatScale, scaleForCells } from '../../core/scale.ts';
import { NodeBody } from './render.tsx';
import { api } from './api.ts';
import {
  addNode, createNode, findFreeSlot, flash, isContainer, lockedIds, moveNodes, patchNode, setProp, setSelection, setState, toggleSelection, topMost, useStore,
} from './store.ts';

export const DND = 'application/x-hoi4nf';
export type DropPayload =
  | { kind: 'pack'; id: string; props?: Record<string, string>; preset?: PackPreset }
  | { kind: 'sprite'; ref: string };

interface Drag {
  id: string;                     // the element under the pointer
  ids: string[];                  // everything that moves with it (move mode)
  mode: 'move' | 'e' | 's' | 'se';
  sx: number; sy: number; dc: number; dr: number; bad: boolean; scale?: number;
}
interface Marquee { x0: number; y0: number; x1: number; y1: number; add: boolean; base: string[] }

export function Stage() {
  const screen = useStore((s) => s.screen);
  const showRef = useStore((s) => s.showRef);
  const refOpacity = useStore((s) => s.refOpacity);
  const refRev = useStore((s) => s.refRev);
  const refX = useStore((s) => s.refX);
  const refY = useStore((s) => s.refY);
  const refScale = useStore((s) => s.refScale);
  const refMove = useStore((s) => s.refMove);
  const projectName = useStore((s) => s.projectName);
  const refDrag = useRef<{ px: number; py: number; x: number; y: number } | null>(null);
  const activeRoot = useStore((s) => s.activeRoot);
  const selected = useStore((s) => s.selected);
  const selection = useStore((s) => s.selection);
  const zoom = useStore((s) => s.zoom);
  const showGrid = useStore((s) => s.showGrid);
  const outlines = useStore((s) => s.showOutlines);
  const blockOverlap = useStore((s) => s.blockOverlap);
  const nestNew = useStore((s) => s.nestNew);
  const packs = useStore((s) => s.packs);
  const sprites = useStore((s) => s.sprites);
  const sheets = useStore((s) => s.sheets);
  const sheetVersion = useStore((s) => s.sheetVersion);
  const flashState = useStore((s) => s.flash);
  const [drag, setDrag] = useState<Drag | null>(null);
  // Pointer events bubble from an element up through its containers, and every .node has these handlers.
  // The drag lives in a ref too, so the release is processed exactly once, whatever the bubbling does.
  const dragRef = useRef<Drag | null>(null);
  const putDrag = (d: Drag | null) => { dragRef.current = d; setDrag(d); };
  const [marq, setMarq] = useState<Marquee | null>(null);
  const [hover, setHover] = useState<string | null>(null);
  const [dropOk, setDropOk] = useState(false);
  const stageRef = useRef<HTMLDivElement>(null);

  const L: Lookups = useMemo(() => ({ sprites, sheets, packs: new Map(packs.map((p) => [p.id, p])), sheetVersion }), [sprites, sheets, packs, sheetVersion]);
  const root = activeRoot ? findNode(screen.roots, activeRoot) : undefined;
  const cell = screen.grid.cell;
  const boxes = useMemo(() => (root ? computeBoxes(root, screen, L) : new Map<string, Box>()), [root, screen, L]);
  const abs = useMemo(() => (root ? absoluteBoxes(root, boxes) : new Map<string, Box>()), [root, boxes]);
  const locked = useMemo(() => lockedIds(screen), [screen]);
  const selSet = useMemo(() => new Set(selection), [selection]);

  const rootBox = root ? boxes.get(root.id) : undefined;
  const PAD = 48;

  // pointer position in window-frame pixels
  const point = (e: { clientX: number; clientY: number }) => {
    const r = stageRef.current!.getBoundingClientRect();
    return { x: (e.clientX - r.left) / zoom - PAD, y: (e.clientY - r.top) / zoom - PAD };
  };

  // deepest unlocked, visible node at a point; `containersOnly` limits to containers
  const nodeAt = (px: number, py: number, containersOnly: boolean): GuiNode | null => {
    if (!root) return null;
    let best: GuiNode | null = null;
    const visit = (n: GuiNode) => {
      if (n.hidden && n.id !== root.id) return;
      const a = abs.get(n.id);
      if (!a) return;
      if (!locked.has(n.id) && px >= a.x && px < a.x + a.w && py >= a.y && py < a.y + a.h && (!containersOnly || isContainer(n))) best = n;
      n.children.forEach(visit);
    };
    visit(root);
    return best;
  };

  // ---- element drag / resize ----
  const startDrag = (e: RPE, n: GuiNode, mode: Drag['mode']) => {
    e.stopPropagation();
    if (mode === 'move') {
      if (e.shiftKey || e.metaKey || e.ctrlKey) { toggleSelection(n.id); return; }       // modifier click only edits the selection
      const inSel = selSet.has(n.id);
      if (!inSel) setSelection([n.id]);
      (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId);
      if (n.id === root?.id) return;                                                    // the window itself is moved via properties
      putDrag({ id: n.id, ids: topMost(inSel ? selection : [n.id]), mode, sx: e.clientX, sy: e.clientY, dc: 0, dr: 0, bad: false });
    } else {
      (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId);
      putDrag({ id: n.id, ids: [n.id], mode, sx: e.clientX, sy: e.clientY, dc: 0, dr: 0, bad: false });
    }
  };

  // Icons resize through `scale`: returns the new scale and the resulting box for a handle drag.
  const scaleResize = (d: Drag, n: GuiNode, b: Box, dc: number, dr: number): { scale: number; box: Box } | null => {
    const pack = L.packs.get(n.type);
    const sv = pack?.resizeBy === 'scale' ? spriteView(spriteRefOf(n, pack), L) : null;
    if (!sv) return null;
    const cells = {
      w: d.mode !== 's' ? Math.max(1, Math.round(b.w / cell) + dc) : undefined,
      h: d.mode !== 'e' ? Math.max(1, Math.round(b.h / cell) + dr) : undefined,
    };
    const scale = scaleForCells({ w: sv.w, h: sv.h }, cell, cells);
    return { scale, box: { ...b, w: sv.w * scale, h: sv.h * scale } };
  };

  const evalDrag = (d: Drag, e: { clientX: number; clientY: number }): Drag => {
    const dc = Math.round((e.clientX - d.sx) / zoom / cell);
    const dr = Math.round((e.clientY - d.sy) / zoom / cell);
    const n = findNode(screen.roots, d.id);
    if (!n || !root) return d;
    if (d.mode === 'move') {
      let hit = false;
      if (blockOverlap) {
        const moved = new Set(d.ids);
        hit = d.ids.some((id) => {
          const nn = findNode(screen.roots, id), par = findParentIn(root, id), bb = boxes.get(id);
          if (!nn || !par || !bb) return false;
          return !!collides(par.children.filter((c) => !moved.has(c.id)), boxes, nn, { ...bb, x: bb.x + dc * cell, y: bb.y + dr * cell }, cell);
        });
      }
      return { ...d, dc, dr, bad: hit };
    }
    const b = boxes.get(n.id)!;
    const sr = scaleResize(d, n, b, dc, dr);
    const probe: Box = sr ? sr.box : { ...b, w: b.w + (d.mode !== 's' ? dc * cell : 0), h: b.h + (d.mode !== 'e' ? dr * cell : 0) };
    const small = probe.w < Math.min(cell, 2) || probe.h < Math.min(cell, 2) || (!sr && (probe.w < cell || probe.h < cell));
    const parent = findParentIn(root, n.id);
    const hit = blockOverlap && parent ? collides(parent.children, boxes, n, probe, cell) : null;
    return { ...d, dc, dr, bad: !!hit || small, scale: sr?.scale };
  };

  const onMove = (e: RPE) => {
    const d = dragRef.current;
    if (!d || !root) return;
    e.stopPropagation();
    putDrag(evalDrag(d, e));
  };

  const onUp = (e: RPE) => {
    const start = dragRef.current;
    if (!start || !root) return;
    e.stopPropagation();
    const d = evalDrag(start, e);
    putDrag(null);                                              // from here on any repeated release is ignored
    if (d.dc === 0 && d.dr === 0) {
      // a plain click on one element of a multiple selection selects just that element
      if (d.mode === 'move' && selection.length > 1) setSelection([d.id]);
      return;
    }
    if (d.bad) { flash(d.id, 'blocked: overlaps another element'); return; }
    const n = findNode(screen.roots, d.id);
    if (!n) return;
    if (d.mode === 'move') moveNodes(d.ids, d.dc, d.dr);
    else if (d.scale !== undefined) setProp(n.id, 'scale', formatScale(d.scale), false);
    else {
      const b = boxes.get(n.id)!;
      patchNode(n.id, {
        cols: Math.max(1, Math.round(b.w / cell) + (d.mode !== 's' ? d.dc : 0)),
        rows: Math.max(1, Math.round(b.h / cell) + (d.mode !== 'e' ? d.dr : 0)),
        raw: n.raw?.position ? { position: n.raw.position } : undefined,
      });
    }
  };

  // ---- rubber band selection on empty space ----
  const bgDown = (e: RPE) => {
    if (e.button !== 0 || !root) return;
    const add = e.shiftKey || e.metaKey || e.ctrlKey;
    (e.currentTarget as HTMLElement).setPointerCapture(e.pointerId);
    const p = point(e);
    setMarq({ x0: p.x, y0: p.y, x1: p.x, y1: p.y, add, base: add ? selection : [] });
    if (!add) setSelection([]);
  };
  const bgMove = (e: RPE) => { if (marq) { const p = point(e); setMarq({ ...marq, x1: p.x, y1: p.y }); } };
  const bgUp = (e: RPE) => {
    if (!marq || !root) return;
    const end = point(e);                       // the release point counts even if no move event arrived
    const m = { ...marq, x1: end.x, y1: end.y };
    setMarq(null);
    const x0 = Math.min(m.x0, m.x1), x1 = Math.max(m.x0, m.x1), y0 = Math.min(m.y0, m.y1), y1 = Math.max(m.y0, m.y1);
    if (x1 - x0 < 3 && y1 - y0 < 3) return;
    const hit: string[] = [];
    const visit = (n: GuiNode) => {
      if (n.hidden) return;
      const a = abs.get(n.id);
      if (a && n.id !== root.id && !locked.has(n.id)) {
        const inter = a.x < x1 && a.x + a.w > x0 && a.y < y1 && a.y + a.h > y0;
        const inside = a.x >= x0 && a.y >= y0 && a.x + a.w <= x1 && a.y + a.h <= y1;
        // an element that fully contains the area (a panel background) is what the user is selecting *in*, not selecting
        const surrounds = a.x <= x0 && a.y <= y0 && a.x + a.w >= x1 && a.y + a.h >= y1;
        if (!surrounds && (isContainer(n) ? inside : inter)) hit.push(n.id);
      }
      n.children.forEach(visit);
    };
    visit(root);
    setSelection(m.add ? [...m.base, ...hit] : hit);
  };

  // ---- palette drops ----
  const onDragOver = (e: DragEvent) => { if (e.dataTransfer.types.includes(DND)) { e.preventDefault(); setDropOk(true); } };
  const onDrop = (e: DragEvent) => {
    setDropOk(false);
    const raw = e.dataTransfer.getData(DND);
    if (!raw || !root) return;
    e.preventDefault();
    const payload = JSON.parse(raw) as DropPayload;
    const p = point(e);
    if (payload.kind === 'sprite') {
      const target = nodeAt(p.x, p.y, false);
      const pack = target ? L.packs.get(target.type) : undefined;
      const key = pack?.props.find((x) => x.kind === 'sprite');
      if (target && key && target.id !== root.id) { setProp(target.id, spriteKeyOf(target, L), payload.ref, false); setSelection([target.id]); return; }
    }
    // dropped inside the container under the pointer only when nesting is on (or Alt is held); otherwise into the window
    const parent = (nestNew || e.altKey ? nodeAt(p.x, p.y, true) : null) ?? root;
    const pa = abs.get(parent.id)!;
    const col = Math.floor((p.x - pa.x) / cell), row = Math.floor((p.y - pa.y) / cell);
    if (payload.kind === 'pack') {
      const pack = L.packs.get(payload.id);
      if (!pack) return;
      placeAndAdd(createNode(screen, pack, { col, row }, payload.props, payload.preset), parent, { col, row });
    } else {
      placeAndAdd(createNode(screen, L.packs.get('icon')!, { col, row }, { spriteType: payload.ref }), parent, { col, row });
    }
  };
  const placeAndAdd = (node: GuiNode, parent: GuiNode, want: { col: number; row: number }) => {
    const sv = spriteView(spriteRefOf(node, L.packs.get(node.type)), L);
    const w = node.cols !== undefined ? node.cols * cell : (sv ? sv.w : cell * 4);
    const h = node.rows !== undefined ? node.rows * cell : (sv ? sv.h : cell * 2);
    // dropped exactly where the pointer is; only the "block overlaps" option moves it to a free spot
    const hit = blockOverlap && collides(parent.children, boxes, node, { x: want.col * cell, y: want.row * cell, w, h }, cell);
    const slot = hit ? findFreeSlot(parent, w, h, want) : want;
    node.col = slot.col; node.row = slot.row;
    addNode(node, parent.id);
    if (hit) flash(node.id, 'moved to the nearest free cells');
  };

  if (!root || !rootBox) {
    return <div className="stage-empty">No screen yet. Create one with <b>New</b> or import a game <code>.gui</code> from the <b>Blocks</b> tab.</div>;
  }

  const gridStyle: CSSProperties = showGrid ? {
    backgroundImage: `linear-gradient(to right, rgba(120,170,255,.18) 1px, transparent 1px), linear-gradient(to bottom, rgba(120,170,255,.18) 1px, transparent 1px)`,
    backgroundSize: `${cell}px ${cell}px`,
  } : {};

  const renderNode = (n: GuiNode, depth: number): ReactElement | null => {
    const b = boxes.get(n.id); if (!b) return null;
    if (n.hidden && n.id !== root.id) return null;           // hidden in the preview (layers panel: eye)
    const pack = L.packs.get(n.type);
    const isSel = selSet.has(n.id);
    const isLocked = locked.has(n.id);
    const isDrag = drag?.id === n.id;
    const isMoved = drag?.mode === 'move' && drag.ids.includes(n.id);
    let { x, y, w, h } = b;
    if (isMoved) {
      // an element still at its exact game pixels lands on the nearest cell when dropped; show that, so it does not jump on release
      let ex = 0, ey = 0;
      if (n.raw?.position && drag!.ids.length === 1) { const [ox, oy] = nodeOffset(n, cell, [0, 0]); ex = Math.round(ox / cell) * cell - ox; ey = Math.round(oy / cell) * cell - oy; }   // a group is shifted rigidly: no snapping
      x += drag!.dc * cell + ex; y += drag!.dr * cell + ey;
    }
    let shown = n;
    if (isDrag && drag!.mode !== 'move') {
      if (drag!.scale !== undefined) {
        const sv = spriteView(spriteRefOf(n, pack), L);
        if (sv) { w = sv.w * drag!.scale; h = sv.h * drag!.scale; }
        shown = { ...n, props: { ...n.props, scale: String(drag!.scale) } };
      } else {
        if (drag!.mode !== 's') w += drag!.dc * cell;
        if (drag!.mode !== 'e') h += drag!.dr * cell;
      }
    }
    const style: CSSProperties = { left: x, top: y, width: Math.max(w, 1), height: Math.max(h, 1), zIndex: isSel ? 5 : undefined };
    const cls = ['node', `t-${n.type}`, isSel && 'sel', isLocked && 'locked', hover === n.id && !isSel && 'hov', n.offGrid && 'off', (isDrag || isMoved) && drag!.bad && 'bad', n.overlay && 'overlay'].filter(Boolean).join(' ');
    const scalable = pack?.resizeBy === 'scale' && !!spriteView(spriteRefOf(n, pack), L);
    const resizable = isSel && selection.length === 1 && !isLocked && (scalable || (pack && pack.sizeMode !== 'none' && !n.offGrid && n.id !== root.id) || (n.id === root.id && !n.offGrid));
    return (
      <div key={n.id} className={cls} style={style} data-id={n.id}
        onPointerDown={(e) => startDrag(e, n, 'move')} onPointerMove={onMove} onPointerUp={onUp}
        onPointerOver={(e) => { e.stopPropagation(); setHover(n.id); }} onPointerOut={() => setHover((h0) => (h0 === n.id ? null : h0))}>
        <NodeBody n={shown} w={w} h={h} L={L} />
        {n.children.map((c) => renderNode(c, depth + 1))}
        {((selected === n.id && selection.length === 1) || hover === n.id) && !isLocked && <span className="tag">{n.name || n.type}{n.required ? ' ⚙' : ''}{n.offGrid ? ' ⌗off' : ''}</span>}
        {flashState?.id === n.id && <span className="flash">{flashState.msg}</span>}
        {resizable && (<>
          <i className="h h-e" onPointerDown={(e) => startDrag(e, n, 'e')} onPointerMove={onMove} onPointerUp={onUp} />
          <i className="h h-s" onPointerDown={(e) => startDrag(e, n, 's')} onPointerMove={onMove} onPointerUp={onUp} />
          <i className="h h-se" onPointerDown={(e) => startDrag(e, n, 'se')} onPointerMove={onMove} onPointerUp={onUp} />
        </>)}
      </div>
    );
  };

  const mr = marq && { left: Math.min(marq.x0, marq.x1), top: Math.min(marq.y0, marq.y1), width: Math.abs(marq.x1 - marq.x0), height: Math.abs(marq.y1 - marq.y0) };

  return (
    <div className={`stage-scroll ${outlines ? 'outlines' : ''}`} onPointerDown={bgDown} onPointerMove={bgMove} onPointerUp={bgUp}>
      {showRef && <RefControls />}
      <div ref={stageRef} className={`stage ${dropOk ? 'drop' : ''}`} onDragOver={onDragOver} onDragLeave={() => setDropOk(false)} onDrop={onDrop}
        style={{ width: (rootBox.w + PAD * 2) * zoom, height: (rootBox.h + PAD * 2) * zoom }}>
        <div className="stage-inner" style={{ transform: `scale(${zoom})`, left: 0, top: 0, width: rootBox.w + PAD * 2, height: rootBox.h + PAD * 2 }}>
          <div className="window-frame" style={{ left: PAD, top: PAD, width: rootBox.w, height: rootBox.h, ...gridStyle }}>
            {renderNode(root, 0)}
            {showRef && <img key={`${projectName ?? screen.name}-${refRev}`} className={`ref-img ${refMove ? 'moving' : ''}`} src={api.refUrl(projectName ?? screen.name, refRev)}
              style={{ opacity: refOpacity, left: refX, top: refY, transform: `scale(${refScale})`, transformOrigin: '0 0' }} draggable={false} alt=""
              onError={(e) => { (e.target as HTMLImageElement).style.display = 'none'; }}
              onPointerDown={(e) => { if (!refMove) return; e.stopPropagation(); (e.target as HTMLElement).setPointerCapture(e.pointerId); refDrag.current = { px: e.clientX, py: e.clientY, x: refX, y: refY }; }}
              onPointerMove={(e) => { const d = refDrag.current; if (!d) return; e.stopPropagation(); setState({ refX: Math.round(d.x + (e.clientX - d.px) / zoom), refY: Math.round(d.y + (e.clientY - d.py) / zoom), dirty: true }); }}
              onPointerUp={(e) => { if (refDrag.current) { e.stopPropagation(); refDrag.current = null; } }} />}
            {mr && <div className="marquee" style={mr} />}
          </div>
        </div>
      </div>
    </div>
  );
}

function findParentIn(root: GuiNode, id: string): GuiNode | null {
  for (const c of root.children) { if (c.id === id) return root; const r = findParentIn(c, id); if (r) return r; }
  return null;
}

function spriteKeyOf(n: GuiNode, L: Lookups): string {
  const pack = L.packs.get(n.type);
  const keys = (pack?.props ?? []).filter((p) => p.kind === 'sprite').map((p) => p.key);
  return keys.find((k) => n.props[k]) ?? keys[0] ?? 'spriteType';
}

void setState;

// Placement of the reference image: numeric fields, a drag mode and a reset. Saved with the project (view.ref).
function RefControls(): ReactElement {
  const x = useStore((s) => s.refX); const y = useStore((s) => s.refY); const sc = useStore((s) => s.refScale);
  const op = useStore((s) => s.refOpacity); const mv = useStore((s) => s.refMove);
  const num = (v: number, set: (n: number) => void, step = 1, w = 56) => (
    <input type="number" value={v} step={step} style={{ width: w }} onChange={(e) => { const n = Number(e.target.value); if (Number.isFinite(n)) { set(n); setState({ dirty: true }); } }} />
  );
  return (
    <div style={{ position: 'sticky', top: 0, height: 0, zIndex: 10000 }} onPointerDown={(e) => e.stopPropagation()}>
      <div className="ref-panel">
        <b>Reference</b>
        <label>x {num(x, (n) => setState({ refX: n }))}</label>
        <label>y {num(y, (n) => setState({ refY: n }))}</label>
        <label>scale % {num(Math.round(sc * 1000) / 10, (n) => setState({ refScale: Math.max(0.1, n / 100) }), 0.5, 60)}</label>
        <label>opacity {num(Math.round(op * 100), (n) => setState({ refOpacity: Math.min(1, Math.max(0, n / 100)) }), 5, 50)}</label>
        <button className={mv ? 'primary' : ''} title="Drag the reference image with the mouse (the screen elements ignore the pointer while this is on)" onClick={() => setState({ refMove: !mv })}>{mv ? 'Moving' : 'Move'}</button>
        <button title="x 0, y 0, scale 100%" onClick={() => setState({ refX: 0, refY: 0, refScale: 1, dirty: true })}>Reset</button>
      </div>
    </div>
  );
}
