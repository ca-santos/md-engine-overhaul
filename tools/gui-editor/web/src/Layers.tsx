import { useMemo, useRef, useState, type ReactElement } from 'react';
import type { GuiNode } from '../../core/model.ts';
import { findNode } from '../../core/tree.ts';
import { OrderButtons, NestButtons } from './Arrange.tsx';
import { isContainer, lockedIds, moveInTree, patchNode, setLocked, setSelection, setState, toggleSelection, unlockAll, useStore } from './store.ts';

const LAYER_DND = 'application/x-hoi4nf-layer';

export function Layers() {
  const screen = useStore((s) => s.screen);
  const activeRoot = useStore((s) => s.activeRoot);
  const selection = useStore((s) => s.selection);
  const packs = useStore((s) => s.packs);
  const [open, setOpen] = useState<Set<string>>(new Set());
  const [over, setOver] = useState<{ id: string; where: 'before' | 'after' | 'inside' } | null>(null);
  const anchor = useRef<string | null>(null);
  const root = activeRoot ? findNode(screen.roots, activeRoot) : undefined;
  const locked = useMemo(() => lockedIds(screen), [screen]);
  const selSet = new Set(selection);

  const label = (n: GuiNode) => packs.find((p) => p.id === n.type)?.label ?? n.guiKey ?? n.type;
  const toggle = (id: string) => setOpen((o) => { const s = new Set(o); if (s.has(id)) s.delete(id); else s.add(id); return s; });

  // rows in display order, for Shift-click ranges
  const visible: string[] = [];
  const collect = (n: GuiNode, depth: number) => {
    visible.push(n.id);
    if (n.children.length && (open.has(n.id) || depth === 0)) n.children.forEach((c) => collect(c, depth + 1));
  };
  if (root) collect(root, 0);

  const pick = (e: React.MouseEvent, n: GuiNode) => {
    if (locked.has(n.id)) return;                                   // a locked element cannot be selected (its children can)
    if (e.shiftKey && anchor.current && visible.includes(anchor.current)) {
      const a = visible.indexOf(anchor.current), b = visible.indexOf(n.id);
      setSelection(visible.slice(Math.min(a, b), Math.max(a, b) + 1), n.id);
    } else if (e.metaKey || e.ctrlKey) {
      toggleSelection(n.id);
      anchor.current = n.id;
    } else {
      setSelection([n.id]);
      anchor.current = n.id;
    }
  };

  const row = (n: GuiNode, depth: number): ReactElement => {
    const kids = n.children.length > 0;
    const expanded = open.has(n.id) || depth === 0;
    const isLocked = !!n.locked;
    const cls = ['lrow', selSet.has(n.id) && 'sel', n.hidden && 'dim', isLocked && 'lockedrow', over?.id === n.id && `over-${over.where}`].filter(Boolean).join(' ');
    return (
      <div key={n.id}>
        <div className={cls} style={{ paddingLeft: 6 + depth * 14 }} draggable={depth > 0 && !isLocked}
          onClick={(e) => pick(e, n)}
          onDragStart={(e) => { e.dataTransfer.setData(LAYER_DND, n.id); e.dataTransfer.effectAllowed = 'move'; }}
          onDragOver={(e) => {
            if (!e.dataTransfer.types.includes(LAYER_DND)) return;
            e.preventDefault();
            const r = e.currentTarget.getBoundingClientRect();
            const y = (e.clientY - r.top) / r.height;
            const where = y < 0.28 ? 'before' : y > 0.72 ? 'after' : isContainer(n) ? 'inside' : y < 0.5 ? 'before' : 'after';
            setOver({ id: n.id, where: depth === 0 && where !== 'inside' ? 'inside' : where });
          }}
          onDragLeave={() => setOver(null)}
          onDrop={(e) => { const id = e.dataTransfer.getData(LAYER_DND); if (id && over) moveInTree(id, n.id, over.where); setOver(null); }}>
          <span className="caret" onClick={(e) => { e.stopPropagation(); if (kids) toggle(n.id); }}>{kids ? (expanded ? '▾' : '▸') : ''}</span>
          <span className="ltype">{label(n)}</span>
          <span className="lname">{n.name || '(no name)'}</span>
          {n.required && <span title="required by a plugin: cannot be renamed or deleted">⚙</span>}
          <span className="grow" />
          {n.comment && <span className="cmt" title={n.comment}>💬</span>}
          <span className={`lock ${n.locked ? 'on' : ''}`}
            title={n.locked ? 'Locked: this element cannot be selected or moved (click to unlock). Its children are free.' : 'Lock this element: it cannot be selected or moved until unlocked'}
            onClick={(e) => { e.stopPropagation(); setLocked(n.id, !n.locked); }}>{n.locked ? '🔒' : '🔓'}</span>
          <span className={`eye ${n.hidden ? 'off' : ''}`} title={n.hidden ? 'Hidden in the preview (click to show)' : 'Hide in the preview'}
            onClick={(e) => { e.stopPropagation(); patchNode(n.id, { hidden: n.hidden ? undefined : true }); }}>{n.hidden ? '◌' : '◉'}</span>
        </div>
        {kids && expanded && n.children.map((c) => row(c, depth + 1))}
      </div>
    );
  };

  const lockedCount = (() => { let k = 0; const v = (n: GuiNode) => { if (n.locked) k++; n.children.forEach(v); }; screen.roots.forEach(v); return k; })();

  return (
    <div className="layers">
      <div className="row">
        <select value={activeRoot ?? ''} onChange={(e) => setState({ activeRoot: e.target.value, selected: null })} title="Window shown on the stage">
          {screen.roots.map((r) => <option key={r.id} value={r.id}>{r.name || r.type}</option>)}
        </select>
        <span className="count">{screen.roots.length} window(s)</span>
      </div>
      <div className="row arrange"><OrderButtons /><NestButtons /></div>
      {lockedCount > 0 && (
        <div className="row"><span className="count">🔒 {lockedCount} locked</span><button onClick={() => { const k = unlockAll(); setState({ status: `unlocked ${k} element(s)` }); }}>Unlock all</button></div>
      )}
      <div className="tree">{root ? row(root, 0) : <p className="hint">empty</p>}</div>
    </div>
  );
}
