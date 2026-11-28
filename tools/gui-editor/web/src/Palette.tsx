import { useEffect, useMemo, useState } from 'react';
import { NodePreview, useSeen } from './render.tsx';
import type { GuiNode, Pack, PackPreset, Screen } from '../../core/model.ts';
import { cloneNode, walk } from '../../core/tree.ts';
import { uid } from '../../core/model.ts';
import { api, faUrl, sheetTileUrl, textureUrl } from './api.ts';
import { DND, type DropPayload } from './Stage.tsx';
import { SheetImporter } from './SheetImporter.tsx';
import { isFramedSprite, addSpriteNode, setSpriteOnNode,  askConfirm, addFromPack, addNode, commit, createNode, defaultParent, getState, isContainer, openScreen, selectedNode, setProp, setState, uniqueName, useStore, type Tab } from './store.ts';
import type { Lookups } from './layout.ts';

function drag(e: React.DragEvent, p: DropPayload) {
  e.dataTransfer.setData(DND, JSON.stringify(p));
  e.dataTransfer.effectAllowed = 'copy';
}

// Alt-click: nest into the selected container once, whatever the checkbox says.
function nestTarget(): string | undefined {
  const sel = selectedNode();
  return sel && isContainer(sel) ? sel.id : undefined;
}

// Put a sprite on the selected node when it has a sprite property, otherwise add a new icon.
export function applySprite(ref: string): void {
  const n = selectedNode();
  const pack = n ? getState().packs.find((p) => p.id === n.type) : undefined;
  const keys = (pack?.props ?? []).filter((p) => p.kind === 'sprite').map((p) => p.key);
  if (n && keys.length && n.id !== getState().activeRoot) {
    setSpriteOnNode(n.id, ref, keys.find((k) => n.props[k]) ?? keys[0]);
  } else if (isFramedSprite(ref)) {
    addSpriteNode(ref);
  } else {
    addFromPack('icon', undefined, undefined, { spriteType: ref });
  }
}

export function Palette() {
  const tab = useStore((s) => s.tab);
  const tabs: [Tab, string][] = [['components', 'Components'], ['sprites', 'Sprites'], ['icons', 'Icons'], ['blocks', 'Blocks'], ['sheets', 'Sheets']];
  return (
    <div className="palette">
      <div className="tabs">{tabs.map(([k, l]) => <button key={k} className={tab === k ? 'on' : ''} onClick={() => setState({ tab: k })}>{l}</button>)}</div>
      <div className="tab-body">
        {tab === 'components' && <ComponentsTab />}
        {tab === 'sprites' && <SpritesTab />}
        {tab === 'icons' && <IconsTab />}
        {tab === 'blocks' && <BlocksTab />}
        {tab === 'sheets' && <SheetImporter />}
      </div>
    </div>
  );
}

function useLookups(): Lookups {
  const sprites = useStore((s) => s.sprites);
  const sheets = useStore((s) => s.sheets);
  const packs = useStore((s) => s.packs);
  const sheetVersion = useStore((s) => s.sheetVersion);
  return useMemo(() => ({ sprites, sheets, packs: new Map(packs.map((p) => [p.id, p])), sheetVersion }), [sprites, sheets, packs, sheetVersion]);
}

const SECTION_ORDER = ['basic', 'panels', 'buttons', 'text', 'inputs', 'layout'];

function ComponentsTab() {
  const nestNew = useStore((s) => s.nestNew);
  const packs = useStore((s) => s.packs);
  const screen = useStore((s) => s.screen);
  const L = useLookups();
  type Card = { key: string; label: string; sub: string; pack: Pack; preset?: PackPreset };
  const groups = new Map<string, Card[]>();
  const add = (cat: string, c: Card) => groups.set(cat, [...(groups.get(cat) ?? []), c]);
  for (const p of packs) {
    if (p.palette === false) continue;
    add(p.category, { key: p.id, label: p.label, sub: p.guiType, pack: p });
    for (const pr of p.presets ?? []) add(pr.category ?? p.category, { key: `${p.id}:${pr.label}`, label: pr.label, sub: pr.hint ?? `${p.guiType} preset`, pack: p, preset: pr });
  }
  const ordered = [...groups].sort((a, b) => {
    const ia = SECTION_ORDER.indexOf(a[0]), ib = SECTION_ORDER.indexOf(b[0]);
    return (ia < 0 ? 99 : ia) - (ib < 0 ? 99 : ib);
  });
  return (
    <div>
      <label className="inline" title="Off: a new element is added next to the selected one (same parent). On: inside the selected container. Alt-click a card to nest just once."><input type="checkbox" checked={nestNew} onChange={(e) => setState({ nestNew: e.target.checked })} /> add inside the selected container</label>
      <p className="hint">Click adds next to the selected element; drag onto the stage to place it. Hover a card for what it is made of.</p>
      {ordered.map(([cat, list]) => (
        <section key={cat}>
          <h4>{cat}</h4>
          <div className="cards">
            {list.map((c) => {
              const node = createNode(screen, c.pack, { col: 0, row: 0 }, undefined, c.preset);
              return (
                <div key={c.key} className="card" draggable onDragStart={(e) => drag(e, { kind: 'pack', id: c.pack.id, preset: c.preset })} onClick={(e) => addFromPack(c.pack.id, undefined, e.altKey ? nestTarget() : undefined, undefined, c.preset)}
                  title={`${c.sub}${c.pack.source === 'user' ? ' (user pack)' : ''}`}>
                  <div className="pbox sm"><NodePreview root={node} screen={screen} maxW={120} maxH={44} L={L} /></div>
                  <b>{c.label}</b><small>{c.preset ? c.pack.label : c.sub}</small>
                </div>
              );
            })}
          </div>
        </section>
      ))}
    </div>
  );
}

