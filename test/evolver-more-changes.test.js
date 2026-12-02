// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl
//
// The evolver (evolver/, #142) on the tiny hill of warriors/koenigstuhl:
// --more-changes P (#275), the chance in percent of one more change after
// each change of a child (35 by default, at most 6 changes). The counts are
// checked by the C unit test (test_more_changes()); here the option reaches
// the children of a run, its state, an island variant and the refusals.
// What the evolver's test files share is in test/evolver-common.js; built
// with cc, or prebuilt in M42_BIN (test/native.js). POSIX only.

import { after, before, test } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { copyFileSync, existsSync, mkdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { setup, cleanup, tmp, evolve, skip, TINY, run, events, without, stateParam, root } from './evolver-common.js';

before(() => setup({ base: false }));
after(cleanup);

const NOT_BRED = new Set(['start', 'random', 'reintroduce']);
// The number of changes of each child of a run that entered, from the ops of its enter line.
const changes = (evs) => evs.filter((e) => e.type === 'enter' && !NOT_BRED.has(e.ops)).map((e) => e.ops.split(' ').length);

test('--more-changes: 0 gives every child one change, 100 nearly six; the start event, the state and an island variant have it', { skip }, () => {
  const args = [...without(TINY, '--batch'), '--batch', '32', '--threads', '4', '--batches', '4'];
  const one = join(tmp, 'more0');
  run(one, [...args, '--more-changes', '0']);
  const a = events(one), na = changes(a);
  assert.equal(a[0].params.moreChanges, 0);
  assert.equal(stateParam(readFileSync(join(one, 'state.txt'), 'utf8'), 'moreChanges'), '0');
  assert.ok(na.length >= 10, `${na.length} children`);
  assert.deepEqual([...new Set(na)], [1]);
  // the children of the start warriors in the first batch too
  const start = join(tmp, 'more-start'), started = join(tmp, 'more0-start');
  mkdirSync(start);
  copyFileSync(join(root, 'warriors', 'dwarf.red'), join(start, 'dwarf.red'));
  run(started, [...without(TINY, '--batch'), '--batch', '128', '--threads', '4', '--batches', '1', '--start', start, '--more-changes', '0']);
  const ns = changes(events(started));
  assert.ok(ns.length >= 10, `${ns.length} children of the start`);
  assert.deepEqual([...new Set(ns)], [1]);
  // the default, and a run of islands whose second variant has 100
  const isl = join(tmp, 'more-islands');
  run(isl, [...args, '--islands', '2', '--migrate', '0', '--island-variant', '', '--island-variant', '--more-changes 100']);
  const b = events(join(isl, 'island-01')), c = events(join(isl, 'island-02'));
  assert.deepEqual([b[0].params.moreChanges, c[0].params.moreChanges], [35, 100]);
  const nb = changes(b), nc = changes(c);
  assert.ok(nb.includes(1) && nb.some((n) => n > 1), `the default: ${nb}`);
  assert.ok(nc.length >= 10 && Math.min(...nc) >= 3 && nc.filter((n) => n === 6).length > nc.length / 2, `100: ${nc}`);
});

test('--more-changes: what it refuses', { skip }, () => {
  for (const value of ['101', '2.5', '-1', 'x']) {
    const d = join(tmp, `more-no-${value}`);
    const r = spawnSync(evolve, [d, ...TINY, '--more-changes', value, '--batches', '1'], { encoding: 'utf8', timeout: 60000 });
    assert.equal(r.status, 2, `${value}: ${r.stderr}`);
    assert.match(r.stderr, /usage/);
    assert.ok(!existsSync(join(d, 'state.txt')));
  }
  // a run that continues keeps its number
  const d = join(tmp, 'more-resume');
  run(d, [...TINY, '--batches', '1']);
  const r = spawnSync(evolve, [d, '--more-changes', '50', '--batches', '1'], { encoding: 'utf8', timeout: 60000 });
  assert.equal(r.status, 2, r.stderr);
  assert.match(r.stderr, /has a run; only --threads/);
});
