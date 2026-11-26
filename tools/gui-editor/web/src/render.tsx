import { useEffect, useMemo, useRef, useState, type ReactElement } from 'react';
import type { GuiNode, Screen } from '../../core/model.ts';
import { backgroundInfo, computeBoxes, spriteRefOf, spriteView, type Lookups } from './layout.ts';
import { getState } from './store.ts';
import { layoutText, type Align } from '../../core/fnt.ts';
import { getFont, resolveText, useTextRes } from './textres.ts';

export function SpriteBox({ ref_, frame, L, scale = 1, fit }: { ref_: string; frame: number; L: Lookups; scale?: number; fit?: { w: number; h: number } }) {
  const sv = spriteView(ref_, L);
  if (!sv) return <div className="missing" title={`${ref_} (texture not found)`}>{ref_.replace(/^GFX_/, '')}</div>;
  if (sv.mask) return <div className="glyph" style={{ width: '100%', height: '100%', maskImage: `url(${sv.url})`, WebkitMaskImage: `url(${sv.url})`, backgroundColor: sv.tint }} />;
  if (sv.border) {
    const b = sv.border, sl = sv.slice ?? b;
    const bw = fit?.w, bh = fit?.h;
    // corners never exceed half the element, so a small button keeps its exact size
    const cw = bw ? Math.min(b.w, bw / 2) : b.w, ch = bh ? Math.min(b.h, bh / 2) : b.h;
    return <div className="nine" style={{ borderStyle: 'solid', borderWidth: `${ch}px ${cw}px`, borderImage: `url(${sv.url}) ${sl.h} ${sl.w} fill / ${ch}px ${cw}px ${sv.tile ? 'round' : 'stretch'}`, width: bw ?? '100%', height: bh ?? '100%', boxSizing: 'border-box' }} />;
  }
  if (sv.stretch) return <div className="spr" style={{ width: sv.w * scale, height: sv.h * scale, backgroundImage: `url(${sv.url})`, backgroundSize: '100% 100%' }} />;
  const f = Math.min(Math.max(frame, 1), sv.frames) - 1;
  // an element with an explicit size stretches its sprite to it (quadTextureSprite, button size)
  const fw = fit ? fit.w : sv.w * scale, fh = fit ? fit.h : sv.h * scale;
  return <div className="spr" style={{ width: fw, height: fh, backgroundImage: `url(${sv.url})`, backgroundSize: `${fw * sv.frames}px ${fh}px`, backgroundPosition: `${-f * fw}px 0` }} />;
}

// Text drawn with the game's own bitmap font, glyph by glyph.
export type VAlign = 'top' | 'middle' | 'bottom';
export function BitmapText({ text, font, w, h, align = 'left', valign = 'top', single = false }: { text: string; font: string | undefined; w: number; h: number; align?: Align; valign?: VAlign; single?: boolean }) {
  useTextRes();
  const ref = useRef<HTMLCanvasElement>(null);
  const f = getFont(font);
  const loaded = f && f !== 'loading' ? f : null;
  useEffect(() => {
    const c = ref.current;
    if (!c || !loaded) return;
    const ctx = c.getContext('2d')!;
    ctx.clearRect(0, 0, c.width, c.height);
    ctx.imageSmoothingEnabled = false;
    const lay = layoutText(loaded.data, text, w, align, { single });
    const top = valign === 'middle' ? Math.round((h - lay.height) / 2) : valign === 'bottom' ? h - lay.height : 0;
    for (const g of lay.glyphs) ctx.drawImage(loaded.atlas[g.page] ?? loaded.atlas[0], g.x, g.y, g.w, g.h, g.dx, top + g.dy, g.w, g.h);
  }, [loaded, text, w, h, align, valign, single]);
  if (!loaded) {
    const px = Number(/(\d+)/.exec(font ?? '')?.[1]) || 14;
    return <div className="txt" style={{ fontSize: Math.min(px, 40), textAlign: align, width: w, height: h, display: valign !== 'top' ? 'grid' : undefined, alignContent: valign === 'middle' ? 'center' : valign === 'bottom' ? 'end' : undefined }}>{text}</div>;
  }
  return <canvas ref={ref} width={Math.max(1, Math.ceil(w))} height={Math.max(1, Math.ceil(h))} className="bmtext" style={{ width: w, height: h }} />;
}

