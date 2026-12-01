// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl
//
// The lab of the evolver (#283): what tools/lab.mjs computes of an
// experiment. An experiment is a JSON file (experiments/<issue>-<name>.json)
// with a question, a test bed, arms, seeds and a budget; its rule is set by
// the bed, before any result.
//
// The test beds, and why they are these (docs/evolver.md, "The lab"):
//   sprint   '94, --start from a warrior, 16 islands without migration, to
//            batch 50, scores at 25 and 50. The arms are the island variants
//            of one run: island i has arm (i - 1) mod arms, the first arm is
//            the control. An island is one try; the rule is on z, the
//            arm's mean minus the control's in standard errors:
//              z <= 0 after the first sprint: drop;
//              else the next seed; all sprints together at z >= 2: keep;
//              a sprint stops at its first score when every arm is at
//              z <= -2 there.
//   tiny500  the tiny hill from random code, 16 islands with migration, to
//            batch 500. The arms are runs, every arm with every seed; a run
//            is one try (its islands exchange migrants), the mean of its
//            islands, compared with the control's run of the same seed.
//            Keep: z >= 2 and ahead on every seed.
// A score of an island is the one 42evolve writes into islands.jsonl with
// --select-after: the best of its best.red and its 3 best by panel average
// against the whole opponent folder (.claude/rules/evolver.md).

import { existsSync, readFileSync } from 'node:fs';
import { join } from 'node:path';

// the weights of the baseline (#196), which every run since has had
export const CHANGES = 'opcode=81,modifier=81,a-mode=54,b-mode=54,a-operand=108,b-operand=108,org=27,replace=27,insert=100,delete=100,duplicate=70,move=70,'
  + 'crossover-insert=60,crossover-replace=60,repeat=30,count=40,fold=30,unroll=15,index=40,expression=40,constant=40,extract=20,parameter=20,call=25,inline=10,transplant=15';

export const BEDS = {
  sprint: {
    base: ['--opponents', 'warriors/koenigstuhl/94nop', '--islands', '16', '--island-panels', 'own', '--migrate', '0', '--changes', CHANGES],
    checkpoints: [25, 50],
    arms: 'islands',
    rule: { drop: 0, keep: 2, stop: -2 },
  },
  tiny500: {
    base: ['--opponents', 'warriors/koenigstuhl/tiny', '--size', '800', '--cycles', '8000', '--processes', '800', '--length', '20', '--distance', '20',
      '--islands', '16', '--island-panels', 'own', '--migrate', '5', '--migrate-to', 'random', '--changes', CHANGES],
    checkpoints: [250, 500],
    arms: 'runs',
    rule: { keep: 2 },
  },
};

// the hours of the machine an experiment may take without Martin's OK ("approved" in its file)
export const BUDGET = 8;

// ------------------------------------------------------------ statistics

export const mean = (a) => a.reduce((x, y) => x + y, 0) / a.length;
// the standard deviation of a sample; 0 for one value
export function sd(a) {
  if (a.length < 2) return 0;
  const m = mean(a);
  return Math.sqrt(a.reduce((x, y) => x + (y - m) ** 2, 0) / (a.length - 1));
}

// Two samples of tries: the difference of their means and its standard error (each sample with its own spread).
export function compare(control, arm) {
  const diff = mean(arm) - mean(control);
  const se = Math.sqrt(sd(arm) ** 2 / arm.length + sd(control) ** 2 / control.length);
  return { diff, se, z: zOf(diff, se) };
}

// Differences of tries that belong together (an arm's run and the control's of the same seed).
export function paired(diffs) {
  const diff = mean(diffs), se = sd(diffs) / Math.sqrt(diffs.length);
  return { diff, se, z: zOf(diff, se) };
}

// Several independent comparisons as one: the mean of the differences.
export function pool(parts) {
  const diff = mean(parts.map((p) => p.diff));
  const se = Math.sqrt(parts.reduce((x, p) => x + p.se ** 2, 0)) / parts.length;
  return { diff, se, z: zOf(diff, se) };
}

