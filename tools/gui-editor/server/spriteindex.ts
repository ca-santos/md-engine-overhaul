import { readFileSync, existsSync } from 'node:fs';
import { join, relative } from 'node:path';
import { parseGfx, type SpriteDef } from '../core/gfx.ts';
import { walkFiles, imageSize } from './assets.ts';

export interface IndexedSprite extends SpriteDef { root: string; src: string; tw?: number; th?: number }

export class SpriteIndex {
  sprites = new Map<string, IndexedSprite>();
  errors: string[] = [];
  roots: string[];
  labels: string[];
  constructor(roots: string[], labels: string[] = []) { this.roots = roots; this.labels = labels; this.build(); }

  build(): void {
    this.sprites.clear();
    this.errors = [];
    for (const [ri, root] of this.roots.entries()) {              // later roots override earlier ones
      for (const f of walkFiles(join(root, 'interface'), '.gfx')) {
        const rel = relative(root, f);
        try {
          for (const d of parseGfx(readFileSync(f, 'utf8'), rel)) {
            const s: IndexedSprite = { ...d, root, src: this.labels[ri] ?? (ri === 0 ? 'Game' : 'Mod') };
            this.sprites.set(d.name, s);
          }
        } catch (e) { this.errors.push(`${rel}: ${(e as Error).message}`); }
      }
    }
    for (const s of this.sprites.values()) {
      if (!s.texture) continue;
      const p = this.resolveTexture(s.texture);
      const sz = p ? imageSize(p) : null;
      if (sz) { s.tw = sz.w; s.th = sz.h; }
    }
  }

  /** Highest priority root that has the file. The game also loads a texture whose .gfx names another
   *  extension (a .gfx saying .tga while only the .dds exists), so the other image extensions are tried. */
  resolveTexture(texture: string): string | null {
    const base = texture.replace(/\.[A-Za-z0-9]+$/, '');
    const candidates = [texture, ...['.dds', '.tga', '.png'].map((e) => base + e).filter((c) => c.toLowerCase() !== texture.toLowerCase())];
    for (const c of candidates) {
      for (let i = this.roots.length - 1; i >= 0; i--) {
        const p = join(this.roots[i], c);
        if (existsSync(p)) return p;
      }
    }
    return null;
  }
  has(name: string): boolean { return this.sprites.has(name); }
}