function Thumb({ spriteName }: { spriteName: string }) {
  const s = useStore((st) => st.sprites.get(spriteName));
  if (!s?.texture) return <div className="thumb miss">?</div>;
  const frames = Math.max(1, s.frames ?? 1);
  return <div className="thumb" style={{ backgroundImage: `url(${textureUrl(s.texture)})`, backgroundSize: frames > 1 ? `${frames * 100}% 100%` : 'contain', backgroundPosition: '0 0' }} />;
}

function SpritesTab() {
  const rows = useStore((s) => s.spriteRows);
  const [q, setQ] = useState('');
  const [kind, setKind] = useState('');
  const [src, setSrc] = useState('');
  const kinds = useMemo(() => [...new Set(rows.map((r) => r.kind))].sort(), [rows]);
  const sources = useMemo(() => { const m = new Map<string, number>(); for (const r of rows) m.set(r.src ?? '?', (m.get(r.src ?? '?') ?? 0) + 1); return [...m]; }, [rows]);
  const list = useMemo(() => {
    const t = q.trim().toLowerCase();
    const out = [];
    for (const r of rows) {
      if (kind && r.kind !== kind) continue;
      if (src && r.src !== src) continue;
      if (t && !r.name.toLowerCase().includes(t)) continue;
      out.push(r);
      if (out.length >= 150) break;
    }
    return out;
  }, [rows, q, kind, src]);
  return (
    <div>
      <div className="row"><input placeholder={`Search ${rows.length} sprites`} value={q} onChange={(e) => setQ(e.target.value)} />
        <select value={kind} onChange={(e) => setKind(e.target.value)} title="sprite type"><option value="">all types</option>{kinds.map((k) => <option key={k}>{k}</option>)}</select></div>
      <div className="row"><select value={src} onChange={(e) => setSrc(e.target.value)} title="where the sprite is defined (a later source overrides an earlier one with the same name)"><option value="">all sources</option>{sources.map(([s, n]) => <option key={s} value={s}>{s} ({n})</option>)}</select></div>
      <p className="hint">Click: apply to the selected element (or add an icon). Drag onto an element to replace its sprite.</p>
      <div className="grid-thumbs">
        {list.map((r) => (
          <div key={r.name} className="gt" draggable onDragStart={(e) => drag(e, { kind: 'sprite', ref: r.name })} onClick={() => applySprite(r.name)} title={`${r.name}\n${r.src ?? ''} · ${r.kind}${r.frames ? ` · ${r.frames} frames` : ''}${r.tw ? ` · ${r.tw}x${r.th}` : ''}`}>
            <Thumb spriteName={r.name} /><small>{r.name.replace(/^GFX_/, '')}</small>
          </div>
        ))}
      </div>
      {list.length === 150 && <p className="hint">Showing the first 150 matches, refine the search.</p>}
    </div>
  );
}

function IconsTab() {
  const [sub, setSub] = useState<'fa' | 'sheets'>('fa');
  return (
    <div>
      <div className="subtabs"><button className={sub === 'fa' ? 'on' : ''} onClick={() => setSub('fa')}>Font Awesome</button><button className={sub === 'sheets' ? 'on' : ''} onClick={() => setSub('sheets')}>My sheets</button></div>
      {sub === 'fa' ? <FaIcons /> : <SheetTiles />}
    </div>
  );
}

