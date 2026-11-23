import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadRegistry } from '../core/registry.ts';
import { importGui } from '../core/importer.ts';
import { emptyScreen, uid, type GuiNode, type Screen } from '../core/model.ts';
import { findNode } from '../core/tree.ts';
import * as S from '../web/src/store.ts';
import { autoFix, DEFAULT_FIX } from '../web/src/fix.ts';

const here = dirname(fileURLToPath(import.meta.url));
const reg = loadRegistry([{ dir: join(here, '../components/builtin'), source: 'builtin' }]);

const icon = (name: string, col: number, row: number, extra: Partial<GuiNode> = {}): GuiNode =>
  ({ id: uid(), type: 'icon', name, col, row, props: {}, extra: [], children: [], ...extra });
const win = (children: GuiNode[]): Screen => {
  const s = emptyScreen('t');
  s.roots.push({ id: 'root', type: 'container', name: 'win', col: 0, row: 0, cols: 40, rows: 30, props: {}, extra: [], children });
  return s;
};
const open = (s: Screen) => { S.setState({ packs: reg.packs, blockOverlap: false, clipboard: [] }); S.openScreen(s, null); };
const kids = () => S.getState().screen.roots[0].children;
const get = (name: string) => kids().find((c) => c.name === name)!;
const L = () => S.lookups();

beforeEach(() => { open(win([])); });

test('selection ignores locked elements; locking a container leaves its children free', () => {
  const a = icon('a', 0, 0), b = icon('b', 6, 0), c = icon('c', 12, 0);
  const box: GuiNode = { id: uid(), type: 'container', name: 'box', col: 0, row: 10, cols: 10, rows: 10, props: {}, extra: [], children: [icon('inner', 1, 1)] };
  open(win([a, b, c, box]));
  S.setLocked(b.id, true);
  S.setSelection([a.id, b.id, c.id]);
  assert.deepEqual(S.getState().selection.sort(), [a.id, c.id].sort());
  S.setLocked(box.id, true);
  assert.equal(S.isLocked(box.id), true);
  assert.equal(S.isLocked(box.children[0].id), false);       // the child is NOT locked by its parent
  S.setSelection([box.id]);
  assert.deepEqual(S.getState().selection, []);              // the locked container itself cannot be selected
  S.setSelection([box.children[0].id]);
  assert.equal(S.getState().selection.length, 1);            // but what is inside it can
  assert.equal(S.moveNodes([box.children[0].id], 1, 1), true);
  assert.equal(S.moveNodes([box.id], 1, 1), false);
});

test('deleting an element that holds a locked one is refused', () => {
  const box: GuiNode = { id: uid(), type: 'container', name: 'box', col: 0, row: 0, cols: 10, rows: 10, props: {}, extra: [], children: [icon('keep', 1, 1, { locked: true }), icon('free', 5, 5)] };
  open(win([box, icon('x', 20, 0)]));
  S.setSelection([box.id, kids()[1].id]);
  const r = S.deleteSelected();
  assert.deepEqual(r, { deleted: 1, kept: 1 });
  assert.deepEqual(kids().map((k) => k.name), ['box']);
});

test('delete removes every selected element except locked, plugin-owned and the last window', () => {
  const a = icon('a', 0, 0), b = icon('b', 6, 0, { locked: true }), c = icon('c', 12, 0, { required: true }), d = icon('d', 18, 0);
  open(win([a, b, c, d]));
  S.setSelection([a.id, b.id, c.id, d.id]);
  assert.deepEqual(S.getState().selection.length, 3);       // b is locked: never selected
  const r = S.deleteSelected();
  assert.deepEqual(r, { deleted: 2, kept: 1 });
  assert.deepEqual(kids().map((k) => k.name).sort(), ['b', 'c']);
  S.setSelection(['root']);
  assert.equal(S.deleteSelected().deleted, 0);              // the only window stays
});

test('a group moves together by whole cells as one undo step; locked elements stay', () => {
  const a = icon('a', 0, 0), b = icon('b', 6, 0), c = icon('c', 12, 0, { locked: true });
  open(win([a, b, c]));
  S.setSelection([a.id, b.id]);
  const before = S.getState().past.length;
  assert.equal(S.moveNodes(S.getState().selection, 3, 2), true);
  assert.deepEqual([get('a').col, get('a').row, get('b').col, get('b').row], [3, 2, 9, 2]);
  assert.equal(get('c').col, 12);
  assert.equal(S.getState().past.length, before + 1);
  S.undo();
  assert.deepEqual([get('a').col, get('b').col], [0, 6]);
  assert.equal(S.moveNodes([c.id], 5, 5), false);           // nothing movable
});

