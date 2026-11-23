import type { GuiNode, Screen } from './model.ts';
import type { Registry } from './registry.ts';
import { walk } from './tree.ts';
import { parseSpriteRef } from './sprites.ts';

export interface Issue { level: 'error' | 'warning'; nodeId?: string; message: string }

export interface ValidateContext {
  hasSprite?: (name: string) => boolean;
  hasFa?: (style: string, icon: string) => boolean;
  hasSheetTile?: (sheet: string, tile: string) => boolean;
}

const isInt = (n: unknown) => typeof n === 'number' && Number.isInteger(n);

export function validateScreen(screen: Screen, reg: Registry, ctx: ValidateContext = {}): Issue[] {
  const issues: Issue[] = [];
  const add = (level: Issue['level'], message: string, nodeId?: string) => issues.push({ level, message, nodeId });
  const names = new Map<string, GuiNode[]>();
  const siblingNames = new Map<string, GuiNode[]>();   // key: parent id + name

  if (!(screen.grid?.cell > 0) || !isInt(screen.grid.cell)) add('error', 'grid cell must be a positive integer');
  if (!screen.name) add('error', 'screen has no name');

  walk(screen.roots, (n, parent) => {
    const label = n.name || `(${n.type})`;
    const pack = reg.byId(n.type);
    if (!pack && n.type !== 'generic') add('error', `${label}: unknown component '${n.type}'`, n.id);
    if (!n.name) add('warning', `${label}: element has no name`, n.id);
    else {
      names.set(n.name, [...(names.get(n.name) ?? []), n]);
      const k = `${parent?.id ?? '#root'}\u0000${n.name}`;
      siblingNames.set(k, [...(siblingNames.get(k) ?? []), n]);
    }

    if (!n.offGrid) {
      for (const k of ['col', 'row', 'cols', 'rows'] as const) {
        const v = n[k];
        if (v !== undefined && !isInt(v)) add('error', `${label}: ${k} must be a whole number of cells (got ${v})`, n.id);
      }
      if ((n.cols !== undefined && n.cols <= 0) || (n.rows !== undefined && n.rows <= 0)) add('error', `${label}: size must be at least one cell`, n.id);
      // the game accepts elements without a size (it sizes them from their content), so this is only a hint
      if (pack?.sizeMode === 'required' && n.col !== undefined && (n.cols === undefined || n.rows === undefined)) add('warning', `${label}: ${pack.label} has no size`, n.id);
    }
    if (n.offGrid && !n.raw) add('error', `${label}: marked off-grid but has no original pixels`, n.id);
    if (n.children.length && pack && !pack.container) add('error', `${label}: ${pack.label} cannot hold children`, n.id);

    for (const p of pack?.props ?? []) {
      const v = n.props[p.key];
      if (v === undefined) continue;
      if (p.kind === 'sprite') {
        if (v === '') { add('warning', `${label}: ${p.key} is empty`, n.id); continue; }
        const ref = parseSpriteRef(v);
        if (!ref) { if (ctx.hasSprite && !ctx.hasSprite(v)) add('warning', `${label}: sprite '${v}' is not defined in the game or mods`, n.id); }
        else if (ref.kind === 'fa' && ctx.hasFa && !ctx.hasFa(ref.style, ref.icon)) add('error', `${label}: Font Awesome icon ${ref.style}/${ref.icon} not found`, n.id);
        else if (ref.kind === 'sheet' && ctx.hasSheetTile && !ctx.hasSheetTile(ref.sheet, ref.tile)) add('error', `${label}: sheet tile ${ref.sheet}/${ref.tile} not found`, n.id);
      }
      if (p.kind === 'enum' && p.options && !p.options.includes(v) && !p.options.map((o) => o.toLowerCase()).includes(v.toLowerCase())) {
        add('warning', `${label}: ${p.key} = '${v}' is not one of ${p.options.join(', ')}`, n.id);
      }
      if (p.kind === 'number' && !/^-?\d+(\.\d+)?$/.test(v)) add('warning', `${label}: ${p.key} = '${v}' is not a number`, n.id);
    }
  });

  // names the native code looks up
  const required = new Set(screen.requiredNames);
  walk(screen.roots, (n) => { if (n.required && n.name) required.add(n.name); });
  for (const name of required) {
    const found = names.get(name);
    if (!found) add('error', `required name '${name}' is missing (a plugin looks it up)`);
    else if (found.length > 1) add('error', `required name '${name}' appears ${found.length} times`, found[1].id);
  }
  // repeated names only matter between siblings (lookups happen inside a parent)
  for (const [k, list] of siblingNames) {
    const name = k.split('\u0000')[1];
    if (list.length > 1 && !required.has(name)) add('warning', `name '${name}' is used ${list.length} times in the same parent`, list[1].id);
  }
  return issues;
}
