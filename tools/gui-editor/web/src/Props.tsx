import { useEffect, useMemo, useRef, useState } from 'react';
import type { GuiNode, PackProp } from '../../core/model.ts';
import { backgroundSprite } from './layout.ts';
import { OrderButtons, NestButtons } from './Arrange.tsx';
import { findNode } from '../../core/tree.ts';
import { serializeEntries } from '../../core/clausewitz.ts';
import { computeBoxes, spriteRefOf, spriteView } from './layout.ts';
import { formatScale, scaleForCells } from '../../core/scale.ts';
import { askConfirm, alignSelected, roundSizeToCells, copySelected, deleteSelected, duplicateSelected, lockSelected, patchSelected, selectedNodes, setBackground, setLocked, setPropSelected, snapSubtree, tryPatch, deleteNode, duplicateNode, lookups, patchNode, reorder, rescaleGrid, setProp, setState, snapToGrid, commit, uniqueName, useStore } from './store.ts';

const GROUP_ORDER = ['sprite', 'text', 'size', 'layout', 'slots', 'range', 'behavior', 'tooltip'];

export function Props() {
  const screen = useStore((s) => s.screen);
  const selected = useStore((s) => s.selected);
  const selection = useStore((s) => s.selection);
  const packs = useStore((s) => s.packs);
  if (selection.length > 1) return <MultiProps />;
  const n = selected ? findNode(screen.roots, selected) : undefined;
  if (!n) return <ScreenSettings />;
  const pack = packs.find((p) => p.id === n.type);
  const cell = screen.grid.cell;
  const isRoot = screen.roots.some((r) => r.id === n.id);
  const hasSize = pack ? pack.sizeMode !== 'none' : n.cols !== undefined;

  const ci = (k: 'col' | 'row' | 'cols' | 'rows', v: string, min?: number) => {
    const x = Math.trunc(Number(v));
    if (!Number.isFinite(x) || (v === '' )) return;
    tryPatch(n.id, { [k]: min !== undefined ? Math.max(min, x) : x } as Partial<GuiNode>, `pos:${n.id}:${k}`);
  };

  const groups = new Map<string, PackProp[]>();
  for (const p of pack?.props ?? []) groups.set(p.group ?? 'other', [...(groups.get(p.group ?? 'other') ?? []), p]);
  const ordered = [...groups].sort((a, b) => (GROUP_ORDER.indexOf(a[0]) + 100) % 100 - (GROUP_ORDER.indexOf(b[0]) + 100) % 100);

  return (
    <div className="props">
      <h3>{pack?.label ?? n.type} <small>{pack?.guiType ?? n.guiKey}</small></h3>
      <label className="f">Name<input value={n.name} onChange={(e) => patchNode(n.id, { name: e.target.value }, `name:${n.id}`)} /></label>
      <label className="f" title="A note for yourself. It is saved in the project and written as # lines above the element in the generated .gui">Comment
        <textarea rows={2} value={n.comment ?? ''} placeholder="what is this element for?" onChange={(e) => patchNode(n.id, { comment: e.target.value || undefined }, `comment:${n.id}`)} /></label>
      <div className="row">
        <label className="inline" title="A native plugin looks this name up: it cannot be renamed or deleted"><input type="checkbox" checked={!!n.required} onChange={(e) => patchNode(n.id, { required: e.target.checked || undefined })} /> required by plugin</label>
        <label className="inline" title="May overlap its siblings (backgrounds, badges)"><input type="checkbox" checked={!!n.overlay} onChange={(e) => patchNode(n.id, { overlay: e.target.checked || undefined })} /> overlay</label>
        <label className="inline" title="Locked elements cannot be selected or moved until you unlock them in the layers panel"><input type="checkbox" checked={!!n.locked} onChange={(e) => { setLocked(n.id, e.target.checked); if (e.target.checked) setState({ status: `locked '${n.name}': unlock it in the layers panel` }); }} /> locked</label>
        <label className="inline" title="Preview only: the game shows and hides elements at run time"><input type="checkbox" checked={!!n.hidden} onChange={(e) => patchNode(n.id, { hidden: e.target.checked || undefined })} /> hidden in preview</label>
      </div>
      {pack?.guiType === 'iconType' && (
        <label className="f" title="Preview only, never exported: a sprite name (GFX_...) shown instead of the icon's sprite, for icons whose sprite a plugin sets at run time">Preview sprite<input value={n.sample ?? ''} placeholder="(the sprite of the file)" onChange={(e) => patchNode(n.id, { sample: e.target.value || undefined }, `sample:${n.id}`)} /></label>
      )}
      {(pack?.props.some((p) => p.key === 'text' || p.key === 'buttonText')) && (
        <label className="f" title="Preview only, never exported: text that a plugin fills in at run time">Preview text<input value={n.sample ?? ''} placeholder="(the file's text)" onChange={(e) => patchNode(n.id, { sample: e.target.value || undefined }, `sample:${n.id}`)} /></label>
      )}

      <h4>Placement <small>cell = {cell}px</small></h4>
      {n.offGrid ? (
        <div className="offgrid">
          <b>Off-grid</b> (original game pixels kept).
          <code>{n.raw?.position ? serializeEntries([{ k: 'position', v: n.raw.position }]).trim() : 'no position'} {n.raw?.size ? serializeEntries([{ k: 'size', v: n.raw.size }]).trim() : ''}</code>
          <div className="row"><button onClick={() => snapToGrid(n.id)}>Snap to grid</button>{n.children.length > 0 && <button onClick={() => { const k = snapSubtree(n.id); setState({ status: `${k} element(s) moved onto the grid` }); }}>Snap everything inside</button>}</div>
        </div>
      ) : (
        <div className="grid2">
          <label className="f">col<input type="number" value={n.col ?? ''} onChange={(e) => ci('col', e.target.value)} /></label>
          <label className="f">row<input type="number" value={n.row ?? ''} onChange={(e) => ci('row', e.target.value)} /></label>
          {hasSize && n.raw?.size && (
            <div className="span2 offgrid"><span>Exact size kept from the game file (unchanged by moves).</span>
              <button onClick={() => roundSizeToCells(n.id)}>Round size to whole cells</button></div>
          )}
          {hasSize && !n.raw?.size && (n.cols !== undefined ? (<>
            <label className="f">cols<input type="number" min={1} value={n.cols} onChange={(e) => ci('cols', e.target.value, 1)} /></label>
            <label className="f">rows<input type="number" min={1} value={n.rows ?? 1} onChange={(e) => ci('rows', e.target.value, 1)} /></label>
          </>) : (
            <div className="span2"><SizeInit id={n.id} /></div>
          ))}
        </div>
      )}
      {pack?.resizeBy === 'scale' && <ScaleSize node={n} />}
      {n.col === undefined && !n.offGrid && <p className="hint">This element has no position in the game file.</p>}

      {pack?.container && <BackgroundField node={n} />}

      {ordered.map(([g, list]) => (
        <section key={g}>
          <h4>{g}</h4>
          {list.map((p) => <PropField key={p.key} node={n} p={p} />)}
        </section>
      ))}

      {n.extra.length > 0 && (
        <details><summary>Other game entries kept verbatim ({n.extra.length})</summary><pre>{serializeEntries(n.extra).slice(0, 4000)}</pre></details>
      )}
      <h4>Layer order and container</h4>
      <div className="row"><OrderButtons /><NestButtons /></div>
      <div className="row actions">
        <button onClick={() => duplicateNode(n.id)}>Duplicate</button>
        <button className="danger" disabled={!!n.required || isRoot && screen.roots.length === 1 && false} title={n.required ? 'Required by a plugin' : ''} onClick={() => deleteNode(n.id)}>Delete</button>
      </div>
      {n.required && <p className="hint">Required elements cannot be deleted; untick "required by plugin" first.</p>}
    </div>
  );
}

