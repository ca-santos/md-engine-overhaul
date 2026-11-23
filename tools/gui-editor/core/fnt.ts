// BMFont text format (.fnt) as used by the game's bitmap fonts (gfx/fonts).
export interface FontData {
  name: string;
  lineHeight: number;
  base: number;
  scaleW: number;
  scaleH: number;
  /** texture of each page, relative to the game root */
  pages: string[];
  /** char id -> [x, y, width, height, xoffset, yoffset, xadvance, page] */
  chars: Record<number, number[]>;
  /** "first,second" -> amount */
  kerning: Record<string, number>;
}

function kv(line: string): Record<string, string> {
  const out: Record<string, string> = {};
  for (const m of line.matchAll(/(\w+)=("[^"]*"|\S+)/g)) out[m[1]] = m[2].replace(/^"|"$/g, '');
  return out;
}

export function parseFnt(src: string, name: string, dir: string): FontData {
  const f: FontData = { name, lineHeight: 0, base: 0, scaleW: 0, scaleH: 0, pages: [], chars: {}, kerning: {} };
  for (const raw of src.split(/\r?\n/)) {
    const line = raw.trim();
    if (line.startsWith('common ')) {
      const o = kv(line);
      f.lineHeight = Number(o.lineHeight); f.base = Number(o.base); f.scaleW = Number(o.scaleW); f.scaleH = Number(o.scaleH);
    } else if (line.startsWith('page ')) {
      const o = kv(line);
      f.pages[Number(o.id)] = `${dir}/${o.file}`.replace(/^\/+/, '');
    } else if (line.startsWith('char ')) {
      const o = kv(line);
      f.chars[Number(o.id)] = [o.x, o.y, o.width, o.height, o.xoffset, o.yoffset, o.xadvance, o.page ?? '0'].map(Number);
    } else if (line.startsWith('kerning ')) {
      const o = kv(line);
      f.kerning[`${o.first},${o.second}`] = Number(o.amount);
    }
  }
  if (!f.lineHeight || !f.pages.length) throw new Error(`not a BMFont file: ${name}`);
  return f;
}

// ---- text layout (shared by the browser renderer and the tests) ----------------------------
export interface Glyph { x: number; y: number; w: number; h: number; dx: number; dy: number; page: number }

export type Align = 'left' | 'center' | 'right';

/** Lays text out like the game's text boxes: words wrap at maxWidth, lines are aligned inside it. */
export interface LayoutOptions { single?: boolean }

export function layoutText(font: FontData, text: string, maxWidth: number, align: Align, opts: LayoutOptions = {}): { glyphs: Glyph[]; width: number; height: number } {
  const adv = (code: number) => font.chars[code]?.[6] ?? font.chars[63]?.[6] ?? 0;
  const kern = (a: number, b: number) => font.kerning[`${a},${b}`] ?? 0;
  const widthOf = (s: string) => {
    let w = 0, prev = 0;
    for (const ch of s) { const c = ch.codePointAt(0)!; w += adv(c) + (prev ? kern(prev, c) : 0); prev = c; }
    return w;
  };
  const lines: string[] = [];
  if (opts.single) {
    // multiline = no: one line, cut with "..." when it does not fit the box
    let t = text.replace(/\n/g, ' ');
    if (maxWidth > 0 && widthOf(t) > maxWidth) {
      const dots = '...';
      while (t.length > 0 && widthOf(t + dots) > maxWidth) t = t.slice(0, -1);
      t = t.trimEnd() + dots;
    }
    lines.push(t);
  } else
  for (const para of text.split('\n')) {
    let cur = '';
    for (const word of para.split(' ')) {
      const trial = cur ? `${cur} ${word}` : word;
      if (cur && maxWidth > 0 && widthOf(trial) > maxWidth) { lines.push(cur); cur = word; } else cur = trial;
    }
    lines.push(cur);
  }
  const glyphs: Glyph[] = [];
  let widest = 0;
  lines.forEach((line, i) => {
    const lw = widthOf(line);
    widest = Math.max(widest, lw);
    const box = maxWidth > 0 ? maxWidth : lw;
    let x = align === 'center' ? (box - lw) / 2 : align === 'right' ? box - lw : 0;
    const y = i * font.lineHeight;
    let prev = 0;
    for (const ch of line) {
      const c = ch.codePointAt(0)!;
      const g = font.chars[c] ?? font.chars[63];
      if (prev) x += kern(prev, c);
      if (g && g[2] > 0 && g[3] > 0) glyphs.push({ x: g[0], y: g[1], w: g[2], h: g[3], dx: Math.round(x + g[4]), dy: y + g[5], page: g[7] });
      x += g ? g[6] : 0;
      prev = c;
    }
  });
  return { glyphs, width: widest, height: lines.length * font.lineHeight };
}