const valignOf = (v: string | undefined, dflt: VAlign): VAlign => { const x = (v ?? '').toLowerCase(); return x === 'top' ? 'top' : x === 'bottom' ? 'bottom' : x === 'center' || x === 'middle' ? 'middle' : dflt; };
const alignOf = (fmt: string | undefined): Align => { const f = (fmt ?? 'left').toLowerCase(); return f === 'center' || f === 'centre' ? 'center' : f === 'right' ? 'right' : 'left'; };
// Natural size of a sprite (only needed to size border sprites exactly); undefined for plain sprites.
function natural(ref: string, L: Lookups, scale: number, onlyBorder = false): { w: number; h: number } | undefined {
  const sv = spriteView(ref, L);
  if (!sv || (onlyBorder && !sv.border)) return undefined;
  return { w: sv.w * scale, h: sv.h * scale };
}

const yes = (v: string | undefined) => (v ?? '').toLowerCase() === 'yes';

// What an element looks like on the stage. Components without a (known) sprite get a drawn stand-in
// so every component always shows something.
export function NodeBody({ n, w, h, L }: { n: GuiNode; w: number; h: number; L: Lookups }): ReactElement | null {
  useTextRes();                       // texts arrive after the first draw: draw again when they do
  const single = (n.props.multiline ?? '').toLowerCase() === 'no';
  const pack = L.packs.get(n.type);
  const ref = spriteRefOf(n, pack);
  const frame = Number(n.props.frame) || 1;
  const scale = Number(n.props.scale) || 1;
  const font = n.props.buttonFont ?? n.props.font;
  const label = resolveText(n.props.buttonText ?? n.props.text, n.sample);
  const explicit = (n.cols !== undefined && n.rows !== undefined) || !!n.raw?.size;
  const fit = explicit ? { w, h } : undefined;

  switch (n.type) {
    case 'text':
      return <BitmapText text={resolveText(n.props.text, n.sample)} font={font} w={w} h={h} align={alignOf(n.props.format)} valign={valignOf(n.props.vertical_alignment, 'top')} single={single} />;
    case 'editbox':
      return <div className="fb-edit"><BitmapText text={resolveText(n.props.text, n.sample)} font={font} w={Math.max(1, w - 8)} h={h} align={alignOf(n.props.format)} valign="middle" /><i className="caret-bar" /></div>;
    case 'scrollbar':
      return <div className={`fb-scroll ${yes(n.props.horizontal) ? 'h' : 'v'}`}><i /></div>;
    case 'listbox':
      return <div className="fb-list" />;
    case 'gridbox':
      return <div className="gridbox" />;
    case 'icon': {
      // preview only: `sample` can name another sprite (an icon whose sprite a plugin sets at run time)
      const iref = n.sample && n.sample.startsWith('GFX_') ? spriteRefOf({ ...n, props: { ...n.props, spriteType: n.sample } }, pack) ?? ref : ref;
      return iref ? <SpriteBox ref_={iref} frame={frame} L={L} scale={scale} fit={natural(iref, L, scale, true)} />
        : <div className="fb-icon" title="no sprite yet">▣</div>;
    }
    case 'button':
      return (
        <>
          {ref ? <SpriteBox ref_={ref} frame={frame} L={L} scale={scale} fit={fit ?? natural(ref, L, scale)} /> : <div className="fb-button" />}
          {label && <div className="btn-txt"><BitmapText text={label} font={font} w={w} h={h} align={alignOf(n.props.format ?? 'center')} valign={valignOf(n.props.vertical_alignment, 'middle')} /></div>}
        </>
      );
    case 'dropdown': {
      // stand-in for the closed header, as in the Division Designer: the game's generic background, the selected text at x 25, and the expand arrow
      // 9 px from the right edge and 4 px from the top (expandButton position = { x = -9 y = 4 }, Orientation UPPER_RIGHT). The sprites are named directly:
      // the pack has no sprite property, so spriteRefOf() would return nothing (the earlier stand-in drew neither the background nor the arrow).
      const bgRef = 'GFX_generic_background';
      const exRef = 'GFX_expand_button';
      return (
        <>
          <SpriteBox ref_={bgRef} frame={1} L={L} fit={{ w, h }} />
          <div className="btn-txt" style={{ left: 25, right: 'auto', width: Math.max(1, w - 25 - 30) }}><BitmapText text={resolveText(n.sample ?? 'Selected option', n.sample)} font="hoi_18mbs" w={Math.max(1, w - 25 - 30)} h={h} align="left" valign="middle" /></div>
          <div style={{ position: 'absolute', right: 9, top: 4 }}><SpriteBox ref_={exRef} frame={1} L={L} fit={natural(exRef, L, 1)} /></div>
        </>
      );
    }
    case 'checkbox':
      return (
        <>
          {ref ? <SpriteBox ref_={ref} frame={frame} L={L} scale={scale} fit={fit ?? natural(ref, L, scale)} /> : <div className="fb-check"><b>✓</b></div>}
          {label && <div className="btn-txt" style={{ left: w + 4, right: 'auto', width: 'max-content' }}><BitmapText text={label} font={font} w={200} h={h} align={alignOf(n.props.format)} valign="middle" /></div>}
        </>
      );
    default: {
      const bgi = backgroundInfo(n);
      if (bgi) {
        // The game draws a plain `spriteType` background at the size of its texture (the Division Designer art is 1200x720 inside a 1200x820 window);
        // `quadTextureSprite` and cornered-tile sprites are stretched to the element.
        const sv = spriteView(bgi.ref, L);
        const plain = !!sv && !bgi.quad && !sv.border && !sv.tile && !sv.stretch;
        return <div className={`bg ${plain ? 'plain' : ''}`}><SpriteBox ref_={bgi.ref} frame={1} L={L} fit={plain && sv ? { w: sv.w, h: sv.h } : { w, h }} /></div>;
      }
      if (n.type === 'generic' && n.children.length === 0) return <div className="missing">{n.guiKey}</div>;
      return null;
    }
  }
}