// Icons have no size in the game: their size is the sprite times `scale`. Edit it in cells (aspect ratio kept).
function ScaleSize({ node }: { node: GuiNode }) {
  const screen = useStore((s) => s.screen);
  const sprites = useStore((s) => s.sprites);
  const sheets = useStore((s) => s.sheets);
  const packs = useStore((s) => s.packs);
  const L = useMemo(() => ({ ...lookups(), sprites, sheets }), [sprites, sheets, packs]);
  const pack = packs.find((p) => p.id === node.type);
  const sv = spriteView(spriteRefOf(node, pack), L);
  if (!sv) return null;
  const cell = screen.grid.cell;
  const sc = Number(node.props.scale) || 1;
  const wc = (sv.w * sc) / cell, hc = (sv.h * sc) / cell;
  const set = (cols: number | undefined, rows: number | undefined) => {
    if (!(Number(cols ?? rows) > 0)) return;
    setProp(node.id, 'scale', formatScale(scaleForCells({ w: sv.w, h: sv.h }, cell, { w: cols, h: rows })));
  };
  const f = (v: number) => String(Math.round(v * 100) / 100);
  return (
    <>
      <h4>Size <small>sprite {sv.w}×{sv.h}px × scale {sc}</small></h4>
      <div className="grid2">
        <label className="f">width (cells)<input type="number" min={0.1} step={1} value={f(wc)} onChange={(e) => set(Number(e.target.value), undefined)} /></label>
        <label className="f">height (cells)<input type="number" min={0.1} step={1} value={f(hc)} onChange={(e) => set(undefined, Number(e.target.value))} /></label>
      </div>
      <div className="row"><button onClick={() => setProp(node.id, 'scale', undefined, false)}>Original size</button></div>
      <p className="hint">Aspect ratio is kept (the game scales icons uniformly). Drag the handles on the stage or type a size.</p>
    </>
  );
}

