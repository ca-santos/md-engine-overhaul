import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, mkdirSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadRegistry } from '../core/registry.ts';
import { generateGui } from '../core/generator.ts';
import { parse, serialize } from '../core/clausewitz.ts';
import { importGui } from '../core/importer.ts';
import { emptyScreen, uid, type GuiNode } from '../core/model.ts';
import { validateScreen } from '../core/validate.ts';

const here = dirname(fileURLToPath(import.meta.url));
const builtin = { dir: join(here, '../components/builtin'), source: 'builtin' as const };

function userDir(packs: Record<string, unknown>): string {
  const dir = mkdtempSync(join(tmpdir(), 'nfe-packs-'));
  for (const [name, pack] of Object.entries(packs)) {
    mkdirSync(join(dir, name));
    writeFileSync(join(dir, name, 'component.json'), typeof pack === 'string' ? pack : JSON.stringify(pack));
  }
  return dir;
}
const node = (type: string, name: string, extra: Partial<GuiNode> = {}): GuiNode => ({ id: uid(), type, name, props: {}, extra: [], children: [], col: 1, row: 2, ...extra });

const badge = {
  id: 'badge', label: 'Badge', category: 'custom', guiType: 'iconType', sizeMode: 'none',
  props: [{ key: 'spriteType', kind: 'sprite' }, { key: 'text', kind: 'text' }],
  emit: { template: 'containerWindowType = {\n name = "{{name}}"\n position = { x = {{x}} y = {{y}} }\n iconType = { name = "{{name}}_ic" spriteType = "{{sprite.spriteType}}" }\n instantTextBoxType = { name = "{{name}}_tx" text = "{{props.text}}" }\n}' },
};

test('a user pack is loaded next to the builtin ones and can use a custom emitter', () => {
  // guiType clashes with the builtin icon: must be rejected, not silently override
  const clash = loadRegistry([builtin, { dir: userDir({ badge }), source: 'user' }]);
  assert.equal(clash.byId('badge'), undefined);
  assert.match(clash.errors.join('\n'), /already used by 'icon'/);

  const ok = loadRegistry([builtin, { dir: userDir({ badge: { ...badge, guiType: 'badgeType' } }), source: 'user' }]);
  assert.deepEqual(ok.errors, []);
  assert.equal(ok.byId('badge')?.source, 'user');

  const screen = emptyScreen('t');
  screen.roots.push(node('container', 'win', { cols: 10, rows: 10, children: [node('badge', 'b1', { props: { spriteType: 'fa:solid/ship', text: 'Hi' } })] }));
  const out = generateGui(screen, ok);
  assert.deepEqual(out.errors, []);
  assert.match(out.gui, /name = "b1_ic"/);
  assert.match(out.gui, /spriteType = "GFX_nfe_fa_solid_ship"/);
  assert.match(out.gui, /position = \{ x = 8 y = 16 \}/);
  assert.ok(out.assets.has('GFX_nfe_fa_solid_ship'));
  parse(out.gui, 'generated', { strict: true });          // valid script
});

test('a broken pack is skipped with an error and the others still load', () => {
  const reg = loadRegistry([builtin, { dir: userDir({
    nokey: { id: 'nokey', label: 'x', sizeMode: 'none', props: [] },
    badjson: '{ not json',
    badkind: { id: 'bk', label: 'x', guiType: 'bkType', sizeMode: 'none', props: [{ key: 'a', kind: 'weird' }] },
  }), source: 'user' }]);
  assert.equal(reg.errors.length, 3);
  assert.ok(reg.byId('button'));
});

test('template with an unknown placeholder reports an error instead of emitting garbage', () => {
  const reg = loadRegistry([builtin, { dir: userDir({ p: { ...badge, guiType: 'pType', emit: { template: 'iconType = { name = "{{nope}}" }' } } }), source: 'user' }]);
  const screen = emptyScreen('t');
  screen.roots.push(node('badge', 'x'));
  assert.match(generateGui(screen, reg).errors.join(), /unknown placeholder \{\{nope\}\}/);
});

test('grid rules: whole cells, required size and missing assets are validated', () => {
  const reg = loadRegistry([builtin]);
  const screen = emptyScreen('t');
  screen.roots.push(node('container', 'win', { cols: 10, rows: 10, children: [
    node('icon', 'a', { col: 1.5 }),
    node('text', 'b', { cols: 0, rows: 2 }),
    node('icon', 'c', { props: { spriteType: 'sheet:nosuch/tile' } }),
    node('icon', 'c', { props: { spriteType: 'fa:solid/ship' } }),
  ] }));
  screen.requiredNames = ['gone'];
  const msgs = validateScreen(screen, reg, { hasSheetTile: () => false, hasFa: () => true }).map((i) => i.message).join('\n');
  assert.match(msgs, /col must be a whole number of cells/);
  assert.match(msgs, /size must be at least one cell/);
  assert.match(msgs, /sheet tile nosuch\/tile not found/);
  assert.match(msgs, /required name 'gone' is missing/);
  assert.match(msgs, /name 'c' is used 2 times in the same parent/);
});

test('off-grid game pixels are kept verbatim and the node joins the grid only when snapped', () => {
  const reg = loadRegistry([builtin]);
  const src = 'guiTypes = { containerWindowType = { name = "w" position = { x = 139 y = -4 } size = { width = 550 height = 100%% } iconType = { name = "i" position = { x = 16 y = 24 } spriteType = "GFX_x" } } }';
  const s = importGui(src, { file: 't.gui', cell: 8, registry: reg });
  const w = s.roots[0];
  assert.equal(w.offGrid, true);
  assert.equal(w.children[0].offGrid, undefined);
  assert.equal(w.children[0].col, 2);
  assert.equal(w.children[0].row, 3);
  assert.match(generateGui(s, reg).gui, /position = \{ x = 139 y = -4 \}/);
  assert.match(generateGui(s, reg).gui, /height = 100%%/);
  assert.equal(serialize(parse(generateGui(s, reg).gui)).includes('x = 16 y = 24'), true);
});
