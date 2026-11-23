// Sprite references used in props:
//   GFX_xxx                  a sprite defined by the game or another mod
//   fa:<style>/<icon>[#hex]  Font Awesome Free icon, rasterised at export
//   sheet:<sheet>/<tile>     a named tile of an imported sprite sheet
export type AssetSpec =
  | { kind: 'fa'; style: string; icon: string; tint: string }
  | { kind: 'sheet'; sheet: string; tile: string };

export interface ResolvedSprite { name: string; asset?: AssetSpec }

const clean = (s: string) => s.replace(/[^A-Za-z0-9]+/g, '_').replace(/^_+|_+$/g, '');

export function parseSpriteRef(ref: string): AssetSpec | null {
  let m = /^fa:([a-z]+)\/([a-z0-9-]+)(?:#([0-9a-fA-F]{6}))?$/.exec(ref);
  if (m) return { kind: 'fa', style: m[1], icon: m[2], tint: (m[3] ?? 'ffffff').toLowerCase() };
  m = /^sheet:([^/]+)\/(.+)$/.exec(ref);
  if (m) return { kind: 'sheet', sheet: m[1], tile: m[2] };
  return null;
}

export function resolveSprite(ref: string, prefix: string): ResolvedSprite {
  const a = parseSpriteRef(ref);
  if (!a) return { name: ref };
  if (a.kind === 'fa') {
    const tint = a.tint === 'ffffff' ? '' : `_${a.tint}`;
    return { name: `${prefix}fa_${clean(a.style)}_${clean(a.icon)}${tint}`, asset: a };
  }
  return { name: `${prefix}${clean(a.sheet)}_${clean(a.tile)}`, asset: a };
}

// File name (without extension) of the texture generated for an asset.
export function textureBase(name: string, prefix: string): string {
  return name.startsWith(prefix) ? name.slice(prefix.length) : name;
}
