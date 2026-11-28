import { test } from 'node:test';
import assert from 'node:assert/strict';
import sharp from 'sharp';
import { faPng, faAvailable, pngToDds, toPng, removeChroma, parseChromaKey } from '../server/assets.ts';
import { writeFileSync, mkdtempSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';

const firstOpaque = async (png: Buffer) => {
  const { data } = await sharp(png).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
  for (let i = 0; i < data.length; i += 4) if (data[i + 3] > 200) return [data[i], data[i + 1], data[i + 2]];
  return null;
};

test('Font Awesome glyph takes the requested colour', { skip: !faAvailable() }, async () => {
  assert.deepEqual(await firstOpaque(await faPng('solid', 'ship', 'ffcc00')), [255, 204, 0]);
  assert.deepEqual(await firstOpaque(await faPng('solid', 'ship', 'ffffff')), [255, 255, 255]);
});

test('PNG -> DDS is uncompressed 32 bit 64x64 and keeps colour and alpha', { skip: !faAvailable() }, async () => {
  const dds = await pngToDds(await faPng('solid', 'ship', 'ffcc00'));
  assert.equal(dds.toString('latin1', 0, 4), 'DDS ');
  assert.equal(dds.readUInt32LE(12), 64);
  assert.equal(dds.readUInt32LE(16), 64);
  assert.equal(dds.readUInt32LE(88), 32);                         // RGB bit count
  assert.equal(dds.toString('latin1', 84, 88), '\0\0\0\0');        // no FourCC: not block compressed
  const f = join(mkdtempSync(join(tmpdir(), 'nfe-')), 'x.dds');
  writeFileSync(f, dds);
  assert.deepEqual(await firstOpaque(await toPng(f)), [255, 204, 0]);
});

import { imageSize } from '../server/assets.ts';
import { writeFileSync as wf } from 'node:fs';

test('imageSize reads PNG, TGA and DDS headers', async () => {
  const dir = mkdtempSync(join(tmpdir(), 'nfe-size-'));
  const png = await sharp({ create: { width: 30, height: 12, channels: 4, background: '#fff' } }).png().toBuffer();
  wf(join(dir, 'a.png'), png);
  assert.deepEqual(imageSize(join(dir, 'a.png')), { w: 30, h: 12 });
  const tga = Buffer.alloc(18); tga.writeUInt16LE(40, 12); tga.writeUInt16LE(20, 14);
  wf(join(dir, 'b.tga'), tga);
  assert.deepEqual(imageSize(join(dir, 'b.tga')), { w: 40, h: 20 });
  wf(join(dir, 'c.dds'), await pngToDds(png));
  assert.deepEqual(imageSize(join(dir, 'c.dds')), { w: 30, h: 12 });
  assert.equal(imageSize(join(dir, 'missing.png')), null);
});

test('toPng decodes DDS with a DX10 header (B8G8R8A8_UNORM_SRGB, 4 757 Millennium Dawn textures)', async () => {
  const hdr = Buffer.alloc(148);
  hdr.write('DDS ', 0, 'latin1'); hdr.writeUInt32LE(124, 4); hdr.writeUInt32LE(2, 12); hdr.writeUInt32LE(2, 16);
  hdr.writeUInt32LE(32, 76); hdr.writeUInt32LE(4, 80); hdr.write('DX10', 84, 'latin1'); hdr.writeUInt32LE(91, 128); hdr.writeUInt32LE(3, 132);
  const px = Buffer.from([0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255]);   // BGRA red
  const f = join(mkdtempSync(join(tmpdir(), 'nfe-dx10-')), 'x.dds');
  writeFileSync(f, Buffer.concat([hdr, px]));
  assert.deepEqual(await firstOpaque(await toPng(f)), [255, 0, 0]);
});

test('removeChroma: the magenta background becomes transparent, the icon stays opaque and the edge loses its magenta', async () => {
  // 3 pixels: pure magenta, pure red, a 50 % mix of red and magenta (an anti-aliased edge)
  const raw = Buffer.from([255, 0, 255, 255, 255, 0, 0, 255, 255, 0, 128, 255]);
  const png = await sharp(raw, { raw: { width: 3, height: 1, channels: 4 } }).png().toBuffer();
  const out = await sharp(await removeChroma(png, { key: [255, 0, 255], low: 40, high: 200 })).ensureAlpha().raw().toBuffer();
  assert.equal(out[3], 0, 'magenta -> alpha 0');
  assert.deepEqual([...out.slice(4, 8)], [255, 0, 0, 255], 'red stays red and opaque');
  assert.ok(out[11] > 80 && out[11] < 140, `edge alpha is partial (${out[11]})`);
  assert.ok(out[8] === 255 && out[9] === 0 && out[10] === 0, `edge colour is unmixed to red (${[...out.slice(8, 11)]})`);
});

test('removeChroma: green key, a custom key colour and the validation of low/high', async () => {
  const raw = Buffer.from([0, 255, 0, 255, 200, 40, 40, 255, 10, 20, 250, 255]);
  const png = await sharp(raw, { raw: { width: 3, height: 1, channels: 4 } }).png().toBuffer();
  const g = await sharp(await removeChroma(png, { key: [0, 255, 0], low: 40, high: 200 })).ensureAlpha().raw().toBuffer();
  assert.equal(g[3], 0); assert.equal(g[7], 255);
  const k = await sharp(await removeChroma(png, { key: [10, 20, 250], low: 40, high: 200 })).ensureAlpha().raw().toBuffer();
  assert.equal(k[11], 0, 'a custom key colour is removed by distance');
  await assert.rejects(() => removeChroma(png, { key: [255, 0, 255], low: 100, high: 100 }));
  assert.deepEqual(parseChromaKey('#ff00FF'), [255, 0, 255]); assert.equal(parseChromaKey('zzz'), null);
});