function FaIcons() {
  const icons = useStore((s) => s.faIcons);
  const [q, setQ] = useState('');
  const [style, setStyle] = useState<'solid' | 'regular' | 'brands'>('solid');
  const [tint, setTint] = useState('#ffffff');
  const list = useMemo(() => {
    const t = q.trim().toLowerCase();
    const out = [];
    for (const i of icons) {
      if (!i.styles.includes(style)) continue;
      if (t && !i.name.includes(t)) continue;
      out.push(i);
      if (out.length >= 200) break;
    }
    return out;
  }, [icons, q, style]);
  const ref = (name: string) => `fa:${style}/${name}${tint.toLowerCase() === '#ffffff' ? '' : tint.toLowerCase()}`;
  return (
    <div>
      <div className="row">
        <input placeholder={`Search ${icons.length} icons`} value={q} onChange={(e) => setQ(e.target.value)} />
        <select value={style} onChange={(e) => setStyle(e.target.value as typeof style)}><option>solid</option><option>regular</option><option>brands</option></select>
        <input type="color" value={tint} onChange={(e) => setTint(e.target.value)} title="Icon colour (baked into the exported sprite)" />
      </div>
      <p className="hint">Exported as 64×64 sprites. Font Awesome Free, CC BY 4.0 (attribution file is generated).</p>
      <div className="grid-thumbs">
        {list.map((i) => (
          <div key={i.name} className="gt" draggable onDragStart={(e) => drag(e, { kind: 'sprite', ref: ref(i.name) })} onClick={() => applySprite(ref(i.name))} title={i.name}>
            <div className="thumb fa" style={{ maskImage: `url(${faUrl(style, i.name)})`, WebkitMaskImage: `url(${faUrl(style, i.name)})`, backgroundColor: tint }} /><small>{i.name}</small>
          </div>
        ))}
      </div>
    </div>
  );
}

function SheetTiles() {
  const sheets = useStore((s) => s.sheets);
  const v = useStore((s) => s.sheetVersion);
  const [name, setName] = useState('');
  const list = [...sheets.values()];
  useEffect(() => { if (!name && list.length) setName(list[0].name); }, [list.length]); // eslint-disable-line
  const sheet = sheets.get(name);
  if (!list.length) return <p className="hint">No sheets yet. Import one in the <b>Sheets</b> tab: your large sprite sheet is cut into named tiles there.</p>;
  return (
    <div>
      <select value={name} onChange={(e) => setName(e.target.value)}>{list.map((s) => <option key={s.name}>{s.name}</option>)}</select>
      <div className="grid-thumbs">
        {sheet?.tiles.map((t) => {
          const ref = `sheet:${sheet.name}/${t.name}`;
          return (
            <div key={t.name} className="gt" draggable onDragStart={(e) => drag(e, { kind: 'sprite', ref })} onClick={() => applySprite(ref)} title={`${t.name}${t.tags?.length ? ` · ${t.tags.join(', ')}` : ''}`}>
              <img className="thumb" src={sheetTileUrl(sheet.name, t.name, v)} alt={t.name} /><small>{t.name}</small>
            </div>
          );
        })}
      </div>
    </div>
  );
}

// Imports are cached and limited to a few at a time: the file grid imports lazily, as cards scroll into view.
const importCache = new Map<string, Promise<Screen>>();
let importing = 0;
const importWaiters: (() => void)[] = [];
function loadScreen(file: string, cell: number): Promise<Screen> {
  const key = `${cell}|${file}`;
  let p = importCache.get(key);
  if (!p) {
    p = (async () => {
      while (importing >= 3) await new Promise<void>((r) => importWaiters.push(r));
      importing++;
      try { return await api.importGui(file, cell); }
      finally { importing--; importWaiters.shift()?.(); }
    })();
    p.catch(() => importCache.delete(key));
    importCache.set(key, p);
  }
  return p;
}
const countNodes = (n: GuiNode): number => 1 + n.children.reduce((a, c) => a + countNodes(c), 0);
const biggest = (s: Screen): GuiNode | undefined => s.roots.reduce<GuiNode | undefined>((best, r) => (!best || countNodes(r) > countNodes(best) ? r : best), undefined);

