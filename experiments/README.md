# Experiments of the evolver's lab

One JSON file per experiment, `<issue>-<name>.json`, committed before its runs: the question and the rule are set before the results. [`tools/lab.mjs`](../tools/lab.mjs) plays them (`add`, `run`, `verdict`, `status`, `ledger`); the test beds, their noise and their rules are in [`docs/evolver.md`](../docs/evolver.md), "The lab".

```json
{
  "issue": 283,
  "name": "screen",
  "question": "From Origami, do islands with --screen-members 80 --screen-rounds 8 score more than plain ones?",
  "bed": "sprint",
  "commit": "f918da8",
  "start": "warriors/origami.red",
  "arms": [
    { "name": "plain", "options": "" },
    { "name": "screen80", "options": "--screen-members 80 --screen-rounds 8" }
  ],
  "seeds": [502, 503]
}
```

| field | |
|---|---|
| `issue`, `name` | the GitHub issue and a short name; the runs are `~/42evolve.<issue>-<name>-<seed>`, with the arm's name before the seed when the arms are runs |
| `question` | what the experiment asks, in a sentence; it goes into the verdict and the ledger |
| `bed` | `sprint`: '94 from a start warrior, the arms as the island variants of one run, to batch 50. `tiny500`: the tiny hill from random code, a run per arm and seed, to batch 500 |
| `commit` | the commit of `main` whose `42evolve` plays it (or `binary`, a path, for a test) |
| `arms` | the control first; each with `name` and `options` (what 42evolve gets for it), in a sprint also `start` |
| `seeds` | a sprint plays them one after the other, the next one only when the rule leaves an arm open; `tiny500` plays every arm with every seed |
| `start` | a warrior, a folder of warriors, or a folder of `island-NN` folders (the nth island of an arm takes the nth) |
| `base` | the arguments of every run in place of the bed's (`BEDS` in `tools/lab.js`), when the arms need another one for all: `184-paper-panel` has `--island-panels kinds` for `own` |
| `islands`, `checkpoints` | other than the bed's 16 islands and its batches of the scores (25 and 50; 250 and 500) |
| `rule` | `"none"` for a table without a verdict; or other numbers than the bed's `drop`, `keep`, `stop` |
| `budgetHours`, `approved` | 8 hours by default; more needs `"approved": "<who, when>"` |
| `reuse` | `{ "<a run of the plan>": "<the name of a run that exists>" }`: that run is read, never started |

## Ledger

The finished experiments (`node tools/lab.mjs ledger`). The differences are points against the 1,107 '94 warriors per 100 rounds for a sprint, against the 429 tiny ones for `tiny500`.

