import { test } from 'node:test';
import assert from 'node:assert/strict';
import { parse } from '../core/clausewitz.ts';
import { loadRegistry } from '../core/registry.ts';
import { importGui } from '../core/importer.ts';
import { computeBoxes, spriteView, type Lookups } from '../web/src/layout.ts';
import { parseGfx } from '../core/gfx.ts';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { mkdtempSync, mkdirSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { SpriteIndex } from '../server/spriteindex.ts';

const here = dirname(fileURLToPath(import.meta.url));
const reg = loadRegistry([{ dir: join(here, '../components/builtin'), source: 'builtin' }]);
const L = (sprites = new Map()): Lookups => ({ sprites, sheets: new Map(), packs: new Map(reg.packs.map((p) => [p.id, p])), sheetVersion: 0 });

test('size = { x y } is read like { width height }', () => {
  const s = importGui('guiTypes = { containerWindowType = { name = "w" size = { width = 240 height = 450 } buttonType = { name = "b" position = { x = 18 y = 96 } size = { x = 26 y = 18 } } } }', { file: 't.gui', cell: 8, registry: reg });
  const boxes = computeBoxes(s.roots[0], s, L());
  const b = s.roots[0].children[0];
  assert.deepEqual([boxes.get(b.id)!.w, boxes.get(b.id)!.h], [26, 18]);
});

test('orientation anchors the element to the parent edge', () => {
  const s = importGui('guiTypes = { containerWindowType = { name = "w" size = { width = 240 height = 450 } buttonType = { name = "close" position = { x = -35 y = 7 } size = { width = 28 height = 28 } Orientation = "UPPER_RIGHT" } } }', { file: 't.gui', cell: 8, registry: reg });
  const box = computeBoxes(s.roots[0], s, L()).get(s.roots[0].children[0].id)!;
  assert.deepEqual([box.x, box.y], [205, 7]);      // 240 - 35 from the left edge, inside the window
});

test('cornered tile corners are rescaled when the texture differs from the sprite size', () => {
  const [def] = parseGfx('spriteTypes = { corneredTileSpriteType = { name = "GFX_t" size = { x = 32 y = 32 } texturefile = "t.dds" borderSize = { x = 12 y = 12 } tilingCenter = yes } }', 'x.gfx');
  assert.equal(def.tilingCenter, true);
  // the shape /api/sprites returns
  const sprites = new Map([['GFX_t', { name: def.name, kind: def.kind, texture: def.texture, size: def.size, border: def.border, tiling: def.tilingCenter, tw: 26, th: 26 }]]);
  const v = spriteView('GFX_t', L(sprites))!;
  assert.deepEqual(v.border, { w: 12, h: 12 });
  assert.deepEqual(v.slice, { w: 10, h: 10 });      // 12 * 26 / 32 texture pixels
  assert.equal(v.tile, true);
});

test('a .gfx naming a missing .tga still finds the .dds next to it', () => {
  const root = mkdtempSync(join(tmpdir(), 'nfe-tex-'));
  mkdirSync(join(root, 'interface'), { recursive: true });
  mkdirSync(join(root, 'gfx/interface'), { recursive: true });
  writeFileSync(join(root, 'interface/a.gfx'), 'spriteTypes = { spriteType = { name = "GFX_a" texturefile = "gfx/interface/a.tga" } }');
  const png = Buffer.alloc(24); png.write('\x89PNG', 0, 'latin1'); png.writeUInt32BE(30, 16); png.writeUInt32BE(12, 20);
  writeFileSync(join(root, 'gfx/interface/a.png'), png);
  const idx = new SpriteIndex([root]);
  assert.equal(idx.resolveTexture('gfx/interface/a.tga'), join(root, 'gfx/interface/a.png'));
  assert.equal(idx.sprites.get('GFX_a')?.tw, 30);
  void parse;
});