function FileCard({ file, origin, on, cell, L, onPick }: { file: string; origin: string; on: boolean; cell: number; L: Lookups; onPick: (f: string) => void }) {
  const [ref, seen] = useSeen<HTMLDivElement>();
  const [scr, setScr] = useState<Screen | null>(null);
  const [bad, setBad] = useState(false);
  useEffect(() => { if (seen) loadScreen(file, cell).then(setScr).catch(() => setBad(true)); }, [seen, file, cell]);
  const root = scr ? biggest(scr) : undefined;
  return (
    <div ref={ref} className={`pcard ${on ? 'on' : ''}`} onClick={() => onPick(file)} title={file}>
      <div className="pbox">{root ? <NodePreview root={root} screen={scr!} maxW={140} maxH={84} L={L} /> : <span className="hint">{bad ? 'cannot import' : seen ? 'loading…' : ''}</span>}</div>
      <span className="pname">{file.replace(/^interface\//, '')}</span>
      <small>{scr ? `${scr.roots.length} window(s)` : ''}{origin !== 'Game' ? ` · ${origin}` : ''}</small>
    </div>
  );
}

function WindowCard({ root, screen, L, onInsert }: { root: GuiNode; screen: Screen; L: Lookups; onInsert: (r: GuiNode) => void }) {
  const [ref, seen] = useSeen<HTMLDivElement>();
  return (
    <div ref={ref} className="pcard" onClick={() => onInsert(root)} title="Insert into the current screen">
      <div className="pbox tall">{seen ? <NodePreview root={root} screen={screen} maxW={140} maxH={130} L={L} /> : null}</div>
      <span className="pname">＋ {root.name || root.type}</span>
      <small>{countNodes(root)} element(s)</small>
    </div>
  );
}

function BlocksTab() {
  const [files, setFiles] = useState<{ file: string; origin: string }[]>([]);
  const [q, setQ] = useState('');
  const [origin, setOrigin] = useState('');
  const [limit, setLimit] = useState(60);
  const [loaded, setLoaded] = useState<Screen | null>(null);
  const [err, setErr] = useState('');
  const cell = useStore((s) => s.screen.grid.cell);
  const dirty = useStore((s) => s.dirty);
  const L = useLookups();
  useEffect(() => { api.guiFiles().then(setFiles).catch((e) => setErr(e.message)); }, []);
  const origins = useMemo(() => { const m = new Map<string, number>(); for (const f of files) m.set(f.origin, (m.get(f.origin) ?? 0) + 1); return [...m]; }, [files]);
  const matches = useMemo(() => files.filter((f) => (!origin || f.origin === origin) && f.file.toLowerCase().includes(q.toLowerCase())), [files, q, origin]);
  useEffect(() => setLimit(60), [q, origin]);
  const pick = async (file: string) => {
    setErr('');
    try { setLoaded(await loadScreen(file, cell)); } catch (e) { setErr((e as Error).message); }
  };
  const insert = (root: GuiNode) => {
    const parent = defaultParent();
    const copy = cloneNode(root, uid);
    const s = getState().screen;
    walk([copy], (c) => { c.name = uniqueName(s, c.name); c.required = false; });
    addNode(copy, parent?.id);
  };
  const open = async () => {
    if (!loaded) return;
    if (dirty && !(await askConfirm('Discard unsaved changes?', 'Opening this game screen replaces the current one.'))) return;
    openScreen(structuredClone(loaded), null);
    setState({ dirty: true });
  };
  return (
    <div>
      <p className="hint">Pick a game <code>.gui</code> to see its windows; click a window to insert it as a block, or open the whole file as a screen.</p>
      <div className="row"><input placeholder={`Search ${files.length} .gui files`} value={q} onChange={(e) => setQ(e.target.value)} />
        <select value={origin} onChange={(e) => setOrigin(e.target.value)} title="the file as the game would use it: a mod's file replaces the game's file of the same path"><option value="">all</option>{origins.map(([o, n]) => <option key={o} value={o}>{o} ({n})</option>)}</select></div>
      {err && <p className="err">{err}</p>}
      <div className="cards-prev files">
        {matches.slice(0, limit).map((f) => <FileCard key={f.file} file={f.file} origin={f.origin} on={loaded?.source === f.file} cell={cell} L={L} onPick={pick} />)}
      </div>
      {matches.length > limit && <div className="row"><button onClick={() => setLimit(limit + 60)}>Show more ({matches.length - limit} left)</button></div>}
      {loaded && (
        <div className="loaded">
          <div className="row between"><b>{loaded.source}</b><button className="primary" onClick={open}>Open as screen</button></div>
          {loaded.warnings?.map((w, i) => <p key={i} className="warn">{w}</p>)}
          <h4>Windows ({loaded.roots.length})</h4>
          <div className="cards-prev">
            {loaded.roots.map((r) => <WindowCard key={r.id} root={r} screen={loaded} L={L} onInsert={insert} />)}
          </div>
        </div>
      )}
    </div>
  );
}

export { commit };
