#!/usr/bin/env node
// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl
//
// The style of warriors (tools/style.js): what each does to the core against
// a few opponents, measured with the watch.
//
//   node tools/style.mjs <dir or .red files...> [--against a.red,b.red,...] [--rounds 2] [--json out.json]
//
// --against: the opponents, by default our Dwarf, Origami and Seeker (a
// stone, a paper, a scanner). '94 rules without p-space; warriors that do not
// fit them are skipped with a message.

import { readFileSync, readdirSync, statSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { assemble, createMarsSync } from '../wasm/42mars.js';
import { describe, kind, measureStyle } from './style.js';

const root = fileURLToPath(new URL('..', import.meta.url));
const o = { files: [], against: ['dwarf', 'origami', 'seeker'].map((n) => join(root, 'warriors', `${n}.red`)), rounds: 2, json: null };
const argv = process.argv.slice(2);
for (let i = 0; i < argv.length; i++) {
  const a = argv[i];
  if (a === '--against') o.against = argv[++i].split(',');
  else if (a === '--rounds') o.rounds = Number(argv[++i]);
  else if (a === '--json') o.json = argv[++i];
  else if (a.startsWith('--')) {
    console.error(`unknown option ${a}\nusage: node tools/style.mjs <dir or .red files...> [--against a.red,...] [--rounds 2] [--json out.json]`);
    process.exit(2);
  } else if (statSync(a).isDirectory()) {
    const red = readdirSync(a).filter((x) => x.endsWith('.red')).sort();
    if (!red.length) {
      console.error(`${a}: no .red files in it (its subfolders are not read: pass their files, e.g. ${join(a, '*', 'best.red')})`);
      process.exit(2);
    }
    for (const f of red) o.files.push(join(a, f));
  } else o.files.push(a);
}
// Each file's label: its name, or as many of its last folders as tell it apart (island-01/best.red).
const parts = o.files.map((f) => f.split(/[\\/]/));
const label = parts.map((p) => {
  for (let k = 1; ; k++) {
    const tail = p.slice(-k).join('/');
    if (k >= p.length || parts.every((q) => q === p || q.slice(-k).join('/') !== tail)) return tail;
  }
});
if (!o.files.length || !(o.rounds >= 1)) {
  console.error('usage: node tools/style.mjs <dir or .red files...> [--against a.red,...] [--rounds 2] [--json out.json]');
  process.exit(2);
}
const rules = { coreSize: 8000, maxCycles: 80000, maxProcesses: 8000, maxLength: 100, minDistance: 100 };
const load = (f) => assemble(readFileSync(f, 'latin1'), rules);
const opponents = o.against.map(load);
const m = createMarsSync({ ...rules, watch: true });
const out = [];
for (const [i, f] of o.files.entries()) {
  const w = load(f);
  if (!w.ok || w.instructions.length > rules.maxLength || w.instructions.some((i) => i.op >= 17)) {
    console.error(`${f}: skipped, it does not fit the '94 rules without p-space`);
    continue;
  }
  const s = measureStyle(m, w, opponents, { rounds: o.rounds });
  out.push({ file: label[i], name: w.name, ...s, kind: kind(s) });
  console.log(`${label[i].padEnd(24)} ${describe(s)}`);
}
if (o.json) writeFileSync(o.json, JSON.stringify(out, null, 1));