// Three-state checkbox for "all / none / some of the selected elements".
function Tri({ label, title, values, onChange }: { label: string; title: string; values: boolean[]; onChange: (v: boolean) => void }) {
  const ref = useRef<HTMLInputElement>(null);
  const all = values.every(Boolean), none = values.every((v) => !v);
  useEffect(() => { if (ref.current) ref.current.indeterminate = !all && !none; });
  return <label className="inline" title={title}><input ref={ref} type="checkbox" checked={all} onChange={(e) => onChange(e.target.checked)} /> {label}</label>;
}

// Several elements selected: flags, comment, shared properties and actions that apply to all of them.
function MultiProps() {
  const selection = useStore((s) => s.selection);
  const packs = useStore((s) => s.packs);
  const nodes = selectedNodes();
  const align = (e: Parameters<typeof alignSelected>[0], label: string) => <button key={e} title={`Align ${label}`} onClick={() => alignSelected(e)}>{label}</button>;
  const comments = new Set(nodes.map((n) => n.comment ?? ''));
  // properties every selected element has (same key and kind), taken from the first element's component
  const packOf = (n: GuiNode) => packs.find((p) => p.id === n.type);
  const common: PackProp[] = (packOf(nodes[0])?.props ?? []).filter((p) => nodes.every((n) => packOf(n)?.props.some((q) => q.key === p.key && q.kind === p.kind)));
  const types = [...new Set(nodes.map((n) => packOf(n)?.label ?? n.type))];
  return (
    <div className="props">
      <h3>{selection.length} elements selected</h3>
      <p className="hint">{types.join(', ')}: {nodes.slice(0, 5).map((n) => n.name || n.type).join(', ')}{nodes.length > 5 ? ` and ${nodes.length - 5} more` : ''}</p>
      <div className="row">
        <Tri label="required by plugin" title="A native plugin looks these names up: they cannot be renamed or deleted" values={nodes.map((n) => !!n.required)} onChange={(v) => patchSelected({ required: v || undefined })} />
        <Tri label="overlay" title="May overlap siblings" values={nodes.map((n) => !!n.overlay)} onChange={(v) => patchSelected({ overlay: v || undefined })} />
      </div>
      <div className="row">
        <Tri label="locked" title="Locked elements cannot be selected or moved until unlocked in the layers panel" values={nodes.map((n) => !!n.locked)} onChange={(v) => lockSelected(v)} />
        <Tri label="hidden in preview" title="Preview only" values={nodes.map((n) => !!n.hidden)} onChange={(v) => patchSelected({ hidden: v || undefined })} />
      </div>
      <label className="f">Comment (applies to all)
        <textarea rows={2} value={comments.size === 1 ? [...comments][0] : ''} placeholder={comments.size > 1 ? '(different comments: typing replaces them all)' : 'what are these elements for?'}
          onChange={(e) => patchSelected({ comment: e.target.value || undefined }, 'multi-comment')} /></label>

      <h4>Actions</h4>
      <div className="row">
        <button className="danger" onClick={() => deleteSelected()} title="Delete (locked, plugin-owned and the last window are kept)">Delete</button>
        <button onClick={() => duplicateSelected()}>Duplicate</button>
        <button onClick={() => copySelected()}>Copy</button>
      </div>
      <h4>Layer order and container</h4>
      <div className="row"><OrderButtons /><NestButtons /></div>
      <h4>Align (on the grid)</h4>
      <div className="row">{align('left', '⇤ left')}{align('hcenter', '↔ center')}{align('right', 'right ⇥')}</div>
      <div className="row">{align('top', '⤒ top')}{align('vcenter', '↕ middle')}{align('bottom', 'bottom ⤓')}</div>

      {common.length > 0 && (
        <details open><summary>Shared properties ({common.length}): changing one sets it on all</summary>
          {common.map((p) => <MultiPropField key={p.key} nodes={nodes} p={p} />)}
        </details>
      )}
      <p className="hint">Drag any selected element to move them all. Shift/⌘-click toggles, drag on empty space selects an area, ⌘A selects all.</p>
    </div>
  );
}