// no spread (one try per arm, or equal tries) says nothing: null, never an infinite z
const zOf = (diff, se) => (se > 0 ? diff / se : null);

// ------------------------------------------------------------ the experiment

// An options string as arguments: split at spaces, "..." keeps them.
export function splitOptions(text) {
  const out = [];
  for (const m of (text ?? '').matchAll(/"([^"]*)"|(\S+)/g)) out.push(m[1] ?? m[2]);
  return out;
}

const withOption = (args, name, value) => {
  const out = [...args], i = out.indexOf(name);
  if (i < 0) out.push(name, String(value));
  else out[i + 1] = String(value);
  return out;
};
const optionOf = (args, name) => (args.indexOf(name) < 0 ? null : args[args.indexOf(name) + 1]);

// The id of an experiment, the start of its runs' names and its file's name in the lab folder.
export const idOf = (exp) => `${exp.issue}-${exp.name}`;

// The experiment with the bed's values where it has none of its own, or an Error that names what is wrong.
export function checkExperiment(exp) {
  const bad = (text) => { throw new Error(`experiment ${exp?.issue ?? '?'}-${exp?.name ?? '?'}: ${text}`); };
  if (!Number.isInteger(exp.issue) || exp.issue < 1) bad('"issue" is the number of its GitHub issue');
  if (typeof exp.name !== 'string' || !/^[a-z0-9][a-z0-9-]*$/.test(exp.name)) bad('"name" is lower case letters, digits and -');
  if (typeof exp.question !== 'string' || !exp.question.trim()) bad('"question" says what the experiment asks');
  const bed = BEDS[exp.bed];
  if (!bed) bad(`"bed" is one of ${Object.keys(BEDS).join(', ')}`);
  if (!exp.binary === !exp.commit) bad('one of "commit" (the commit of main whose 42evolve runs) and "binary" (a path)');
  if (exp.commit && !/^[0-9a-f]{7,40}$/.test(exp.commit)) bad('"commit" is a commit hash of 7 digits or more');
  if (!Array.isArray(exp.arms) || !exp.arms.length) bad('"arms" is a list, the control first');
  const names = new Set();
  for (const a of exp.arms) {
    if (typeof a.name !== 'string' || !/^[a-z0-9][a-z0-9-]*$/.test(a.name)) bad('an arm\'s "name" is lower case letters, digits and -');
    if (names.has(a.name)) bad(`two arms are called ${a.name}`);
    names.add(a.name);
    if (a.options !== undefined && typeof a.options !== 'string') bad(`the "options" of arm ${a.name} are one string`);
  }
  if (!Array.isArray(exp.seeds) || !exp.seeds.length || exp.seeds.some((s) => !Number.isInteger(s)) || new Set(exp.seeds).size !== exp.seeds.length) bad('"seeds" is a list of different whole numbers');
  const checkpoints = exp.checkpoints ?? bed.checkpoints;
  if (!Array.isArray(checkpoints) || !checkpoints.length || checkpoints.some((c, i) => !Number.isInteger(c) || c < 1 || c % checkpoints[0] || (i && c <= checkpoints[i - 1]))) {
    bad('"checkpoints" are rising batches, each a multiple of the first (--select-after)');
  }
  let base = exp.base ?? bed.base;
  if (!Array.isArray(base) || base.some((x) => typeof x !== 'string')) bad('"base" is a list of arguments');
  for (const o of ['--seed', '--batches', '--select-after', '--island-variant', '--start', '--threads']) if (base.includes(o)) bad(`"base" has ${o}, which the lab sets`);
  if (exp.islands !== undefined) base = withOption(base, '--islands', exp.islands);
  const islands = Number(optionOf(base, '--islands'));
  if (!Number.isInteger(islands) || islands < 2) bad('a run has 2 islands or more (--islands in "base", or "islands")');
  if (bed.arms === 'islands' && islands % exp.arms.length) bad(`${islands} islands do not divide into ${exp.arms.length} arms`);
  if (bed.arms === 'runs' && exp.arms.some((a) => a.start !== undefined)) bad('a start per arm goes with the bed sprint only; here "start" is for all');
  if (exp.start === undefined && exp.arms.some((a) => a.start !== undefined) && exp.arms.some((a) => a.start === undefined)) bad('some arms have a "start" and some have none');
  const budgetHours = exp.budgetHours ?? BUDGET;
  if (!(budgetHours > 0)) bad('"budgetHours" is more than 0');
  if (budgetHours > BUDGET && (typeof exp.approved !== 'string' || !exp.approved.trim())) bad(`${budgetHours} hours are more than ${BUDGET}: that needs Martin's OK, as "approved": "<who, when>"`);
  const rule = exp.rule === 'none' ? null : { ...bed.rule, ...(exp.rule ?? {}) };
  return { ...exp, bed: exp.bed, mode: bed.arms, base, islands, checkpoints, budgetHours, rule: exp.arms.length < 2 ? null : rule };
}

