#!/usr/bin/env node
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl
//
// The lab of the evolver (#283): experiments that run by a rule set before
// their results, one after the other (tools/lab.js has the test beds, the
// rule and the numbers; docs/evolver.md, "The lab", the why).
//
//   node tools/lab.mjs add <experiment.json> [...]   into the queue
//   node tools/lab.mjs run [--once]                  the queue; --once ends when nothing is left to play
//   node tools/lab.mjs verdict <experiment.json or its id> [--json]
//   node tools/lab.mjs status
//   node tools/lab.mjs ledger                        the finished experiments as rows of a Markdown table
//   node tools/lab.mjs pass [--now]                  one pass of the agent on the events that wait (--now: also without)
//
// The lab folder is $LAB (~/42evolve.lab): queue.txt (one id per line, in
// order; a line that starts with # is skipped, a line STOP ends the queue),
// experiments/<id>.json (the file as it was added: the rule does not change
// after that), state/<id>.json (its runs with their hours, and the verdict),
// lab.log, ledger.jsonl (one line per finished experiment), bin/ and src/
// (42evolve of a commit, built once from `git archive`), start/ (the start
// folders of sprints), and config.json:
//   poll     30: the seconds between looks at a run
//   idle     true: the runs in the idle class (chrt -i 0 nice -n 19)
//   threads  null: --threads of the runs
//   pass     null: a shell command that starts `lab.mjs pass` and returns,
//            e.g. as a systemd unit of its own
//   agent    null: the shell command of a pass (the agent, e.g. a headless
//            `claude -p "/lab $LAB_EVENTS"`), with LAB_EVENTS the events
//   watch    null: a shell command whose output is new work when it
//            changes (the open issues); watchEvery 300 seconds
// The run folders are $LAB_RUNS/42evolve.<name> (the home folder), their
// output <folder>.log.
//
// run is meant as a user service that survives the session, started from a
// worktree of its own (docs/evolver.md, "The lab"):
//   systemd-run --user --unit=lab -p KillMode=mixed -p TimeoutStopSec=1h -p RestartForceExitStatus=3 node tools/lab.mjs run
// It plays one run at a time. At every score of a run it asks the rule
// (lab.js, shouldStop) and ends a settled run with SIGTERM, which 42evolve
// takes after the current batch. On SIGTERM itself it does the same and
// exits; started again it continues that run. A run that fails, or a folder
// it did not make, stops the queue with a line in lab.log. It never touches
// a run that is not in its queue: a run named in "reuse" is only read.
// Between runs it exits with 3 when lab.mjs or lab.js changed on disk, so
// that systemd starts the new code (RestartForceExitStatus=3).
//
// When there is something to do it starts a pass: the events wait in
// pending.txt, one line each, and `pass` takes them all at once (pass.pid:
// one pass at a time). The events: `verdict <id> <verdict>` (an experiment
// has its verdict), `low <id>` (a run of the last experiment of the queue
// starts: time to write the next ones while it plays), `idle` (nothing left
// to play; once until the queue changes), `failed <text>` (the queue
// stopped), `watch` (the output of "watch" changed since the last pass).