function MultiPropField({ nodes, p }: { nodes: GuiNode[]; p: PackProp }) {
  const vals = nodes.map((n) => n.props[p.key]);
  const same = vals.every((v) => v === vals[0]);
  const v = same ? vals[0] : undefined;
  const set = (val: string | undefined) => setPropSelected(p.key, val);
  const label = p.label ?? p.key;
  const mixedOpt = !same && <option value="__mixed" disabled>(mixed)</option>;
  if (p.kind === 'bool') return <label className="f">{label}<select value={same ? v ?? '' : '__mixed'} onChange={(e) => set(e.target.value || undefined)}>{mixedOpt}<option value="">(unset)</option><option>yes</option><option>no</option></select></label>;
  if (p.kind === 'enum') return <label className="f">{label}<select value={same ? v ?? '' : '__mixed'} onChange={(e) => set(e.target.value || undefined)}>{mixedOpt}<option value="">(unset)</option>{(p.options ?? []).map((o) => <option key={o}>{o}</option>)}</select></label>;
  if (p.kind === 'sprite') return <SpriteInput label={label} value={v ?? ''} placeholder={same ? undefined : '(mixed)'} onChange={set} />;
  return <label className="f">{label}<input type={p.kind === 'number' ? 'number' : 'text'} step="any" value={v ?? ''} placeholder={same ? p.default ?? '' : '(mixed)'} onChange={(e) => set(e.target.value === '' ? undefined : e.target.value)} /></label>;
}

function SizeInit({ id }: { id: string }) {
  return <button onClick={() => patchNode(id, { cols: 4, rows: 2 })}>Set explicit size (auto now)</button>;
}

function PropField({ node, p }: { node: GuiNode; p: PackProp }) {
  const v = node.props[p.key];
  const set = (val: string | undefined) => setProp(node.id, p.key, val);
  const label = p.label ?? p.key;
  if (p.kind === 'bool') {
    return <label className="f">{label}<select value={v ?? ''} onChange={(e) => set(e.target.value || undefined)}><option value="">(unset)</option><option>yes</option><option>no</option></select></label>;
  }
  if (p.kind === 'enum') {
    const opts = p.options ?? [];
    return <label className="f">{label}<select value={v ?? ''} onChange={(e) => set(e.target.value || undefined)}><option value="">(unset)</option>{v && !opts.includes(v) && <option>{v}</option>}{opts.map((o) => <option key={o}>{o}</option>)}</select></label>;
  }
  if (p.kind === 'sprite') return <SpriteField node={node} p={p} />;
  return <label className="f">{label}<input type={p.kind === 'number' ? 'number' : 'text'} step="any" value={v ?? ''} placeholder={p.default ?? ''} onChange={(e) => set(e.target.value === '' ? undefined : e.target.value)} /></label>;
}

function SpriteField({ node, p }: { node: GuiNode; p: PackProp }) {
  return <SpriteInput label={p.label ?? p.key} value={node.props[p.key] ?? ''} onChange={(val) => setProp(node.id, p.key, val)} onPick={(val) => setProp(node.id, p.key, val, false)} />;
}