// Reads and checks an experiment file.
export function readExperiment(file) {
  let exp;
  try {
    exp = JSON.parse(readFileSync(file, 'utf8'));
  } catch (e) {
    throw new Error(`${file}: ${e.message}`);
  }
  return checkExperiment(exp);
}

// The runs of a checked experiment, in the order they are played: name (its folder is 42evolve.<name>), seed, arm
// (the index of its arm when the arms are runs, else null: all arms are in it) and the arguments of 42evolve after the
// folder, without --start and --threads (the runner adds them). "reuse" maps a name to the name of a run that exists.
export function runsOf(exp) {
  const last = exp.checkpoints.at(-1);
  const common = [...exp.base, '--select-after', String(exp.checkpoints[0]), '--batches', String(last + 1)];
  const out = [];
  const add = (name, seed, arm, args) => {
    const reused = exp.reuse?.[name];
    out.push({ name: reused ?? name, reused: reused !== undefined, seed, arm, args });
  };
  for (const seed of exp.seeds) {
    if (exp.mode === 'islands') {
      add(`${idOf(exp)}-${seed}`, seed, null, [...common, '--seed', String(seed), ...exp.arms.flatMap((a) => ['--island-variant', a.options ?? ''])]);
    } else {
      exp.arms.forEach((a, k) => add(`${idOf(exp)}-${a.name}-${seed}`, seed, k, [...common, '--seed', String(seed), ...splitOptions(a.options)]));
    }
  }
  return out;
}

// The arm of an island (from 1) in a run that has all arms, as --island-variant deals them.
export const armOfIsland = (exp, island) => (island - 1) % exp.arms.length;

// The start of every island of a sprint, or null when nothing has one: [{ island, arm, start, nth }], nth the
// place of the island among those of its arm (a start folder with island-NN folders gives its nth one).
export function startPlan(exp) {
  if (exp.mode !== 'islands' || !exp.arms.some((a) => (a.start ?? exp.start) !== undefined)) return null;
  const plan = [];
  for (let island = 1; island <= exp.islands; island++) {
    const arm = armOfIsland(exp, island);
    plan.push({ island, arm, start: exp.arms[arm].start ?? exp.start ?? null, nth: Math.floor((island - 1) / exp.arms.length) });
  }
  return plan;
}

// ------------------------------------------------------------ the scores of a run

// The scores of a folder of islands, from its islands.jsonl: { variants, scores: Map(batch -> [{ island, score,
// name }]) }, name the warrior the score is of. null when the folder has no islands.jsonl yet. A line that does
// not parse (the last one of a running run) is skipped.
export function readScores(dir) {
  const file = join(dir, 'islands.jsonl');
  if (!existsSync(file)) return null;
  const out = { variants: null, scores: new Map() };
  for (const line of readFileSync(file, 'utf8').split('\n')) {
    if (!line.startsWith('{"type":"score"') && !line.startsWith('{"type":"islands"')) continue;
    let e;
    try {
      e = JSON.parse(line);
    } catch {
      continue;
    }
    if (e.type === 'islands') out.variants = e.variants ?? null;
    else {
      out.scores.set(e.batch, e.islands.map((i) => ({
        island: i.island, score: i.score,
        name: bestName(i.warriors ?? []),
      })));
    }
  }
  return out;
}

