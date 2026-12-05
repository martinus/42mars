// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl
//
// The evolver (evolver/, #142) on the tiny hill of warriors/koenigstuhl:
// --mutable from-to,... (#339), the lines of the start warriors that may
// change, the others held still. genome_change() on lines held still is
// checked by the C unit test (test_mutable()); here the option reaches the
// children of a run, a resume keeps the lines held, the start event and the
// state have it, --mutable over every line is the run without it, and the
// refusals. What the evolver's test files share is in
// test/evolver-common.js; built with cc, or prebuilt in M42_BIN
// (test/native.js). POSIX only.

import { after, before, test } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setup, cleanup, tmp, evolve, spectrum, skip, TINY, run, events, without, stable, root } from './evolver-common.js';

before(() => setup({ base: false }));
after(cleanup);

// A Dwarf (lines 1 to 4, its start 2) between lines that only carry
// immediate values or point at each other, so that their code stays the same
// wherever they are: line 0 in front, lines 5 and 6 behind.
const start = join(tmp, 'mutable-start');
const HELD_FRONT = ['DAT.F #21, #22'];
const HELD_BACK = ['DAT.F #23, #24', 'DAT.F #25, $-1'];
const args = [...without(TINY, '--batches'), '--start', start, '--more-changes', '0'];
const instructions = (code) => code.split('\n').filter((l) => /^\s+[A-Z]{3}\.[A-Z]+\s/.test(l)).map((l) => l.trim().replace(/\s+/g, ' '));

before(() => {
  if (skip) return;
  mkdirSync(start, { recursive: true });
  writeFileSync(join(start, 'held-dwarf.red'), [';redcode-94', ';name Held Dwarf', '        DAT.F #21, #22', 'bomb    DAT.F #0, #0',
    'top     ADD.AB #4, bomb', '        MOV.I bomb, @bomb', '        JMP.B top, $0', '        DAT.F #23, #24', '        DAT.F #25, $-1',
    '        END top', ''].join('\n'));
});

test('--mutable: the held lines stay in every child, the same on any thread count and after a resume', { skip }, () => {
  const one = join(tmp, 'mutable1'), half = join(tmp, 'mutable-half');
  run(one, [...args, '--mutable', '1-4', '--threads', '1', '--batches', '4']);
  run(half, [...args, '--mutable', '1-4', '--threads', '2', '--batches', '2']);
  run(half, ['--threads', '3', '--batches', '2']);
  const a = stable(events(one));
  assert.deepEqual(stable(events(half)), a);
  assert.equal(a[0].mutable, '1-4');
  const state = readFileSync(join(one, 'state.txt'), 'utf8');
  assert.match(state, /^mutable 1-4$/m);
  // every newcomer: line 0 first, lines 5 and 6 last, its start among the lines between
  const enters = a.filter((e) => e.type === 'enter');
  const first = instructions(enters.find((e) => e.ops === 'start').code).join('\n');
  let differ = 0, longer = 0;
  for (const e of enters) {
    const lines = instructions(e.code);
    assert.deepEqual(lines.slice(0, 1), HELD_FRONT, e.code);
    assert.deepEqual(lines.slice(-2), HELD_BACK, e.code);
    const org = Number(/^\s+ORG\s+(\d+)$/m.exec(e.code)[1]);
    assert.ok(org >= 1 && org < lines.length - 2, e.code);
    differ += lines.join('\n') !== first;
    longer += lines.length > 7;
  }
  assert.ok(enters.length >= 8 && differ >= 6 && longer >= 2, `${enters.length} newcomers, ${differ} changed, ${longer} longer`);
  // without --mutable the held lines change too
  const free = join(tmp, 'mutable-none');
  run(free, [...args, '--threads', '2', '--batches', '4']);
  const plain = stable(events(free));
  assert.equal(plain[0].mutable, '');
  assert.ok(plain.some((e) => e.type === 'enter' && JSON.stringify(instructions(e.code).slice(-2)) !== JSON.stringify(HELD_BACK)));
  // --mutable over every line is the run without it: the same numbers drawn
  const all = join(tmp, 'mutable-all');
  run(all, [...args, '--mutable', '0-6', '--threads', '2', '--batches', '4']);
  const b = stable(events(all));
  assert.equal(b[0].mutable, '0-6');
  b[0].mutable = '';
  assert.deepEqual(b, plain);
});

