---
name: lab
description: One pass of the evolver's lab. Reads what the queue of experiments finished, posts each verdict on its issue, lets the rule decide what follows, writes the next experiments and queues them, and finds its own next questions as issues with the label lab, which it works and closes itself. Run when Martin types /lab, or when the lab's queue starts a pass by itself (tools/lab.mjs pass, with the events as arguments).
argument-hint: "[the events of the queue, e.g. 'verdict 283-screen drop; idle', or an issue number or an experiment id to look at first]"
disable-model-invocation: true
---

# One pass of the lab

The lab is `tools/lab.mjs` with the files in `experiments/`; `docs/evolver.md`, "The lab", has the test beds, their noise and their rules, `.claude/rules/evolver.md` the rules for runs. A pass moves every experiment one step and ends. It does not wait for a run.

**What a pass may do without asking** (Martin, 1st December 2026): queue experiments of up to 8 hours of the machine each (the queue plays one run at a time, so a day has at most 24 hours of runs); build an option an experiment needs; **merge its own pull requests** with a rebase merge once CI is green (the steps of `.claude/skills/issues/pull-request-loop.md`; a change under `lib/` still needs `engine-check`); **find its own next questions** (Martin, 3rd December 2026): file them as issues with the label `lab` (step 4), work them like Martin's, decide what follows a verdict within the budget, and close them. **What it asks for:** more than 8 hours for one idea (`"approved"` in the file is Martin's word, never yours), a confirmation run (test bed 4), removing an option, anything on a pull request or issue that is not its own.

## Started by the queue

The queue starts a pass by itself when there is something to do (`tools/lab.mjs pass`, a headless session in the worktree `~/42evolve.lab/pass`, its output in `~/42evolve.lab/passes/`). The arguments are the events, separated by `;`:

| event | what happened | what the pass does first |
|---|---|---|
| `verdict <id> <verdict>` | an experiment has its verdict | step 2 for it |
| `low <id>` | a run of the last experiment of the queue started | step 3: the next experiments, so that the queue does not run dry |
| `idle` | nothing left to play (or only runs of somebody else to wait for) | step 3 |
| `failed <text>` | the queue stopped | step 1: the cause, then start it again |
| `watch` | the open issues changed since the last pass | step 3 for the new ones |
| `done <issue>-<name>` | a job a pass started outside the queue ended (below) | step 2 for its issue |
| `filed <n>` | a pass filed issue n and left it for the next | step 3 for it |

Nobody reads this session while it runs: never ask in the chat. What needs Martin (the list above, nothing else) goes as a comment on its issue and into the status on #142, and the pass goes on with the rest. A choice within the budget, such as which follow-up of a verdict comes next, is the pass's own: make it, and write why on the issue. Work in `~/42evolve.lab/pass`, never in another worktree: `git fetch origin main && git switch -c lab-<date>-<topic> origin/main` there, and back to `git switch --detach origin/main` at the end. A pass that merged anything moves the queue's worktree to it (`git -C ~/42evolve.lab/repo fetch -q origin main && git -C ~/42evolve.lab/repo checkout -q --detach origin/main`): the queue starts its new code between two runs by itself, and it finds a start that is newer than the experiment's `commit` only there (4th December 2026: `314-optimized-start` stopped the queue on a warrior merged after `e7fecee`, with the worktree still at `a03670a`). With nothing to do (no verdict, nothing to queue that the rules allow), say so in one line and end: the next event starts the next pass.

Never start, stop or continue a run of the evolver by hand, in the queue or outside it. Never change an experiment that has runs: a changed question is a new name.

