import { test } from 'node:test';
import assert from 'node:assert/strict';
import sharp from 'sharp';
import { detectFreeGrid, findRuns, autoBounds, snappedBounds, detectGrid, analyzeCuts, contentBBox, makeSquare, resizeSquare, legibilityPreview, validatePack } from '../server/cutter.ts';

// A 3 x 2 sheet of 40 px cells; every icon is a filled block of a different size, centred off the cell centre.
async function sheet() {
  const W = 120, H = 80, d = Buffer.alloc(W * H * 4);
  const block = (x0: number, y0: number, w: number, h: number) => { for (let y = y0; y < y0 + h; y++) for (let x = x0; x < x0 + w; x++) { const i = (y * W + x) * 4; d[i] = 200; d[i + 1] = 50; d[i + 2] = 50; d[i + 3] = 255; } };
  block(5, 6, 20, 24); block(50, 8, 24, 24); block(85, 5, 28, 30); block(8, 45, 30, 26); /* cell (1,1) empty */ block(88, 50, 14, 14);
  return sharp(d, { raw: { width: W, height: H, channels: 4 } }).png().toBuffer();
}

test('findRuns and autoBounds split at the empty gaps', () => {
  assert.deepEqual(findRuns([false, true, true, false, true]), [[1, 3], [4, 5]]);
  const p = new Array(100).fill(0); for (let i = 5; i < 30; i++) p[i] = 20; for (let i = 60; i < 90; i++) p[i] = 20;
  assert.deepEqual(autoBounds(p, 1, 4, 8), [0, 45, 100]);
});

test('snappedBounds moves a cut to the emptiest place near the ideal line', () => {
  const p = new Array(100).fill(10); p[44] = 0; p[45] = 0;
  assert.deepEqual(snappedBounds(p, 2), [0, 45, 100], 'the empty column 45 is closer to 50 than 44');
  assert.deepEqual(snappedBounds(new Array(90).fill(5), 3), [0, 30, 60, 90], 'a flat profile keeps the uniform grid');
});

test('detectGrid and analyzeCuts find the cells and the empty one', async () => {
  const png = await sheet();
  const g = await detectGrid(png, 3, 2); assert.equal(g.xs.length, 4); assert.equal(g.ys.length, 3);
  const a = await analyzeCuts(png, { xs: g.xs, ys: g.ys }, 150);
  assert.equal(a.cols, 3); assert.equal(a.rows, 2); assert.deepEqual(a.empty, [false, false, false, false, true, false]);
  const auto = await detectGrid(png); assert.equal(auto.xs.length, 4); assert.equal(auto.ys.length, 3);
});

test('contentBBox crops to the icon; makeSquare centres it with the margin', async () => {
  const png = await sheet();
  const { data, info } = await sharp(png).extract({ left: 0, top: 0, width: 40, height: 40 }).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
  const b = contentBBox({ data, width: info.width, height: info.height })!; assert.deepEqual(b, { x0: 5, y0: 6, x1: 25, y1: 30 });
  const cut = await sharp(data, { raw: { width: 40, height: 40, channels: 4 } }).extract({ left: 5, top: 6, width: 20, height: 24 }).raw().toBuffer();
  const sq = await makeSquare({ data: cut, width: 20, height: 24 }, 0.1);
  const m = await sharp(sq).metadata(); assert.equal(m.width, m.height); assert.equal(m.width, Math.round(24 / 0.8));
  const bb = contentBBox({ data: await sharp(sq).ensureAlpha().raw().toBuffer(), width: m.width!, height: m.height! })!;
  assert.ok(Math.abs((bb.x0 + bb.x1) / 2 - m.width! / 2) <= 1 && Math.abs((bb.y0 + bb.y1) / 2 - m.height! / 2) <= 1, 'centred');
  assert.equal(contentBBox({ data: Buffer.alloc(16 * 4), width: 4, height: 4 }), null, 'an empty cell has no content');
});

test('keepScale side: a side bigger than the icon keeps it smaller than the canvas', async () => {
  const cut = Buffer.alloc(10 * 10 * 4, 255);
  const m = await sharp(await makeSquare({ data: cut, width: 10, height: 10 }, 0.05, 40)).metadata();
  assert.equal(m.width, Math.round(40 / 0.9));
});

test('resizeSquare gives the requested size and the preview is built', async () => {
  const cut = Buffer.alloc(30 * 30 * 4, 255); const sq = await makeSquare({ data: cut, width: 30, height: 30 }, 0.06);
  const r = await sharp(await resizeSquare(sq, 24, true)).metadata(); assert.equal(r.width, 24); assert.equal(r.height, 24);
  const pv = await sharp(await legibilityPreview([{ name: 'a', square: sq }, { name: 'b', square: sq }], 24)).metadata(); assert.ok(pv.width! > 48 && pv.height! > 100);
});

test('validatePack checks sizes, prefix, folder and file name', () => {
  const ok = { sizes: [24, 64], prefix: 'GFX_icon_', dir: 'gfx/interface/icons', gfxFile: 'icons.gfx' };
  assert.equal(validatePack(ok), null);
  assert.ok(validatePack({ ...ok, sizes: [] })); assert.ok(validatePack({ ...ok, sizes: [4] }));
  assert.ok(validatePack({ ...ok, prefix: 'icon_' })); assert.ok(validatePack({ ...ok, dir: '../x' }));
  assert.ok(validatePack({ ...ok, gfxFile: 'a/b.gfx' })); assert.ok(validatePack({ ...ok, gfxSize: 32 }));
});

test('detectFreeGrid: every row gets its own columns (a wide icon alone in a row is one tile)', async () => {
  const W = 120, H = 80, d = Buffer.alloc(W * H * 4);
  const block = (x0: number, y0: number, w: number, h: number) => { for (let y = y0; y < y0 + h; y++) for (let x = x0; x < x0 + w; x++) { const i = (y * W + x) * 4; d[i + 3] = 255; } };
  block(5, 5, 20, 25); block(50, 5, 20, 25); block(90, 5, 20, 25); block(5, 45, 110, 25);
  const png = await sharp(d, { raw: { width: W, height: H, channels: 4 } }).png().toBuffer();
  const g = await detectFreeGrid(png);
  assert.equal(g.ys.length, 3); assert.equal(g.rowXs[0].length, 4); assert.equal(g.rowXs[1].length, 2);
  const a = await analyzeCuts(png, { xs: g.xs, ys: g.ys, rowXs: g.rowXs }, 150);
  assert.deepEqual(a.empty, [false, false, false, false, true, true]);
});
