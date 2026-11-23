import { test } from 'node:test';
import assert from 'node:assert/strict';
import { scaleForCells, formatScale } from '../core/scale.ts';

test('a 64x64 icon resized to 3 cells of 8 px gets scale 0.375', () => {
  assert.equal(scaleForCells({ w: 64, h: 64 }, 8, { w: 3 }), 0.375);
  assert.equal(scaleForCells({ w: 64, h: 64 }, 8, { h: 8 }), 1);
});

test('non-square sprites keep their aspect: width and height drive the same scale', () => {
  assert.equal(scaleForCells({ w: 100, h: 50 }, 8, { w: 5 }), 0.4);       // 40 px wide, 20 px high
  assert.equal(scaleForCells({ w: 100, h: 50 }, 8, { h: 5 }), 0.8);
  assert.equal(scaleForCells({ w: 100, h: 50 }, 8, { w: 5, h: 5 }), 0.8); // the larger wins
});

test('scale never reaches zero and scale 1 is left out of the file', () => {
  assert.equal(scaleForCells({ w: 64, h: 64 }, 8, { w: 0 }), 0.01);
  assert.equal(formatScale(1), undefined);
  assert.equal(formatScale(1.0004), undefined);
  assert.equal(formatScale(0.375), '0.375');
});
