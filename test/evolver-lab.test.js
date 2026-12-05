// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl
//
// The lab of the evolver (#283): tools/lab.js (the runs of an experiment, the
// numbers of two arms, the rule) on scores made up here, and tools/lab.mjs
// (the queue) on small runs of 42evolve on the tiny hill: a sprint of two
// arms and two seeds, a sprint its rule stops, a run that is stopped and
// continued, and what the queue refuses. What the evolver's test files share
// is in test/evolver-common.js; built with cc, or prebuilt in M42_BIN
// (test/native.js). The runs are POSIX only.

import { after, before, test } from 'node:test';
import assert from 'node:assert/strict';
import { spawn, spawnSync } from 'node:child_process';
import { copyFileSync, existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { BEDS, CHANGES, checkExperiment, compare, judge, ledgerRows, paired, pool, readScores, runsOf, sd, shouldStop, splitOptions, startPlan, verdictText } from '../tools/lab.js';
import { setup, cleanup, root, tmp, skip, TINY, evolve, events, stable, without, run as evolveRun } from './evolver-common.js';
import { slowdown } from './load.js';

before(() => setup({ base: false }));
after(cleanup);

const near = (a, b, text) => assert.ok(Math.abs(a - b) < 1e-9, `${text}: ${a} is not ${b}`);

// ------------------------------------------------------------ tools/lab.js

test('lab: the difference of two arms, of pairs and of several sprints, with its standard error', () => {
  // means 2 and 4, standard deviations 1 and 2: the error is sqrt(1/3 + 4/3)
  const c = compare([1, 2, 3], [2, 4, 6]);
  near(c.diff, 2, 'diff');
  near(c.se, Math.sqrt(5 / 3), 'se');
  near(c.z, 2 / Math.sqrt(5 / 3), 'z');
  near(sd([2, 4, 6]), 2, 'sd');
  assert.equal(sd([7]), 0);
  // one try per arm has no spread: no z, never an infinite one
  assert.deepEqual(compare([1], [5]), { diff: 4, se: 0, z: null });
  const p = paired([1, 2, 3]);
  near(p.diff, 2, 'paired diff');
  near(p.se, 1 / Math.sqrt(3), 'paired se');
  // two sprints: the mean of the differences, the errors add as squares
  const q = pool([{ diff: 2, se: 1 }, { diff: 4, se: 2 }]);
  near(q.diff, 3, 'pooled diff');
  near(q.se, Math.sqrt(5) / 2, 'pooled se');
  near(q.z, 6 / Math.sqrt(5), 'pooled z');
});

const SPRINT = { issue: 9, name: 't', question: 'does --x help?', bed: 'sprint', binary: '/bin/true', islands: 8, seeds: [1, 2], arms: [{ name: 'control' }, { name: 'arm', options: '--x 1 --y' }] };
const TINY500 = { issue: 9, name: 'u', question: 'does --x help?', bed: 'tiny500', commit: 'abcdef1', seeds: [201, 217, 233], arms: [{ name: 'control', options: '' }, { name: 'arm', options: '--x 1 --island-variant "--y 2"' }] };

test('lab: the runs of an experiment: a sprint is one run per seed with its arms as island variants, tiny500 a run per arm and seed', () => {
  assert.deepEqual(splitOptions('--a 1  "--b 2 --c" d'), ['--a', '1', '--b 2 --c', 'd']);
  assert.deepEqual(splitOptions(undefined), []);
  const s = checkExperiment(SPRINT);
  assert.deepEqual(s.checkpoints, [25, 50]);
  assert.deepEqual(s.rule, { drop: 0, keep: 2, stop: -2 });
  assert.equal(s.budgetHours, 8);
  const runs = runsOf(s);
  assert.deepEqual(runs.map((r) => [r.name, r.seed, r.arm, r.reused]), [['9-t-1', 1, null, false], ['9-t-2', 2, null, false]]);
  assert.deepEqual(runs[1].args, ['--opponents', 'warriors/koenigstuhl/94nop', '--islands', '8', '--island-panels', 'own', '--migrate', '0', '--changes', CHANGES,
    '--select-after', '25', '--batches', '51', '--seed', '2', '--island-variant', '', '--island-variant', '--x 1 --y']);
  // a run that exists takes the place of one of the plan
  assert.deepEqual(runsOf(checkExperiment({ ...SPRINT, reuse: { '9-t-2': 'old-run' } })).map((r) => [r.name, r.reused]), [['9-t-1', false], ['old-run', true]]);
  // the start of each island: of its arm, else of the experiment; nth counts the islands of one arm
  assert.equal(startPlan(s), null);
  assert.deepEqual(startPlan(checkExperiment({ ...SPRINT, islands: 4, start: 'a.red', arms: [{ name: 'control' }, { name: 'arm', start: 'dir' }] })),
    [{ island: 1, arm: 0, start: 'a.red', nth: 0 }, { island: 2, arm: 1, start: 'dir', nth: 0 }, { island: 3, arm: 0, start: 'a.red', nth: 1 }, { island: 4, arm: 1, start: 'dir', nth: 1 }]);

  const t = checkExperiment(TINY500);
  const truns = runsOf(t);
  assert.deepEqual(truns.map((r) => [r.name, r.seed, r.arm]), [['9-u-control-201', 201, 0], ['9-u-arm-201', 201, 1], ['9-u-control-217', 217, 0], ['9-u-arm-217', 217, 1], ['9-u-control-233', 233, 0], ['9-u-arm-233', 233, 1]]);
  assert.deepEqual(truns[1].args, [...BEDS.tiny500.base, '--select-after', '250', '--batches', '501', '--seed', '201', '--x', '1', '--island-variant', '--y 2']);
  assert.deepEqual(truns[0].args.slice(-2), ['--seed', '201']);
});

test('lab: an experiment that is wrong is refused, by what is wrong', () => {
  const bad = (change, re) => assert.throws(() => checkExperiment({ ...SPRINT, ...change }), re, JSON.stringify(change));
  bad({ issue: 0 }, /"issue"/);
  bad({ name: 'With Space' }, /"name"/);
  bad({ question: ' ' }, /"question"/);
  bad({ bed: 'gate' }, /"bed" is one of sprint, tiny500/);
  bad({ commit: 'abcdef1' }, /one of "commit"/); // both
  bad({ binary: undefined }, /one of "commit"/); // none
  bad({ binary: undefined, commit: 'main' }, /"commit" is a commit hash/);
  bad({ arms: [] }, /"arms"/);
  bad({ arms: [{ name: 'a' }, { name: 'a' }] }, /two arms are called a/);
  bad({ arms: [{ name: 'a', options: ['--x'] }] }, /one string/);
  bad({ seeds: [1, 1] }, /"seeds"/);
  bad({ seeds: [] }, /"seeds"/);
  bad({ checkpoints: [25, 60] }, /"checkpoints"/);
  bad({ checkpoints: [50, 25] }, /"checkpoints"/);
  bad({ base: ['--seed', '3', '--islands', '8'] }, /"base" has --seed/);
  bad({ islands: 9 }, /9 islands do not divide into 2 arms/);
  bad({ islands: 1 }, /2 islands or more/);
  bad({ arms: [{ name: 'a', start: 'x.red' }, { name: 'b' }] }, /some arms have a "start"/);
  bad({ budgetHours: 0 }, /"budgetHours"/);
  // more than 8 hours needs Martin's OK in the file
  bad({ budgetHours: 9 }, /9 hours are more than 8.*"approved"/);
  assert.equal(checkExperiment({ ...SPRINT, budgetHours: 9, approved: 'Martin, 1st December 2026' }).budgetHours, 9);
  assert.throws(() => checkExperiment({ ...TINY500, arms: [{ name: 'a' }, { name: 'b', start: 'x.red' }] }), /bed sprint only/);
  // one arm, or "rule": "none": a report without a rule
  assert.equal(checkExperiment({ ...SPRINT, islands: 8, arms: [{ name: 'only' }] }).rule, null);
  assert.equal(checkExperiment({ ...SPRINT, rule: 'none' }).rule, null);
  assert.deepEqual(checkExperiment({ ...SPRINT, rule: { stop: null } }).rule, { drop: 0, keep: 2, stop: null });
});

// The scores of a run made up: per batch the scores of each arm's islands; island i has arm (i - 1) mod arms.
const scoresOf = (byBatch, ended = false) => ({
  variants: null, ended,
  scores: new Map(Object.entries(byBatch).map(([b, arms]) => [Number(b), arms[0].flatMap((_, j) => arms.map((a, k) => ({ island: j * arms.length + k + 1, score: a[j], name: `w${k}${j}` })))])),
});
const C = [100, 102, 98, 100]; // the control: mean 100, standard deviation sqrt(8/3)
const plus = (d) => C.map((x) => x + d); // an arm d above it: z = d / sqrt(4/3)

test('lab: the rule of a sprint: drop at z <= 0, else the next seed, keep at z >= 2 over all of them', () => {
  const exp = checkExperiment(SPRINT);
  // nothing played
  let v = judge(exp, [null, null]);
  assert.deepEqual([v.state, v.verdict, v.next, v.tables.length], ['open', null, '9-t-1', 0]);
  assert.equal(v.arms[0].verdict, 'open');
  // the first sprint at its first score: going, no verdict from batch 25
  v = judge(exp, [scoresOf({ 25: [C, plus(-1)] }), null]);
  assert.deepEqual([v.state, v.verdict, v.next], ['open', null, '9-t-1']);
  assert.equal(v.arms[0].runs, 0);
  near(v.tables[0].rows[1].diff, -1, 'diff at 25');
  // z = 1 / sqrt(4/3) = 0.87 at batch 50: the second seed
  v = judge(exp, [scoresOf({ 25: [C, plus(-1)], 50: [C, plus(1)] }), null]);
  assert.deepEqual([v.state, v.verdict, v.next], ['open', null, '9-t-2']);
  near(v.arms[0].z, 1 / Math.sqrt(4 / 3), 'z');
  assert.deepEqual(v.tables.map((t) => [t.run, t.batch]), [['9-t-1', 25], ['9-t-1', 50]]);
  assert.deepEqual([v.tables[1].rows[0].arm, v.tables[1].rows[0].n, v.tables[1].rows[0].mean, v.tables[1].rows[0].best, v.tables[1].rows[0].bestIsland, v.tables[1].rows[0].bestName], ['control', 4, 100, 102, 3, 'w01']);
  // exactly 0 drops: the rule says z <= 0
  v = judge(exp, [scoresOf({ 50: [C, plus(0)] }), null]);
  assert.deepEqual([v.state, v.verdict, v.next, v.arms[0].verdict], ['done', 'drop', null, 'drop']);
  v = judge(exp, [scoresOf({ 50: [C, plus(-1)] }), null]);
  assert.deepEqual([v.state, v.verdict, v.next], ['done', 'drop', null]);
  // two sprints at +1: z = 1 / sqrt(2/3) = 1.22, below 2
  v = judge(exp, [scoresOf({ 50: [C, plus(1)] }), scoresOf({ 50: [C, plus(1)] })]);
  assert.deepEqual([v.state, v.verdict, v.next, v.arms[0].runs], ['done', 'drop', null, 2]);
  near(v.arms[0].z, 1 / Math.sqrt(2 / 3), 'pooled z');
  // two sprints at +1.7: z = 2.08
  v = judge(exp, [scoresOf({ 50: [C, plus(1.7)] }), scoresOf({ 50: [C, plus(1.7)] })]);
  assert.deepEqual([v.state, v.verdict, v.arms[0].verdict], ['done', 'keep', 'keep']);
  // the second sprint is still going: open, and only the first counts
  v = judge(exp, [scoresOf({ 50: [C, plus(1)] }), scoresOf({ 25: [C, plus(9)] })]);
  assert.deepEqual([v.state, v.next, v.arms[0].runs], ['open', '9-t-2', 1]);
  // a sprint that ended at its first score was stopped by the rule
  v = judge(exp, [scoresOf({ 25: [C, plus(-9)] }, true), null]);
  assert.deepEqual([v.state, v.verdict, v.arms[0].verdict], ['done', 'drop', 'drop']);
  // the second sprint was stopped at its first score: a drop, though both together are at z = 3.5 / sqrt(2/3)
  v = judge(exp, [scoresOf({ 50: [C, plus(10)] }), scoresOf({ 25: [C, plus(-3)] }, true)]);
  assert.ok(v.arms[0].z > 2, `z ${v.arms[0].z}`);
  assert.deepEqual([v.state, v.verdict, v.arms[0].verdict], ['done', 'drop', 'drop']);
  // a run that ended without any score is not done: the queue fails on it, the rule does not pass it by
  v = judge(exp, [scoresOf({}, true), null]);
  assert.deepEqual([v.state, v.next], ['open', '9-t-1']);
});

test('lab: an arm that was dropped stays dropped, the others go on; no rule gives a report', () => {
  const exp = checkExperiment({ ...SPRINT, islands: 12, arms: [{ name: 'control' }, { name: 'a' }, { name: 'b' }] });
  // a is behind after the first sprint, b ahead: a second sprint, for b
  let v = judge(exp, [scoresOf({ 50: [C, plus(-1), plus(1)] }), null]);
  assert.deepEqual([v.state, v.next, v.arms.map((a) => a.verdict)], ['open', '9-t-2', ['drop', 'open']]);
  // in it a is far ahead: over both it has z > 2, and stays dropped; b at +1 and +3.7 has z = 2.35 / sqrt(2/3)
  v = judge(exp, [scoresOf({ 50: [C, plus(-1), plus(1)] }), scoresOf({ 50: [C, plus(20), plus(3.7)] })]);
  assert.ok(v.arms[0].z > 2, `a has z ${v.arms[0].z}`);
  assert.deepEqual([v.state, v.verdict, v.arms.map((a) => a.verdict)], ['done', 'keep', ['drop', 'keep']]);
  // both behind: no second sprint
  v = judge(exp, [scoresOf({ 50: [C, plus(-1), plus(-2)] }), null]);
  assert.deepEqual([v.state, v.verdict, v.next], ['done', 'drop', null]);

  const none = checkExperiment({ ...SPRINT, rule: 'none' });
  v = judge(none, [scoresOf({ 50: [C, plus(-5)] }), null]);
  assert.deepEqual([v.state, v.verdict, v.next, v.arms[0].verdict], ['open', null, '9-t-2', 'open']);
  v = judge(none, [scoresOf({ 50: [C, plus(-5)] }), scoresOf({ 50: [C, plus(-5)] })]);
  assert.deepEqual([v.state, v.verdict, v.next], ['done', 'report', null]);
  near(v.arms[0].diff, -5, 'the difference is there without a rule');
});

test('lab: a sprint stops at its first score when every arm is at z <= -2 there, and only then', () => {
  const exp = checkExperiment(SPRINT);
  assert.equal(shouldStop(exp, scoresOf({ 25: [C, plus(-9)] })), true);
  // z = -2.3 / sqrt(4/3) = -1.99
  assert.equal(shouldStop(exp, scoresOf({ 25: [C, plus(-2.3)] })), false);
  assert.equal(shouldStop(exp, scoresOf({ 25: [C, plus(-2.32)] })), true);
  assert.equal(shouldStop(exp, scoresOf({ 25: [C, plus(-9)], 50: [C, plus(-9)] })), false, 'at its last score a run ends by itself');
  assert.equal(shouldStop(exp, scoresOf({})), false);
  assert.equal(shouldStop(exp, null), false);
  assert.equal(shouldStop(checkExperiment({ ...SPRINT, rule: 'none' }), scoresOf({ 25: [C, plus(-9)] })), false);
  assert.equal(shouldStop(checkExperiment({ ...SPRINT, rule: { stop: null } }), scoresOf({ 25: [C, plus(-9)] })), false);
  // of two arms one far behind and one not: the run goes on
  const three = checkExperiment({ ...SPRINT, islands: 12, arms: [{ name: 'control' }, { name: 'a' }, { name: 'b' }] });
  assert.equal(shouldStop(three, scoresOf({ 25: [C, plus(-9), plus(1)] })), false);
  assert.equal(shouldStop(three, scoresOf({ 25: [C, plus(-9), plus(-8)] })), true);
  assert.equal(shouldStop(checkExperiment(TINY500), scoresOf({ 250: [C, plus(-9)] })), false, 'arms that are runs never stop');
});

test('lab: arms that are runs: the mean of a run against the control of its seed, kept only when ahead on every seed', () => {
  const exp = checkExperiment({ ...TINY500, seeds: [1, 2, 3, 4, 5] });
  // a run is its islands; runs in the order of runsOf(): control and arm of seed 1, of seed 2, ...
  const one = (m) => ({ variants: null, ended: false, scores: new Map([[250, [{ island: 1, score: m - 11, name: 'a' }, { island: 2, score: m - 9, name: 'b' }]], [500, [{ island: 1, score: m - 1, name: 'a' }, { island: 2, score: m + 1, name: 'b' }]]]) });
  const runs = (diffs) => diffs.flatMap((d) => [one(150), d === null ? null : one(150 + d)]);
  let v = judge(exp, runs([3, 4, 5, 4, null]));
  assert.deepEqual([v.state, v.verdict, v.next, v.arms[0].runs, v.arms[0].verdict], ['open', null, '9-u-arm-5', 4, 'open']);
  v = judge(exp, runs([3, 4, 5, 4, 4]));
  assert.deepEqual([v.state, v.verdict, v.next, v.arms[0].ahead], ['done', 'keep', null, 5]);
  near(v.arms[0].diff, 4, 'the mean of the differences');
  near(v.arms[0].se, sd([3, 4, 5, 4, 4]) / Math.sqrt(5), 'their standard error');
  // z = 3.9 with one seed behind: dropped
  v = judge(exp, runs([-0.1, 10, 10, 10, 10]));
  assert.ok(v.arms[0].z > 2);
  assert.deepEqual([v.verdict, v.arms[0].ahead], ['drop', 4]);
  // ahead on every seed at z = 1.6: dropped
  v = judge(exp, runs([0.1, 9, 0.1, 9, 0.1]));
  assert.ok(v.arms[0].z < 2 && v.arms[0].z > 1);
  assert.equal(v.verdict, 'drop');
  // the table has a row per arm of a seed, the arm with its difference
  const t = v.tables.find((x) => x.run === 'seed 2' && x.batch === 500);
  assert.deepEqual(t.rows.map((r) => [r.arm, r.mean, r.best, r.folder, r.diff]), [['control', 150, 151, '9-u-control-2', undefined], ['arm', 159, 160, '9-u-arm-2', 9]]);
});

test('lab: the verdict as text and the row of the ledger', () => {
  const exp = checkExperiment(SPRINT);
  const v = judge(exp, [scoresOf({ 50: [C, plus(1.7)] }), scoresOf({ 50: [C, plus(1.7)] })]);
  const text = verdictText(exp, v, 7.25).split('\n');
  assert.equal(text[0], '**9-t** (#9, sprint): does --x help?');
  assert.ok(text.includes('| 9-t-2 | 50 | arm | 4 | 101.7 | 1.6 | 103.7 (w11, island 4) | +1.7 | 1.15 | +1.47 |'), text.join('\n'));
  assert.ok(text.includes('| 9-t-2 | 50 | control | 4 | 100.0 | 1.6 | 102.0 (w01, island 3) |  |  |  |'), text.join('\n'));
  assert.ok(text.includes('- `arm` against `control`, 2 sprints: +1.7 ± 0.82, z = +2.08: **keep**'), text.join('\n'));
  assert.ok(text.includes('- **Verdict: keep.** The rule: z ≤ 0 after a sprint drops an arm; all 2 sprints together at z ≥ 2 keep it; a sprint stops at batch 25 when every arm is at z ≤ -2.'), text.join('\n'));
  assert.equal(text.at(-1), '- Machine time: 7.3 h of 8.');
  const open = verdictText(exp, judge(exp, [scoresOf({ 50: [C, plus(-1.7)] }, false), null])).split('\n');
  assert.ok(open.includes('- `arm` against `control`, 1 sprint: −1.7 ± 1.15, z = −1.47: **drop**'), open.join('\n'));
  assert.deepEqual(ledgerRows([{ date: '2026-12-01', id: '9-t', issue: 9, bed: 'sprint', question: 'q?', verdict: 'keep', hours: 7.25, arms: [{ name: 'arm', diff: 1.7, se: 0.8165 }] }]),
    ['| 2026-12-01 | #9 | `9-t` | sprint | q? | `arm` +1.7 ± 0.8 | keep | 7.3 |']);
});

// ------------------------------------------------------------ tools/lab.mjs

// A lab folder and a folder for its runs, of one test.
function labOf(name, cfg = {}) {
  const lab = join(tmp, name, 'lab'), runs = join(tmp, name, 'runs');
  mkdirSync(lab, { recursive: true });
  mkdirSync(runs, { recursive: true });
  writeFileSync(join(lab, 'config.json'), JSON.stringify({ poll: 0.1, idle: false, threads: 2, ...cfg }));
  const env = { ...process.env, LAB: lab, LAB_RUNS: runs };
  const call = (...args) => spawnSync(process.execPath, [join(root, 'tools/lab.mjs'), ...args], { encoding: 'utf8', timeout: Math.ceil(240000 * slowdown()), env });
  const file = (exp) => {
    const f = join(tmp, name, `${exp.issue}-${exp.name}.json`);
    writeFileSync(f, JSON.stringify(exp));
    return f;
  };
  return { lab, runs, env, call, file, dir: (run) => join(runs, `42evolve.${run}`), state: (id) => JSON.parse(readFileSync(join(lab, 'state', `${id}.json`), 'utf8')), log: () => readFileSync(join(lab, 'lab.log'), 'utf8') };
}
// the tiny hill of the tests as the base of an experiment: 4 islands without migration, 5 rounds a score
const base = () => [...without(TINY, '--seed'), '--list', '16', '--survivors', '8', '--islands', '4', '--migrate', '0', '--score-rounds', '5'];
const experimentOf = (more) => ({ issue: 283, name: 'x', question: 'a test', bed: 'sprint', binary: evolve, base: base(), checkpoints: [2, 4], seeds: [5, 6], arms: [{ name: 'plain', options: '' }, { name: 'ties', options: '--tie-points 0' }], ...more });

test('lab run: a sprint of two arms and two seeds, the start of each island, the verdict, the ledger', { skip }, () => {
  // the pass is a line in a file here: it is started, and takes no events
  const l = labOf('sprint', { pass: `echo started >> ${join(tmp, 'sprint', 'passes.txt')}` });
  // the arm's start is a folder of islands: its first island takes the first, its second the second
  const start = join(tmp, 'sprint', 'start');
  for (const [d, f] of [['island-01', 'dwarf.red'], ['island-02', 'second.red']]) {
    mkdirSync(join(start, d), { recursive: true });
    copyFileSync(join(root, 'warriors', 'dwarf.red'), join(start, d, f));
  }
  // z <= -1000 never: the second sprint is played whatever the first says
  const exp = experimentOf({ start: 'warriors/imp.red', arms: [{ name: 'plain', options: '' }, { name: 'ties', options: '--tie-points 0', start }], rule: { drop: -1000, stop: null } });
  const added = l.call('add', l.file(exp));
  assert.equal(added.status, 0, added.stderr);
  assert.match(added.stdout, /283-x: added to the queue \(2 runs at most, 8 h\)/);
  assert.match(l.call('status').stdout, /283-x +0\.0 h of 8 +next: 283-x-5/);
  const r = l.call('run', '--once');
  assert.equal(r.status, 0, r.stderr + l.log());

  const checked = checkExperiment(exp), scores = ['283-x-5', '283-x-6'].map((n) => readScores(l.dir(n)));
  for (const [k, n] of ['283-x-5', '283-x-6'].entries()) {
    assert.deepEqual([...scores[k].scores.keys()], [2, 4], n);
    assert.deepEqual(scores[k].variants, ['', '--tie-points 0'], n);
    // island i started from the warrior of its arm, and with the seed of its run
    const starts = [1, 2, 3, 4].map((i) => events(join(l.dir(n), `island-0${i}`))[0]);
    assert.deepEqual(starts.map((e) => e.startWarriors.map((w) => w.file)), [['imp.red'], ['dwarf.red'], ['imp.red'], ['second.red']], n);
    assert.deepEqual(starts.map((e) => [e.params.seed, e.params.tiePoints]), [[5 + k, 1], [6 + k, 0], [7 + k, 1], [8 + k, 0]], n);
  }
  // the verdict is judge() of the folders, and the command prints it
  const v = judge(checked, scores);
  assert.equal(v.state, 'done');
  const state = l.state('283-x');
  assert.equal(state.final.verdict, v.verdict);
  assert.deepEqual(Object.keys(state.runs), ['283-x-5', '283-x-6']);
  for (const x of Object.values(state.runs)) assert.ok(x.ended && x.hours > 0, JSON.stringify(x));
  const printed = JSON.parse(l.call('verdict', '283-x', '--json').stdout);
  assert.deepEqual([printed.id, printed.state, printed.verdict, printed.final.verdict], ['283-x', 'done', v.verdict, v.verdict]);
  // the means of the table against the scores of islands.jsonl, read here
  const event = events(l.dir('283-x-6'), 'islands.jsonl').filter((e) => e.type === 'score').at(-1);
  const ties = event.islands.filter((i) => i.island % 2 === 0).map((i) => i.score);
  const row = printed.tables.find((t) => t.run === '283-x-6' && t.batch === 4).rows[1];
  assert.deepEqual([row.arm, row.n], ['ties', 2]);
  near(row.mean, (ties[0] + ties[1]) / 2, 'the mean of the arm');
  assert.equal(row.best, Math.max(...ties));
  assert.match(l.call('verdict', '283-x').stdout, new RegExp(`\\*\\*Verdict: ${v.verdict}\\.\\*\\*`));
  // one line in the ledger, and its row
  const ledger = readFileSync(join(l.lab, 'ledger.jsonl'), 'utf8').trim().split('\n').map((x) => JSON.parse(x));
  assert.deepEqual(ledger.map((x) => [x.id, x.verdict, x.runs, x.control, x.arms[0].name, x.arms[0].runs]), [['283-x', v.verdict, ['283-x-5', '283-x-6'], 'plain', 'ties', 2]]);
  near(ledger[0].arms[0].diff, v.arms[0].diff, 'the difference of the ledger');
  assert.match(l.call('ledger').stdout, /\| #283 \| `283-x` \| sprint \| a test \| `ties` /);
  assert.match(l.call('status').stdout, new RegExp(`283-x .* done \\d{4}-\\d\\d-\\d\\d: ${v.verdict}`));
  // a second start finds nothing to play and writes nothing
  const again = l.call('run', '--once');
  assert.equal(again.status, 0, again.stderr);
  // the events: the run of the last experiment started, its verdict, nothing left to play; one pass was started for
  // them (the next one waits 2 minutes for it to take them), the second start added nothing
  const pending = readFileSync(join(l.lab, 'pending.txt'), 'utf8').trim().split('\n').map((x) => x.split(' ').slice(1).join(' '));
  assert.deepEqual(pending, ['low 283-x', `verdict 283-x ${v.verdict}`, 'idle']);
  assert.equal(readFileSync(join(tmp, 'sprint', 'passes.txt'), 'utf8'), 'started\nstarted\n', 'one pass per start of the queue');
  assert.match(l.call('status').stdout, /^no pass runs, 3 events waiting\n/);
  assert.equal(readFileSync(join(l.lab, 'ledger.jsonl'), 'utf8').trim().split('\n').length, 1);
  assert.equal(l.log().split('\n').filter((x) => / starts \(283-x/.test(x)).length, 2);
  // an experiment that has runs is not replaced
  const second = l.call('add', l.file(exp));
  assert.equal(second.status, 2);
  assert.match(second.stderr, /283-x is in the queue and has runs/);
});

test('lab run: the rule stops a sprint at its first score, and the second seed is not played', { skip }, () => {
  const l = labOf('stop');
  // every z is <= 1000: the sprint stops at its first score, long before batch 300
  const exp = experimentOf({ checkpoints: [2, 300], rule: { stop: 1000 } });
  assert.equal(l.call('add', l.file(exp)).status, 0);
  const r = l.call('run', '--once');
  assert.equal(r.status, 0, r.stderr + l.log());
  const scores = readScores(l.dir('283-x-5'));
  assert.ok(!scores.scores.has(300) && scores.scores.has(2), `scores at ${[...scores.scores.keys()]}`);
  const state = l.state('283-x');
  assert.equal(state.runs['283-x-5'].stopped, 2);
  assert.ok(state.runs['283-x-5'].ended);
  assert.equal(state.final.verdict, 'drop');
  assert.ok(!existsSync(l.dir('283-x-6')));
  assert.match(l.log(), /283-x-5 stops by its rule at batch 2\n/);
  assert.match(l.log(), /283-x-5 ended, exit 0 /);
});

test('lab run: SIGTERM ends the run after its batch, and the next start continues it to the same run', { skip }, async () => {
  const l = labOf('resume');
  const exp = experimentOf({ checkpoints: [4, 8], seeds: [5], rule: 'none' });
  assert.equal(l.call('add', l.file(exp)).status, 0);
  const p = spawn(process.execPath, [join(root, 'tools/lab.mjs'), 'run'], { env: l.env, stdio: 'ignore' });
  const ended = new Promise((resolve) => p.on('exit', (code, signal) => resolve(code ?? signal)));
  // wait for a batch of every island, then stop the lab
  const state = join(l.dir('283-x-5'), 'island-04', 'state.txt');
  const limit = Date.now() + 120000 * slowdown();
  while (!(existsSync(state) && /^batch [1-9]/m.test(readFileSync(state, 'utf8'))) && Date.now() < limit) await new Promise((r) => setTimeout(r, 20));
  p.kill('SIGTERM');
  assert.equal(await ended, 0, l.log());
  const first = l.state('283-x');
  assert.ok(!first.runs['283-x-5'].ended && !first.final, JSON.stringify(first));
  assert.ok(!readScores(l.dir('283-x-5'))?.scores.has(8), 'the run was stopped before its end');
  assert.match(l.log(), /the lab stops\n$/);
  const r = l.call('run', '--once');
  assert.equal(r.status, 0, r.stderr + l.log());
  assert.match(l.log(), /283-x-5 continues after \d+ batches\n/);
  const second = l.state('283-x');
  assert.ok(second.runs['283-x-5'].ended && second.runs['283-x-5'].hours > first.runs['283-x-5'].hours);
  assert.equal(second.final.verdict, 'report');
  // the same run as one that never stopped
  const whole = join(tmp, 'resume', 'whole');
  evolveRun(whole, [...runsOf(checkExperiment(exp))[0].args, '--threads', '2']);
  for (const i of [1, 2, 3, 4]) assert.deepEqual(stable(events(join(l.dir('283-x-5'), `island-0${i}`))), stable(events(join(whole, `island-0${i}`))), `island ${i}`);
  const scoresOfRun = (d) => events(d, 'islands.jsonl').filter((e) => e.type === 'score');
  assert.deepEqual(scoresOfRun(l.dir('283-x-5')), scoresOfRun(whole));
});

test('lab: what the queue refuses: more hours than 8 without an OK, a folder it did not make, a STOP line', { skip }, () => {
  const l = labOf('refuse');
  const big = l.call('add', l.file(experimentOf({ name: 'big', budgetHours: 30 })));
  assert.equal(big.status, 2);
  assert.match(big.stderr, /30 hours are more than 8/);
  const gone = l.call('add', l.file(experimentOf({ name: 'gone', binary: join(tmp, 'no-such-program') })));
  assert.equal(gone.status, 2);
  assert.match(gone.stderr, /283-gone: no binary/);
  const commit = l.call('add', l.file(experimentOf({ name: 'commit', binary: undefined, commit: '0123456789abcdef0123456789abcdef01234567' })));
  assert.equal(commit.status, 2);
  assert.match(commit.stderr, /283-commit: no commit 0123456/);
  assert.match(l.call('verdict', 'nothing').stderr, /no experiment of that id/);
  assert.match(l.call('frobnicate').stderr, /^usage: node tools\/lab.mjs add/);
  // before it has runs an experiment can be replaced
  const exp = experimentOf({});
  assert.match(l.call('add', l.file(exp)).stdout, /added to/);
  assert.match(l.call('add', l.file(exp)).stdout, /replaced in/);
  assert.equal(readFileSync(join(l.lab, 'queue.txt'), 'utf8'), '283-x\n');
  // a folder with the name of its run, made by somebody else: the queue stops and says so, the folder stays
  mkdirSync(l.dir('283-x-5'));
  const r = l.call('run', '--once');
  assert.equal(r.status, 1);
  assert.match(l.log(), /FAILED: .*42evolve\.283-x-5 exists and is not a run of the lab.*: the queue stops\n/);
  assert.ok(existsSync(l.dir('283-x-5')) && !existsSync(join(l.lab, 'state', '283-x.json')));
  assert.match(readFileSync(join(l.lab, 'pending.txt'), 'utf8'), /^\S+ failed .*42evolve\.283-x-5 exists and is not a run of the lab.*\n$/);
  // a queue that runs already (here: this process) is not started a second time; one that is gone is no lock
  writeFileSync(join(l.lab, 'run.pid'), `${process.pid}\n`);
  const twice = l.call('run', '--once');
  assert.equal(twice.status, 2);
  assert.match(twice.stderr, new RegExp(`runs already \\(process ${process.pid}\\)`));
  const dead = spawnSync(process.execPath, ['-e', '']).pid;
  writeFileSync(join(l.lab, 'run.pid'), `${dead}\n`);
  // a STOP line before it: nothing is played
  writeFileSync(join(l.lab, 'queue.txt'), '# waits for Martin\nSTOP\n283-x\n');
  const stopped = l.call('run');
  assert.equal(stopped.status, 0, stopped.stderr);
  assert.match(l.log(), /STOP: the queue ends\n$/);
  assert.ok(!existsSync(join(l.lab, 'run.pid')), 'the lock is gone with the queue');
  // the log has the machine's time with its offset
  assert.match(l.log(), /^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d[+-]\d\d:\d\d the lab starts\n/);
  assert.match(l.call('status').stdout, /^no pass runs, 1 event waiting\nSTOP\n283-x /);
});

test('lab run: an experiment past its hours ends with the verdict budget', { skip }, () => {
  const l = labOf('budget');
  // a millionth of an hour: the first look at the run is past it
  const exp = experimentOf({ checkpoints: [2, 300], budgetHours: 1e-6, rule: 'none' });
  assert.equal(l.call('add', l.file(exp)).status, 0);
  const r = l.call('run', '--once');
  assert.equal(r.status, 0, r.stderr + l.log());
  const state = l.state('283-x');
  assert.equal(state.final.verdict, 'budget');
  assert.ok(state.runs['283-x-5'].ended && !existsSync(l.dir('283-x-6')), 'the first run ended, the second was not started');
  assert.match(l.log(), /283-x-5 stops: 283-x is past its 0\.000001 hours\n/);
  assert.equal(JSON.parse(readFileSync(join(l.lab, 'ledger.jsonl'), 'utf8')).verdict, 'budget');
});

test('lab pass: the agent on the events that wait, each once, one pass at a time, then the baseline of the watch', () => {
  const out = join(tmp, 'pass', 'agent.txt'), seen = join(tmp, 'pass', 'issues.txt');
  const l = labOf('pass', { agent: `printf '%s' "$LAB_EVENTS" > ${out}`, watch: `cat ${seen}` });
  writeFileSync(seen, '281\n283\n');
  writeFileSync(join(l.lab, 'pending.txt'), '2026-12-01T10:00:00+01:00 verdict 283-a keep\n2026-12-01T10:00:01+01:00 low 283-b\n2026-12-01T10:00:02+01:00 verdict 283-a keep\n');
  let r = l.call('pass');
  assert.equal(r.status, 0, r.stderr);
  assert.equal(readFileSync(out, 'utf8'), 'verdict 283-a keep; low 283-b');
  assert.ok(!existsSync(join(l.lab, 'pending.txt')) && !existsSync(join(l.lab, 'pass.pid')));
  assert.equal(readFileSync(join(l.lab, 'watch.txt'), 'utf8'), '281\n283\n');
  assert.match(l.log(), /pass on: verdict 283-a keep; low 283-b \(.*passes\/[0-9T+-]+\.log\)\n.* pass ended, exit 0\n$/);
  // nothing waits: no pass, unless --now
  rmSync(out);
  r = l.call('pass');
  assert.deepEqual([r.status, r.stdout, existsSync(out)], [0, 'no events: nothing to do\n', false]);
  assert.equal(l.call('pass', '--now').status, 0);
  assert.equal(readFileSync(out, 'utf8'), 'none');
  // a pass that runs (here: this process) is not started a second time
  writeFileSync(join(l.lab, 'pass.pid'), `${process.pid}\n`);
  r = l.call('pass', '--now');
  assert.equal(r.status, 2);
  assert.match(r.stderr, new RegExp(`a pass of .* runs already \\(process ${process.pid}\\)`));
  rmSync(join(l.lab, 'pass.pid'));
  // an agent that fails makes the pass fail
  writeFileSync(join(l.lab, 'config.json'), JSON.stringify({ agent: 'exit 4' }));
  assert.equal(l.call('pass', '--now').status, 1);
  assert.match(l.log(), /pass ended, exit 4\n$/);
  writeFileSync(join(l.lab, 'config.json'), '{}');
  assert.match(l.call('pass', '--now').stderr, /no "agent" in .*config.json/);
  assert.match(l.call('pass', '--later').stderr, /^usage: /);
});

test('lab run: idle once until the queue changes, the watch, and a new start when the code changed', { skip }, async () => {
  const seen = join(tmp, 'idle', 'issues.txt'), passes = join(tmp, 'idle', 'passes.txt');
  const l = labOf('idle', { watch: `cat ${seen}`, watchEvery: 0, pass: `echo started >> ${passes}` });
  writeFileSync(seen, '281\n');
  const waiting = () => readFileSync(join(l.lab, 'pending.txt'), 'utf8').trim().split('\n').map((x) => x.split(' ').slice(1).join(' '));
  assert.equal(l.call('run', '--once').status, 0);
  // the first look at the watch is its baseline
  assert.deepEqual(waiting(), ['idle']);
  assert.equal(l.call('run', '--once').status, 0);
  assert.deepEqual(waiting(), ['idle'], 'the same queue is idle once');
  writeFileSync(seen, '281\n290\n');
  assert.equal(l.call('run', '--once').status, 0);
  assert.deepEqual(waiting(), ['idle', 'watch']);
  // the pass was started at each start of the queue, since the events still wait
  assert.equal(readFileSync(passes, 'utf8'), 'started\n'.repeat(3));
  // a queue that changed is idle again: here an experiment that waits for runs of somebody else
  const held = experimentOf({ name: 'held', binary: evolve, reuse: { '283-held-5': 'nobody-5', '283-held-6': 'nobody-6' } });
  assert.equal(l.call('add', l.file(held)).status, 0);
  writeFileSync(join(l.lab, 'queue.txt'), 'STOP\n283-held\n');
  assert.equal(l.call('run', '--once').status, 0);
  assert.deepEqual(waiting(), ['idle', 'watch'], 'a STOP line ends the queue before it is idle');
  writeFileSync(join(l.lab, 'queue.txt'), '283-held\n');
  assert.equal(l.call('run', '--once').status, 0);
  assert.deepEqual(waiting(), ['idle', 'watch', 'idle']);
  assert.equal(readFileSync(join(l.lab, 'idle.txt'), 'utf8'), '283-held open');

  // between runs the queue ends with 3 when its code changed
  const code = join(tmp, 'idle', 'code.mjs');
  writeFileSync(code, '// one\n');
  // the queue has read its code once it logs its start; that line stays the last one only
  // until its pass starts, which a slow machine misses (#334), so count the starts
  const starts = () => l.log().split('the lab starts\n').length;
  const before = starts();
  const p = spawn(process.execPath, [join(root, 'tools/lab.mjs'), 'run'], { env: { ...l.env, LAB_CODE: code }, stdio: 'ignore' });
  const ended = new Promise((resolve) => p.on('exit', (c, sig) => resolve(c ?? sig)));
  const limit = Date.now() + 30000 * slowdown();
  while (starts() === before && Date.now() < limit) await new Promise((r) => setTimeout(r, 20));
  writeFileSync(code, '// two\n');
  // a queue that does not see it would wait for ever: give it 30 s
  const timer = setTimeout(() => p.kill('SIGKILL'), 30000 * slowdown());
  const code3 = await ended;
  clearTimeout(timer);
  assert.equal(code3, 3, l.log());
  assert.match(l.log(), /the code of the lab changed: it starts again \(exit 3\)\n$/);
});

test('lab run: an experiment that waits for a run of somebody else gets its verdict while another one plays, and then low', { skip }, async () => {
  const l = labOf('settle');
  const b = experimentOf({ name: 'b', checkpoints: [4, 8], seeds: [5], rule: 'none' });
  const a = experimentOf({ name: 'a', checkpoints: [2, 4], seeds: [5], rule: 'none', reuse: { '283-a-5': 'other-5' } });
  assert.equal(l.call('add', l.file(a)).status, 0);
  assert.equal(l.call('add', l.file(b)).status, 0);
  const p = spawn(process.execPath, [join(root, 'tools/lab.mjs'), 'run', '--once'], { env: l.env, stdio: 'ignore' });
  const ended = new Promise((resolve) => p.on('exit', (c, sig) => resolve(c ?? sig)));
  const limit = Date.now() + 60000 * slowdown();
  while (!/283-b-5 starts/.test(existsSync(join(l.lab, 'lab.log')) ? l.log() : '') && Date.now() < limit) await new Promise((r) => setTimeout(r, 20));
  // the run of somebody else gets its scores at batches 2 and 4 while 283-b-5 plays
  mkdirSync(l.dir('other-5'));
  const score = (batch) => JSON.stringify({ type: 'score', batch, islands: [1, 2, 3, 4].map((island) => ({ island, score: 100 + island, warriors: [] })) });
  writeFileSync(join(l.dir('other-5'), 'islands.jsonl'), `${score(2)}\n${score(4)}\n`);
  // a queue that does not end fails here with its log, not when CI cancels the job (#334)
  const timer = setTimeout(() => p.kill('SIGKILL'), 120000 * slowdown());
  const code = await ended;
  clearTimeout(timer);
  assert.equal(code, 0, l.log());
  const log = l.log();
  assert.ok(log.indexOf('event: verdict 283-a report') < log.indexOf('283-b-5 ended'), log);
  const waiting = readFileSync(join(l.lab, 'pending.txt'), 'utf8').trim().split('\n').map((x) => x.split(' ').slice(1).join(' '));
  assert.deepEqual(waiting, ['verdict 283-a report', 'low 283-b', 'verdict 283-b report', 'idle']);
});