test('moving a container does not move its children twice', () => {
  const inner = icon('inner', 2, 2);
  const box: GuiNode = { id: uid(), type: 'container', name: 'box', col: 0, row: 0, cols: 10, rows: 10, props: {}, extra: [], children: [inner] };
  open(win([box]));
  S.setSelection([box.id, inner.id]);
  S.moveNodes(S.getState().selection, 4, 0);
  assert.equal(get('box').col, 4);
  assert.equal(get('box').children[0].col, 2);              // relative position unchanged
});

test('overlaps are allowed by default and refused only when the option is on', () => {
  const a = icon('a', 0, 0), b = icon('b', 10, 0);
  open(win([a, b]));
  assert.equal(S.moveNodes([b.id], -10, 0), true);          // b lands exactly on a
  assert.equal(get('b').col, 0);
  S.setState({ blockOverlap: true });
  assert.equal(S.moveNodes([b.id], 6, 0), true);            // free space is fine
  assert.equal(S.moveNodes([b.id], -6, 0), false);          // back onto a: blocked
  assert.equal(get('b').col, 6);
  assert.deepEqual(S.overlapIssues(), []);
});

test('align puts selected elements on one grid line', () => {
  const a = icon('a', 2, 0), b = icon('b', 9, 7), c = icon('c', 15, 3);
  open(win([a, b, c]));
  S.setSelection([a.id, b.id, c.id]);
  S.alignSelected('left');
  assert.deepEqual(kids().map((k) => k.col), [2, 2, 2]);
  S.alignSelected('bottom');
  assert.equal(new Set(kids().map((k) => (k.row ?? 0) + 4)).size, 1);   // 4 cells high each
});

test('duplicate selected copies every element and selects the copies', () => {
  const a = icon('a', 0, 0), b = icon('b', 8, 0);
  open(win([a, b]));
  S.setSelection([a.id, b.id]);
  S.duplicateSelected();
  assert.equal(kids().length, 4);
  assert.equal(S.getState().selection.length, 2);
  assert.ok(S.getState().selection.every((id) => !(id === a.id || id === b.id)));
  assert.equal(new Set(kids().map((k) => k.name)).size, 4);
});

test('copy and paste keep several elements', () => {
  const a = icon('a', 0, 0), b = icon('b', 8, 0);
  open(win([a, b]));
  S.setSelection([a.id, b.id]);
  S.copySelected();
  S.cloneForPaste();
  assert.equal(kids().length, 4);
});

// ---- fix screen ------------------------------------------------------------------------
const SRC = `guiTypes = { containerWindowType = { name = "w" size = { width = 320 height = 240 }
  iconType = { name = "i1" position = { x = 13 y = 5 } spriteType = "GFX_x" }
  iconType = { name = "i2" position = { x = 11 y = 7 } spriteType = "GFX_x" }
  iconType = { name = "i2" position = { x = 304 y = 7 } spriteType = "GFX_x" }
  iconType = { name = "far" position = { x = 800 y = 7 } spriteType = "GFX_x" }
  containerWindowType = { name = "nosize" position = { x = 16 y = 64 }
    iconType = { name = "k" position = { x = 40 y = 24 } spriteType = "GFX_x" } }
} }`;
const fixed = (opts = DEFAULT_FIX, locked = new Set<string>()) => {
  const s = importGui(SRC, { file: 't.gui', cell: 8, registry: reg });
  open(s);
  return { before: s, ...autoFix(s, [], opts, L(), locked) };
};

