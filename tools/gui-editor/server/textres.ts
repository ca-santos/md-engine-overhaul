import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';
import { parseFnt, type FontData } from '../core/fnt.ts';
import { parseLoc } from '../core/loc.ts';
import { walkFiles } from './assets.ts';

const FONT_NAME = /^[A-Za-z0-9_.-]{1,60}$/;

export class TextResources {
  roots: string[];
  private fonts = new Map<string, FontData | null>();
  private loc: Map<string, string> | null = null;
  constructor(roots: string[]) { this.roots = roots; }

  reset(): void { this.fonts.clear(); this.loc = null; }

  font(name: string): FontData | null {
    if (!FONT_NAME.test(name)) return null;
    const key = name.toLowerCase();
    if (this.fonts.has(key)) return this.fonts.get(key)!;
    let data: FontData | null = null;
    for (let i = this.roots.length - 1; i >= 0 && !data; i--) {
      const dir = join(this.roots[i], 'gfx', 'fonts');
      if (!existsSync(dir)) continue;
      const file = readdirSync(dir).find((f) => f.toLowerCase() === `${key}.fnt`);
      if (!file) continue;
      try { data = parseFnt(readFileSync(join(dir, file), 'utf8'), name, 'gfx/fonts'); } catch { data = null; }
    }
    if (data) data.pages = data.pages.map((p) => this.findPage(p, name));
    this.fonts.set(key, data);
    return data;
  }

  /** A .fnt may name a page that is not on disk (hoi_18mbs.fnt says hoi_18mbs_0.dds, the file is hoi_18mbs.dds):
   *  try other extensions, then the font's own name. */
  private findPage(page: string, fontName: string): string {
    const base = page.replace(/\.[A-Za-z0-9]+$/, '');
    const candidates = [page, ...['.dds', '.tga', '.png'].map((e) => base + e), ...['.dds', '.tga', '.png'].map((e) => `gfx/fonts/${fontName}${e}`)];
    for (const c of candidates) for (let i = this.roots.length - 1; i >= 0; i--) if (existsSync(join(this.roots[i], c))) return c;
    return page;
  }

  /** English strings of the game and the mods; later roots override earlier ones. */
  private load(): Map<string, string> {
    const all = new Map<string, string>();
    for (const root of this.roots) {
      for (const f of walkFiles(join(root, 'localisation'), '.yml')) {
        let m: Map<string, string> | null = null;
        try { m = parseLoc(readFileSync(f, 'utf8')); } catch { m = null; }
        if (m) for (const [k, v] of m) all.set(k, v);
      }
    }
    return all;
  }

  lookup(keys: string[]): Record<string, string | null> {
    this.loc ??= this.load();
    const out: Record<string, string | null> = {};
    for (const k of keys.slice(0, 2000)) out[k] = this.loc.get(k) ?? null;
    return out;
  }
  get locSize(): number { return this.loc?.size ?? 0; }
}