test('--mutable: what it refuses', { skip }, () => {
  const refused = (name, more, pattern, base = args) => {
    const d = join(tmp, `mutable-no-${name}`);
    const r = spawnSync(evolve, [d, ...base, '--batches', '1', ...more], { encoding: 'utf8', timeout: 60000 });
    assert.equal(r.status, 2, `${name}: ${r.stderr}`);
    assert.match(r.stderr, pattern, name);
    assert.ok(!existsSync(join(d, 'state.txt')), name);
  };
  const only = /--mutable with --start and --genome list, not with --graft or --join/;
  refused('start', ['--mutable', '1-4'], only, without(TINY, '--batches'));
  refused('gen', ['--mutable', '1-4', '--genome', 'gen'], only, without(args, '--genome'));
  refused('join', ['--mutable', '1-4', '--join', '60', '--donors', start], only);
  refused('order', ['--mutable', '4-1'], /--mutable takes lines from 0 to 255/);
  refused('past', ['--mutable', '1-7'], /--mutable 1-7: a line past the end of .*held-dwarf\.red/);
});

test('42spectrum --mutable: the confirmed children and the damaged copies it writes keep the held lines; not with join', { skip }, () => {
  const out = join(tmp, 'mutable-spectrum');
  const tiny = ['--opponents', join(root, 'warriors/koenigstuhl/tiny'), '--size', '800', '--cycles', '2000', '--processes', '800',
    '--length', '20', '--distance', '20', '--panel', '8', '--children', '40', '--rounds', '20', '--confirm-rounds', '40', '--threads', '2'];
  const red = join(start, 'held-dwarf.red');
  const r = spawnSync(spectrum, [...tiny, '--mutable', '1-4', '--write', out, red], { encoding: 'utf8', timeout: 120000 });
  assert.equal(r.status, 0, r.stderr);
  const files = readdirSync(out);
  assert.ok(files.length >= 3, `${files.length} confirmed children`);
  for (const f of files) {
    assert.match(f, /^held-dwarf-[a-z-]+-\d+\.red$/);
    const lines = instructions(readFileSync(join(out, f), 'utf8'));
    assert.deepEqual([lines[0], ...lines.slice(-2)], [...HELD_FRONT, ...HELD_BACK], f);
  }
  // --damage: copies with 3 changes each, all in lines 1 to 4 (without --mutable most would change a line held here)
  const damaged = join(tmp, 'mutable-damaged');
  const d = spawnSync(spectrum, [...tiny, '--mutable', '1-4', '--damage', '3', '--damaged', '8', '--write', damaged, red], { encoding: 'utf8', timeout: 120000 });
  assert.equal(d.status, 0, d.stderr);
  const islands = readdirSync(damaged);
  assert.equal(islands.length, 8);
  for (const i of islands)
    for (const f of readdirSync(join(damaged, i))) {
      const lines = instructions(readFileSync(join(damaged, i, f), 'utf8'));
      assert.deepEqual([lines[0], ...lines.slice(-2)], [...HELD_FRONT, ...HELD_BACK], `${i}/${f}`);
    }
  const no = spawnSync(spectrum, [...tiny, '--mutable', '1-4', '--changes', 'insert,join', '--donors', start, red], { encoding: 'utf8', timeout: 60000 });
  assert.equal(no.status, 2, no.stderr);
  assert.match(no.stderr, /--mutable not with the changes graft and join/);
});
