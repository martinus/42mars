// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl
//
// The evolver (evolver/, #142) on the tiny hill of warriors/koenigstuhl:
// --graft W --donors <dir> (#308), the live part of one of our warriors and
// an SPL to its start inserted into a child, with the weight W next to those
// of --changes. genome_graft() itself is checked by the C unit test
// (test_graft()), the live part by test/evolver.test.js (42spectrum
// --donors); here the option reaches the children of a run, its start
// event, its state, a resume and the refusals. What the evolver's test files
// share is in test/evolver-common.js; built with cc, or prebuilt in M42_BIN
// (test/native.js). POSIX only.

import { after, before, test } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { copyFileSync, existsSync, mkdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { setup, cleanup, tmp, evolve, skip, TINY, run, events, without, stable, stateParam, root } from './evolver-common.js';

before(() => setup({ base: false }));
after(cleanup);

const donors = join(tmp, 'graft-donors');
const args = [...without(TINY, '--batches'), '--graft', '2000', '--more-changes', '0', '--donors', donors];
const instructions = (code) => code.split('\n').filter((l) => /^\s+[A-Z]{3}\.[A-Z]+\s/.test(l));

before(() => {
  if (skip) return;
  mkdirSync(donors, { recursive: true });
  for (const f of ['dwarf.red', 'imp.red']) copyFileSync(join(root, 'warriors', f), join(donors, f));
});

test('--graft: children with the live part of a donor, the same on any thread count and after a resume', { skip }, () => {
  const one = join(tmp, 'graft1'), three = join(tmp, 'graft3'), half = join(tmp, 'graft-half');
  run(one, [...args, '--threads', '1', '--batches', '4']);
  run(three, [...args, '--threads', '3', '--batches', '4']);
  run(half, [...args, '--threads', '2', '--batches', '2']);
  run(half, ['--threads', '2', '--batches', '2']);
  const a = stable(events(one));
  assert.deepEqual(stable(events(three)), a);
  assert.deepEqual(stable(events(half)), a);
  // the start event: the weight, the folder, the donors with their live parts
  assert.equal(a[0].params.graft, 2000);
  assert.equal(a[0].donors, donors);
  assert.deepEqual(a[0].donorWarriors, [
    { name: 'Dwarf', file: 'dwarf.red', length: 4, start: 1, from: 0, lines: 4 },
    { name: 'Imp', file: 'imp.red', length: 1, start: 0, from: 0, lines: 1 },
  ]);
  const state = readFileSync(join(one, 'state.txt'), 'utf8');
  assert.equal(stateParam(state, 'graft'), '2000');
  assert.match(state, new RegExp(`^donors-dir ${donors}$`, 'm'));
  // a child of one graft: its parent's instructions, a donor's live part and one SPL
  const code = new Map(a.filter((e) => e.type === 'enter').map((e) => [e.id, e.code]));
  const grafts = a.filter((e) => e.type === 'enter' && e.ops === 'graft' && code.has(e.parents[0]));
  assert.ok(grafts.length >= 3, `${grafts.length} children of one graft`);
  for (const e of grafts) {
    const child = instructions(e.code), parent = instructions(code.get(e.parents[0]));
    assert.ok([4 + 1, 1 + 1].includes(child.length - parent.length), `${child.length} after ${parent.length}`);
    assert.ok(child.some((l) => /^\s+SPL\.B\s+\$-?\d+,\s+\$0$/.test(l)), e.code);
  }
  // without --graft: no graft, no donors
  const none = join(tmp, 'graft-none');
  run(none, [...TINY, '--threads', '2', '--batches', '4']);
  const plain = events(none);
  assert.ok(!plain.some((e) => e.type === 'enter' && / ?graft/.test(e.ops)));
  assert.equal(plain[0].params.graft, 0);
  assert.deepEqual(plain[0].donorWarriors, []);
});

test('--graft: what it refuses', { skip }, () => {
  const refused = (name, more, pattern) => {
    const d = join(tmp, `graft-no-${name}`);
    const r = spawnSync(evolve, [d, ...without(TINY, '--batches'), '--batches', '1', ...more], { encoding: 'utf8', timeout: 60000 });
    assert.equal(r.status, 2, `${name}: ${r.stderr}`);
    assert.match(r.stderr, pattern, name);
    assert.ok(!existsSync(join(d, 'state.txt')), name);
  };
  refused('donors', ['--graft', '60'], /--graft W or --join W, and --donors <dir> together/);
  refused('weight', ['--donors', donors], /--graft W or --join W, and --donors <dir> together/);
  refused('gen', [...without(args, '--genome'), '--genome', 'gen'], /--graft and --join with --genome list/);
  refused('half', ['--graft', '2.5', '--donors', donors], /usage/);
  // a run that continues: no --graft of its own, and only with the donors it started with
  const d = join(tmp, 'graft-resume'), moved = join(tmp, 'graft-moved');
  mkdirSync(moved);
  copyFileSync(join(root, 'warriors', 'dwarf.red'), join(moved, 'dwarf.red'));
  run(d, [...without(args, '--donors'), '--donors', moved, '--batches', '1']);
  let r = spawnSync(evolve, [d, '--graft', '50', '--batches', '1'], { encoding: 'utf8', timeout: 60000 });
  assert.equal(r.status, 2, r.stderr);
  assert.match(r.stderr, /has a run; only --threads/);
  copyFileSync(join(root, 'warriors', 'imp.red'), join(moved, 'imp.red'));
  r = spawnSync(evolve, [d, '--batches', '1'], { encoding: 'utf8', timeout: 60000 });
  assert.equal(r.status, 2, r.stderr);
  assert.match(r.stderr, /the donors in .* are not those the run started with/);
});