// The name of the warrior an island's score is of; its best.red has none in the event.
function bestName(warriors) {
  const w = warriors.filter((x) => x.tag !== 'design').sort((a, b) => b.score - a.score)[0];
  return w ? w.name ?? (w.tag === 'best' ? 'best.red' : null) : null;
}

// ------------------------------------------------------------ the rule

// What the rule says of an experiment, from its runs as far as they are: runs is, in the order of runsOf(), what
// readScores() gave for each (null for a run that is not there), with `ended` true for a run that will get no more
// scores (the runner knows; a run with its last checkpoint has ended anyway).
// Gives { tables, arms, next, state, verdict }:
//   tables  per run and checkpoint the rows of the arms: [{ run, batch, rows: [{ arm, n, mean, sd, best, bestName,
//           bestIsland, diff, se, z }] }]
//   arms    per arm but the control: { name, diff, se, z, runs, verdict: 'keep' | 'drop' | 'open' }
//   next    the name of the run to play next, or null
//   state   'open' (runs to play or going), 'done'
//   verdict 'keep' (an arm is kept), 'drop', 'report' (no rule: one arm, or nothing to compare), null while open
export function judge(exp, runs) {
  const plan = runsOf(exp);
  const last = exp.checkpoints.at(-1);
  const done = (i) => !!runs[i] && (runs[i].scores.has(last) || (runs[i].ended && runs[i].scores.size > 0));
  const lastOf = (i) => (runs[i].scores.has(last) ? last : Math.max(...runs[i].scores.keys()));
  const tables = [];
  const best = (rows) => rows.reduce((b, r) => (b && b.score >= r.score ? b : r), null);

  if (exp.mode === 'islands') {
    const split = (rows) => exp.arms.map((_, k) => rows.filter((r) => armOfIsland(exp, r.island) === k));
    const row = (name, rows, control) => {
      const b = best(rows), s = rows.map((r) => r.score);
      return { arm: name, n: s.length, mean: mean(s), sd: sd(s), best: b.score, bestName: b.name, bestIsland: b.island, ...(control ? compare(control, s) : {}) };
    };
    plan.forEach((p, i) => {
      if (!runs[i]) return;
      for (const batch of [...runs[i].scores.keys()].sort((a, b) => a - b)) {
        const parts = split(runs[i].scores.get(batch));
        tables.push({ run: p.name, batch, rows: parts.map((rows, k) => row(exp.arms[k].name, rows, k ? parts[0].map((r) => r.score) : null)) });
      }
    });
    const finished = plan.map((_, i) => i).filter(done);
    const at = (i) => tables.find((t) => t.run === plan[i].name && t.batch === lastOf(i)).rows;
    // the runs count in their order: a sprint is only played when the ones before it left an arm open
    const firstOpen = plan.findIndex((_, i) => !done(i));
    const counted = finished.filter((i) => firstOpen < 0 || i < firstOpen);
    const arms = exp.arms.slice(1).map((a, k) => {
      const parts = counted.map((i) => at(i)[k + 1]);
      const out = { name: a.name, runs: parts.length, ...(parts.length ? pool(parts) : { diff: null, se: null, z: null }), verdict: 'open' };
      if (!exp.rule) return out;
      // the rule after each sprint, on all sprints up to it: an arm that was dropped stays dropped
      for (let n = 1; n <= parts.length && out.verdict === 'open'; n++) {
        const z = pool(parts.slice(0, n)).z;
        // a run that ended before its last checkpoint was stopped by the rule: every arm was far behind
        if (!runs[counted[n - 1]].scores.has(last)) out.verdict = 'drop';
        else if (n === plan.length) out.verdict = z !== null && z >= exp.rule.keep ? 'keep' : 'drop';
        else if (z !== null && z <= exp.rule.drop) out.verdict = 'drop';
      }
      return out;
    });
    if (!exp.rule) {
      const next = plan.find((_, i) => !done(i))?.name ?? null;
      return { tables, arms, next, state: next ? 'open' : 'done', verdict: next ? null : 'report' };
    }
    const open = !counted.length || arms.some((a) => a.verdict === 'open');
    const next = open ? plan.find((_, i) => !done(i))?.name ?? null : null;
    return { tables, arms, next, state: open ? 'open' : 'done', verdict: open ? null : arms.some((a) => a.verdict === 'keep') ? 'keep' : 'drop' };
  }

  // the arms are runs: a run is one try, the mean of its islands
  const value = new Map(); // "arm seed" -> the run's mean at its last checkpoint
  plan.forEach((p, i) => {
    if (!runs[i]) return;
    for (const batch of [...runs[i].scores.keys()].sort((a, b) => a - b)) {
      const rows = runs[i].scores.get(batch), s = rows.map((r) => r.score), b = best(rows);
      let t = tables.find((x) => x.run === `seed ${p.seed}` && x.batch === batch);
      if (!t) tables.push(t = { run: `seed ${p.seed}`, batch, rows: [] });
      t.rows.push({ arm: exp.arms[p.arm].name, n: s.length, mean: mean(s), sd: sd(s), best: b.score, bestName: b.name, bestIsland: b.island, folder: p.name });
    }
    if (runs[i].scores.has(last)) value.set(`${p.arm} ${p.seed}`, mean(runs[i].scores.get(last).map((r) => r.score)));
  });
  for (const t of tables) {
    const c = t.rows.find((r) => r.arm === exp.arms[0].name);
    for (const r of t.rows) if (c && r !== c) r.diff = r.mean - c.mean;
  }
  const next = plan.find((_, i) => !done(i))?.name ?? null;
  const arms = exp.arms.slice(1).map((a, k) => {
    const diffs = exp.seeds.filter((s) => value.has(`${k + 1} ${s}`) && value.has(`0 ${s}`)).map((s) => value.get(`${k + 1} ${s}`) - value.get(`0 ${s}`));
    const p = diffs.length ? paired(diffs) : { diff: null, se: null, z: null };
    let verdict = 'open';
    if (!next && exp.rule) verdict = p.z !== null && p.z >= exp.rule.keep && diffs.every((d) => d > 0) ? 'keep' : 'drop';
    return { name: a.name, runs: diffs.length, ...p, ahead: diffs.filter((d) => d > 0).length, verdict };
  });
  if (next) return { tables, arms, next, state: 'open', verdict: null };
  return { tables, arms, next: null, state: 'done', verdict: !exp.rule ? 'report' : arms.some((a) => a.verdict === 'keep') ? 'keep' : 'drop' };
}