test('fix: snaps off-grid elements, sizes containers, brings strays inside, renames duplicates', () => {
  const { screen, report } = fixed();
  const w = screen.roots[0];
  const [i1, i2, i2b, far, ns] = w.children;
  assert.deepEqual([i1.col, i1.row, i1.offGrid], [2, 1, false]);        // 13,5 -> cell 2,1
  assert.deepEqual([i2.col, i2.row], [1, 1]);                          // 11,7 -> 1,1 (two near-misaligned icons now line up)
  assert.equal(i2.row, i1.row);
  assert.ok((i2b.col ?? 0) * 8 + 32 <= 320);                            // was at x=304 with 32 px width: 16 px outside a 320 px window
  assert.equal(far.col, 100);                                           // 800 px: placed there on purpose, left alone
  assert.equal(report.farOutside, 1);
  assert.equal(i2b.name, 'i2_2');
  assert.ok((ns.cols ?? 0) >= 2 && (ns.rows ?? 0) >= 2);                // container without a size got one from its content
  assert.ok(report.snapped >= 4 && report.inside >= 1 && report.renamed === 1 && report.sized >= 1);
});

test('fix: options are independent, overlaps are separated only when asked, locked elements are untouched', () => {
  const none = { snap: false, sizes: false, inside: false, names: false, overlaps: false };
  const off = fixed(none);
  assert.equal(off.screen, off.before);                                 // nothing selected -> same object
  const snapOnly = fixed({ ...none, snap: true });
  assert.equal(snapOnly.report.renamed, 0);
  assert.equal(snapOnly.screen.roots[0].children[1].name, 'i2');

  const s = importGui(SRC, { file: 't.gui', cell: 8, registry: reg });
  const snapped = autoFix(s, [], { ...none, snap: true }, L(), new Set()).screen;
  const withOverlap = autoFix(snapped, [], { ...none, overlaps: true }, L(), new Set());
  assert.ok(withOverlap.report.separated >= 1);                          // i1 (2,1) and i2 (1,1) overlap 4x4 icons
  const [a, b] = withOverlap.screen.roots[0].children;
  assert.ok(Math.abs((a.col ?? 0) - (b.col ?? 0)) >= 4 || Math.abs((a.row ?? 0) - (b.row ?? 0)) >= 4);

  const lockedId = s.roots[0].children[0].id;
  const l = autoFix(s, [], DEFAULT_FIX, L(), new Set([lockedId]));
  assert.equal(findNode(l.screen.roots, lockedId)!.offGrid, true);       // locked: still off the grid
  assert.equal(l.report.lockedSkipped, 1);
});

// ---- exact sizes from game files ------------------------------------------------------------
import { generateGui } from '../core/generator.ts';
import { computeBoxes } from '../web/src/layout.ts';

const BTN = `guiTypes = { containerWindowType = { name = "w" size = { width = 320 height = 240 }
  buttonType = { name = "b" position = { x = 18 y = 96 } size = { x = 26 y = 18 } quadTextureSprite = "GFX_x" }
  buttonType = { name = "c" position = { x = 21 y = 96 } size = { x = 34 y = 18 } quadTextureSprite = "GFX_x" }
} }`;
const sizeOf = (s: Screen, name: string) => { const b = computeBoxes(s.roots[0], s, L()); const n = s.roots[0].children.find((c) => c.name === name)!; const bb = b.get(n.id)!; return [bb.w, bb.h]; };

test('a position on the grid keeps the exact pixel size from the game file', () => {
  const s = importGui(BTN, { file: 't.gui', cell: 8, registry: reg });
  const b = s.roots[0].children[0];
  assert.equal(b.offGrid, true);                        // 18 px is not on the grid: the whole node stays off-grid...
  const s2 = importGui(BTN.replace('x = 18', 'x = 16'), { file: 't.gui', cell: 8, registry: reg });
  const onGrid = s2.roots[0].children[0];
  assert.equal(onGrid.col, 2);                          // ...16 px is: position on the grid, size kept verbatim
  assert.ok(onGrid.raw?.size && onGrid.cols === undefined);
  assert.match(generateGui(s2, reg).gui, /size = \{ x = 26 y = 18 \}/);
});

test('moving, snapping and aligning never change the size of an element', () => {
  open(importGui(BTN, { file: 't.gui', cell: 8, registry: reg }));
  const [b, c] = kids();
  assert.deepEqual(sizeOf(S.getState().screen, 'b'), [26, 18]);
  S.setSelection([b.id, c.id]);
  S.moveNodes(S.getState().selection, 3, 2);
  assert.deepEqual(sizeOf(S.getState().screen, 'b'), [26, 18]);
  assert.deepEqual(sizeOf(S.getState().screen, 'c'), [34, 18]);
  S.alignSelected('left');
  assert.deepEqual(sizeOf(S.getState().screen, 'c'), [34, 18]);
  assert.match(generateGui(S.getState().screen, reg).gui, /size = \{ x = 34 y = 18 \}/);
});