// A sprite name box with a preview and suggestions from every sprite the game defines.
function SpriteInput({ label, value, onChange, onPick, placeholder }: { label: string; value: string; onChange: (v: string | undefined) => void; onPick?: (v: string) => void; placeholder?: string }) {
  const sprites = useStore((s) => s.sprites);
  const sheets = useStore((s) => s.sheets);
  const packs = useStore((s) => s.packs);
  const v = value;
  const [focus, setFocus] = useState(false);
  const L = useMemo(() => ({ ...lookups(), sprites, sheets }), [sprites, sheets, packs]);
  const view = spriteView(v, L);
  const sugg = useMemo(() => {
    if (!focus || !v || v.startsWith('fa:') || v.startsWith('sheet:')) return [];
    const t = v.toLowerCase();
    const out: string[] = [];
    for (const k of sprites.keys()) { if (k.toLowerCase().includes(t)) { out.push(k); if (out.length >= 8) break; } }
    return out;
  }, [focus, v, sprites]);
  return (
    <div className="f sprite-field">
      <span>{label}</span>
      <div className="row">
        <input value={v} onFocus={() => setFocus(true)} onBlur={() => setTimeout(() => setFocus(false), 150)} onChange={(e) => onChange(e.target.value === '' ? undefined : e.target.value)} placeholder={placeholder ?? 'GFX_… / fa:solid/ship / sheet:name/tile'} />
        {view && !view.mask && <span className="mini" style={{ backgroundImage: `url(${view.url})`, backgroundSize: view.frames > 1 ? `${view.frames * 100}% 100%` : 'contain' }} />}
        {view?.mask && <span className="mini" style={{ maskImage: `url(${view.url})`, WebkitMaskImage: `url(${view.url})`, backgroundColor: view.tint }} />}
      </div>
      {sugg.length > 0 && <div className="sugg">{sugg.map((s) => <div key={s} onMouseDown={() => (onPick ?? onChange)(s)}>{s}</div>)}</div>}
      {v && !view && <small className="warn">sprite not found or not loadable</small>}
    </div>
  );
}

// Containers draw a background sprite from a `background = { ... }` block.
function BackgroundField({ node }: { node: GuiNode }) {
  const current = backgroundSprite(node) ?? '';
  return (
    <section>
      <h4>background</h4>
      <SpriteInput label="Background sprite" value={current} onChange={(val) => setBackground(node.id, val)} onPick={(val) => setBackground(node.id, val)} placeholder="GFX_tiled_bg (a game sprite)" />
    </section>
  );
}

function ScreenSettings() {
  const screen = useStore((s) => s.screen);
  const [cell, setCell] = useState('');
  const [msg, setMsg] = useState('');
  const apply = async () => {
    const c = Math.trunc(Number(cell));
    if (!(c >= 1 && c <= 64)) { setMsg('cell must be between 1 and 64'); return; }
    if (c === screen.grid.cell) return;
    const probe = rescaleProbe(screen, c);
    if (probe > 0 && !(await askConfirm('Change grid size', `${probe} element(s) will change their pixel position or size when snapped to ${c}px cells. Continue?`))) return;
    rescaleGrid(c);
    setMsg(`grid is now ${c}px`);
  };
  return (
    <div className="props">
      <h3>Screen</h3>
      <label className="f">Name<input value={screen.name} onChange={(e) => commit((s) => ({ ...s, name: e.target.value }), 'screen-name')} /></label>
      <label className="f">Grid cell (px)<div className="row"><input type="number" value={cell || screen.grid.cell} onChange={(e) => setCell(e.target.value)} /><button onClick={apply}>Apply</button></div></label>
      {msg && <p className="hint">{msg}</p>}
      <label className="f">Sprite prefix<input value={screen.spritePrefix} onChange={(e) => commit((s) => ({ ...s, spritePrefix: e.target.value }), 'prefix')} /></label>
      <label className="f">Output .gui path<input value={screen.export?.guiPath ?? ''} placeholder={screen.source ?? `interface/gui_editor/${screen.name}.gui`} onChange={(e) => commit((s) => ({ ...s, export: { ...s.export, guiPath: e.target.value || undefined } }), 'guipath')} /></label>
      <label className="f">Names a plugin looks up (one per line)<textarea rows={4} value={screen.requiredNames.join('\n')} onChange={(e) => commit((s) => ({ ...s, requiredNames: e.target.value.split('\n').map((x) => x.trim()).filter(Boolean) }), 'reqnames')} /></label>
      {screen.source && <p className="hint">Imported from <code>{screen.source}</code>. Off-grid elements keep their original pixels until moved.</p>}
      {screen.warnings?.map((w, i) => <p key={i} className="warn">{w}</p>)}
      <p className="hint">Select an element on the stage to edit it.</p>
    </div>
  );
}

function rescaleProbe(screen: { grid: { cell: number }; roots: GuiNode[] }, newCell: number): number {
  const old = screen.grid.cell;
  let n = 0;
  const visit = (x: GuiNode) => {
    if (!x.offGrid) {
      const bad = (v?: number) => v !== undefined && Math.round((v * old) / newCell) * newCell !== v * old;
      if (bad(x.col) || bad(x.row) || bad(x.cols) || bad(x.rows)) n++;
    }
    x.children.forEach(visit);
  };
  screen.roots.forEach(visit);
  return n;
}
void computeBoxes; void uniqueName; void setState;
