import { useEffect, useMemo, useRef, useState } from 'react';
import { api } from './api.ts';
import { Stage } from './Stage.tsx';
import { Palette } from './Palette.tsx';
import { Props } from './Props.tsx';
import { Layers } from './Layers.tsx';
import {
  askConfirm, askText, cloneForPaste, commit, copySelected, deleteSelected, duplicateSelected, getState, init, lockedIds, lockSelected, lookups, moveNodes, newProject,
  openScreen, overlapIssues, redo, refreshSprites, reorderSelected, selectAllInActive, setSelection, setState, showText, undo, useStore,
} from './store.ts';
import { autoFix, DEFAULT_FIX, type FixOptions } from './fix.ts';
import type { Issue } from '../../core/validate.ts';
import { findNode } from '../../core/tree.ts';

const NAME_RE = /^[A-Za-z0-9_-]{1,60}$/;

export function App() {
  const ready = useStore((s) => s.ready);
  const error = useStore((s) => s.error);
  useEffect(() => { init(); }, []);
  if (error) return <div className="boot err">Cannot reach the editor server: {error}<br />Start it with <code>npm run serve</code>.</div>;
  if (!ready) return <div className="boot">Loading game data (sprites, components)…</div>;
  return <Shell />;
}

function Shell() {
  useHotkeys();
  useAutoValidate();
  const dirty = useStore((s) => s.dirty);
  useEffect(() => {
    // ?noguard=1 disables the unsaved-changes prompt (automated tests)
    if (new URLSearchParams(location.search).has('noguard')) return;
    const h = (e: BeforeUnloadEvent) => { if (getState().dirty) { e.preventDefault(); } };
    window.addEventListener('beforeunload', h);
    return () => window.removeEventListener('beforeunload', h);
  }, []);
  useEffect(() => {   // the server rebuilds its sprite index when a .gfx file changes: fetch the list again when this tab gets the focus
    const f = () => { void refreshSprites(); };
    window.addEventListener('focus', f); document.addEventListener('visibilitychange', f);
    return () => { window.removeEventListener('focus', f); document.removeEventListener('visibilitychange', f); };
  }, []);
  void dirty;
  return (
    <div className="app">
      <Toolbar />
      <div className="main">
        <Palette />
        <div className="center"><Stage /><IssuesBar /></div>
        <div className="right"><Layers /><Props /></div>
      </div>
      <StatusBar />
      <DialogHost />
      <FixDialog />
    </div>
  );
}

function useAutoValidate() {
  const screen = useStore((s) => s.screen);
  useEffect(() => {
    const t = setTimeout(() => { api.validate(screen).then((issues) => setState({ issues })).catch(() => {}); }, 500);
    return () => clearTimeout(t);
  }, [screen]);
}

function inField(e: KeyboardEvent): boolean {
  const t = e.target as HTMLElement | null;
  return !!t && (t.tagName === 'INPUT' || t.tagName === 'TEXTAREA' || t.tagName === 'SELECT' || t.isContentEditable);
}

