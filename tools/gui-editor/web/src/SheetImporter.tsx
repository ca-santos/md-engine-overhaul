import { useEffect, useMemo, useRef, useState } from 'react';
import { api, sheetImageUrl, type SheetAnalysis, type SheetMeta } from './api.ts';
import { askConfirm, refreshSheets, useStore } from './store.ts';

const NAME_RE = /^[A-Za-z0-9_-]{1,60}$/;
const SHEET_RE = /^[A-Za-z0-9_-]{1,40}$/;
type Sel = Map<string, { name: string; tags: string }>;
const key = (c: number, r: number) => `${c},${r}`;

export function SheetImporter() {
  const sheets = useStore((s) => s.sheets);
  const [name, setName] = useState('');
  const [blob, setBlob] = useState<Blob | null>(null);
  const [url, setUrl] = useState('');
  const [tw, setTw] = useState(64);
  const [th, setTh] = useState(64);
  const [margin, setMargin] = useState(0);
  const [spacing, setSpacing] = useState(0);
  const [ox, setOx] = useState(0);
  const [oy, setOy] = useState(0);
  const [an, setAn] = useState<SheetAnalysis | null>(null);
  const [sel, setSel] = useState<Sel>(new Map());
  const [hideEmpty, setHideEmpty] = useState(true);
  const [zoom, setZoom] = useState(0.5);
  const [prefix, setPrefix] = useState('tile_');
  const [start, setStart] = useState(1);
  const [msg, setMsg] = useState('');
  const [err, setErr] = useState('');
  const [busy, setBusy] = useState(false);
  const last = useRef<[number, number] | null>(null);
  const pending = useRef(0);

  const setFile = (b: Blob | null) => {
    if (url) URL.revokeObjectURL(url);
    setBlob(b);
    setUrl(b ? URL.createObjectURL(b) : '');
    setAn(null);
  };

  // analysis (debounced)
  useEffect(() => {
    if (!blob) return;
    const id = ++pending.current;
    const t = setTimeout(async () => {
      try {
        const r = await api.analyzeSheet(blob, { tw, th, margin, spacing, ox, oy });
        if (id === pending.current) { setAn(r); setErr(''); }
      } catch (e) { if (id === pending.current) { setAn(null); setErr((e as Error).message); } }
    }, 300);
    return () => clearTimeout(t);
  }, [blob, tw, th, margin, spacing, ox, oy]);

  const onFile = async (f: File | undefined) => {
    if (!f) return;
    setMsg(''); setSel(new Map());
    if (!name) setName(f.name.replace(/\.[^.]+$/, '').replace(/[^A-Za-z0-9_-]+/g, '_').slice(0, 40));
    setFile(f);
  };

  const edit = async (m: SheetMeta) => {
    setMsg(''); setErr('');
    const r = await fetch(sheetImageUrl(m.name, Date.now()));
    if (!r.ok) { setErr('could not load the sheet image'); return; }
    setName(m.name); setTw(m.tile.w); setTh(m.tile.h); setMargin(m.margin); setSpacing(m.spacing); setOx(m.offset.x); setOy(m.offset.y);
    setSel(new Map(m.tiles.map((t) => [key(t.col, t.row), { name: t.name, tags: (t.tags ?? []).join(', ') }])));
    setFile(await r.blob());
  };

  const tiles = useMemo(() => {
    if (!an) return [];
    const out: { c: number; r: number; empty: boolean }[] = [];
    for (let r = 0; r < an.rows; r++) for (let c = 0; c < an.cols; c++) {
      const empty = an.empty[r * an.cols + c];
      if (hideEmpty && empty && !sel.has(key(c, r))) continue;
      out.push({ c, r, empty });
    }
    return out;
  }, [an, hideEmpty, sel]);

  const toggle = (c: number, r: number, shift: boolean) => {
    const next = new Map(sel);
    const add = (cc: number, rr: number) => { if (!next.has(key(cc, rr))) next.set(key(cc, rr), { name: `${prefix}${cc}_${rr}`, tags: '' }); };
    if (shift && last.current && an) {
      const a = last.current[1] * an.cols + last.current[0], b = r * an.cols + c;
      for (let i = Math.min(a, b); i <= Math.max(a, b); i++) {
        const cc = i % an.cols, rr = Math.floor(i / an.cols);
        if (!(hideEmpty && an.empty[i])) add(cc, rr);
      }
    } else if (next.has(key(c, r))) next.delete(key(c, r));
    else add(c, r);
    last.current = [c, r];
    setSel(next);
  };

  const selectAll = () => {
    if (!an) return;
    const next = new Map(sel);
    for (let r = 0; r < an.rows; r++) for (let c = 0; c < an.cols; c++) if (!an.empty[r * an.cols + c]) if (!next.has(key(c, r))) next.set(key(c, r), { name: `${prefix}${c}_${r}`, tags: '' });
    setSel(next);
  };

  const ordered = useMemo(() => [...sel].map(([k, v]) => { const [c, r] = k.split(',').map(Number); return { c, r, ...v }; }).sort((a, b) => a.r - b.r || a.c - b.c), [sel]);

  const renameAll = () => {
    const next: Sel = new Map();
    ordered.forEach((t, i) => next.set(key(t.c, t.r), { name: `${prefix}${String(i + start).padStart(3, '0')}`, tags: t.tags }));
    setSel(next);
  };

  const problems = useMemo(() => {
    const p: string[] = [];
    if (!SHEET_RE.test(name)) p.push('sheet name: letters, digits, _ and - (max 40)');
    if (!blob) p.push('choose an image');
    if (!ordered.length) p.push('select at least one tile');
    const seen = new Set<string>();
    for (const t of ordered) {
      if (!NAME_RE.test(t.name)) { p.push(`bad tile name '${t.name}'`); continue; }
      if (seen.has(t.name)) p.push(`duplicate tile name '${t.name}'`);
      seen.add(t.name);
    }
    return p;
  }, [name, blob, ordered]);

  const save = async () => {
    if (!blob || problems.length) return;
    setBusy(true); setErr(''); setMsg('');
    try {
      const meta: SheetMeta = {
        name, tile: { w: tw, h: th }, margin, spacing, offset: { x: ox, y: oy },
        tiles: ordered.map((t) => ({ col: t.c, row: t.r, name: t.name, ...(t.tags.trim() ? { tags: t.tags.split(',').map((x) => x.trim()).filter(Boolean) } : {}) })),
      };
      await api.putSheetImage(name, blob);
      await api.putSheetMeta(meta);
      await refreshSheets();
      setMsg(`Saved sheet '${name}' with ${meta.tiles.length} tiles. Find them in Icons → My sheets.`);
    } catch (e) { setErr((e as Error).message); } finally { setBusy(false); }
  };

  const remove = async (n: string) => {
    if (!(await askConfirm(`Delete sheet '${n}'?`, 'Its tile definitions are removed. Screens that use its tiles will report errors.'))) return;
    await api.deleteSheet(n); await refreshSheets();
  };

  const num = (v: string, min = 0) => Math.max(min, Math.floor(Number(v) || 0));
  return (
    <div className="sheet-importer">
      <p className="hint">Cut a large sprite sheet (PNG, JPG or DDS) into named tiles. Only the tiles you pick (and use) are exported, each as its own DDS sprite.</p>
      {sheets.size > 0 && (
        <details><summary>Saved sheets ({sheets.size})</summary>
          {[...sheets.values()].map((m) => <div key={m.name} className="row between"><span>{m.name} <em>{m.tiles.length} tiles · {m.tile.w}×{m.tile.h}</em></span><span><button onClick={() => edit(m)}>Edit</button> <button onClick={() => remove(m.name)}>Delete</button></span></div>)}
        </details>
      )}
      <div className="row"><input type="file" accept=".png,.jpg,.jpeg,.dds,image/png,image/jpeg" onChange={(e) => onFile(e.target.files?.[0])} /></div>
      <div className="form">
        <label>Sheet name<input value={name} onChange={(e) => setName(e.target.value)} /></label>
        <label>Tile W<input type="number" value={tw} min={1} onChange={(e) => setTw(num(e.target.value, 1))} /></label>
        <label>Tile H<input type="number" value={th} min={1} onChange={(e) => setTh(num(e.target.value, 1))} /></label>
        <label>Margin<input type="number" value={margin} onChange={(e) => setMargin(num(e.target.value))} /></label>
        <label>Spacing<input type="number" value={spacing} onChange={(e) => setSpacing(num(e.target.value))} /></label>
        <label>Offset X<input type="number" value={ox} onChange={(e) => setOx(num(e.target.value))} /></label>
        <label>Offset Y<input type="number" value={oy} onChange={(e) => setOy(num(e.target.value))} /></label>
      </div>
      {an && (
        <p className="hint">{an.width}×{an.height} px → {an.cols}×{an.rows} tiles ({an.empty.filter((x) => !x).length} non-empty).
          {(an.leftoverX > 0 || an.leftoverY > 0) && <span className="warn"> Leftover {an.leftoverX}×{an.leftoverY} px is ignored (the tile size does not divide the sheet).</span>}</p>
      )}
      {an && !an.hasAlpha && <p className="hint">This image has no transparency (JPG, or a PNG without alpha). Tiles that are one flat colour count as empty, and exported sprites will be opaque.</p>}
      {err && <p className="err">{err}</p>}
      {url && (
        <>
          <div className="row">
            <label className="inline"><input type="checkbox" checked={hideEmpty} onChange={(e) => setHideEmpty(e.target.checked)} /> hide empty tiles</label>
            <label className="inline">zoom <input type="range" min={0.1} max={2} step={0.05} value={zoom} onChange={(e) => setZoom(Number(e.target.value))} /></label>
          </div>
          <div className="row"><button onClick={selectAll} disabled={!an}>Select all non-empty</button><button onClick={() => setSel(new Map())}>Clear</button><span>{sel.size} selected</span></div>
          <div className="sheet-view">
            <div style={{ position: 'relative', width: (an?.width ?? 1) * zoom, height: (an?.height ?? 1) * zoom }}>
              <img src={url} alt="sheet" draggable={false} style={{ width: (an?.width ?? 0) * zoom || undefined, imageRendering: 'pixelated', display: 'block' }} />
              {tiles.map(({ c, r, empty }) => (
                <div key={key(c, r)} className={`tile ${sel.has(key(c, r)) ? 'on' : ''} ${empty ? 'empty' : ''}`}
                  style={{ left: (ox + margin + c * (tw + spacing)) * zoom, top: (oy + margin + r * (th + spacing)) * zoom, width: tw * zoom, height: th * zoom }}
                  onClick={(e) => toggle(c, r, e.shiftKey)} title={`${c},${r}`} />
              ))}
            </div>
          </div>
        </>
      )}
      {ordered.length > 0 && (
        <>
          <h4>Selected tiles</h4>
          <div className="row">
            <input value={prefix} onChange={(e) => setPrefix(e.target.value)} style={{ width: 90 }} />
            <input type="number" value={start} onChange={(e) => setStart(Number(e.target.value) || 0)} style={{ width: 60 }} />
            <button onClick={renameAll} title="Names selected tiles in reading order: prefix + 3 digit index">Rename in order</button>
          </div>
          <div className="tilelist">
            {ordered.map((t) => (
              <div key={key(t.c, t.r)} className="trow">
                <span className="tt" style={{ width: 32, height: 32 }}><span style={{ display: 'block', width: tw, height: th, transform: `scale(${32 / Math.max(tw, th)})`, transformOrigin: '0 0', backgroundImage: `url(${url})`, backgroundPosition: `${-(ox + margin + t.c * (tw + spacing))}px ${-(oy + margin + t.r * (th + spacing))}px` }} /></span>
                <input value={t.name} onChange={(e) => setSel(new Map(sel).set(key(t.c, t.r), { name: e.target.value, tags: t.tags }))} />
                <input placeholder="tags" value={t.tags} onChange={(e) => setSel(new Map(sel).set(key(t.c, t.r), { name: t.name, tags: e.target.value }))} />
                <button onClick={() => { const n = new Map(sel); n.delete(key(t.c, t.r)); setSel(n); }}>✕</button>
              </div>
            ))}
          </div>
        </>
      )}
      {problems.length > 0 && blob && <ul className="problems">{problems.slice(0, 5).map((p, i) => <li key={i}>{p}</li>)}</ul>}
      <div className="row"><button className="primary" disabled={busy || problems.length > 0} onClick={save}>{busy ? 'Saving…' : 'Save sheet'}</button></div>
      {msg && <p className="ok">{msg}</p>}
    </div>
  );
}