| date | issue | experiment | bed | question | arms against the control | verdict | hours |
|---|---|---|---|---|---|---|---|
| 2026-12-02 | #275 | `275-damaged` | sprint | From Origami, do islands that start from a copy broken by two changes (origami275/k2) end higher than islands that start from Origami itself? In #275 the two best warriors came from k = 2 (152.3 and 150.2, against 148.3 from the intact start), while the mean of its islands was 20 points lower. The best island counts next to the mean. | `k2` −26.0 ± 9.0 | drop | 2.9 |
| 2026-12-02 | #283 | `283-screen` | sprint | From Origami, do islands with --screen-members 80 --screen-rounds 8 score more than plain ones? In origami275-k0 they were 4.1 ± 1.8 behind at batch 100, in a comparison nobody planned. | `screen80` −2.9 ± 1.8 | drop | 0.0 |
| 2026-12-02 | #172 | `172-target-loop` | sprint | From Origami, do islands with shared-target=40 (#172) or random-loop=30 (#201) added to the weights of the changes score more than islands with the weights of the baseline? | `shared-target` +1.1 ± 1.7; `random-loop` −1.2 ± 1.3 | budget | 5.5 |
| 2026-12-02 | #275 | `275-more-changes` | sprint | From Origami, do islands with --more-changes 50 (one more change after each with 50%, not 35%: 25% of the children get 2 changes, 25% 3 or more) score more than islands with the default 35? Rule 1 of #275 applied: 8 of the 16 islands of origami275-k2 recovered from two changes. | `more50` +0.3 ± 1.5 | drop | 7.4 |
| 2026-12-02 | #290 | `290-plain-tiny` | tiny500 | From random code on the tiny hill, do runs whose 16 islands are all plain (--island-variant "") end higher at batch 500 than runs with the default two variants, whose even islands screen against 80 members (--screen-members 80 --screen-rounds 8)? From Origami the screened islands lost twice (-3.5 +- 1.3 over origami275-k0 and 283-screen); from random code they came in on 20th November 2026 to break up the SPL/JMP loops. The control of seed 201 is played again on 37a09ce: tiny-own16 came from 42evolve of 23rd November, before the change loop was removed (603c059) and the island score changed (bbd5bed). tiny-own16-217 and tiny-own16-233 are reused: 37a09ce replays the first batches of tiny-own16-217 event for event on all 16 islands. | `plain` −3.0 ± 1.3 | drop | 4.3 |
| 2026-12-02 | #201 | `201-loop-tiny` | tiny500 | From random code on the tiny hill, do runs with random-loop=30 added to the weights of the changes end higher at batch 500 than runs with the weights of the baseline? The sprint from Origami (172-target-loop) dropped it (-1.2 +- 1.3), but it started from a paper that has its loop; the idea of random-loop is the loop a run from random code does not find. On the tiny hill it was fatal for 65 to 76% of the children (42spectrum). The controls are reused: 290-plain-tiny-control-201 is the control of seed 201 played on 37a09ce, and 37a09ce replays tiny-own16-217 and tiny-own16-233. | `random-loop` −1.4 ± 1.2 | drop | 3.0 |
| 2026-12-03 | #297 | `297-screen-tiny` | tiny500 | From random code on the tiny hill, do runs whose 16 islands all screen against 80 members (--island-variant "--screen-members 80 --screen-rounds 8") end higher at batch 500 than runs with the default two variants, the odd islands plain and the even ones screened? In 290-plain-tiny the plain islands of the mix averaged 150.3 at batch 500, those of all-plain runs 147.8, and the screened islands of the mix 151.2: the screened islands seem to help the others through migration. The controls are reused: 290-plain-tiny-control-201 is the control of seed 201 played on 37a09ce, and 37a09ce replays tiny-own16-217 and tiny-own16-233. | `screen` −10.0 ± 7.1 | drop | 2.7 |
| 2026-12-03 | #184 | `184-paper-panel` | sprint | From Scarlet Heron, do islands whose panel is the 30 strongest papers of the pick's sample (--island-panels kinds, --panel-kind paper) score more against the whole '94 hill than islands with a mixed panel of their own, as --island-panels own gives them? Papers are the strongest kind on '94: the 30 of the paper panel were among the 62 strongest of the sample of 300, while a mixed panel reaches down to rank 148. #184 asks whether a panel of one kind pushes an island toward a counter to that kind; the designs on top of each arm say whether it changed the structure or only the tuning. | `paper` −0.1 ± 0.7 | drop | 7.3 |
| 2026-12-04 | #308 | `308-graft` | sprint | From Unruly Bumblebee, on lists, do islands with --graft 60 --donors (the live part of one of 46 of our scanners and stones, with an SPL to its start after a line the child executes) score more against the whole '94 hill than islands with the same weights without it? Step 1 (42spectrum --donors) gave 3 confirmed better graft children of Unruly Bumblebee's 400, all with a part that runs, where crossover gave 0 of 1,600; the designs on top say whether any island keeps a second part that runs, the question of #281. | `graft` 0.0 ± 0.4 | drop | 6.9 |
| 2026-12-04 | #314 | `314-optimized-start` | sprint | From Brazen Kernel III, optimized (157.7 against the 1,107, the mean of seeds 1 to 3), do 8 islands of a sprint climb 2 points or more past their start, as M at batch 50 or as the best island benched by itself, or did --optimize leave it on a peak that one change at a time does not leave? The control starts from Brazen Kernel III itself (150.1) and also says whether evolution finds what the optimizer found. A second search from the optimized warrior took no step in 416 positions (#309), so the optimized arm starts from it as it is. No verdict by the sprint's rule: the head start of 7.5 points alone would keep the arm; the rules of #314 decide. | `optimized` +6.7 ± 0.5 | report | 3.1 |
| 2026-12-05 | #323 | `323-twin-sprint` | sprint | From Twin (Wobbly Djinn III, optimized and Scarlet Heron, the heron copied 2,000 cells away; 161.7 against the 1,107, the mean of seeds 1 to 3), do 8 islands of a sprint climb 2 points or more past their start, as M at batch 50 or as the best island benched by itself, where sprints from either part alone stayed where they started (#314)? Step 1, --optimize on Twin, took one step for +0.9 (under the +1 of rule 1), so the arm starts from Twin as it is (rule 2). The control starts from Wobbly Djinn III, optimized (159.6). No verdict by the sprint's rule: the head start alone would keep the arm; rule 3 of #323 decides. | `twin` +3.6 ± 0.3 | report | 3.2 |
| 2026-12-05 | #327 | `327-join` | sprint | From Wobbly Djinn III, optimized, on lists, do islands with --join 60 --donors (one of our 13 papers of 9 to 27 lines whole in front of the child, copied 100 to 7,900 cells away by a boot that starts both, as Twin was built by hand) score more against the whole '94 hill than islands with the same weights without it? Step 1 (42spectrum --changes join) gave 222 confirmed better join children of 1,134, all with a donor that runs: 11 of Wobbly Djinn III, optimized, 3 of Brazen Kernel III, optimized, 208 of Unruly Bumblebee. Rule 3 of #327 counts the islands whose top 3 have a join on their line, and benches the best warrior of the join arm against Humble Lemur VI's 164.4. | `join` +2.4 ± 0.3 | keep | 6.3 |
| 2026-12-05 | #332 | `332-join-scanners` | sprint | From Wobbly Djinn III, optimized, on lists, do islands with --join 60 whose donors are 40 of our scanners and stones of 3 to 26 lines score more against the whole '94 hill than islands with --join 60 whose donors are our 13 papers of #327 (+2.4 +- 0.3 over plain in 327-join)? A second paper turns losses against papers into ties, never into wins; a second part of another kind might win there. Step 1 (42spectrum --changes join with the 40) gave 10 confirmed better join children of 1,200, all of Unruly Bumblebee (up to +1.6), none of Wobbly Djinn III, optimized or Brazen Kernel III, optimized; with the papers it was 222. Rule 3 of #332 benches the best warrior of the scanner arm against Humble Lemur VI's 164.4 and counts the islands whose best warrior carries a donor that is not a paper. | `scanners` −1.5 ± 0.6 | drop | 1.6 |