function useHotkeys() {
  useEffect(() => {
    const h = (e: KeyboardEvent) => {
      const mod = e.metaKey || e.ctrlKey;
      const k = e.key.toLowerCase();
      const st = getState();
      if (mod && k === 's') { e.preventDefault(); saveProject(); return; }
      if (inField(e) || st.dialog || st.fixOpen) return;
      if (mod && k === 'z') { e.preventDefault(); if (e.shiftKey) redo(); else undo(); return; }
      if (mod && k === 'y') { e.preventDefault(); redo(); return; }
      if (mod && k === 'a') { e.preventDefault(); selectAllInActive(); return; }
      if (e.key === 'Escape') { setSelection([]); return; }
      if (mod && k === 'v' && st.clipboard.length) { e.preventDefault(); cloneForPaste(); return; }
      if (!st.selection.length) return;
      if (mod && k === 'd') { e.preventDefault(); duplicateSelected(); return; }
      if (mod && k === 'c') { e.preventDefault(); copySelected(); return; }
      if (mod && k === 'l') { e.preventDefault(); lockSelected(true); return; }
      if (mod && e.code === 'BracketRight') { e.preventDefault(); reorderSelected(e.shiftKey ? 'front' : 'forward'); return; }
      if (mod && e.code === 'BracketLeft') { e.preventDefault(); reorderSelected(e.shiftKey ? 'back' : 'backward'); return; }
      if (e.key === 'Delete' || e.key === 'Backspace') { e.preventDefault(); deleteSelected(); return; }
      const step = e.shiftKey ? 5 : 1;
      const mv: Record<string, [number, number]> = { ArrowLeft: [-step, 0], ArrowRight: [step, 0], ArrowUp: [0, -step], ArrowDown: [0, step] };
      if (mv[e.key]) { e.preventDefault(); moveNodes(st.selection, mv[e.key][0], mv[e.key][1]); }
    };
    window.addEventListener('keydown', h);
    return () => window.removeEventListener('keydown', h);
  }, []);
}

async function saveProject(): Promise<void> {
  const st = getState();
  let name = st.projectName;
  if (!name) {
    const n = await askText('Save project', st.screen.name, 'Project name (letters, digits, _ and -)');
    if (!n) return;
    if (!NAME_RE.test(n)) { setState({ status: 'invalid project name' }); return; }
    name = n;
  }
  try {
    const cur = getState();
    await api.saveProject(name, { ...cur.screen, view: { activeRoot: cur.activeRoot ?? undefined, ref: { x: cur.refX, y: cur.refY, scale: cur.refScale, opacity: cur.refOpacity } } });
    setState({ projectName: name, dirty: false, status: `saved ${name}` });
  } catch (e) { setState({ status: `save failed: ${(e as Error).message}` }); }
}

async function openProject(): Promise<void> {
  const list = await api.projects();
  if (!list.length) { setState({ status: 'no saved projects yet' }); return; }
  const name = await askText('Open project', list[0].name, `Saved: ${list.map((p) => p.name).join(', ')}`);
  if (!name) return;
  if (getState().dirty && !(await askConfirm('Discard unsaved changes?'))) return;
  try { openScreen(await api.loadProject(name), name); setState({ status: `opened ${name}` }); }
  catch (e) { setState({ status: `open failed: ${(e as Error).message}` }); }
}

async function newScreen(): Promise<void> {
  const n = await askText('New screen', 'my_screen', 'Name (letters, digits, _ and -)');
  if (!n) return;
  if (!NAME_RE.test(n)) { setState({ status: 'invalid name' }); return; }
  if (getState().dirty && !(await askConfirm('Discard unsaved changes?'))) return;
  newProject(n);
}

async function preview(): Promise<void> {
  try {
    const r = await api.generate(getState().screen);
    const head = `# → ${r.guiPath}   (${r.assets.length} generated sprite(s))${r.errors.length ? `\n# ERRORS: ${r.errors.join('; ')}` : ''}\n\n`;
    showText('Generated .gui', head + r.gui);
  } catch (e) { setState({ status: `generate failed: ${(e as Error).message}` }); }
}

