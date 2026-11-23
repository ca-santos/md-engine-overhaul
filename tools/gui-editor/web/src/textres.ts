// Fonts and texts of the game, loaded on demand so the preview draws text like the game does.
import { useSyncExternalStore } from 'react';
import type { FontData } from '../../core/fnt.ts';
import { displayLoc } from '../../core/loc.ts';
import { textureUrl } from './api.ts';

let version = 0;
const listeners = new Set<() => void>();
const bump = () => { version++; listeners.forEach((l) => l()); };
export function useTextRes(): number {
  return useSyncExternalStore((cb) => { listeners.add(cb); return () => listeners.delete(cb); }, () => version);
}

// ---- localisation ----
const loc = new Map<string, string | null>();
const wanted = new Set<string>();
let timer: ReturnType<typeof setTimeout> | null = null;

function flush() {
  timer = null;
  const keys = [...wanted];
  wanted.clear();
  fetch('/api/loc', { method: 'POST', headers: { 'content-type': 'application/json' }, body: JSON.stringify({ keys }) })
    .then((r) => r.json())
    .then((m: Record<string, string | null>) => { for (const k of keys) loc.set(k, m[k] ?? null); bump(); })
    .catch(() => { for (const k of keys) loc.set(k, null); bump(); });
}

const KEY = /^[A-Za-z0-9_.'-]+$/;

/** The text the game would show for a text property (a localisation key, or literal text). */
export function resolveText(raw: string | undefined, sample: string | undefined): string {
  if (sample) return displayLoc(sample);
  if (!raw) return '';
  if (!KEY.test(raw)) return displayLoc(raw);
  if (!loc.has(raw)) {
    loc.set(raw, undefined as unknown as null);          // marks "requested"
    wanted.add(raw);
    timer ??= setTimeout(flush, 0);
    return raw;
  }
  const v = loc.get(raw);
  return typeof v === 'string' ? displayLoc(v) : raw;
}

// ---- fonts ----
export interface LoadedFont { data: FontData; atlas: HTMLImageElement[] }
const fonts = new Map<string, LoadedFont | null | 'loading'>();

export function getFont(name: string | undefined): LoadedFont | null | 'loading' {
  if (!name) return null;
  const hit = fonts.get(name);
  if (hit !== undefined) return hit;
  fonts.set(name, 'loading');
  fetch(`/api/font/${encodeURIComponent(name)}`)
    .then((r) => (r.ok ? (r.json() as Promise<FontData>) : null))
    .then((data) => {
      if (!data) { fonts.set(name, null); bump(); return; }
      let left = data.pages.length;
      const atlas = data.pages.map((p) => {
        const img = new Image();
        const done = () => { if (--left === 0) { fonts.set(name, { data, atlas }); bump(); } };
        img.onload = done;
        img.onerror = () => { fonts.set(name, null); bump(); };
        img.src = textureUrl(p);
        return img;
      });
    })
    .catch(() => { fonts.set(name, null); bump(); });
  return 'loading';
}