// ---- static (non interactive) rendering, used for miniatures ----------------------------
export function StaticTree({ root, screen, L, budget = 700 }: { root: GuiNode; screen: Screen; L: Lookups; budget?: number }) {
  const boxes = useMemo(() => computeBoxes(root, screen, L), [root, screen, L]);
  let left = budget;
  const draw = (n: GuiNode): ReactElement | null => {
    const b = boxes.get(n.id);
    if (!b || n.hidden || left-- <= 0) return null;
    return (
      <div key={n.id} className={`node t-${n.type}`} style={{ left: b.x, top: b.y, width: Math.max(b.w, 1), height: Math.max(b.h, 1) }}>
        <NodeBody n={n} w={b.w} h={b.h} L={L} />
        {n.children.map(draw)}
      </div>
    );
  };
  return <>{draw(root)}</>;
}

export function boxOfRoot(root: GuiNode, screen: Screen, L: Lookups) {
  return computeBoxes(root, screen, L).get(root.id)!;
}

/** Miniature of a window, scaled to fit. */
export function NodePreview({ root, screen, maxW, maxH, L }: { root: GuiNode; screen: Screen; maxW: number; maxH: number; L: Lookups }) {
  const rb = useMemo(() => boxOfRoot(root, screen, L), [root, screen, L]);
  const sc = Math.max(0.03, Math.min(maxW / Math.max(rb.w, 1), maxH / Math.max(rb.h, 1), 1));
  return (
    <div className="prev" style={{ width: Math.max(2, rb.w * sc), height: Math.max(2, rb.h * sc) }}>
      <div className="prev-inner" style={{ width: rb.w, height: rb.h, transform: `scale(${sc})` }}>
        <StaticTree root={root} screen={screen} L={L} />
      </div>
    </div>
  );
}

/** True once the element has been on screen; keeps true afterwards (lazy rendering of long lists). */
export function useSeen<T extends Element>(): [React.RefObject<T | null>, boolean] {
  const ref = useRef<T | null>(null);
  const [seen, setSeen] = useState(false);
  useEffect(() => {
    if (seen || !ref.current) return;
    const io = new IntersectionObserver((es) => { if (es.some((e) => e.isIntersecting)) { setSeen(true); io.disconnect(); } }, { rootMargin: '120px' });
    io.observe(ref.current);
    return () => io.disconnect();
  }, [seen]);
  return [ref, seen];
}
void getState;