async function doExport(target: 'out' | 'submod'): Promise<void> {
  const screen = getState().screen;
  if (target === 'submod' && !(await askConfirm('Install into the submod?', `Writes the generated files into ${getState().info?.submodRoot}. Replaced files are backed up first.`))) return;
  try {
    const r = await api.exportTo(screen, target);
    showText('Export done', `${r.written.length} file(s) written to\n${r.root}\n\n${r.written.join('\n')}\n\nbackup of replaced files: ${r.backup}${r.warnings.length ? `\n\nwarnings:\n${r.warnings.map((w) => '- ' + w.message).join('\n')}` : ''}`);
  } catch (e: any) {
    if (e.status === 409) {
      const ok = await askConfirm('Overwrite hand-written files?', `These files were not generated by the editor:\n${e.data.conflicts.join('\n')}\n\nThey are backed up before being replaced.`);
      if (ok) { try { const r = await api.exportTo(screen, target, true); showText('Export done', `${r.written.length} file(s) written to\n${r.root}\n\n${r.written.join('\n')}\n\nbackup: ${r.backup}`); } catch (e2) { setState({ status: `export failed: ${(e2 as Error).message}` }); } }
    } else if (e.status === 422) {
      const d = e.data;
      showText('Export blocked', d.reason === 'validation' ? d.issues.filter((i: Issue) => i.level === 'error').map((i: Issue) => `- ${i.message}`).join('\n') : (d.errors ?? []).join('\n'));
    } else setState({ status: `export failed: ${e.message}` });
  }
}

function Toolbar() {
  const past = useStore((s) => s.past.length);
  const future = useStore((s) => s.future.length);
  const zoom = useStore((s) => s.zoom);
  const showGrid = useStore((s) => s.showGrid);
  const outlines = useStore((s) => s.showOutlines);
  const showRef = useStore((s) => s.showRef);
  const refOpacity = useStore((s) => s.refOpacity);
  const blockOverlap = useStore((s) => s.blockOverlap);
  const serverIssues = useStore((s) => s.issues);
  const screenT = useStore((s) => s.screen);
  const rootT = useStore((s) => s.activeRoot);
  const issues = useMemo(() => [...serverIssues, ...overlapIssues()], [serverIssues, screenT, rootT]);
  const errors = issues.filter((i) => i.level === 'error').length;
  const warnings = issues.length - errors;
  const z = (f: number) => setState({ zoom: Math.min(4, Math.max(0.1, +(getState().zoom * f).toFixed(3))) });
  return (
    <header className="toolbar">
      <b className="brand">HOI4 GUI editor</b>
      <button onClick={newScreen}>New</button>
      <button onClick={openProject}>Open</button>
      <button onClick={saveProject}>Save</button>
      <span className="sep" />
      <button onClick={undo} disabled={!past} title="Undo (⌘Z)">↶</button>
      <button onClick={redo} disabled={!future} title="Redo (⇧⌘Z)">↷</button>
      <span className="sep" />
      <button onClick={() => z(1 / 1.25)}>−</button>
      <button onClick={() => setState({ zoom: 1 })} title="Reset zoom">{Math.round(zoom * 100)}%</button>
      <button onClick={() => z(1.25)}>+</button>
      <label className="inline"><input type="checkbox" checked={showGrid} onChange={(e) => setState({ showGrid: e.target.checked })} /> grid</label>
      <label className="inline" title="Off: elements may overlap freely. On: moves, drops and size changes that would overlap a sibling are refused or moved to free cells"><input type="checkbox" checked={blockOverlap} onChange={(e) => setState({ blockOverlap: e.target.checked })} /> block overlaps</label>
      <label className="inline" title="Draw the outline of every element (structure view). Off = the screen as the game shows it"><input type="checkbox" checked={outlines} onChange={(e) => setState({ showOutlines: e.target.checked })} /> outlines</label>
      <label className="inline" title="Draw the reference image of this project (a capture of the game window, 1:1) over the window"><input type="checkbox" checked={showRef} onChange={(e) => setState({ showRef: e.target.checked })} /> reference</label>
      <input type="range" min={0} max={100} value={Math.round(refOpacity * 100)} title="reference opacity" style={{ width: 70 }} onChange={(e) => setState({ refOpacity: Number(e.target.value) / 100, showRef: true })} />
      <label className="inline" title="Load a PNG/JPG capture as the reference image of this project (saved next to the project)"><button onClick={(e) => (e.currentTarget.nextElementSibling as HTMLInputElement).click()}>Load reference…</button><input type="file" accept="image/png,image/jpeg" style={{ display: 'none' }} onChange={async (e) => { const f = e.target.files?.[0]; e.target.value = ''; if (!f) return; await api.putRef(getState().projectName ?? getState().screen.name, f); setState({ refRev: Date.now(), showRef: true }); }} /></label>
      <span className="grow" />
      <span className={`badge ${errors ? 'bad' : warnings ? 'warn' : 'ok'}`} title="validation">{errors} err · {warnings} warn</span>
      <button onClick={() => setState({ fixOpen: true })} title="Tidy the layout automatically: snap to the grid, fix sizes, bring elements back inside, rename duplicates">Fix screen…</button>
      <button onClick={preview}>Preview .gui</button>
      <button onClick={() => doExport('out')}>Export</button>
      <button className="primary" onClick={() => doExport('submod')}>Install to submod</button>
    </header>
  );
}

