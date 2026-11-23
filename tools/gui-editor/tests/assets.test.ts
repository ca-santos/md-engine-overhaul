import { test } from 'node:test';
import assert from 'node:assert/strict';
import sharp from 'sharp';
import { faPng, faAvailable, pngToDds, toPng } from '../server/assets.ts';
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
