import { test } from 'node:test';
import assert from 'node:assert/strict';
import { parse, serialize } from '../core/clausewitz.ts';

test('parses nested blocks, glued tokens and comments', () => {
  const b = parse('guiTypes = {\n a = { x=-606 y =78}\n # c\n name = "A b" list = { 1 2 3 }\n}');
  assert.equal(b.e.length, 1);
  const out = serialize(b);
  const again = parse(out);
  assert.deepEqual(again, b);
});

test('percent values stay verbatim', () => {
  const b = parse('size = { width=550 height=100%% }');
  assert.match(serialize(b), /height = 100%%/);
});

test('reports line of unbalanced block', () => {
  assert.throws(() => parse('a = {\n b = 1\n', 'f.gui', { strict: true }), /f\.gui:\d+: missing \}/);
  const w: string[] = [];
  assert.equal(parse('a = {\n b = 1\n', 'f.gui', { warnings: w }).e.length, 1);
  assert.equal(w.length, 1);
});