test('fix: snap keeps exact sizes; "round sizes" turns them into cells only when asked', () => {
  const s = importGui(BTN, { file: 't.gui', cell: 8, registry: reg });
  open(s);
  const snapped = autoFix(s, [], { snap: true, roundSizes: false, sizes: false, inside: false, names: false, overlaps: false }, L(), new Set());
  assert.deepEqual(sizeOf(snapped.screen, 'b'), [26, 18]);
  const rounded = autoFix(s, [], { snap: true, roundSizes: true, sizes: false, inside: false, names: false, overlaps: false }, L(), new Set());
  const rb = rounded.screen.roots[0].children[0];
  assert.deepEqual([rb.cols, rb.rows, rb.raw], [3, 2, undefined]);
  assert.ok(rounded.report.sized >= 2);
});

// ---- comments, presets, shared editing ------------------------------------------------------------
import { createNode } from '../web/src/store.ts';
import { SpriteIndex } from '../server/spriteindex.ts';
import { existsSync } from 'node:fs';

test('a comment is written as # lines above the element in the generated .gui', () => {
  const s = win([icon('a', 1, 1, { comment: 'first line\nsecond line', props: { spriteType: 'GFX_x' } })]);
  const out = generateGui(s, reg).gui;
  assert.match(out, /\t\t# first line\n\t\t# second line\n\t\ticonType = \{/);
  assert.doesNotThrow(() => importGui(out, { file: 'g.gui', cell: 8, registry: reg }));    // still valid script
});

test('presets create ready-made panels, buttons and texts', () => {
  const pack = (id: string) => reg.byId(id)!;
  const panel = createNode(emptyScreen('t'), pack('container'), { col: 0, row: 0 }, undefined, pack('container').presets!.find((p) => p.label === 'Framed window'));
  assert.equal(panel.name, 'window');
  assert.deepEqual([panel.cols, panel.rows], [30, 24]);
  assert.match(generateGui(win([panel]), reg).gui, /background = \{ name = "Background" spriteType = "GFX_tiled_bg" \}/);
  const small = createNode(emptyScreen('t'), pack('button'), { col: 0, row: 0 }, undefined, pack('button').presets!.find((p) => p.label === 'Small button'));
  assert.equal(small.props.quadTextureSprite, 'GFX_mini_tooltip');
  assert.equal(small.props.spriteType, undefined);           // a preset replaces the component's default sprite
  assert.deepEqual([small.cols, small.rows], [6, 3]);
});

const gameRoot = process.env.HOI4_ROOT ?? join(here, '../../../..');
test('every sprite named by a preset exists in the game', { skip: !existsSync(join(gameRoot, 'interface/core.gfx')) }, () => {
  const idx = new SpriteIndex([gameRoot]);
  const missing: string[] = [];
  for (const p of reg.packs) for (const pr of p.presets ?? []) {
    const names = [...Object.entries(pr.props).filter(([k]) => /sprite/i.test(k)).map(([, v]) => v), ...[...(pr.extra ?? '').matchAll(/(?:spriteType|quadTextureSprite)\s*=\s*"([^"]+)"/g)].map((m) => m[1])];
    for (const n of names) if (n && !idx.has(n)) missing.push(`${p.id}/${pr.label}: ${n}`);
  }
  assert.deepEqual(missing, []);
});

test('shared editing: one property on every selected element, one undo step', () => {
  const a = icon('a', 0, 0), b = icon('b', 8, 0);
  open(win([a, b]));
  S.setSelection([a.id, b.id]);
  const before = S.getState().past.length;
  S.setPropSelected('Orientation', 'CENTER');
  assert.deepEqual(kids().map((k) => k.props.Orientation), ['CENTER', 'CENTER']);
  assert.equal(S.getState().past.length, before + 1);
  S.setPropSelected('nonexistent', 'x');
  assert.equal(kids()[0].props.nonexistent, undefined);     // only properties the component has
  S.patchSelected({ comment: 'hello', required: true });
  assert.deepEqual(kids().map((k) => [k.comment, k.required]), [['hello', true], ['hello', true]]);
});

test('a container background is edited through its background block', () => {
  open(win([]));
  S.setBackground('root', 'GFX_tiled_bg');
  assert.match(generateGui(S.getState().screen, reg).gui, /background = \{ name = "Background" spriteType = "GFX_tiled_bg" \}/);
  S.setBackground('root', 'GFX_tiled_plain_bg');
  const gui = generateGui(S.getState().screen, reg).gui;
  assert.match(gui, /GFX_tiled_plain_bg/);
  assert.doesNotMatch(gui, /GFX_tiled_bg"/);
  S.setBackground('root', undefined);
  assert.doesNotMatch(generateGui(S.getState().screen, reg).gui, /background/);
});

// ---- layer order, containers, paste ---------------------------------------------------------------
const names = (list: GuiNode[]) => list.map((c) => c.name).join(',');

test('layer order: forward, backward, front, back keep the order of the selected elements', () => {
  const [a, b, c, d] = ['a', 'b', 'c', 'd'].map((n, i) => icon(n, i * 5, 0));
  open(win([a, b, c, d]));
  S.setSelection([b.id]);
  S.reorderSelected('forward');   assert.equal(names(kids()), 'a,c,b,d');
  S.reorderSelected('backward');  assert.equal(names(kids()), 'a,b,c,d');
  S.setSelection([a.id, c.id]);
  S.reorderSelected('front');     assert.equal(names(kids()), 'b,d,a,c');
  S.reorderSelected('back');      assert.equal(names(kids()), 'a,c,b,d');
  S.setSelection([a.id, b.id]);
  S.reorderSelected('forward');   assert.equal(names(kids()), 'c,a,d,b');   // a and b each step over a neighbour
  S.reorderSelected('backward');  assert.equal(names(kids()), 'a,c,b,d');
  const before = S.getState().past.length;
  S.setSelection([a.id]);
  S.reorderSelected('back');                                                  // already at the back: nothing happens
  assert.equal(S.getState().past.length, before);
});

test('taking elements out of a container, or into one, keeps them where they are on screen', () => {
  const inner = icon('in', 2, 3);
  const box: GuiNode = { id: uid(), type: 'container', name: 'box', col: 4, row: 4, cols: 12, rows: 12, props: {}, extra: [], children: [inner] };
  open(win([box, icon('x', 20, 20)]));
  S.setSelection([inner.id]);
  assert.equal(S.moveOutOfParent(), 1);
  const moved = kids().find((k) => k.name === 'in')!;
  assert.deepEqual([moved.col, moved.row], [6, 7]);          // 4+2, 4+3
  assert.equal(get('box').children.length, 0);
  S.setSelection([moved.id]);
  assert.equal(S.moveIntoPreviousContainer(), 1);            // `in` now follows `box` in the list
  const back = get('box').children[0];
  assert.deepEqual([back.col, back.row], [2, 3]);
  assert.equal(S.moveOutOfParent(), 1);                      // twice: still no drift
  S.setSelection(['root']);
  assert.equal(S.moveOutOfParent(), 0);                      // a window has nowhere to go
});

test('ungroup keeps the children in place, in order, as one undo step', () => {
  const box: GuiNode = { id: uid(), type: 'container', name: 'box', col: 4, row: 4, cols: 20, rows: 10, props: {}, extra: [], children: [icon('a', 1, 1), icon('b', 8, 1)] };
  open(win([icon('first', 0, 0), box, icon('last', 30, 0)]));
  const before = S.getState().past.length;
  assert.equal(S.ungroup(box.id), 2);
  assert.equal(names(kids()), 'first,a,b,last');
  assert.deepEqual([get('a').col, get('a').row, get('b').col, get('b').row], [5, 5, 12, 5]);
  assert.equal(S.getState().past.length, before + 1);
  S.undo();
  assert.equal(names(kids()), 'first,box,last');
});

test('new elements go next to the selection; inside a container only when nesting is on', () => {
  const box: GuiNode = { id: uid(), type: 'container', name: 'box', col: 0, row: 0, cols: 12, rows: 12, props: {}, extra: [], children: [] };
  open(win([box]));
  S.setSelection([box.id]);
  assert.equal(S.defaultParent()?.id, 'root');               // not inside the selected panel
  S.setState({ nestNew: true });
  assert.equal(S.defaultParent()?.id, box.id);
  S.addFromPack('icon');
  assert.equal(get('box').children.length, 1);
  S.setState({ nestNew: false });
  S.setSelection([get('box').children[0].id]);
  assert.equal(S.defaultParent()?.id, box.id);               // a sibling of the selected child
});

test('duplicate and paste keep the exact arrangement of a group, also for elements at their game pixels', () => {
  const src = `guiTypes = { containerWindowType = { name = "w" size = { width = 320 height = 240 }
    iconType = { name = "i1" position = { x = 18 y = 96 } spriteType = "GFX_x" }
    iconType = { name = "i2" position = { x = 21 y = 96 } spriteType = "GFX_x" }
    iconType = { name = "i3" position = { x = 40 y = 97 } spriteType = "GFX_x" } } }`;
  const s = importGui(src, { file: 't.gui', cell: 8, registry: reg });
  open(s);
  const kidsNow = () => S.getState().screen.roots[0].children;
  const xy = (n: GuiNode) => { const p = n.raw!.position!; return p.e.map((e) => Number((e.v as { v: string }).v)); };
  S.setSelection(kidsNow().map((k) => k.id));
  S.duplicateSelected();
  const all = kidsNow();
  assert.equal(all.length, 6);
  const copies = all.slice(3);
  const gaps = (l: GuiNode[]) => [xy(l[1])[0] - xy(l[0])[0], xy(l[2])[0] - xy(l[1])[0], xy(l[2])[1] - xy(l[0])[1]];
  assert.deepEqual(gaps(copies), gaps(all.slice(0, 3)));      // 3 px and 19 px apart, exactly as before
  assert.deepEqual(xy(copies[0]), [18 + 8, 96 + 8]);          // one shift for the whole group
  assert.deepEqual(S.getState().selection, copies.map((c) => c.id));
  // copy / paste of the copies lands in the same parent, again as a block
  S.copySelected();
  S.cloneForPaste();
  assert.equal(kidsNow().length, 9);
  const pasted = kidsNow().slice(6);
  assert.deepEqual(gaps(pasted), gaps(copies));
});

test('pasting with a container selected puts the copies next to it, not inside it', () => {
  const box: GuiNode = { id: uid(), type: 'container', name: 'box', col: 10, row: 10, cols: 12, rows: 12, props: {}, extra: [], children: [] };
  const a = icon('a', 0, 0);
  open(win([a, box]));
  S.setSelection([a.id]);
  S.copySelected();
  S.setSelection([box.id]);
  S.cloneForPaste();
  assert.equal(get('box').children.length, 0);
  assert.equal(kids().length, 3);
});

test('a group moves rigidly, so its exact arrangement survives a move; a single element lands on the grid', () => {
  const s = importGui(`guiTypes = { containerWindowType = { name = "w" size = { width = 320 height = 240 }
    iconType = { name = "i1" position = { x = 18 y = 96 } spriteType = "GFX_x" }
    iconType = { name = "i2" position = { x = 21 y = 96 } spriteType = "GFX_x" } } }`, { file: 't.gui', cell: 8, registry: reg });
  open(s);
  const [i1, i2] = S.getState().screen.roots[0].children;
  S.moveNodes([i1.id, i2.id], 2, 0);
  const [m1, m2] = S.getState().screen.roots[0].children;
  assert.deepEqual([m1.raw!.position!.e.map((e) => (e.v as { v: string }).v)], [['34', '96']]);
  assert.equal(Number((m2.raw!.position!.e[0].v as { v: string }).v) - Number((m1.raw!.position!.e[0].v as { v: string }).v), 3);
  S.moveNodes([m1.id], 1, 0);                                  // alone: joins the grid
  assert.equal(S.getState().screen.roots[0].children[0].offGrid, false);
});

test('buttons, checkboxes and edit boxes have a horizontal text alignment', () => {
  for (const id of ['button', 'checkbox', 'editbox', 'text']) {
    const f = reg.byId(id)!.props.find((p) => p.key === 'format');
    assert.ok(f, `${id} has no format property`);
    assert.ok(f!.options!.includes('center') && f!.options!.includes('right'));
  }
});
