// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl
//
// The evolver (evolver/, #142) on the tiny hill of warriors/koenigstuhl:
// --island-panels kinds with --panel-kind (#184). An island with
// --panel-kind K has a panel of the strongest warriors of kind K in the pick's
// sample; one without it gets the panel --island-panels own gives it. What
// the evolver's test files share is in test/evolver-common.js; built with
// cc, or prebuilt in M42_BIN (test/native.js). POSIX only.

import { after, before, test } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { existsSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { setup, cleanup, tmp, evolve, skip, TINY, run, events, without, stable, stateParam } from './evolver-common.js';

before(() => setup({ base: false }));
after(cleanup);

const PAPER = 'copies itself with many processes (paper)', IMP = 'runs copies of its code, few processes (imp, a stone that moves)';
const files = (ws) => ws.map((w) => w.file);
const pickOf = (ev) => ev.find((e) => e.type === 'pick');

test('--island-panels kinds: an island with --panel-kind gets the strongest warriors of that kind in the sample, the others the panels of own; one holdout in no panel', { skip }, () => {
  // a panel of 10 by kinds from a sample of 80, whose candidates are its strongest 40
  const args = [...without(TINY, '--panel-choice', '--panel'), '--panel-choice', 'kinds', '--pick-sample', '80', '--panel', '10', '--migrate', '0', '--islands', '4'];
  const variants = ['--island-variant', '', '--island-variant', '--panel-kind paper', '--island-variant', '', '--island-variant', '--panel-kind imp'];
  const dir = join(tmp, 'kinds');
  run(dir, [...args, '--island-panels', 'kinds', ...variants, '--threads', '3', '--batches', '2']);
  assert.equal(events(dir, 'islands.jsonl')[0].islandPanels, 'kinds');
  const all = [1, 2, 3, 4].map((i) => events(join(dir, `island-0${i}`)));
  const panels = all.map((ev) => files(ev[0].panel));
  assert.deepEqual(all.map((ev) => ev[0].params.panelKind), ['all', 'paper', 'all', 'imp']);
  assert.deepEqual([1, 2, 3, 4].map((i) => stateParam(readFileSync(join(dir, `island-0${i}`, 'state.txt'), 'utf8'), 'panelKind')), ['0', '1', '0', '2']);
  for (const [k, kind] of [[1, PAPER], [3, IMP]]) {
    // 10 of the kind, named by the island's pick
    const pick = pickOf(all[k]);
    assert.deepEqual(files(pick.picked), panels[k]);
    assert.equal(pick.picked.length, 10, `island ${k + 1}`);
    assert.ok(pick.picked.every((p) => p.kind === kind), pick.picked.map((p) => p.kind).join(' | '));
    // the strongest of the kind: one the mixed islands picked that is stronger than the weakest of the panel is in it
    const weakest = Math.max(...pick.picked.map((p) => p.rank));
    const seen = [0, 2].flatMap((i) => pickOf(all[i]).picked).filter((p) => p.kind === kind && p.rank < weakest);
    assert.ok(seen.length, `island ${k + 1}: the mixed islands picked none of the kind stronger than rank ${weakest}: the check says nothing`);
    for (const p of seen) assert.ok(panels[k].includes(p.file), `island ${k + 1}: ${p.file} (rank ${p.rank}) is stronger than rank ${weakest}`);
  }
  // the imps reach past the 40 candidates of the mixed islands: a kind takes from the whole sample
  assert.ok(Math.max(...pickOf(all[3]).picked.map((p) => p.rank)) >= 40, pickOf(all[3]).picked.map((p) => p.rank).join(' '));
  // the islands without a kind: the panels of --island-panels own with the same seed
  const own = join(tmp, 'kinds-own');
  run(own, [...args, '--island-panels', 'own', '--island-variant', '', '--threads', '2', '--batches', '1']);
  for (const i of [1, 3]) assert.deepEqual(panels[i - 1], files(events(join(own, `island-0${i}`))[0].panel), `island ${i}`);
  // the holdout: the same for every island, in no panel
  for (const ev of all) {
    assert.deepEqual(files(ev[0].holdout), files(all[0][0].holdout));
    for (const p of panels) assert.ok(!files(ev[0].holdout).some((f) => p.includes(f)), 'a holdout warrior in a panel');
  }
  // the same stopped and continued on another thread count
  const again = join(tmp, 'kinds-resumed');
  run(again, [...args, '--island-panels', 'kinds', ...variants, '--threads', '1', '--batches', '1']);
  run(again, ['--threads', '4', '--batches', '1']);
  [1, 2, 3, 4].forEach((i) => assert.deepEqual(stable(events(join(again, `island-0${i}`))), stable(all[i - 1]), `island ${i}`));
});

test('--panel-kind: what it refuses', { skip }, () => {
  const args = [...without(TINY, '--panel-choice', '--panel'), '--panel-choice', 'kinds', '--pick-sample', '80', '--panel', '6'];
  const cases = [
    [['--panel-kind', 'paper'], /--panel-kind with --islands and --island-panels kinds/],
    [['--islands', '2', '--panel-kind', 'paper'], /--panel-kind with --island-panels kinds/],
    [['--islands', '2', '--island-panels', 'own', '--island-variant', '', '--island-variant', '--panel-kind imp'], /--panel-kind with --island-panels kinds/],
    [['--islands', '2', '--island-panels', 'kinds', '--panel-kind', 'wizard'], /usage/],
    [['--islands', '1', '--island-panels', 'kinds'], /--island-panels kinds with 2 islands or more/],
    [['--islands', '2', '--island-panels', 'kinds', '--ladder'], /--ladder with --islands needs --island-panels own/],
  ];
  for (const [extra, message] of cases) {
    const d = join(tmp, 'kind-no');
    const r = spawnSync(evolve, [d, ...args, ...extra, '--batches', '1'], { encoding: 'utf8', timeout: 60000 });
    assert.equal(r.status, 2, `${extra.join(' ')}: ${r.stderr}`);
    assert.match(r.stderr, message, extra.join(' '));
    assert.ok(!existsSync(d), extra.join(' '));
  }
  // a kind with fewer warriors in the sample than the panel (of the 80, 10 imps by the style of the pick): refused with how many
  // there are
  const few = spawnSync(evolve, [join(tmp, 'kind-few'), ...without(args, '--panel'), '--panel', '20', '--islands', '2', '--island-panels', 'kinds',
    '--island-variant', '', '--island-variant', '--panel-kind imp', '--batches', '1'], { encoding: 'utf8', timeout: 60000 });
  assert.notEqual(few.status, 0);
  assert.match(few.stderr, /--panel-kind imp: \d+ warriors of that kind in the sample of 80 for a panel of 20/);
});