function IssuesBar() {
  const serverIssues = useStore((s) => s.issues);
  const screen0 = useStore((s) => s.screen);
  const activeRoot = useStore((s) => s.activeRoot);
  const sprites0 = useStore((s) => s.sprites);
  const issues = useMemo(() => [...serverIssues, ...overlapIssues()], [serverIssues, screen0, activeRoot, sprites0]);
  const [open, setOpen] = useState(false);
  const screen = useStore((s) => s.screen);
  if (!issues.length) return null;
  const select = (i: Issue) => {
    if (!i.nodeId) return;
    // switch to the window that contains it
    const root = screen.roots.find((r) => !!findNode([r], i.nodeId!));
    setState({ selected: i.nodeId, ...(root ? { activeRoot: root.id } : {}) });
  };
  return (
    <div className={`issues ${open ? 'open' : ''}`}>
      <div className="ihead" onClick={() => setOpen(!open)}>{open ? '▾' : '▸'} {issues.length} issue(s)</div>
      {open && <div className="ilist">{issues.slice(0, 200).map((i, k) => <div key={k} className={`iss ${i.level}`} onClick={() => select(i)}>{i.level === 'error' ? '✖' : '⚠'} {i.message}</div>)}</div>}
    </div>
  );
}

function StatusBar() {
  const status = useStore((s) => s.status);
  const name = useStore((s) => s.projectName);
  const dirty = useStore((s) => s.dirty);
  const cell = useStore((s) => s.screen.grid.cell);
  const sel = useStore((s) => s.selected);
  return <footer className="status"><span>{status}</span><span className="grow" /><span>{name ?? '(unsaved)'}{dirty ? ' •' : ''}</span><span>cell {cell}px</span><span>{sel ? `selected ${sel}` : ''}</span></footer>;
}

function DialogHost() {
  const d = useStore((s) => s.dialog);
  const [val, setVal] = useState('');
  const ref = useRef<HTMLInputElement>(null);
  useEffect(() => { if (d) { setVal(d.value ?? ''); setTimeout(() => ref.current?.select(), 30); } }, [d]);
  if (!d) return null;
  const done = (v: string | boolean | null) => d.resolve(v);
  return (
    <div className="modal-bg" onMouseDown={(e) => { if (e.target === e.currentTarget) done(d.kind === 'confirm' ? false : null); }}>
      <div className={`modal ${d.kind === 'text' ? 'wide' : ''}`} role="dialog">
        <h3>{d.title}</h3>
        {d.message && <p style={{ whiteSpace: 'pre-wrap' }}>{d.message}</p>}
        {d.kind === 'prompt' && <input ref={ref} value={val} onChange={(e) => setVal(e.target.value)} onKeyDown={(e) => { if (e.key === 'Enter') done(val); if (e.key === 'Escape') done(null); }} />}
        {d.kind === 'text' && <textarea readOnly value={d.value} />}
        <div className="row end">
          {d.kind === 'text' ? <button className="primary" onClick={() => done(true)}>Close</button> : (<>
            <button onClick={() => done(d.kind === 'confirm' ? false : null)}>Cancel</button>
            <button className="primary" onClick={() => done(d.kind === 'confirm' ? true : val)}>OK</button>
          </>)}
        </div>
      </div>
    </div>
  );
}

