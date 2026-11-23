import { readdirSync, readFileSync, existsSync, statSync } from 'node:fs';
import { join } from 'node:path';
import type { Pack, PropKind, SizeMode } from './model.ts';

const KINDS: PropKind[] = ['sprite', 'string', 'text', 'number', 'bool', 'enum', 'font', 'color'];
const SIZE_MODES: SizeMode[] = ['none', 'optional', 'required', 'maxwh'];

export class Registry {
  packs: Pack[] = [];
  errors: string[] = [];
  private byIdMap = new Map<string, Pack>();
  private byKey = new Map<string, Pack>();

  add(p: Pack, where: string): void {
    const err = validatePack(p);
    if (err) { this.errors.push(`${where}: ${err}`); return; }
    if (this.byIdMap.has(p.id)) { this.errors.push(`${where}: duplicate component id '${p.id}'`); return; }
    const k = p.guiType.toLowerCase();
    if (this.byKey.has(k)) { this.errors.push(`${where}: guiType '${p.guiType}' already used by '${this.byKey.get(k)!.id}'`); return; }
    this.packs.push(p);
    this.byIdMap.set(p.id, p);
    this.byKey.set(k, p);
  }
  byId(id: string): Pack | undefined { return this.byIdMap.get(id); }
  byGuiKey(key: string | null): Pack | undefined { return key ? this.byKey.get(key.toLowerCase()) : undefined; }
  hasGuiKey(key: string | null): boolean { return !!key && this.byKey.has(key.toLowerCase()); }
  nodeKeys(): Set<string> { return new Set(this.byKey.keys()); }
}

export function validatePack(p: any): string | null {
  if (!p || typeof p !== 'object') return 'not an object';
  if (typeof p.id !== 'string' || !/^[a-z][a-z0-9_-]*$/.test(p.id)) return `bad id '${p.id}'`;
  if (typeof p.label !== 'string') return 'missing label';
  if (typeof p.guiType !== 'string' || !p.guiType) return 'missing guiType';
  if (!SIZE_MODES.includes(p.sizeMode)) return `bad sizeMode '${p.sizeMode}'`;
  if (p.resizeBy !== undefined && p.resizeBy !== 'scale') return `bad resizeBy '${p.resizeBy}'`;
  if (!Array.isArray(p.props)) return 'props must be an array';
  const seen = new Set<string>();
  for (const pr of p.props) {
    if (!pr || typeof pr.key !== 'string') return 'prop without key';
    if (!KINDS.includes(pr.kind)) return `prop '${pr.key}': bad kind '${pr.kind}'`;
    if (pr.kind === 'enum' && !Array.isArray(pr.options)) return `prop '${pr.key}': enum needs options`;
    const lk = pr.key.toLowerCase();
    if (seen.has(lk)) return `duplicate prop '${pr.key}'`;
    seen.add(lk);
  }
  if (p.emit && typeof p.emit.template !== 'string') return 'emit.template must be a string';
  if (p.presets !== undefined && (!Array.isArray(p.presets) || p.presets.some((x: any) => !x || typeof x.label !== 'string' || typeof x.props !== 'object' || (x.extra !== undefined && typeof x.extra !== 'string')))) return 'presets must be [{label, props}]';
  if (p.previewSize !== undefined && !(p.previewSize.cols > 0 && p.previewSize.rows > 0)) return 'previewSize needs positive cols and rows';
  return null;
}

// A pack failing validation is skipped with an error; the editor still starts.
export function loadRegistry(dirs: { dir: string; source: 'builtin' | 'user' }[]): Registry {
  const reg = new Registry();
  for (const { dir, source } of dirs) {
    if (!existsSync(dir)) continue;
    for (const name of readdirSync(dir).sort()) {
      const folder = join(dir, name);
      if (!statSync(folder).isDirectory()) continue;
      const file = join(folder, 'component.json');
      if (!existsSync(file)) continue;
      try {
        const pack = JSON.parse(readFileSync(file, 'utf8')) as Pack;
        pack.source = source;
        reg.add(pack, file);
      } catch (e) {
        reg.errors.push(`${file}: ${(e as Error).message}`);
      }
    }
  }
  return reg;
}
