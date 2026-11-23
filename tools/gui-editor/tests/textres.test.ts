import { test } from 'node:test';
import assert from 'node:assert/strict';
import { existsSync, readFileSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseFnt, layoutText, type FontData } from '../core/fnt.ts';
import { parseLoc, displayLoc } from '../core/loc.ts';

const here = dirname(fileURLToPath(import.meta.url));
const game = process.env.HOI4_ROOT ?? join(here, '../../../..');
const fntPath = join(game, 'gfx/fonts/hoi_16mbs.fnt');

const mini: FontData = {
  name: 't', lineHeight: 10, base: 8, scaleW: 64, scaleH: 64, pages: ['gfx/fonts/t.dds'],
  chars: { 65: [0, 0, 5, 8, 0, 1, 6, 0], 66: [6, 0, 5, 8, 0, 1, 6, 0], 32: [0, 0, 0, 0, 0, 0, 4, 0] }, kerning: { '65,66': -1 },
};

test('fnt parser reads the real game font', { skip: !existsSync(fntPath) }, () => {
  const f = parseFnt(readFileSync(fntPath, 'utf8'), 'hoi_16mbs', 'gfx/fonts');
  assert.equal(f.lineHeight, 16);
  assert.deepEqual(f.pages, ['gfx/fonts/hoi_16mbs.dds']);
  assert.ok(f.chars[65][2] > 0);                      // 'A' has a glyph
  assert.ok(Object.keys(f.chars).length > 300);
});

test('text layout: kerning, alignment inside maxWidth and word wrap', () => {
  const left = layoutText(mini, 'AB', 40, 'left');
  assert.equal(left.glyphs.length, 2);
  assert.equal(left.glyphs[1].dx, 5);                 // 6 advance - 1 kerning
  const center = layoutText(mini, 'AB', 40, 'center');
  assert.equal(center.glyphs[0].dx, Math.round((40 - 11) / 2));
  const right = layoutText(mini, 'AB', 40, 'right');
  assert.equal(right.glyphs[1].dx + 6, 40);                // the line ends at the advance of its last letter
  const wrap = layoutText(mini, 'AA BB', 14, 'left');   // two words of 12 px cannot share a 14 px line
  assert.equal(wrap.height, 20);
  assert.equal(layoutText(mini, 'A\nB', 0, 'left').height, 20);
});

test('localisation: header check, escaped quotes, comments, colour codes', () => {
  const m = parseLoc('﻿l_english:\n # c\n KEY_A:0 "Hello \\"x\\""\n KEY_B: "Plain" # tail\n');
  assert.equal(m?.get('KEY_A'), 'Hello "x"');
  assert.equal(m?.get('KEY_B'), 'Plain');
  assert.equal(parseLoc('l_german:\n A:0 "x"'), null);
  assert.equal(displayLoc('§YGold§! and\\nmore'), 'Gold and\nmore');
});

import { mkdtempSync, mkdirSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { TextResources } from '../server/textres.ts';

test('a font page that is not on disk falls back to the font-named texture', () => {
  const root = mkdtempSync(join(tmpdir(), 'nfe-font-'));
  mkdirSync(join(root, 'gfx/fonts'), { recursive: true });
  writeFileSync(join(root, 'gfx/fonts/myfont.fnt'), 'info face="x" size=16\ncommon lineHeight=16 base=13 scaleW=64 scaleH=64 pages=1\npage id=0 file="myfont_0.dds"\nchar id=65 x=0 y=0 width=5 height=5 xoffset=0 yoffset=0 xadvance=6 page=0\n');
  writeFileSync(join(root, 'gfx/fonts/myfont.dds'), 'x');
  const f = new TextResources([root]).font('myfont');
  assert.deepEqual(f?.pages, ['gfx/fonts/myfont.dds']);
  assert.equal(new TextResources([root]).font('../etc/passwd'), null);
});

test('multiline = no: one line, cut with an ellipsis when it does not fit', () => {
  const f: FontData = { ...mini, chars: { ...mini.chars, 46: [0, 0, 2, 2, 0, 6, 3, 0] } };   // '.' is 3 px wide
  const wrapped = layoutText(f, 'AA BB', 14, 'left');
  assert.equal(wrapped.height, 20);                                // normal: wraps to two lines
  const one = layoutText(f, 'AA BB', 14, 'left', { single: true });
  assert.equal(one.height, 10);                                    // single: one line
  assert.ok(one.glyphs.length >= 1 && one.width <= 14);            // and it fits, ending in dots
  const fits = layoutText(f, 'AB', 40, 'left', { single: true });
  assert.equal(fits.glyphs.length, 2);                             // short text untouched
});
