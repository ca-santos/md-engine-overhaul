import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, readdirSync, statSync, existsSync } from 'node:fs';
import { join, relative, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parse, canonical, type Block, type Entry } from '../core/clausewitz.ts';
import { loadRegistry } from '../core/registry.ts';
import { importGui, mergeGuiTypes } from '../core/importer.ts';
import { generateGui } from '../core/generator.ts';

const here = dirname(fileURLToPath(import.meta.url));
const gameRoot = process.env.HOI4_ROOT ?? join(here, '../../../..');
const reg = loadRegistry([{ dir: join(here, '../components/builtin'), source: 'builtin' }]);

// The generator writes `size = { x y }` for buttons (the engine ignores `{ width height }` there: "Malformed token: height"). Files that still carry the old form are compared with it normalised.
const buttonSizesXY = (b: Block): Block => {
  const fix = (es: Entry[], inButton: boolean): Entry[] => es.map((e) => {
    if (e.v.t !== 'b') return e;
    const isBtn = e.k === 'buttonType' || e.k === 'editBoxType';
    if (inButton && e.k === 'size') {
      const w = e.v.e.find((x) => x.k === 'width'), h = e.v.e.find((x) => x.k === 'height');
      if (w && h && e.v.e.length === 2) return { ...e, v: { t: 'b', e: [{ k: 'x', v: w.v }, { k: 'y', v: h.v }] } };
    }
    return { ...e, v: { t: 'b', e: fix(e.v.e, isBtn) } };
  });
  return { t: 'b', e: fix(b.e, false) };
};
const walk = (d: string): string[] => readdirSync(d).flatMap((f) => { const p = join(d, f); return statSync(p).isDirectory() ? walk(p) : [p]; });

test('registry loads without errors', () => {
  assert.deepEqual(reg.errors, []);
  assert.ok(reg.byId('icon'));
});

const iface = join(gameRoot, 'interface');
test('every game .gui survives import -> JSON -> generate', { skip: !existsSync(iface) }, () => {
  const files = walk(iface).filter((f) => f.endsWith('.gui'));
  assert.ok(files.length > 100, `expected the game gui files, got ${files.length}`);
  const ordered = reg.nodeKeys();
  ordered.add('guitypes');
  let offGrid = 0, nodes = 0;
  const failures: string[] = [];
  for (const f of files) {
    const rel = relative(gameRoot, f);
    const src = readFileSync(f, 'utf8');
    const screen = JSON.parse(JSON.stringify(importGui(src, { file: rel, cell: 8, registry: reg })));
    const walkN = (ns: any[]) => ns.forEach((n) => { nodes++; if (n.offGrid) offGrid++; walkN(n.children); });
    walkN(screen.roots);
    const out = generateGui(screen, reg);
    if (out.errors.length) { failures.push(`${rel}: ${out.errors[0]}`); continue; }
    const a = JSON.stringify(canonical(mergeGuiTypes(parse(src, rel)), ordered));
    const b = JSON.stringify(canonical(mergeGuiTypes(parse(out.gui, rel)), ordered));
    if (a !== b) failures.push(`${rel}: round trip differs`);
  }
  console.log(`  ${files.length} files, ${nodes} nodes, ${offGrid} kept off-grid (${((offGrid / nodes) * 100).toFixed(1)}%)`);
  assert.deepEqual(failures.slice(0, 10), []);
});

const submodIface = join(here, '../../../submod-missile-vls/interface');
test('the submod .gui files survive the round trip too', { skip: !existsSync(submodIface) }, () => {
  const files = walk(submodIface).filter((f) => f.endsWith('.gui'));
  const ordered = reg.nodeKeys();
  ordered.add('guitypes');
  for (const f of files) {
    const src = readFileSync(f, 'utf8');
    const screen = JSON.parse(JSON.stringify(importGui(src, { file: f, cell: 8, registry: reg })));
    const out = generateGui(screen, reg);
    assert.deepEqual(out.errors, [], f);
    assert.equal(JSON.stringify(canonical(mergeGuiTypes(parse(out.gui, f)), ordered)), JSON.stringify(canonical(buttonSizesXY(mergeGuiTypes(parse(src, f))), ordered)), f);
  }
});

// Millennium Dawn (Steam Workshop), when installed: its 288 screens must go through the editor unchanged too.
const mdIface = join(gameRoot, '..', '..', 'workshop', 'content', '394360', '2777392649', 'interface');
test('Millennium Dawn .gui files survive the round trip', { skip: !existsSync(mdIface) }, () => {
  const files = walk(mdIface).filter((f) => f.endsWith('.gui'));
  assert.ok(files.length > 100, `expected the mod's gui files, got ${files.length}`);
  const ordered = reg.nodeKeys();
  ordered.add('guitypes');
  const failures: string[] = [];
  for (const f of files) {
    const rel = relative(mdIface, f);
    try {
      const src = readFileSync(f, 'utf8');
      const screen = JSON.parse(JSON.stringify(importGui(src, { file: rel, cell: 8, registry: reg })));
      const out = generateGui(screen, reg);
      if (out.errors.length) { failures.push(`${rel}: ${out.errors[0]}`); continue; }
      const a = JSON.stringify(canonical(mergeGuiTypes(parse(src, rel)), ordered));
      const b = JSON.stringify(canonical(mergeGuiTypes(parse(out.gui, rel)), ordered));
      if (a !== b) failures.push(`${rel}: round trip differs`);
    } catch (e) { failures.push(`${rel}: ${(e as Error).message}`); }
  }
  console.log(`  ${files.length} Millennium Dawn files, ${failures.length} failures`);
  assert.deepEqual(failures.slice(0, 10), []);
});

test('preview-only flags (hidden, sample) survive generate -> import through # @preview comment lines', () => {
  const src = 'guiTypes = {\n\tcontainerWindowType = {\n\t\tname = "win"\n\t\tposition = { x = 0 y = 0 }\n\t\tsize = { width = 100 height = 100 }\n\t\tbuttonType = {\n\t\t\tname = "unit"\n\t\t\tposition = { x = 0 y = 0 }\n\t\t\tquadTextureSprite = "GFX_x"\n\t\t}\n\t\tinstantTextBoxType = {\n\t\t\tname = "label"\n\t\t\tposition = { x = 0 y = 20 }\n\t\t\ttext = ""\n\t\t}\n\t}\n}\n';
  const s = importGui(src, { file: 'interface/x.gui', cell: 8, registry: reg });
  const win = s.roots[0]; const unit = win.children.find((c) => c.name === 'unit')!; const label = win.children.find((c) => c.name === 'label')!;
  unit.hidden = true; label.sample = 'Launchers 1-4 of "11"';
  const gen = generateGui(s, reg).gui;
  assert.match(gen, /# @preview win\/unit hidden=true/);
  assert.ok(gen.includes('# @preview win/label sample="Launchers 1-4 of \\"11\\""'));
  const back = importGui(gen, { file: 'interface/x.gui', cell: 8, registry: reg });
  assert.equal(back.roots[0].children.find((c) => c.name === 'unit')!.hidden, true);
  assert.equal(back.roots[0].children.find((c) => c.name === 'label')!.sample, 'Launchers 1-4 of "11"');
  assert.equal(JSON.stringify(canonical(parse(gen, 'a').e[0].v, new Set())), JSON.stringify(canonical(parse(src, 'b').e[0].v, new Set())), 'the comment lines do not change the script');
});
