// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl
//
// The evolver (evolver/, #142) on the tiny hill of warriors/koenigstuhl:
// --join W --donors <dir> (#327), a donor whole in front of a child and a
// boot behind it that copies the donor away and starts both, with the
// weight W next to those of --changes. genome_join() itself is checked by
// the C unit test (test_join()), 42spectrum --changes join by
// test/evolver.test.js; here the option reaches the children of a run, its
// start event, its state, a resume and the refusals. What the evolver's test
// files share is in test/evolver-common.js; built with cc, or prebuilt in
// M42_BIN (test/native.js). POSIX only.

import { after, before, test } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { copyFileSync, existsSync, mkdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { setup, cleanup, tmp, evolve, skip, TINY, run, events, without, stable, stateParam, root } from './evolver-common.js';

before(() => setup({ base: false }));
after(cleanup);

const donors = join(tmp, 'join-donors');
const args = [...without(TINY, '--batches'), '--join', '2000', '--more-changes', '0', '--donors', donors];
const instructions = (code) => code.split('\n').filter((l) => /^\s+[A-Z]{3}\.[A-Z]+\s/.test(l));

before(() => {
  if (skip) return;
  mkdirSync(donors, { recursive: true });
  for (const f of ['dwarf.red', 'imp.red']) copyFileSync(join(root, 'warriors', f), join(donors, f));
});

test('--join: children with a donor copied away by a boot, the same on any thread count and after a resume', { skip }, () => {
  const one = join(tmp, 'join1'), three = join(tmp, 'join3'), half = join(tmp, 'join-half');
  run(one, [...args, '--threads', '1', '--batches', '4']);
  run(three, [...args, '--threads', '3', '--batches', '4']);
  run(half, [...args, '--threads', '2', '--batches', '2']);
  run(half, ['--threads', '2', '--batches', '2']);
  const a = stable(events(one));
  assert.deepEqual(stable(events(three)), a);
  assert.deepEqual(stable(events(half)), a);
  // the start event: the weight, no graft, the folder and the donors
  assert.equal(a[0].params.join, 2000);
  assert.equal(a[0].params.graft, 0);
  assert.equal(a[0].donors, donors);
  assert.deepEqual(a[0].donorWarriors.map((d) => [d.name, d.length, d.start]), [['Dwarf', 4, 1], ['Imp', 1, 0]]);
  const state = readFileSync(join(one, 'state.txt'), 'utf8');
  assert.equal(stateParam(state, 'join'), '2000');
  assert.equal(stateParam(state, 'graft'), '0');
  assert.match(state, new RegExp(`^donors-dir ${donors}$`, 'm'));
  // a child of one join: a donor's lines, its parent's, a MOV per donor line, SPL, ADD for Dwarf (start 1), JMP, two DATs; it starts at the boot
  const code = new Map(a.filter((e) => e.type === 'enter').map((e) => [e.id, e.code]));
  const joins = a.filter((e) => e.type === 'enter' && e.ops === 'join' && code.has(e.parents[0]));
  assert.ok(joins.length >= 3, `${joins.length} children of one join`);
  for (const e of joins) {
    const child = instructions(e.code), parent = instructions(code.get(e.parents[0]));
    const k = child.length - parent.length === 2 * 4 + 5 ? 4 : 1;
    assert.equal(child.length - parent.length, k === 4 ? 13 : 6, e.code);
    assert.equal(child.filter((l) => /^\s+MOV\.I\s+\{\d+,\s+<\d+$/.test(l)).length >= k, true, e.code);
    assert.match(e.code, new RegExp(`^\\s+ORG\\s+${k + parent.length}$`, 'm'));
    assert.match(child.at(-3), /^\s+JMP\.B\s+@2,\s+\$0$/, e.code);
  }
  // with --graft too: both kinds in the children
  const both = join(tmp, 'join-graft');
  run(both, [...args, '--graft', '2000', '--threads', '2', '--batches', '3']);
  const ops = new Set(events(both).filter((e) => e.type === 'enter').map((e) => e.ops));
  assert.ok(ops.has('join') && ops.has('graft'), [...ops].join(', '));
  // without --join: none
  const none = join(tmp, 'join-none');
  run(none, [...TINY, '--threads', '2', '--batches', '2']);
  const plain = events(none);
  assert.ok(!plain.some((e) => e.type === 'enter' && / ?join/.test(e.ops)));
  assert.equal(plain[0].params.join, 0);
});

test('--join: what it refuses', { skip }, () => {
  const refused = (name, more, pattern) => {
    const d = join(tmp, `join-no-${name}`);
    const base = without(without(TINY, '--batches'), ...(more.includes('--genome') ? ['--genome'] : []));
    const r = spawnSync(evolve, [d, ...base, '--batches', '1', ...more], { encoding: 'utf8', timeout: 60000 });
    assert.equal(r.status, 2, `${name}: ${r.stderr}`);
    assert.match(r.stderr, pattern, name);
    assert.ok(!existsSync(join(d, 'state.txt')), name);
  };
  refused('donors', ['--join', '60'], /--graft W or --join W, and --donors <dir> together/);
  refused('gen', ['--join', '60', '--donors', donors, '--genome', 'gen'], /--graft and --join with --genome list/);
  refused('half', ['--join', '2.5', '--donors', donors], /usage/);
  const d = join(tmp, 'join-resume');
  run(d, [...args, '--batches', '1']);
  const r = spawnSync(evolve, [d, '--join', '50', '--batches', '1'], { encoding: 'utf8', timeout: 60000 });
  assert.equal(r.status, 2, r.stderr);
  assert.match(r.stderr, /has a run; only --threads/);
});
