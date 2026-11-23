// Minimal Clausewitz script parser/serializer for .gui and .gfx files.
// Comments are dropped on parse (documented limitation). Keys keep their original case.

export type Scalar = { t: 's'; v: string; q: boolean };
export type Block = { t: 'b'; e: Entry[] };
export type Value = Scalar | Block;
// k === null is a bare value inside a block (list item).
export type Entry = { k: string | null; v: Value; c?: string };   // c: comment written above the entry (never parsed back)

type Tok = { k: 'str' | 'bare' | 'open' | 'close' | 'eq'; v: string; pos: number };

export class ParseError extends Error {}

function tokenize(src: string): Tok[] {
  const out: Tok[] = [];
  let i = 0;
  const n = src.length;
  if (src.charCodeAt(0) === 0xfeff) i = 1;
  while (i < n) {
    const c = src[i];
    if (c === ' ' || c === '\t' || c === '\r' || c === '\n') { i++; continue; }
    if (c === '#') { while (i < n && src[i] !== '\n') i++; continue; }
    if (c === '{') { out.push({ k: 'open', v: c, pos: i }); i++; continue; }
    if (c === '}') { out.push({ k: 'close', v: c, pos: i }); i++; continue; }
    if (c === '=') { out.push({ k: 'eq', v: c, pos: i }); i++; continue; }
    if (c === '"') {
      let j = i + 1;
      let s = '';
      while (j < n && src[j] !== '"') {
        if (src[j] === '\\' && j + 1 < n) { s += src[j + 1]; j += 2; continue; }
        s += src[j++];
      }
      out.push({ k: 'str', v: s, pos: i });
      i = j + 1;
      continue;
    }
    let j = i;
    while (j < n && !' \t\r\n{}=#"'.includes(src[j])) j++;
    if (j === i) { j = i + 1; } // stray character, consume it
    out.push({ k: 'bare', v: src.slice(i, j), pos: i });
    i = j;
  }
  return out;
}

export type ParseOptions = { strict?: boolean; warnings?: string[] };

// The game tolerates a missing closing brace at end of file (several vanilla files
// have one). Lenient mode closes the open blocks and records a warning.
export function parse(src: string, file = '<input>', opts: ParseOptions = {}): Block {
  const toks = tokenize(src);
  let p = 0;
  const fail = (msg: string, t?: Tok): never => {
    const pos = t ? t.pos : src.length;
    const line = src.slice(0, pos).split('\n').length;
    throw new ParseError(`${file}:${line}: ${msg}`);
  };
  const parseValue = (): Value => {
    const t = toks[p];
    if (!t) return fail('unexpected end of file');
    if (t.k === 'open') { p++; return parseBlock(true); }
    if (t.k === 'str') { p++; return { t: 's', v: t.v, q: true }; }
    if (t.k === 'bare') { p++; return { t: 's', v: t.v, q: false }; }
    return fail(`unexpected token '${t.v}'`, t);
  };
  const parseBlock = (nested: boolean): Block => {
    const e: Entry[] = [];
    for (;;) {
      const t = toks[p];
      if (!t) {
        if (nested) {
          if (opts.strict) fail('missing }');
          opts.warnings?.push(`${file}: missing } at end of file (closed automatically)`);
        }
        return { t: 'b', e };
      }
      if (t.k === 'close') {
        if (!nested) fail('unexpected }', t);
        p++;
        return { t: 'b', e };
      }
      if (t.k === 'open') { p++; e.push({ k: null, v: parseBlock(true) }); continue; }
      if (t.k === 'eq') fail("unexpected '='", t);
      p++;
      const next = toks[p];
      if (next && next.k === 'eq') {
        p++;
        e.push({ k: t.v, v: parseValue() });
      } else if (next && next.k === 'open' && t.k === 'bare') {
        p++;
        e.push({ k: t.v, v: parseBlock(true) });
      } else {
        e.push({ k: null, v: { t: 's', v: t.v, q: t.k === 'str' } });
      }
    }
  };
  return parseBlock(false);
}

const NEEDS_QUOTE = /[\s{}=#"]|^$/;
export function scalarText(s: Scalar, forceQuote = false): string {
  if (s.q || forceQuote || NEEDS_QUOTE.test(s.v)) return `"${s.v.replace(/\\/g, '\\\\').replace(/"/g, '\\"')}"`;
  return s.v;
}

function isInline(b: Block): boolean {
  return b.e.length <= 4 && b.e.every((x) => x.v.t === 's');
}

export function serializeEntries(entries: Entry[], depth = 0): string {
  const pad = '\t'.repeat(depth);
  let out = '';
  for (const en of entries) {
    if (en.c) for (const line of en.c.split(/\r?\n/)) out += `${pad}# ${line}`.trimEnd() + '\n';
    const key = en.k === null ? '' : `${en.k} = `;
    if (en.v.t === 's') {
      out += `${pad}${key}${scalarText(en.v)}\n`;
    } else if (en.v.e.length === 0) {
      out += `${pad}${key}{ }\n`;
    } else if (isInline(en.v)) {
      const inner = en.v.e.map((x) => (x.k === null ? '' : `${x.k} = `) + scalarText(x.v as Scalar)).join(' ');
      out += `${pad}${key}{ ${inner} }\n`;
    } else {
      out += `${pad}${key}{\n${serializeEntries(en.v.e, depth + 1)}${pad}}\n`;
    }
  }
  return out;
}

export function serialize(root: Block): string {
  return serializeEntries(root.e, 0);
}

// ---- helpers --------------------------------------------------------------

export const lc = (s: string | null) => (s ?? '').toLowerCase();

export function find(b: Block, key: string): Entry | undefined {
  const k = key.toLowerCase();
  return b.e.find((x) => lc(x.k) === k);
}
export function findAll(b: Block, key: string): Entry[] {
  const k = key.toLowerCase();
  return b.e.filter((x) => lc(x.k) === k);
}
export function scalarOf(b: Block, key: string): string | undefined {
  const e = find(b, key);
  return e && e.v.t === 's' ? e.v.v : undefined;
}
export const S = (v: string | number, q = false): Scalar => ({ t: 's', v: String(v), q });
export const B = (e: Entry[]): Block => ({ t: 'b', e });

// ---- canonical form for round-trip comparison ------------------------------
// Keys are compared case-insensitively, quotes are ignored, comments are gone.
// `orderedKeys` entries keep their relative order (children); other entries are
// sorted by key so that property order does not matter.
export function canonical(b: Block, orderedKeys: Set<string>): unknown {
  const items = b.e.map((en, idx) => ({ en, idx }));
  const norm = ({ en }: { en: Entry; idx: number }) => {
    const key = lc(en.k);
    if (en.v.t === 's') return [key, en.v.v];
    return [key, canonical(en.v, orderedKeys)];
  };
  const ordered = items.filter(({ en }) => orderedKeys.has(lc(en.k))).map(norm);
  const rest = items
    .filter(({ en }) => !orderedKeys.has(lc(en.k)))
    .map(norm)
    .sort((a, b) => (JSON.stringify(a) < JSON.stringify(b) ? -1 : 1));
  return { ordered, rest };
}