import { spawn, spawnSync } from 'node:child_process';
import { appendFileSync, copyFileSync, existsSync, mkdirSync, openSync, closeSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { isAbsolute, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { idOf, judge, ledgerLine, ledgerRows, readExperiment, readScores, runsOf, shouldStop, startPlan, verdictText } from './lab.js';

const root = fileURLToPath(new URL('..', import.meta.url));
const LAB = process.env.LAB ?? join(homedir(), '42evolve.lab');
const RUNS = process.env.LAB_RUNS ?? homedir();
const USAGE = 'usage: node tools/lab.mjs add <experiment.json> [...] | run [--once] | verdict <experiment.json or id> [--json] | status | ledger | pass [--now]';

const runDir = (name) => join(RUNS, `42evolve.${name}`);
const config = () => ({ poll: 30, idle: true, threads: null, pass: null, agent: null, watch: null, watchEvery: 300, ...(existsSync(join(LAB, 'config.json')) ? JSON.parse(readFileSync(join(LAB, 'config.json'), 'utf8')) : {}) });
// the time as the machine's clock has it, with its offset: 2026-12-01T21:31:48+01:00
function stamp(d = new Date()) {
  const off = -d.getTimezoneOffset(), two = (n) => String(n).padStart(2, '0');
  return `${new Date(d.getTime() + off * 60000).toISOString().slice(0, 19)}${off < 0 ? '-' : '+'}${two(Math.trunc(Math.abs(off) / 60))}:${two(Math.abs(off) % 60)}`;
}
const log = (text) => {
  mkdirSync(LAB, { recursive: true });
  appendFileSync(join(LAB, 'lab.log'), `${stamp()} ${text}\n`);
};
const fail = (text) => {
  console.error(text);
  process.exit(2);
};

const stateFile = (id) => join(LAB, 'state', `${id}.json`);
const readState = (id) => (existsSync(stateFile(id)) ? JSON.parse(readFileSync(stateFile(id), 'utf8')) : { runs: {} });
function writeState(id, state) {
  mkdirSync(join(LAB, 'state'), { recursive: true });
  writeFileSync(stateFile(id), `${JSON.stringify(state, null, 1)}\n`);
}
const hoursOf = (state) => Object.values(state.runs).reduce((x, r) => x + (r.hours ?? 0), 0);

// The ids of queue.txt in order; 'STOP' for such a line.
function queue() {
  const file = join(LAB, 'queue.txt');
  if (!existsSync(file)) return [];
  return readFileSync(file, 'utf8').split('\n').map((l) => l.trim()).filter((l) => l && !l.startsWith('#'));
}

// What the runs of an experiment have so far, for judge(): the scores of each folder, with what the runner knows.
const load = (exp, state) => runsOf(exp).map((r) => {
  const s = readScores(runDir(r.name));
  if (s) s.ended = !!state.runs[r.name]?.ended;
  return s;
});

// An experiment by its file, or by its id in the lab folder.
function experiment(arg) {
  const file = existsSync(arg) && statSync(arg).isFile() ? arg : join(LAB, 'experiments', `${arg}.json`);
  if (!existsSync(file)) fail(`${arg}: no such file, and no experiment of that id in ${join(LAB, 'experiments')}`);
  try {
    return readExperiment(file);
  } catch (e) {
    return fail(e.message);
  }
}

// ------------------------------------------------------------ add, verdict, status, ledger

function add(files) {
  if (!files.length) fail(USAGE);
  for (const file of files) {
    const exp = experiment(file), id = idOf(exp);
    if (exp.commit && spawnSync('git', ['-C', root, 'rev-parse', '--verify', '--quiet', `${exp.commit}^{commit}`]).status !== 0) fail(`${id}: no commit ${exp.commit} in ${root}`);
    if (exp.binary && !existsSync(isAbsolute(exp.binary) ? exp.binary : join(root, exp.binary))) fail(`${id}: no binary ${exp.binary}`);
    const known = queue().includes(id);
    // the rule is set before the results: an experiment that has runs is never replaced
    if (known && Object.keys(readState(id).runs).length) fail(`${id} is in the queue and has runs: a changed experiment gets a new name`);
    mkdirSync(join(LAB, 'experiments'), { recursive: true });
    copyFileSync(file, join(LAB, 'experiments', `${id}.json`));
    if (!known) appendFileSync(join(LAB, 'queue.txt'), `${id}\n`);
    console.log(`${id}: ${known ? 'replaced in' : 'added to'} the queue (${runsOf(exp).length} runs at most, ${exp.budgetHours} h)`);
  }
}

function verdict(args) {
  const json = args.includes('--json');
  const arg = args.find((a) => !a.startsWith('--'));
  if (!arg) fail(USAGE);
  const exp = experiment(arg), state = readState(idOf(exp));
  const v = judge(exp, load(exp, state));
  const hours = Object.keys(state.runs).length ? hoursOf(state) : null;
  console.log(json ? JSON.stringify({ id: idOf(exp), ...v, hours, final: state.final ?? null }, null, 1) : verdictText(exp, v, hours));
}

function status() {
  const pending = join(LAB, 'pending.txt'), events = existsSync(pending) ? readFileSync(pending, 'utf8').split('\n').filter(Boolean).length : 0;
  const passing = holder('pass.pid');
  if (passing || events) console.log(`${passing ? `a pass runs (process ${passing})` : 'no pass runs'}, ${events} event${events === 1 ? '' : 's'} waiting`);
  const ids = queue();
  if (!ids.length) console.log(`the queue of ${LAB} is empty`);
  for (const id of ids) {
    if (id === 'STOP') {
      console.log('STOP');
      continue;
    }
    const exp = experiment(id), state = readState(id);
    const going = Object.entries(state.runs).find(([, r]) => !r.ended);
    let text;
    if (state.final) text = `done ${state.final.date.slice(0, 10)}: ${state.final.verdict}`;
    else {
      const v = judge(exp, load(exp, state));
      const scores = going ? readScores(runDir(going[0])) : null;
      text = going ? `${going[0]} started ${going[1].started.slice(0, 16)}, last score at batch ${scores?.scores.size ? Math.max(...scores.scores.keys()) : '-'}` : v.next ? `next: ${v.next}` : `${v.verdict ?? 'open'}`;
    }
    console.log(`${id.padEnd(28)} ${hoursOf(state).toFixed(1).padStart(5)} h of ${String(exp.budgetHours).padEnd(3)} ${text}`);
  }
}

function ledger() {
  const file = join(LAB, 'ledger.jsonl');
  const lines = existsSync(file) ? readFileSync(file, 'utf8').trim().split('\n').filter(Boolean).map((l) => JSON.parse(l)) : [];
  console.log(['| date | issue | experiment | bed | question | arms against the control | verdict | hours |', '|---|---|---|---|---|---|---|---|', ...ledgerRows(lines)].join('\n'));
}

// ------------------------------------------------------------ run

// The program of an experiment and the folder its runs start in (where `warriors/` is): its "binary" with the
// repository, or 42evolve of its commit, built once into the lab folder from `git archive`.
function programOf(exp) {
  if (exp.binary) return { bin: isAbsolute(exp.binary) ? exp.binary : join(root, exp.binary), cwd: root };
  const sha = spawnSync('git', ['-C', root, 'rev-parse', '--short=7', `${exp.commit}^{commit}`], { encoding: 'utf8' }).stdout.trim();
  if (!sha) throw new Error(`no commit ${exp.commit} in ${root}`);
  const bin = join(LAB, 'bin', `42evolve-${sha}`), cwd = join(LAB, 'src', sha);
  if (!existsSync(bin)) {
    log(`building 42evolve of ${sha}`);
    mkdirSync(cwd, { recursive: true });
    mkdirSync(join(LAB, 'bin'), { recursive: true });
    const tar = spawnSync('git', ['-C', root, 'archive', sha], { maxBuffer: 2 ** 31 - 1 });
    if (tar.status !== 0 || spawnSync('tar', ['-x', '-C', cwd], { input: tar.stdout }).status !== 0) throw new Error(`git archive of ${sha} failed`);
    const make = spawnSync('make', ['build/42evolve'], { cwd, encoding: 'utf8' });
    writeFileSync(join(LAB, `make-${sha}.out`), make.stdout + make.stderr);
    if (make.status !== 0) throw new Error(`make of ${sha} failed: ${join(LAB, `make-${sha}.out`)}`);
    copyFileSync(join(cwd, 'build', '42evolve'), bin);
  }
  return { bin, cwd };
}

// The --start folder of a run, or null: for a sprint a folder of its own with island-NN for every island, from
// the start of its arm (a file; a folder; a folder of island-NN folders, of which the arm's nth island takes the
// nth). A path is taken from the run's folder (the commit), then from the repository.
function startOf(exp, run, cwd) {
  const find = (p) => {
    const at = isAbsolute(p) ? p : [join(cwd, p), join(root, p)].find((x) => existsSync(x));
    if (!at || !existsSync(at)) throw new Error(`${idOf(exp)}: no start ${p}`);
    return at;
  };
  const warriors = (dir) => readdirSync(dir).filter((f) => f.endsWith('.red') || f.endsWith('.gen')).sort().map((f) => join(dir, f));
  const filesOf = (p, nth) => {
    const at = find(p);
    if (!statSync(at).isDirectory()) return [at];
    const islands = readdirSync(at).filter((f) => /^island-\d+$/.test(f)).sort();
    return warriors(islands.length ? join(at, islands[nth % islands.length]) : at);
  };
  const dir = join(LAB, 'start', run.name);
  const plan = startPlan(exp);
  if (!plan && exp.start === undefined) return null;
  rmSync(dir, { recursive: true, force: true });
  for (const p of plan ?? [{ island: 0, start: exp.start, nth: 0 }]) {
    const to = p.island ? join(dir, `island-${String(p.island).padStart(2, '0')}`) : dir;
    mkdirSync(to, { recursive: true });
    const files = filesOf(p.start, p.nth);
    if (!files.length) throw new Error(`${idOf(exp)}: no warriors in the start ${p.start}`);
    for (const f of files) copyFileSync(f, join(to, f.split('/').at(-1)));
  }
  return dir;
}

// The batches the islands of a run folder have played (the fewest of them), or -1 when one has no state yet.
function batchesDone(dir) {
  let fewest = Infinity;
  for (const d of readdirSync(dir).filter((f) => /^island-\d+$/.test(f))) {
    const file = join(dir, d, 'state.txt');
    const m = existsSync(file) ? /^batch (\d+)$/m.exec(readFileSync(file, 'utf8')) : null;
    if (!m) return -1;
    fewest = Math.min(fewest, Number(m[1]));
  }
  return fewest === Infinity ? -1 : fewest;
}

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
// a sleep that a run's end cuts short: { promise, cancel }
function nap(ms) {
  let timer;
  const promise = new Promise((r) => { timer = setTimeout(() => r(null), ms); });
  return { promise, cancel: () => clearTimeout(timer) };
}

let stopping = false, child = null;

// Plays or continues one run of an experiment until it ends, asking the rule at every look.
async function play(exp, state, run) {
  const id = idOf(exp), cfg = config(), dir = runDir(run.name), mine = state.runs[run.name];
  const { bin, cwd } = programOf(exp);
  const threads = cfg.threads ? ['--threads', String(cfg.threads)] : [];
  let args;
  if (!existsSync(dir)) {
    const start = startOf(exp, run, cwd);
    args = [dir, ...run.args, ...(start ? ['--start', start] : []), ...threads];
    state.runs[run.name] = { started: stamp(), hours: 0 };
  } else if (!mine) {
    throw new Error(`${dir} exists and is not a run of the lab: name it in "reuse" of ${id}, or remove it`);
  } else if (mine.ended) {
    throw new Error(`${run.name} of ${id} ended without a score: see ${dir}.log`);
  } else {
    const played = batchesDone(dir), rest = exp.checkpoints.at(-1) + 1 - played;
    if (played < 0) throw new Error(`${run.name} of ${id} stopped before its first batch: remove ${dir} and ${dir}.log`);
    if (rest <= 0) {
      mine.ended = stamp();
      writeState(id, state);
      return;
    }
    args = [dir, '--batches', String(rest), ...threads];
    log(`${run.name} continues after ${played} batches`);
  }
  writeState(id, state);
  const me = state.runs[run.name], before = me.hours, t0 = Date.now();
  const out = openSync(`${dir}.log`, 'a');
  const command = cfg.idle ? ['chrt', '-i', '0', 'nice', '-n', '19', bin, ...args] : [bin, ...args];
  log(`${run.name} starts (${id}, ${bin.split('/').at(-1)})`);
  child = spawn(command[0], command.slice(1), { cwd, stdio: ['ignore', out, out] });
  const exit = new Promise((resolve) => {
    child.on('exit', (code, signal) => resolve(code ?? signal));
    child.on('error', (e) => resolve(e.message));
  });
  if (stopping) child.kill('SIGTERM');
  let seen = 0, done = null, why = null;
  while (done === null) {
    const wait = nap(cfg.poll * 1000);
    done = await Promise.race([exit, wait.promise]);
    wait.cancel();
    me.hours = before + (Date.now() - t0) / 3600000;
    const scores = readScores(dir);
    const batch = scores?.scores.size ? Math.max(...scores.scores.keys()) : 0;
    if (batch > seen) {
      seen = batch;
      log(`${run.name} batch ${batch}: mean ${(scores.scores.get(batch).reduce((x, r) => x + r.score, 0) / scores.scores.get(batch).length).toFixed(1)}`);
      if (done === null && !why && shouldStop(exp, scores)) {
        why = 'rule';
        me.stopped = batch;
        log(`${run.name} stops by its rule at batch ${batch}`);
        child.kill('SIGTERM');
      }
    }
    if (done === null && !why && hoursOf(state) > exp.budgetHours) {
      why = 'budget';
      log(`${run.name} stops: ${id} is past its ${exp.budgetHours} hours`);
      child.kill('SIGTERM');
    }
    writeState(id, state);
    tick({ id, state });
  }
  closeSync(out);
  child = null;
  log(`${run.name} ended, exit ${done} after ${((Date.now() - t0) / 3600000).toFixed(2)} h`);
  if (done !== 0) throw new Error(`${run.name} failed with ${done}: ${dir}.log`);
  // stopped by SIGTERM to the lab itself: the run is not over, the next start continues it
  if (!stopping || why) me.ended = stamp();
  if (why === 'budget') state.budget = true;
  writeState(id, state);
}

// An experiment has its verdict: into its state, the ledger, the log and the events.
function finish(exp, state, v) {
  const id = idOf(exp), date = stamp();
  const verdict = v.verdict ?? 'budget';
  state.final = { date, verdict };
  writeState(id, state);
  appendFileSync(join(LAB, 'ledger.jsonl'), `${JSON.stringify(ledgerLine(exp, { ...v, verdict }, hoursOf(state), date.slice(0, 10)))}\n`);
  log(`${id}: ${verdict} after ${hoursOf(state).toFixed(1)} h`);
  event(`verdict ${id} ${verdict}`);
}

// The next thing to do: { stop } at a STOP line, { exp, state, run } for a run to play, null when nothing is.
// Experiments that are settled get their verdict on the way.
function next() {
  for (const id of queue()) {
    if (id === 'STOP') return { stop: true };
    const state = readState(id);
    if (state.final) continue;
    const exp = readExperiment(join(LAB, 'experiments', `${id}.json`));
    const v = judge(exp, load(exp, state));
    const run = runsOf(exp).find((r) => r.name === v.next);
    // out of hours: stopped in a run, or the next run would not fit (a run takes what the ones before it took)
    const ended = Object.values(state.runs).filter((r) => r.ended);
    const fits = !run || state.runs[run.name] || hoursOf(state) + (ended.length ? ended.reduce((x, r) => x + r.hours, 0) / ended.length : 0) <= exp.budgetHours;
    if (state.budget || !fits) {
      finish(exp, state, { ...v, verdict: null });
      continue;
    }
    if (v.state === 'done') {
      finish(exp, state, v);
      continue;
    }
    // a run of somebody else: read when it has its scores, never started
    if (!run || run.reused) continue;
    return { exp, state, run };
  }
  return null;
}

// The process of a lock file (run.pid, pass.pid) when it still runs, else 0: one that is gone (a reboot) is no lock.
function holder(name) {
  const file = join(LAB, name);
  if (!existsSync(file)) return 0;
  const pid = Number(readFileSync(file, 'utf8'));
  try {
    return pid > 0 && (process.kill(pid, 0), true) ? pid : 0;
  } catch (e) {
    return e.code === 'EPERM' ? pid : 0;
  }
}
// Takes a lock file for this process, or ends with the message: one queue per lab folder (two would play two runs at
// a time, and both the same one), one pass at a time.
function lock(name, what) {
  mkdirSync(LAB, { recursive: true });
  const pid = holder(name);
  if (pid) fail(`${what} of ${LAB} runs already (process ${pid})`);
  writeFileSync(join(LAB, name), `${process.pid}\n`);
  process.on('exit', () => rmSync(join(LAB, name), { force: true }));
}

// ------------------------------------------------------------ events and passes

// An event for the next pass: a line in pending.txt.
function event(text) {
  appendFileSync(join(LAB, 'pending.txt'), `${stamp()} ${text}\n`);
  log(`event: ${text}`);
}

// The output of the "watch" command, or null when there is none or it failed.
function watchOutput(cfg) {
  if (!cfg.watch) return null;
  const r = spawnSync('sh', ['-c', cfg.watch], { encoding: 'utf8', timeout: 60000 });
  return r.status === 0 ? r.stdout : null;
}

// The verdicts of experiments that wait for runs of somebody else ("reuse") while the queue plays another one
// (skip): now, not when that run ends. Budgets and runs to play stay with next(), between runs.
function settle(skip) {
  for (const id of queue()) {
    if (id === 'STOP') return;
    const state = id === skip ? null : readState(id);
    if (!state || state.final) continue;
    const exp = readExperiment(join(LAB, 'experiments', `${id}.json`));
    const v = judge(exp, load(exp, state));
    if (v.state === 'done') finish(exp, state, v);
  }
}

let lastWatch = 0, passStarted = 0;
// What the queue does besides its runs, at every look: while a run plays (current: its experiment's id and state),
// the verdicts that came in meanwhile and the event low; the watch, and a pass when events wait and none runs.
function tick(current = null) {
  const cfg = config();
  if (current) {
    settle(current.id);
    // the last experiment of the queue plays: the next ones can be written meanwhile
    if (!current.state.low && !queue().some((q) => q !== current.id && q !== 'STOP' && !readState(q).final)) {
      current.state.low = true;
      writeState(current.id, current.state);
      event(`low ${current.id}`);
    }
  }
  if (cfg.watch && Date.now() - lastWatch >= cfg.watchEvery * 1000 && !holder('pass.pid')) {
    lastWatch = Date.now();
    const now = watchOutput(cfg), file = join(LAB, 'watch.txt');
    // the first look sets the baseline; a pass sets it again when it ends, so that what it did itself is no event
    if (now !== null && !existsSync(file)) writeFileSync(file, now);
    else if (now !== null && readFileSync(file, 'utf8') !== now) {
      writeFileSync(file, now);
      event('watch');
    }
  }
  const pending = join(LAB, 'pending.txt');
  // a pass started a moment ago may not have taken the events yet
  if (cfg.pass && existsSync(pending) && readFileSync(pending, 'utf8').trim() && !holder('pass.pid') && Date.now() - passStarted > 120000) {
    passStarted = Date.now();
    log('a pass starts');
    // it returns at once (a systemd unit of its own): so it also starts when the queue ends right after
    const r = spawnSync('sh', ['-c', cfg.pass], { stdio: 'ignore', timeout: 60000, env: { ...process.env, LAB } });
    if (r.status !== 0) log(`the pass did not start: exit ${r.status ?? r.signal ?? r.error?.message}`);
  }
}

// One pass: the events that wait, the agent on them, then the watch's baseline.
function pass(args) {
  const now = args.includes('--now');
  if (args.some((a) => a !== '--now')) fail(USAGE);
  const cfg = config();
  if (!cfg.agent) fail(`no "agent" in ${join(LAB, 'config.json')}: the command of a pass`);
  lock('pass.pid', 'a pass');
  const pending = join(LAB, 'pending.txt');
  const lines = existsSync(pending) ? readFileSync(pending, 'utf8').split('\n').filter((l) => l.trim()) : [];
  rmSync(pending, { force: true });
  if (!lines.length && !now) {
    console.log('no events: nothing to do');
    return;
  }
  // the events without their times, the same one once: "verdict 283-screen keep; low 172-target"
  const events = [...new Set(lines.map((l) => l.split(' ').slice(1).join(' ')))].join('; ') || 'none';
  mkdirSync(join(LAB, 'passes'), { recursive: true });
  const out = join(LAB, 'passes', `${stamp().replace(/:/g, '')}.log`);
  log(`pass on: ${events} (${out})`);
  const fd = openSync(out, 'a');
  const r = spawnSync('sh', ['-c', cfg.agent], { stdio: ['ignore', fd, fd], env: { ...process.env, LAB, LAB_EVENTS: events } });
  closeSync(fd);
  log(`pass ended, exit ${r.status ?? r.signal}`);
  const w = watchOutput(cfg);
  if (w !== null) writeFileSync(join(LAB, 'watch.txt'), w);
  if (r.status !== 0) process.exitCode = 1;
}

// The hash of the queue's own code: between runs the queue ends with 3 when it changed (LAB_CODE: other files, for the test).
const CODE = (process.env.LAB_CODE ?? [fileURLToPath(import.meta.url), join(root, 'tools', 'lab.js')].join(',')).split(',');
const codeOf = () => CODE.map((f) => (existsSync(f) ? readFileSync(f, 'utf8') : '')).join('\0');

// What the queue waits for when it has nothing to play: the same text once is one idle event.
function idleText() {
  return queue().map((id) => (id === 'STOP' ? id : `${id} ${readState(id).final?.verdict ?? 'open'}`)).join(',');
}

async function runQueue(once) {
  lock('run.pid', 'the queue');
  const code = codeOf();
  for (const s of ['SIGTERM', 'SIGINT']) {
    process.on(s, () => {
      stopping = true;
      if (child) child.kill('SIGTERM');
    });
  }
  log('the lab starts');
  while (!stopping) {
    let item;
    try {
      if (codeOf() !== code) {
        log('the code of the lab changed: it starts again (exit 3)');
        process.exit(3);
      }
      item = next();
      if (item?.stop) {
        log('STOP: the queue ends');
        return;
      }
      if (!item) {
        const idle = idleText(), file = join(LAB, 'idle.txt');
        if (!existsSync(file) || readFileSync(file, 'utf8') !== idle) {
          writeFileSync(file, idle);
          event('idle');
        }
        tick();
        if (once) break;
        await sleep(config().poll * 1000);
        continue;
      }
      await play(item.exp, item.state, item.run);
    } catch (e) {
      log(`FAILED: ${e.message}: the queue stops`);
      event(`failed ${e.message.replace(/\s+/g, ' ')}`);
      passStarted = 0;
      tick();
      console.error(e.message);
      process.exit(1);
    }
  }
  log(stopping ? 'the lab stops' : 'nothing left to play');
}

const [command, ...rest] = process.argv.slice(2);
if (command === 'add') add(rest);
else if (command === 'verdict') verdict(rest);
else if (command === 'status' && !rest.length) status();
else if (command === 'ledger' && !rest.length) ledger();
else if (command === 'run' && rest.every((a) => a === '--once')) await runQueue(rest.includes('--once'));
else if (command === 'pass') pass(rest);
else fail(USAGE);
