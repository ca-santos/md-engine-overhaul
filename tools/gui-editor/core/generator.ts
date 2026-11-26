import { type Entry, type Block, S, B, serializeEntries, parse } from './clausewitz.ts';
import type { GuiNode, Pack, Screen } from './model.ts';
import type { Registry } from './registry.ts';
import { resolveSprite, type AssetSpec } from './sprites.ts';

export interface GenResult {
  gui: string;
  /** sprite name -> asset, for every generated (non-game) sprite used by the screen */
  assets: Map<string, AssetSpec>;
  errors: string[];
}

const QUOTED_KINDS = new Set(['string', 'text', 'sprite', 'font']);

function sizeBlock(w: number, h: number): Block {
  return B([{ k: 'width', v: S(w) }, { k: 'height', v: S(h) }]);
}

// The engine reads `size = { x y }` for buttonType and editBoxType (a { width height } block is "Malformed token: height" in error.log and the size is ignored);
// containers, dropdowns and grids use { width height }.
const XY_SIZE_KINDS = new Set(['buttonType', 'editBoxType']);
function sizeFor(key: string, blk: Block): Block {
  if (!XY_SIZE_KINDS.has(key) || blk.t !== 'b') return blk;
  const g = (n: string) => blk.e.find((x) => x.k === n)?.v;
  const w = g('width'), h = g('height');
  return w && h ? B([{ k: 'x', v: w }, { k: 'y', v: h }]) : blk;
}

export function nodeToEntry(node: GuiNode, screen: Screen, reg: Registry, res: GenResult): Entry {
  const cell = screen.grid.cell;
  const pack: Pack | undefined = reg.byId(node.type);
  if (!pack && node.type !== 'generic') {
    res.errors.push(`node '${node.name}': unknown component type '${node.type}'`);
  }
  const key = pack ? pack.guiType : node.guiKey ?? 'containerWindowType';

  if (pack?.emit?.template) return templateEntry(node, pack, screen, reg, res);

  const e: Entry[] = [];
  if (node.name) e.push({ k: 'name', v: S(node.name, true) });

  // exact pixels kept from a game file win over the cells; each of position/size is decided on its own
  if (node.raw?.position) e.push({ k: 'position', v: node.raw.position });
  else if (node.col !== undefined && node.row !== undefined) {
    e.push({ k: 'position', v: B([{ k: 'x', v: S(node.col * cell) }, { k: 'y', v: S(node.row * cell) }]) });
  }
  if (node.raw?.size) e.push({ k: 'size', v: sizeFor(key, node.raw.size) });
  else if (node.cols !== undefined && node.rows !== undefined && !node.raw?.position) {
    const mode = pack?.sizeMode ?? 'optional';
    if (mode === 'required' || mode === 'optional') e.push({ k: 'size', v: sizeFor(key, sizeBlock(node.cols * cell, node.rows * cell)) });
  }

  const props = { ...node.props };
  if (pack?.sizeMode === 'maxwh' && !node.offGrid && !node.raw?.size && node.cols !== undefined && node.rows !== undefined) {
    props.maxWidth = String(node.cols * cell);
    props.maxHeight = String(node.rows * cell);
  }
  for (const p of pack?.props ?? []) {
    let v = props[p.key];
    if (v === undefined) continue;
    if (p.kind === 'sprite' && v !== '') {
      const r = resolveSprite(v, screen.spritePrefix);
      if (r.asset) res.assets.set(r.name, r.asset);
      v = r.name;
    }
    e.push({ k: p.key, v: S(v, p.quote ?? QUOTED_KINDS.has(p.kind)) });
  }
  for (const x of node.extra) e.push(x);
  for (const c of node.children) e.push(nodeToEntry(c, screen, reg, res));
  return { k: key, v: B(e), ...(node.comment ? { c: node.comment } : {}) };
}

// Custom emitter. Placeholders: {{name}} {{x}} {{y}} {{width}} {{height}}
// {{props.<key>}} {{sprite.<key>}} (resolved sprite name) {{children}}
function templateEntry(node: GuiNode, pack: Pack, screen: Screen, reg: Registry, res: GenResult): Entry {
  const cell = screen.grid.cell;
  const kids = node.children.map((c) => nodeToEntry(c, screen, reg, res));
  const text = pack.emit!.template.replace(/\{\{\s*([a-zA-Z_.]+)\s*\}\}/g, (_m, name: string) => {
    if (name === 'name') return node.name;
    if (name === 'x') return String((node.col ?? 0) * cell);
    if (name === 'y') return String((node.row ?? 0) * cell);
    if (name === 'width') return String((node.cols ?? 0) * cell);
    if (name === 'height') return String((node.rows ?? 0) * cell);
    if (name === 'children') return serializeEntries(kids, 0);
    if (name.startsWith('props.')) return node.props[name.slice(6)] ?? '';
    if (name.startsWith('sprite.')) {
      const r = resolveSprite(node.props[name.slice(7)] ?? '', screen.spritePrefix);
      if (r.asset) res.assets.set(r.name, r.asset);
      return r.name;
    }
    res.errors.push(`template of '${pack.id}': unknown placeholder {{${name}}}`);
    return '';
  });
  try {
    const parsed = parse(text, `template:${pack.id}`, { strict: true });
    if (parsed.e.length !== 1) throw new Error('template must produce exactly one entry');
    return node.comment ? { ...parsed.e[0], c: node.comment } : parsed.e[0];
  } catch (err) {
    res.errors.push(`template of '${pack.id}': ${(err as Error).message}`);
    return { k: pack.guiType, v: B([]) };
  }
}

// Preview-only flags (hidden, sample text or sprite) are not game properties, but a .gui read back by the editor (Blocks tab, Import, another project) should look like the game, where a plugin hides or fills those
// elements. They are written as comment lines at the top of the file, one per flag: `# @preview <window>/<child>/... hidden=true` or `sample="..."`; the game ignores them and the importer reads them.
export function previewComments(screen: Screen): string {
  const out: string[] = [];
  const walk = (n: GuiNode, path: string): void => {
    const p = path ? `${path}/${n.name}` : n.name; const ok = n.name && !/[\s/]/.test(n.name);
    if (ok && n.hidden) out.push(`# @preview ${p} hidden=true`);
    if (ok && n.sample) out.push(`# @preview ${p} sample=${JSON.stringify(n.sample)}`);
    for (const c of n.children) walk(c, p);
  };
  for (const r of screen.roots) walk(r, '');
  return out.length ? out.join('\n') + '\n' : '';
}

export function generateGui(screen: Screen, reg: Registry): GenResult {
  const res: GenResult = { gui: '', assets: new Map(), errors: [] };
  const entries = screen.roots.map((r) => nodeToEntry(r, screen, reg, res));
  // an imported file that had no guiTypes at all (some mods ship empty .gui files) stays without one
  const hadNothing = !!screen.noGuiTypes && !entries.length && !screen.guiExtra.length;
  const root: Entry[] = [...(hadNothing ? [] : [{ k: 'guiTypes', v: B([...screen.guiExtra, ...entries]) }]), ...screen.fileExtra];
  res.gui = previewComments(screen) + serializeEntries(root, 0);
  return res;
}