// Whether a sprint that goes on should stop now: it has its first score, not its last, and every arm is at
// z <= the rule's stop there. Never for arms that are runs, or without a rule.
export function shouldStop(exp, scores) {
  if (exp.mode !== 'islands' || !exp.rule || exp.rule.stop === undefined || exp.rule.stop === null) return false;
  if (!scores || !scores.scores.size || scores.scores.has(exp.checkpoints.at(-1))) return false;
  const rows = scores.scores.get(Math.max(...scores.scores.keys()));
  const of = (k) => rows.filter((r) => armOfIsland(exp, r.island) === k).map((r) => r.score);
  const control = of(0);
  return exp.arms.slice(1).every((_, k) => {
    const c = compare(control, of(k + 1));
    return c.z !== null && c.z <= exp.rule.stop;
  });
}

// ------------------------------------------------------------ the text

const f1 = (x) => (x === null || x === undefined ? '' : x.toFixed(1));
const f2 = (x) => (x === null || x === undefined ? '' : x.toFixed(2));
const signed = (x, f = f1) => (x === null || x === undefined ? '' : (x > 0 ? '+' : x < 0 ? '−' : '') + f(Math.abs(x)));

// The verdict of judge() as Markdown: the question, a table per run with a row per checkpoint and arm, the arms
// against the control, and the line of the rule. hours: the hours of the machine so far, or null.
export function verdictText(exp, v, hours = null) {
  const out = [`**${idOf(exp)}** (#${exp.issue}, ${exp.bed}): ${exp.question}`, ''];
  if (!v.tables.length) out.push('No scores yet.');
  else {
    out.push('| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |', '|---|---|---|---|---|---|---|---|---|---|');
    for (const t of v.tables) {
      for (const r of t.rows) {
        out.push(`| ${t.run} | ${t.batch} | ${r.arm} | ${r.n} | ${f1(r.mean)} | ${f1(r.sd)} | ${f1(r.best)} (${r.bestName ?? '?'}, island ${r.bestIsland}) | ${signed(r.diff)} | ${f2(r.se)} | ${signed(r.z, f2)} |`);
      }
    }
  }
  out.push('');
  const unit = exp.mode === 'islands' ? 'sprint' : 'seed';
  for (const a of v.arms) {
    if (!a.runs) continue;
    const ahead = a.ahead === undefined ? '' : `, ahead on ${a.ahead} of ${a.runs}`;
    out.push(`- \`${a.name}\` against \`${exp.arms[0].name}\`, ${a.runs} ${unit}${a.runs > 1 ? 's' : ''}: ${signed(a.diff)} ± ${f2(a.se)}${a.z === null ? '' : `, z = ${signed(a.z, f2)}`}${ahead}${a.verdict === 'open' ? '' : `: **${a.verdict}**`}`);
  }
  if (v.state === 'open') out.push(`- Open: ${v.next ? `the next run is \`${v.next}\`` : 'a run is going'}.`);
  else if (v.verdict === 'report') out.push('- No rule: the table is the result.');
  else out.push(`- **Verdict: ${v.verdict}.** ${ruleText(exp)}`);
  if (hours !== null) out.push(`- Machine time: ${hours.toFixed(1)} h of ${exp.budgetHours}.`);
  return out.join('\n');
}

// The rule of a checked experiment in a sentence.
export function ruleText(exp) {
  if (!exp.rule) return 'No rule.';
  if (exp.mode === 'islands') {
    return `The rule: z ≤ ${exp.rule.drop} after a sprint drops an arm; all ${exp.seeds.length} sprint${exp.seeds.length > 1 ? 's' : ''} together at z ≥ ${exp.rule.keep} keep it`
      + `${exp.rule.stop === undefined || exp.rule.stop === null ? '' : `; a sprint stops at batch ${exp.checkpoints[0]} when every arm is at z ≤ ${exp.rule.stop}`}.`;
  }
  return `The rule: keep at z ≥ ${exp.rule.keep} over the seeds and ahead on every seed.`;
}

// One line of the ledger for a finished experiment: what a later look needs without the run folders.
export function ledgerLine(exp, v, hours, date) {
  return {
    date, id: idOf(exp), issue: exp.issue, bed: exp.bed, question: exp.question, binary: exp.commit ?? exp.binary, verdict: v.verdict,
    arms: v.arms.map((a) => ({ name: a.name, diff: a.diff, se: a.se, z: a.z, runs: a.runs, verdict: a.verdict })),
    control: exp.arms[0].name, hours, runs: runsOf(exp).map((r) => r.name),
  };
}

// The ledger's lines as rows of a Markdown table (experiments/README.md).
export function ledgerRows(lines) {
  const round = (x) => (x === null ? '' : signed(Math.round(x * 10) / 10));
  return lines.map((l) => `| ${l.date} | #${l.issue} | \`${l.id}\` | ${l.bed} | ${l.question} | ${l.arms.map((a) => `\`${a.name}\` ${round(a.diff)} ± ${f1(a.se)}`).join('; ') || 'one arm'} | ${l.verdict} | ${l.hours.toFixed(1)} |`);
}
