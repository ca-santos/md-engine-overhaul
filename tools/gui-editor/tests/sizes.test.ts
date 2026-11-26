import { test } from 'node:test';
import assert from 'node:assert/strict';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadRegistry } from '../core/registry.ts';
import { generateGui } from '../core/generator.ts';
import { emptyScreen, type GuiNode } from '../core/model.ts';

const here = dirname(fileURLToPath(import.meta.url));
const reg = loadRegistry([{ dir: join(here, '../components/builtin'), source: 'builtin' }]);

// The engine reads `size = { x y }` for buttonType / editBoxType; `{ width height }` is "Malformed token: height" in error.log and the size is ignored.
test('buttons are generated with size { x y }, containers with { width height }', () => {
  const s = emptyScreen('t');
  const btn: GuiNode = { id: 'b1', type: 'button', name: 'b', props: { quadTextureSprite: 'GFX_mini_tooltip' }, extra: [], children: [], col: 1, row: 1, cols: 8, rows: 5 };
  const btnRaw: GuiNode = { id: 'b2', type: 'button', name: 'c', props: { quadTextureSprite: 'GFX_mini_tooltip' }, extra: [], children: [], offGrid: true, raw: { size: { t: 'b', e: [{ k: 'width', v: { t: 's', v: '28', q: false } }, { k: 'height', v: { t: 's', v: '32', q: false } }] } } };
  const box: GuiNode = { id: 'c1', type: 'container', name: 'w', props: {}, extra: [], children: [], col: 0, row: 0, cols: 4, rows: 4 };
  s.roots = [btn, btnRaw, box];
  const g = generateGui(s, reg).gui;
  assert.match(g, /name = "b"[\s\S]*?size = \{ x = 64 y = 40 \}/);
  assert.match(g, /name = "c"[\s\S]*?size = \{ x = 28 y = 32 \}/);
  assert.match(g, /name = "w"[\s\S]*?size = \{ width = 32 height = 32 \}/);
  assert.doesNotMatch(g, /buttonType = \{[^}]*size = \{ width/);
});