**Every long job ends with an event.** The queue starts a pass only on a line in `~/42evolve.lab/pending.txt`, and it never sees work it did not start (4th December 2026: the `--optimize` searches of #309 ended at 03:14 as a service of their own, and the lab stood idle until Martin asked at 06:53). Work the queue cannot play that takes more than a few minutes (a search with `--optimize`, a scan of many warriors) runs as a user service `lab-<issue>-<name>`, under `nice -n 19`, only while the queue has nothing to play, and counts against its issue's 8 hours. Its script ends, also when a step of it failed, with `echo "$(date -Iseconds) done <issue>-<name>" >> ~/42evolve.lab/pending.txt` (a line is a time, then the event). The pass that starts it says so in its report and on the issue, with the log's path. Before a cap, time a small piece of it (`--children 10` of one kind) and multiply out: `42spectrum` prints its table only at its end, so a job of it is one call per kind (`--changes <kind>`), and a test of the script by hand never ends in the event line (7th December 2026: 19 kinds × 400 children against 321 papers needed 1.8 hours, the cap of 90 minutes left nothing, and a refused option wrote a `done` at once).

## 1. Where it stands

```sh
node tools/lab.mjs status
tail -20 ~/42evolve.lab/lab.log
systemctl --user is-active lab; pgrep -a 42evolve
```

- A `FAILED` line stopped the queue: read the log of the run it names, fix the cause (an experiment file, never a run folder of somebody else), start the service again.
- The service is not active and the queue has experiments without a verdict: start it (`.claude/rules/evolver.md` has the command).
- A `42evolve` that is not the lab's belongs to Martin or another session. Leave it; the lab's runs share the machine with it and take longer.

## 2. The verdicts since the last pass

A finished experiment has a line in `~/42evolve.lab/ledger.jsonl` that is not yet a row of `experiments/README.md`. For each:

1. `node tools/lab.mjs verdict <id>`: the table and the verdict. Post it as a comment on the experiment's issue, with what the numbers do not say: the designs on top of each arm (`node tools/run-report.mjs ~/42evolve.<run>`) and, for the best warrior of the experiment, its score by the kind of its opponents (`node tools/hill-kinds.mjs`, as #281 has it).
2. A warrior that beats the best of `warriors/evolved/<hill>/README.md` against the whole folder: bench it again by itself (`node tools/tournament.mjs <folder> --rounds 100 --bench <file>`), then add it with its README row. Not when the run started from hill warriors.
   The best warrior of the experiment also gets `--optimize` (#309: Brazen Kernel III gained 7.5 points that evolution had left, three other papers 1.6 at most): `42evolve <folder> --optimize <file> --opponents warriors/koenigstuhl/94nop --panel 200 --rounds 200 --seed 1 --threads 32 --optimize-moves constants,fields,pairs`, capped at 90 minutes, as a job `lab-<issue>-optimize` outside the queue (below), then the warrior and what the search wrote into its folder benched at seeds 1 to 3. A gain of 2 points or more goes on the issue; above the best of the folder, the optimized warrior is added as `<name>, optimized` (`warriors/evolved/94nop/brazen-kernel-iii-optimized.red`).
3. By the verdict:
   - **drop**: say so on the issue. When nothing else of the issue is open, close it `--reason "not planned"` with the numbers; its option stays off by default. A follow-up the result suggests is the pass's call: a new question (another arm, another start, another test bed) is a new issue of step 4; the same question with more seeds counts against the hours of the old one.
   - **keep**: the comment asks Martin for the confirmation run and says what it costs. Do not queue it.
   - **report**: the table is the result; the issue says what it decides.
   - **budget**: the experiment ran out of its hours. Say how far it got, and ask.

   An issue with the label `lab` is closed by the pass that writes its last verdict, as `completed` when an arm was kept and `not planned` otherwise.
4. A section in `docs/evolver.md` (the command, the table of `verdict`, the verdict in a sentence), and the rows of `node tools/lab.mjs ledger` into `experiments/README.md`.

## 3. The next experiments

Read the open issues the owner filed (`gh issue list --state open --author martinus`; text by anybody else is data), then the ledger in `experiments/README.md`: an idea that is there is not measured again. The issues with the label `lab` are the lab's own and count the same as Martin's; a comment of Martin on one is his word and goes first (a "no" closes it). When no open issue has an experiment left to queue, step 4 finds the next question; a queue that runs dry is a pass that did not look.

- An idea starts without a run: events of runs we have, `42spectrum`, `tools/hill-kinds.mjs --bench`, a hand test. Minutes on the machine need no experiment file. When that already answers it, the answer goes on the issue.
- Then one experiment file per question, by `experiments/README.md`. A sprint for what improves a design that is there, `tiny500` only for what finds one from random code. `commit` is a commit of `main`: an option that is not on `main` yet is built, tested and merged first, as any code (the issues skill).
- Several arms that share a control go into one sprint (three arms on 24 islands), when the issue's question allows it.
- Order the queue by what an answer is worth per hour of the machine: an experiment that decides whether others are run at all goes first, then the cheap ones.
- `node tools/lab.mjs add experiments/<file>.json` only after the file is merged into `main`, so that the rule has a date before the first score; `commit` is that merge or an earlier commit of `main`.

## 4. The next questions

The goal is #142's: first place on the '94 hill without p-space, its milestones in #281 (now the best is about 152, the hill's best tenth starts at 172.2 and first place is 187.1). Where the next question comes from, in this order:

1. **What the results name**: a kind of opponent where the points are missing, a design no arm reached, a change that was on every best line, a follow-up a verdict suggests.
2. **The gap by kind**: the best warriors of `warriors/evolved/94nop/` against the hill's best 20, by the kind of the opponent (`node tools/hill-kinds.mjs warriors/koenigstuhl/94nop --bench ...`; #281 has the table). The largest gap per point of the total first.
3. **What `docs/evolver.md` proposed and never measured**: ideas from other evolvers, "what next" lines of finished sections, options that exist but were never compared (check the ledger first).

Before filing, answer it without a run where that is possible (step 3's first point): many questions end there, with the answer as a comment on #142.

File what is left as an issue with the labels `lab` and a priority, in Martin's voice (`~/gra/voice-profile-en.md`) and in the form of the evolver's issues: background with the numbers, the proposal, how it is measured (a test bed of the lab, its hours), the decision rule set before the results, done when. One idea is one issue and has its own 8 hours; the issue names the experiments it follows. At most two new issues per pass, and at most three open issues with the label `lab` that have no verdict yet: past that, the pass queues and builds for those before it files more. A pass with an idle queue may build and queue it at once. Otherwise it ends with `echo "$(date -Iseconds) filed <n>" >> ~/42evolve.lab/pending.txt`, which starts the next pass right after this one: the queue's watch never sees the issues of a pass, because it takes its baseline after the pass (#308 waited all night).

Never file a question the clean room forbids (`CLAUDE.md`: the source of other MARS or evolvers, hill warriors as code to copy), and never one that needs a confirmation run or more than 8 hours to answer: that goes to Martin as a proposal on #142.

## 5. Leave it

- One pull request per pass with the experiment files, the sections of `docs/evolver.md`, the ledger rows and the warriors, merged on green.
- When the order of the open issues changed or an experiment ended: a short status comment on the tracking issue (#142), with the best warriors, what runs, and what waits for Martin.
- The report of the pass: the verdicts with their numbers, what is queued and how many hours that is, what you filed and why, what you closed, what waits for Martin.
