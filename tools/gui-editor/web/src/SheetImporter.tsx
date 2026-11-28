import { useEffect, useMemo, useRef, useState } from 'react';
import { api, sheetImageUrl, type SheetAnalysis, type SheetCuts, type SheetMeta, type TrimOpts } from './api.ts';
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
  // background removal (chroma key, port of the remover of cortar_icones.py): the cleaned image replaces the original for the grid, the preview and the saved sheet
  const [chroma, setChroma] = useState(false);
  const [keyHex, setKeyHex] = useState('FF00FF');
  const [low, setLow] = useState(40);
  const [high, setHigh] = useState(200);
  const [proc, setProc] = useState<Blob | null>(null);
  const [procBusy, setProcBusy] = useState(false);
  const procId = useRef(0);
  const keyOk = /^[0-9a-fA-F]{6}$/.test(keyHex) && high > low && low >= 0 && high <= 255;
  const eff = chroma && proc ? proc : blob;
  const [effUrl, setEffUrl] = useState('');
  useEffect(() => { if (!eff) { setEffUrl(''); return; } const u = URL.createObjectURL(eff); setEffUrl(u); return () => URL.revokeObjectURL(u); }, [eff]);
  // grid mode: 'fixed' = uniform tiles (size, margin, spacing, offset); 'auto' = cut lines found in the image (empty spaces between icons, or snapped near a uniform cols x rows grid)
  const [mode, setMode] = useState<'fixed' | 'auto'>('fixed');
  const [gcols, setGcols] = useState(0);
  const [grows, setGrows] = useState(0);
  const [cuts, setCuts] = useState<SheetCuts | null>(null);
  const [free, setFree] = useState(true);     // free grid: the icons of every row are found inside that row (rows may differ)
  const [minPx, setMinPx] = useState(150);
  // crop every icon to its content and centre it in a square (port of cortar_icones.py); used by the exported sprites, the 24 px preview and the icon pack
  const [trim, setTrim] = useState(false);
  const [tMargin, setTMargin] = useState(6);      // percent
  const [keepScale, setKeepScale] = useState(true);
  const [tSize, setTSize] = useState(0);          // 0 = natural size
  const [sharpen, setSharpen] = useState(true);
  const [saved, setSaved] = useState(0);          // counter: bumps the preview after a save
  const [pvSize, setPvSize] = useState(24);
  const [packSizes, setPackSizes] = useState('24, 32, 64');
  const [packPrefix, setPackPrefix] = useState('GFX_icon_');
  const [packDir, setPackDir] = useState('gfx/interface/icons');
  const [packGfx, setPackGfx] = useState('icons.gfx');
  const [packMsg, setPackMsg] = useState('');
  const rect = (c: number, r: number) => mode === 'auto' && cuts
    ? (() => { const xs = cuts.rowXs ? cuts.rowXs[r] ?? [] : cuts.xs; return c + 1 >= xs.length ? { x: 0, y: 0, w: 0, h: 0 } : { x: xs[c], y: cuts.ys[r], w: xs[c + 1] - xs[c], h: cuts.ys[r + 1] - cuts.ys[r] }; })()
    : { x: ox + margin + c * (tw + spacing), y: oy + margin + r * (th + spacing), w: tw, h: th };
  const trimOpts = (): TrimOpts | undefined => trim ? { enabled: true, margin: tMargin / 100, keepScale, minPixels: minPx, ...(tSize ? { size: tSize } : {}), sharpen } : undefined;
  const detect = async () => {
    if (!eff) return; setErr(''); setBusy(true);
    try { const r = await api.gridSheet(eff, { cols: gcols || undefined, rows: grows || undefined, minpx: minPx, free }); setCuts({ xs: r.xs, ys: r.ys, ...(r.rowXs ? { rowXs: r.rowXs } : {}) }); setAn(r); setSel(new Map()); }
    catch (e) { setErr((e as Error).message); } finally { setBusy(false); }
  };
  const last = useRef<[number, number] | null>(null);
  const pending = useRef(0);

  const setFile = (b: Blob | null) => {
    if (url) URL.revokeObjectURL(url);
    setBlob(b);
    setUrl(b ? URL.createObjectURL(b) : '');
    setAn(null);
  };

  // background removal (debounced): runs on the original image whenever the option or its numbers change
  useEffect(() => {
    if (!blob || !chroma || !keyOk) { setProc(null); setProcBusy(false); return; }
    const id = ++procId.current; setProcBusy(true);
    const t = setTimeout(async () => {
      try { const r = await api.chromaSheet(blob, { key: keyHex, low, high }); if (id === procId.current) { setProc(r); setErr(''); } }
      catch (e) { if (id === procId.current) { setProc(null); setErr((e as Error).message); } }
      finally { if (id === procId.current) setProcBusy(false); }
    }, 350);
    return () => clearTimeout(t);
  }, [blob, chroma, keyHex, low, high, keyOk]);

  // analysis (debounced) of the image that will be saved (the cleaned one when the background removal is on)
  useEffect(() => {
    if (!eff || mode === 'auto') return;
    const id = ++pending.current;
    const t = setTimeout(async () => {
      try {
        const r = await api.analyzeSheet(eff, { tw, th, margin, spacing, ox, oy });
        if (id === pending.current) { setAn(r); setErr(''); }
      } catch (e) { if (id === pending.current) { setAn(null); setErr((e as Error).message); } }
    }, 300);
    return () => clearTimeout(t);
  }, [eff, tw, th, margin, spacing, ox, oy, mode]);

  // colour of the top left pixel of the original image (the usual place of the background)
  const pickCorner = async () => {
    if (!blob) return;
    const img = new Image(); const u = URL.createObjectURL(blob);
    try {
      await new Promise<void>((ok, bad) => { img.onload = () => ok(); img.onerror = () => bad(new Error('could not read the image')); img.src = u; });
      const c = document.createElement('canvas'); c.width = 1; c.height = 1; const g = c.getContext('2d')!; g.drawImage(img, 0, 0);
      const d = g.getImageData(0, 0, 1, 1).data; setKeyHex([d[0], d[1], d[2]].map((v) => v.toString(16).padStart(2, '0')).join('').toUpperCase());
    } catch (e) { setErr((e as Error).message); } finally { URL.revokeObjectURL(u); }
  };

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
    setChroma(false); setPackMsg(''); setName(m.name);
    if (m.cuts) { setMode('auto'); setCuts(m.cuts); } else { setMode('fixed'); setCuts(null); }
    setTrim(!!m.trim?.enabled); if (m.trim) { setTMargin(Math.round(m.trim.margin * 100)); setKeepScale(m.trim.keepScale); setMinPx(m.trim.minPixels); setTSize(m.trim.size ?? 0); setSharpen(!!m.trim.sharpen); } setTw(m.tile.w); setTh(m.tile.h); setMargin(m.margin); setSpacing(m.spacing); setOx(m.offset.x); setOy(m.offset.y);
    setSel(new Map(m.tiles.map((t) => [key(t.col, t.row), { name: t.name, tags: (t.tags ?? []).join(', ') }])));
    const b = await r.blob(); setFile(b);
    if (m.cuts) { try { setAn(await api.gridSheet(b, { cuts: m.cuts, minpx: m.trim?.minPixels ?? 150 }).then((g) => ({ ...g }))); } catch { /* the grid is shown after Detect */ } }
  };

  const tiles = useMemo(() => {
    if (!an) return [];
    const out: { c: number; r: number; empty: boolean }[] = [];
    for (let r = 0; r < an.rows; r++) for (let c = 0; c < an.cols; c++) {
      const empty = an.empty[r * an.cols + c];
      if (hideEmpty && empty && !sel.has(key(c, r))) continue;
      if (mode === 'auto' && cuts && (cuts.rowXs ? c + 1 >= (cuts.rowXs[r]?.length ?? 0) : false)) continue;
      out.push({ c, r, empty });
    }
    return out;
  }, [an, hideEmpty, sel, mode, cuts]);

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
    if (chroma && !keyOk) p.push('background removal: key colour with 6 hex digits and 0 <= low < high <= 255');
    else if (chroma && (procBusy || !proc)) p.push('wait for the background removal to finish');
    if (mode === 'auto' && !cuts) p.push('detect the grid first');
    if (!ordered.length) p.push('select at least one tile');
    const seen = new Set<string>();
    for (const t of ordered) {
      if (!NAME_RE.test(t.name)) { p.push(`bad tile name '${t.name}'`); continue; }
      if (seen.has(t.name)) p.push(`duplicate tile name '${t.name}'`);
      seen.add(t.name);
    }
    return p;
  }, [name, blob, ordered, chroma, keyOk, procBusy, proc, mode, cuts]);

  const save = async () => {
    if (!eff || problems.length) return;
    setBusy(true); setErr(''); setMsg('');
    try {
      const meta: SheetMeta = {
        name, tile: { w: tw, h: th }, margin, spacing, offset: { x: ox, y: oy },
        ...(mode === 'auto' && cuts ? { cuts } : {}), ...(trimOpts() ? { trim: trimOpts() } : {}),
        tiles: ordered.map((t) => ({ col: t.c, row: t.r, name: t.name, ...(t.tags.trim() ? { tags: t.tags.split(',').map((x) => x.trim()).filter(Boolean) } : {}) })),
      };
      await api.putSheetImage(name, eff);
      await api.putSheetMeta(meta);
      await refreshSheets(); setSaved((n) => n + 1);
      setMsg(`Saved sheet '${name}' with ${meta.tiles.length} tiles${chroma ? ' (background removed)' : ''}. Find them in Icons → My sheets.`);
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
      <fieldset className="chroma">
        <legend><label className="inline"><input type="checkbox" checked={chroma} onChange={(e) => setChroma(e.target.checked)} /> Remove the background (chroma key)</label></legend>
        {chroma && (
          <>
            <div className="row">
              <input type="color" value={`#${/^[0-9a-fA-F]{6}$/.test(keyHex) ? keyHex : 'FF00FF'}`} onChange={(e) => setKeyHex(e.target.value.slice(1).toUpperCase())} title="colour of the background" />
              <input value={keyHex} maxLength={6} style={{ width: 70 }} onChange={(e) => setKeyHex(e.target.value.replace(/[^0-9a-fA-F]/g, '').toUpperCase())} title="background colour, 6 hex digits" />
              <button onClick={() => setKeyHex('FF00FF')} title="magenta">Magenta</button>
              <button onClick={() => setKeyHex('00FF00')} title="green">Green</button>
              <button onClick={() => setKeyHex('0000FF')} title="blue">Blue</button>
              <button onClick={pickCorner} disabled={!blob} title="take the colour of the top left pixel of the image">Pick top-left</button>
            </div>
            <div className="row">
              <label className="inline">low <input type="number" min={0} max={254} value={low} style={{ width: 60 }} onChange={(e) => setLow(Math.max(0, Math.min(254, Math.floor(Number(e.target.value) || 0))))} title="up to this chroma strength a pixel stays fully opaque" /></label>
              <label className="inline">high <input type="number" min={1} max={255} value={high} style={{ width: 60 }} onChange={(e) => setHigh(Math.max(1, Math.min(255, Math.floor(Number(e.target.value) || 0))))} title="from this chroma strength a pixel is fully transparent" /></label>
              <button onClick={() => { setLow(40); setHigh(200); }} title="the defaults of cortar_icones.py">Defaults</button>
              <span className="hint">{procBusy ? 'removing the background…' : proc ? 'background removed' : ''}</span>
            </div>
            <p className="hint">Pixels between low and high become semi transparent and lose the key colour (soft edges, no pink fringe). A lower high removes more of the background; a higher low keeps more of the edge. The grid, the preview and the saved sheet use the cleaned image; transparency the image already has is kept.</p>
          </>
        )}
      </fieldset>
      <div className="row">
        <label className="inline"><input type="radio" checked={mode === 'fixed'} onChange={() => { setMode('fixed'); setAn(null); }} /> Fixed grid</label>
        <label className="inline"><input type="radio" checked={mode === 'auto'} onChange={() => { setMode('auto'); setAn(cuts ? an : null); }} /> Automatic grid (cuts at the empty spaces)</label>
      </div>
      {mode === 'auto' && (
        <fieldset className="chroma">
          <legend>Automatic grid</legend>
          <div className="row"><label className="inline"><input type="checkbox" checked={free} onChange={(e) => setFree(e.target.checked)} /> Free grid (every row has its own columns and widths)</label></div>
          <div className="row">
            <label className="inline">columns <input disabled={free} type="number" min={0} max={200} value={gcols} style={{ width: 60 }} onChange={(e) => setGcols(num(e.target.value))} title="0 = find the icons by the empty spaces between them" /></label>
            <label className="inline">rows <input disabled={free} type="number" min={0} max={200} value={grows} style={{ width: 60 }} onChange={(e) => setGrows(num(e.target.value))} title="0 = find the icons by the empty spaces between them" /></label>
            <label className="inline">empty below <input type="number" min={0} value={minPx} style={{ width: 70 }} onChange={(e) => setMinPx(num(e.target.value))} title="a cell with fewer visible pixels than this is empty" /> px</label>
            <button onClick={detect} disabled={!eff || busy}>Detect grid</button>
          </div>
          <p className="hint">With columns and rows at 0 the cuts go in the middle of the empty gaps between icons (works with uneven cells). With both numbers set, a uniform grid is laid out and every cut moves to the emptiest place near its ideal line, so no icon is cut in two. Detect again after the background removal changes.</p>
        </fieldset>
      )}
      <fieldset className="chroma">
        <legend><label className="inline"><input type="checkbox" checked={trim} onChange={(e) => setTrim(e.target.checked)} /> Crop to the icon and centre in a square</label></legend>
        {trim && (
          <>
            <div className="row">
              <label className="inline">margin <input type="number" min={0} max={45} value={tMargin} style={{ width: 60 }} onChange={(e) => setTMargin(Math.min(45, num(e.target.value)))} title="empty border around the icon, % of the square" /> %</label>
              <label className="inline"><input type="checkbox" checked={keepScale} onChange={(e) => setKeepScale(e.target.checked)} /> keep the relative sizes</label>
              <label className="inline">size <input type="number" min={0} max={512} value={tSize} style={{ width: 70 }} onChange={(e) => setTSize(Math.min(512, num(e.target.value)))} title="side in px of the exported sprites; 0 = natural size" /> px</label>
              <label className="inline"><input type="checkbox" checked={sharpen} onChange={(e) => setSharpen(e.target.checked)} /> sharpen small sizes</label>
            </div>
            <p className="hint">Each tile is cut to its real content and centred in a transparent square, so icons of different shapes sit the same way in a button. Keep the relative sizes: all icons use the side of the biggest one (a small icon stays small). Without it every icon fills its square. The exported sprites, the preview and the icon pack use this. Size 0 keeps the natural size; sharpen applies up to 32 px.</p>
          </>
        )}
      </fieldset>
      <div className="form">
        <label>Sheet name<input value={name} onChange={(e) => setName(e.target.value)} /></label>
        {mode === 'fixed' && <>
        <label>Tile W<input type="number" value={tw} min={1} onChange={(e) => setTw(num(e.target.value, 1))} /></label>
        <label>Tile H<input type="number" value={th} min={1} onChange={(e) => setTh(num(e.target.value, 1))} /></label>
        <label>Margin<input type="number" value={margin} onChange={(e) => setMargin(num(e.target.value))} /></label>
        <label>Spacing<input type="number" value={spacing} onChange={(e) => setSpacing(num(e.target.value))} /></label>
        <label>Offset X<input type="number" value={ox} onChange={(e) => setOx(num(e.target.value))} /></label>
        <label>Offset Y<input type="number" value={oy} onChange={(e) => setOy(num(e.target.value))} /></label>
        </>}
      </div>
      {an && (
        <p className="hint">{an.width}×{an.height} px → {an.cols}×{an.rows} tiles ({an.empty.filter((x) => !x).length} non-empty).
          {(an.leftoverX > 0 || an.leftoverY > 0) && <span className="warn"> Leftover {an.leftoverX}×{an.leftoverY} px is ignored (the tile size does not divide the sheet).</span>}</p>
      )}
      {an && !an.hasAlpha && <p className="hint">This image has no transparency (JPG, or a PNG without alpha). Tiles that are one flat colour count as empty, and exported sprites will be opaque.</p>}
      {err && <p className="err">{err}</p>}
      {effUrl && (
        <>
          <div className="row">
            <label className="inline"><input type="checkbox" checked={hideEmpty} onChange={(e) => setHideEmpty(e.target.checked)} /> hide empty tiles</label>
            <label className="inline">zoom <input type="range" min={0.1} max={2} step={0.05} value={zoom} onChange={(e) => setZoom(Number(e.target.value))} /></label>
          </div>
          <div className="row"><button onClick={selectAll} disabled={!an}>Select all non-empty</button><button onClick={() => setSel(new Map())}>Clear</button><span>{sel.size} selected</span></div>
          <div className="sheet-view">
            <div style={{ position: 'relative', width: (an?.width ?? 1) * zoom, height: (an?.height ?? 1) * zoom }}>
              <img src={effUrl} alt="sheet" draggable={false} style={{ width: (an?.width ?? 0) * zoom || undefined, imageRendering: 'pixelated', display: 'block' }} />
              {tiles.map(({ c, r, empty }) => (
                <div key={key(c, r)} className={`tile ${sel.has(key(c, r)) ? 'on' : ''} ${empty ? 'empty' : ''}`}
                  style={{ left: rect(c, r).x * zoom, top: rect(c, r).y * zoom, width: rect(c, r).w * zoom, height: rect(c, r).h * zoom }}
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
                <span className="tt" style={{ width: 32, height: 32 }}><span style={{ display: 'block', width: rect(t.c, t.r).w, height: rect(t.c, t.r).h, transform: `scale(${32 / Math.max(rect(t.c, t.r).w, rect(t.c, t.r).h)})`, transformOrigin: '0 0', backgroundImage: `url(${effUrl})`, backgroundPosition: `${-rect(t.c, t.r).x}px ${-rect(t.c, t.r).y}px` }} /></span>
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
      {saved > 0 && SHEET_RE.test(name) && sheets.has(name) && (
        <fieldset className="chroma">
          <legend>Preview and icon pack of the saved sheet</legend>
          <div className="row">
            <label className="inline">preview size <input type="number" min={8} max={128} value={pvSize} style={{ width: 60 }} onChange={(e) => setPvSize(Math.max(8, Math.min(128, num(e.target.value))))} /> px</label>
            <span className="hint">dark and light background, each icon at its size and 3x enlarged, numbered in reading order</span>
          </div>
          <img className="pvimg" alt="legibility preview" src={`/api/sheets/${encodeURIComponent(name)}/preview.png?size=${pvSize}&t=${saved}`} />
          <div className="row">
            <label className="inline">sizes <input value={packSizes} style={{ width: 110 }} onChange={(e) => setPackSizes(e.target.value)} title="up to 6 sizes in px, separated by commas" /></label>
            <label className="inline">prefix <input value={packPrefix} style={{ width: 110 }} onChange={(e) => setPackPrefix(e.target.value)} /></label>
            <label className="inline">folder <input value={packDir} style={{ width: 170 }} onChange={(e) => setPackDir(e.target.value)} /></label>
            <label className="inline">.gfx <input value={packGfx} style={{ width: 110 }} onChange={(e) => setPackGfx(e.target.value)} /></label>
            <button onClick={async () => {
              setPackMsg(''); setErr('');
              try { const sizes = packSizes.split(',').map((x) => Number(x.trim())).filter((x) => x > 0); const r = await api.packSheet(name, { sizes, prefix: packPrefix, dir: packDir, gfxFile: packGfx }); setPackMsg(`Pack with ${r.count} icons (${r.written.length} files, preview.png) written to ${r.root}`); }
              catch (e) { setErr((e as Error).message); }
            }} title="a DDS per icon and size, plus the .gfx file; written to the editor out folder, not to the game">Make icon pack</button>
          </div>
          {packMsg && <p className="ok">{packMsg}</p>}
        </fieldset>
      )}
    </div>
  );
}