void commit;

const FIX_LABELS: { key: keyof FixOptions; title: string; hint: string }[] = [
  { key: 'snap', title: 'Snap to the grid', hint: 'elements the game files left between cells join the nearest cells (this also lines up near-misaligned elements)' },
  { key: 'roundSizes', title: 'Round exact sizes to whole cells', hint: 'off by default: the game files use pixel sizes such as 26x18, and rounding makes them a little bigger or smaller' },
  { key: 'sizes', title: 'Fix sizes', hint: 'containers without a size get one from their content; sizes below one cell become one cell' },
  { key: 'inside', title: 'Bring elements back inside their window', hint: 'only elements that stick out by up to 4 cells; ones further out were placed there on purpose and are left alone' },
  { key: 'names', title: 'Rename duplicate names', hint: 'siblings with the same name get _2, _3... (plugin-owned names are kept)' },
  { key: 'overlaps', title: 'Move overlapping elements apart', hint: 'off by default: overlaps are allowed. Elements marked overlay and locked ones stay' },
];

function FixDialog() {
  const open = useStore((s) => s.fixOpen);
  const screen = useStore((s) => s.screen);
  const activeRoot = useStore((s) => s.activeRoot);
  const [opts, setOpts] = useState<FixOptions>(DEFAULT_FIX);
  const [scope, setScope] = useState<'window' | 'all'>('window');
  const result = useMemo(() => {
    if (!open) return null;
    return autoFix(screen, scope === 'window' && activeRoot ? [activeRoot] : [], opts, lookups(), lockedIds(screen));
  }, [open, screen, activeRoot, opts, scope]);
  if (!open || !result) return null;
  const r = result.report;
  const total = r.snapped + r.sized + r.inside + r.renamed + r.separated;
  const close = () => setState({ fixOpen: false });
  const apply = () => {
    commit(() => result.screen);
    setState({ fixOpen: false, status: `fixed the screen: ${r.snapped} snapped, ${r.sized} sized, ${r.inside} moved inside, ${r.renamed} renamed, ${r.separated} moved apart` });
  };
  const lines: [string, number][] = [['moved onto the grid', r.snapped], ['sizes fixed', r.sized], ['moved back inside', r.inside], ['renamed', r.renamed], ['moved apart', r.separated]];
  return (
    <div className="modal-bg" onMouseDown={(e) => { if (e.target === e.currentTarget) close(); }}>
      <div className="modal" role="dialog">
        <h3>Fix screen</h3>
        <p className="hint">One undo step. Locked elements are never touched. The numbers show what would change.</p>
        <div className="row">
          <label className="inline"><input type="radio" checked={scope === 'window'} onChange={() => setScope('window')} /> this window</label>
          <label className="inline"><input type="radio" checked={scope === 'all'} onChange={() => setScope('all')} /> all {screen.roots.length} windows</label>
        </div>
        {FIX_LABELS.map((f) => (
          <label key={f.key} className="fixopt" title={f.hint}>
            <input type="checkbox" checked={opts[f.key]} onChange={(e) => setOpts({ ...opts, [f.key]: e.target.checked })} />
            <span><b>{f.title}</b><small>{f.hint}</small></span>
          </label>
        ))}
        <p className="hint">{total ? lines.filter(([, n]) => n > 0).map(([t, n]) => n + ' ' + t).join(' · ') : 'nothing to fix with these options'}{r.farOutside ? ' · ' + r.farOutside + ' far outside (left alone)' : ''}{r.lockedSkipped ? ' · ' + r.lockedSkipped + ' locked left alone' : ''}</p>
        <div className="row end"><button onClick={close}>Cancel</button><button className="primary" disabled={!total} onClick={apply}>Fix {total || ''}</button></div>
      </div>
    </div>
  );
}
