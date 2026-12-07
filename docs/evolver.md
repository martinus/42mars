# 42evolve, the evolver

`42evolve` evolves Redcode warriors on top of the 42mars library, with a dashboard that shows the run live and opens any match in the visualizer. The plan and its reasons are in [#142](https://github.com/martinus/42mars/issues/142). This page says how to run it, how it works and what came out so far.

## Run it

```sh
make                                                   # builds build/42evolve, POSIX threads (Linux, macOS)
build/42evolve runs/a --opponents warriors/koenigstuhl/94nop --seconds 3600
node tools/serve.mjs --run runs/a                      # then http://127.0.0.1:8000/ui/evolver.html
node tools/run-report.mjs runs/a                       # the status in the terminal (below)
```

Ctrl-C ends the run after the current batch. `build/42evolve runs/a` continues it, also with another `--threads`, `--batches` or `--seconds`; other options are refused for a folder that has a run. The same seed gives the same run for any number of threads, and a continued run is the same as one that never stopped (`test/evolver.test.js` checks both).

The defaults of a new run are the settings of `gen-var16-rnd` (21st November 2026), which found the best evolved warrior so far (Fancy Falcon, 117.0 against the whole '94 hill): generators, a panel of 30 by kinds, batches of 128, and with `--islands` half the islands screening against every member and every 5 batches a member drawn from an island drawn. A run folder keeps the settings it started with.

| Option | Default | |
|---|---|---|
| `--opponents <dir>` | | hill warriors; those that fit the rules are shuffled with the seed into the panel and the holdout |
| `--panel N`, `--holdout N` | 30, 100 | warriors the evolved ones play all the time, picked (`--panel-choice`); warriors only the benchmark plays, drawn from the rest |
| `--panel-choice picked\|random\|kinds`, `--pick-sample N` | kinds, 300 | picked: N warriors of the folder (drawn with the seed) play a round robin of 100 rounds; of the strongest quarter (at least the panel's size) the strongest first, then each time the one with the largest SD-score to the nearest one picked (event `pick`). About 2 minutes for 300 '94nop warriors on 32 threads. random: the first warriors drawn with the seed, as before 15th November 2026. kinds: the same round robin, then a panel of every kind of design from the strongest half (below)
| `--panel-files a.red,b.red,...` | | the panel is these warriors of `--opponents` instead of N drawn ones; the holdout is drawn from the rest |
| `--screen-members N` | 10 | the screen plays the panel and N members of the list, drawn anew each batch with its seed; the threshold is the weakest member's average against the same opponents. With a small panel and a long list the score is then mostly against the list, as in YACE |
| `--list N` | 80 | evolved warriors kept |
| `--batch N`, `--survivors N` | 128, batch / 8 | candidates per batch; most of them that get past the screen |
| `--rounds N`, `--screen-rounds N` | 100, 20 | rounds per match; the first of them are the screen |
| `--screen-factor x` | 0.8 | a candidate needs this share of the weakest member's panel average after the screen |
| `--alpha x`, `--sd opponent\|sum` | 1, opponent | push-off value = average * distance^alpha; the reading of the SD-score |
| `--diversity all\|panel` | panel | the columns of the push-off's SD-score: everyone in, or the panel only (the average stays over everyone). Among warriors of one design the results against each other differ in small details, so their rows look different by the evolved columns; against the fixed panel two warriors of one design score alike |
| `--average all\|panel` | all | the push-off's average: over everyone in, or over the panel only (the members still play each other, and the screen with `--screen-members`). Over everyone, the design that holds most of the list sets what a high average is, and a design it beats leaves whatever its SD-score: in a merge of 8 islands, isl14's best (103.0 against the 1,107) had an average of 37.8 when it left, the list's median was 147 |
| `--pushoff value\|pareto\|pareto-sd` | pareto-sd; value where pareto does not go (`--average panel` with games among members), and a new run says so on stderr (#199) | pareto: who leaves is decided by NSGA-II (Deb et al. 2002) on two objectives instead of average × SD-score: the average against the panel and the average against the other members. pareto-sd adds a third, the SD-score to the nearest warrior, as `--diversity` computes it (behavioral diversity as an objective, Mouret and Doncieux 2012); it goes against strength (the weakest quarter of a list had the largest distances); on four lists of 18th November its first front had 28 to 41 of 80 members (pareto-age, removed in #193, had the age of the warrior's line as the third objective, and 31 to 78). The members are sorted into fronts (those nobody beats on all objectives, then those only the first front beats, ...), within a front by crowding distance (the gaps to the neighbours on each objective over its range; the ends of a front infinite, a copy with the same numbers as another 0). The value in the events is 10 (fronts - front) + min(crowding, 5): the lowest is the most crowded of the last front and leaves, and the parents' tournament by value is NSGA-II's crowded comparison; panel warriors keep their values. With 55 objectives (a column per panel warrior) all 80 members of two lists were on the first front, with two the first fronts had 6 and 7 (17th November 2026). Not with `--average panel`, unless with `--member-games none`, where members play no members and their average against each other is 0 for all: pareto-sd then has two objectives, the average against the panel and the SD-score, and pareto, which would have the first alone, is refused (26th November 2026, for a run of one panel of 100 without games among members); a new run with `--average panel` and games among members, without `--pushoff`, takes value. pareto-sd is the default since the push-off comparison of 18th November 2026 (below), a run started before keeps value |
| `--clear R` | off | with a pareto push-off: clearing (Pétrowski 1996). The members by average, the strongest first; each is a winner unless its SD-score to a winner before it is below R, and the cleared ones get the fronts after those of the winners, so they leave first. Without it a near copy of a strong member that scores a bit better on one objective stays on the first front: in pareto-sd lists of 18th November 2026 54 of 80 members were on the first front, the member pushed off was at the 21st percentile of the SD-scores to the nearest (with the value push-off always the nearest), and the members were half as far apart in points against the panel as with the value push-off (8.8 against 16.4 per panel warrior to the nearest) |
| `--positions mirror\|pmars` | mirror | mirror: every position of a match is played twice, the second time with the two warriors swapped: game g is round g / 2 + 1 of the seed's sequence of positions and first movers, with the newcomer as the first warrior when g is even and its opponent when it is odd. A warrior and its copy then win exactly as many games, and where two warriors start no longer adds noise to the difference of their scores. pmars: the rounds as pMARS plays them, the newcomer always the first warrior; a run from before has it. Odd numbers of rounds are fine: the last position is then played from one side. The library plays pMARS's rules either way |
| `--genome list\|gen` | gen (list with `--optimize`) | gen: a warrior's genome is a generator, a small program that writes the warrior ([`evolver-gen.md`](evolver-gen.md)), not the list of its instructions. The events carry the generator of every warrior that enters (`gen`), and `best.gen` is the one of `best.red` (`42gen` compiles it). Without `--changes` a quarter of its changes are the kinds that make structure (`repeat`, `count`, `fold`, `unroll`, `index`, `expression`, `constant`) and functions (`extract`, `parameter`, `call`, `inline`, `transplant`), which `--changes` takes with `--genome gen` only; with the changes of a list a run on generators is the run on lists, event for event. A run folder keeps its kind |
| `--min-length N` | off | a child whose warrior has fewer than N instructions that are not `DAT.F $0, $0` (an empty cell, so padding does not count) is not played, as one already seen; random warriors of the start are N to `--init-length` long. Start warriors and those back from the archive always play |
| `--tie-points t` | 1 | what a tie counts, 0 to 3, a win 3, where the run selects: the screen, the values and averages of the push-off, the estimate, the standard errors. What scores the run stays 3/1/0 as on a hill: the holdout, the bench, the islands' scores against the folder; the dashboard's matrix shows 3/1/0 too. Made against lists of SPL/JMP loops that tie each other in every round (20th November 2026) |
| `--parsimony` | off | of a newcomer and a member with the same results, twins, the longer one leaves, the newcomer when they are as long (from RedRace, #172). Twins: the same wins, losses and ties against every panel warrior and every member that was in when the member entered: each played those games with that opponent's seed, the newcomer too; their games against each other do not count. The rule goes before the push-off, also while the list is not full, and with `--stage` on the whole results; of several twins the longest. The event `leave` then has `twin`, the id of the one that stays |
| `--no-spl` | off | no warrior of the run has `SPL`, so that the `SPL`/`MOV` backbone that tops every run on the tiny hill cannot grow (#185). A change after which the child's warrior has an `SPL` is undone and drawn again, like one that does not apply (for every kind, of lists and of generators, the rewrites and their variations too; the warrior is what counts, not the lines of a generator that write nothing), and a random warrior (the first batch, `--fill`) with one is drawn again at its length; both from the child's own random numbers, so the same seed gives the same run. A start warrior with `SPL` is left out with a message, as one that does not fit the rules, and the run is refused when none is left. What comes back from the archive was a member, so it has none. As an `--island-variant`, such an island takes migrants only from islands with `--no-spl` (none: no migrants), while the others take from every island. With `--explorers` the restricted islands take none at all and the core takes from them; the variants then have to name every island, the last K with `--no-spl`: `--islands 4 --explorers 2 --island-variant "" --island-variant "" --island-variant --no-spl --island-variant --no-spl`. The start event has `noSpl` |
| `--ladder`, `--ladder-every E`, `--ladder-above T` | off; 10, 200 | a panel that climbs the hill with the list (#247): with `--panel-choice kinds`, not with `--panel-files`; with `--islands` only with `--island-panels own`, the same for every island, and not with `--groups`. A fixed panel of strong hill warriors gives a young warrior nothing to win: the best it gets is a tie, and the cheapest tie is to be small with many processes. So the candidates are all warriors of the pick's sample that do not die at once, not only the strongest half, in the order of their average in its round robin, and the panel is picked by kinds from the weakest third of them (at least as many as the panel has). Before every E-th batch a step: a panel warrior is beaten when the median of the members' points per 100 rounds against it is T or more. The most beaten first, at most 3 a step so that the values of the list do not jump, each is replaced by the next stronger candidate of its kind that was never in the panel; when its kind has none, by the strongest candidate left of any kind, if that one is stronger. One without such a candidate stays, so the panel only gets stronger, and when no candidate is left nothing changes any more. Everybody in plays the new warrior its whole match (event `rotate`, as a foe of `--groups`, `from` `[0, 0]`; then `values`). Event `ladder` at every step: `beaten`, `replaced` (`slot`, `out` and `in` the ids, `file`, `kind`, `avg` and `was` the averages in the pick of the new and the old one, `median`), `strength` (the mean of the panel warriors' averages in the pick: the pick event has those of the fixed panel to compare with) and `left` (candidates never in). The holdout is drawn from the warriors outside the sample, since every warrior of the sample may come into the panel: the folder needs that many (a smaller `--pick-sample` or `--holdout`, else refused before the pick). With `--island-panels own` each island climbs through its own half of the sample. The state keeps the ladder (`ladder` lines: used, kind, average, file), the start event has `ladder`, `ladderEvery`, `ladderAbove`. The holdout and the scores against the whole folder do not move with the ladder: they are the yardstick |
| `--survivors-by strength\|pushoff` | strength | which of the children past the screen's threshold become the `--survivors`. strength: the highest screen scores. pushoff: the highest estimated place in the pareto push-off (with `--pushoff pareto` or `pareto-sd` only), so that a child that plays unlike every member gets in before a stronger one that plays like one, and has the time of the list to grow; the push-off after its full matches still decides whether it stays. The objectives of the push-off from the screen: the average against the panel, against the members of the screen, and (pareto-sd) the SD-score to the nearest warrior on the panel columns with each difference less one standard error of the screen there, since a row of 20 rounds looks more different than it is (when newcomers entered on 20 rounds, 48% stayed for a batch on that noise, 15th November 2026). The child's front is the one after the worst front of the members that dominate it, the first when none does; on one front the farther from its nearest goes first. `--screen-stop` then stops only children below the threshold, none for being behind the others' screen scores. The event `enter` has `pick`: the front (0 the first) and the three estimates. Why: of the newcomers of `94-own16` and `94-base-302` (26th November 2026) the screen score ranked the ones that stayed above those that left no better than a coin (AUC 0.53 to 0.59), and the estimate of the push-off value of `--select value` (removed in #193) no better (0.54 to 0.56); the screen picks for strength and the push-off for being different, two selections. Off by default until it is measured on several seeds |
| `--replace-parent` | off | deterministic crowding (Mahfoud 1992): when a newcomer's nearest warrior (by the push-off's SD-score, over everyone in, after its whole matches) is its first parent and a member, the two duel: the one with the lower average against the panel leaves, the newcomer when they are equal. This goes before `--parsimony` and the push-off, also while the list is not full; an early leave of `--stage` is no duel. The event `leave` then has `duel`, the id of the winner. Made because the designs that `--survivors-by pushoff` kept did not improve: a lone design stays for its distance to everyone, a child that plays like it takes that distance from both, and the push-off then removed the child, so the line ended with the parent (`94-squid-pv`, 26th November 2026: of the children of non-papers, 0.4% stayed past their batch against 4% of the papers'; of the 878 that beat their parent on the screen 42 stayed; the best non-paper went from 68.0 against the panel at batch 50 to 69.3 at batch 700). With the duel a child that is better takes its parent's place and its distance, and one that is not leaves without pushing out anybody else |
| `--events brief\|full` | brief (a run from before: full) | a newcomer that leaves in the batch it entered (on a long tiny run 99.9% of them) is a brief enter line: `id`, `name`, `parents`, `ops`, `length`, `screen`, `estimate`, `style` with its `kind` only, `newFamily`, `origin`, its average against the panel when it entered (`panelAvg`) and `"brief":true`, without its matches, screen points, code and generator, and its complete line is left out (#187). Everything else is the events of `--events full`, in the same order: the events of a batch are written when it ends. What the operators, the lineage (a brief warrior has children only when it comes back from the archive: no opcodes then) and the ticker need is in it; the tests that replay every push-off use `full` |
| `--member-games all\|none` | all | none: members never play each other. The screen plays the panel only (`--screen-members 0`), a survivor plays the rest of its rounds against the panel only, and the family name compares rows on the panel columns. Only with `--average panel --diversity panel`, where those games count for nothing, and not with `--parents duel`; with `--pushoff pareto-sd` (the default there since 26th November 2026, value before) the push-off and `--survivors-by pushoff` drop the average against the other members. The dashboard shows no cells between members |
| `--islands N`, `--select-after B`, `--keep K`, `--score-rounds R` | | N runs in one process, in `<folder>/island-01` ... (each an ordinary run folder: it can be continued, served and read alone). The panel is picked once and every island has it and the same holdout (`--draw-seed`); island i evolves with seed + i - 1. One pool of threads, and the islands play in rounds: every island its next batch, all at the same time, each on a thread of its own with its matches in the one pool, so that the parts of a batch that run on one thread (the push-off, entering, the style of newcomers, the events) overlap; they advance by batches, not by time, and the run is the same on any thread count. Before a round, on one thread: the scores, then the migrants (taken from the islands as the round before left them). A run stopped while its islands took turns (before 23rd November 2026) continues in rounds once its islands are at one batch. On the tiny hill, 16 islands with full lists on 32 threads: 10 batches in 141.6 s instead of 186.2 s in turns, the threads 90% busy instead of 64%. Every B batches of each, the `best.red` of each island and its three members best against the panel play every warrior of the opponent folder (R rounds each, 100); the first time, the K islands with the best of those scores go on and the others stop. The folder has `islands.jsonl` (events `islands`, `pick`, `score` with every score, the opponents and the seeds; per warrior also its name, code, and `points` and `wins` per opponent in the order of `files`, see `--score-designs`), `islands.txt` (its state) and `best.red`, the best warrior scored so far. `tools/serve.mjs --run <folder>` shows all its islands in the dashboard's list. A folder with islands continues with `--threads`, `--batches` (of each island) and `--seconds` only |
| `--score-designs D` | 3 | with `--islands` and `--select-after`: a score also plays, per island, the best member by panel average of every design with D members or more, 0 none. A design is a family (the noun of the name) and a kind of style: the Kernels and the papers of one island are two (#220). In the event `score` such a warrior has the tag `design` and `noun`, `kind` and `members`; it does not count for the island's score, which stays the best of `best.red` and the 3 best, so that scores compare with runs before. A warrior that is in the score more than once plays once: its `points` and `wins` (one number per opponent, in the order of `files`: 3 for a win and 1 for a tie in the match's `--score-rounds` rounds, and the wins, so ties are `points` − 3 `wins`), `name` and `code` are at its first place. That is enough to compare two warriors per opponent ("the paper beats what the Kernel loses to") from `islands.jsonl` alone. Each design is one more warrior against the whole folder per score. A folder of islands from before keeps 3 when it continues |
| `--migrate M` | 5 with 2 islands or more, 0 off | with `--islands`: every M batches of each, an island first plays the member best against the panel of every other live island, as a start warrior (it enters whatever its screen when it is above the threshold) with no parents here; one whose code is in the list already is not played. The others are as the round before left them, so the run stays the same on any thread count and after a resume. Event `migrate` in the island's events: the batch and `[island, id]` of each. Made because long runs stop rising: the best lines sit on a peak that small changes do not climb, and parts from a line that found something else are a large step ([`evolver-gen.md`](evolver-gen.md), 21st November 2026) |
| `--migrate-pick best\|random`, `--migrate-to all\|random` | random, random | with `--migrate`: random sends a member drawn from the seed, the batch and the two islands instead of the best against the panel; random (to) takes from one other live island drawn each time, one migrant each time (`--migrate 1 --migrate-pick random --migrate-to random`: every batch a member drawn from an island drawn). Sending the best to all made the same loop the best of all 8 islands after two migrations on '94 (`gen-mig-25`, 21st November 2026), while a member that beat the loops and was weak against the panel never moved. |
| `--explorers K` | 0 | with `--islands` and migration (not with `--migrate 0`), K fewer than the islands; not with `--keep`: the last K islands take no migrants. Each is an independent try, like a run of its own, that no strong design from elsewhere pushes out; the other islands (the core) take from all islands, explorers included, so what an explorer finds is taken up and tuned there. With `--island-variant` the core can select differently, for example `--average panel`: on island 10 of `tiny-age16` (23rd November 2026) the score against the island's panel and against the whole tiny hill had a rank correlation of 0.88 over its 80 members, the push-off's average over panel and members 0.01. A new design came up once on one island of that run (batch 347) and the others took it from there. `--no-spl` on the explorers: islands where the `SPL`/`MOV` backbone cannot grow, whose finds the core can take up (#185) |
| `--groups K`, `--group-every E`, `--group-slots S`, `--group-hall H` | none; 10, a third of the panel, half the slots | with `--islands`, K of 2 or more that divides them; not with `--keep` or `--explorers` (#183): the islands are K groups, one after the other (island k of n in group k K / n), that evolve against each other. Migrants stay in their group. The last S panel slots of every island are foe slots (hill warriors until the first foes; S at most the panel less 2): every E batches each island takes as foes S − H of the best members (by average against the panel of their island) of the other groups in turn, the best of the next group, the best of the group after it, ..., then the second best of each, and H drawn from its hall of fame, the foes that left its slots (the latest 64); while the hall has fewer, more of the best. A foe chosen again keeps its slot. Everybody in plays a new foe its whole match (with `--stage` the first stage logged apart), and the values follow. Event `rotate` in the island's events (the new panel warrior with its code, `out` the one it replaced, `from` its island and its id there, its `scores` and with `--stage` `scores1`), then `values`; the event `islands` has `groups`, `groupEvery`, `groupSlots`, `groupHall`. The rest of the panel is the anchor, and the scores against the whole folder are as before. The state keeps the foes and the hall. K = 2 is the symmetric form; the hall and the anchor are the usual remedies for the cycling of two populations |
| `--island-variant "options"` | `""` and `"--screen-members 80 --screen-rounds 8"` with 2 islands or more; with `--start` only `""` (the screened islands lost twice from Origami, −3.5 ± 1.3, #290) | with `--islands`, once or more: island i takes variant (i − 1) mod their number, the options of the command line with the variant's after them (an empty variant is the command line as it is). What selects and changes may differ (the screen, `--tie-points`, `--changes`, the push-off, ...); what makes islands comparable and migrants meaningful may not: the rules, `--opponents`, `--start`, the panel and holdout and how they are chosen, `--seed`, `--draw-seed`, `--genome`, nor the options of the islands or `--batches`. Each island keeps its options in its state. The event `islands` lists the variants. For islands that explore and islands that exploit side by side, with `--migrate` between them: `--island-variant "" --island-variant "--screen-members 80 --screen-rounds 8"` |
| `--island-panels shared\|own\|kinds` | shared | with `--islands` (2 or more) and a picked panel (`--panel-choice picked` or `kinds`): own gives each island a panel of its own. The round robin of the pick is played once; each island then chooses its panel the way the shared pick does, from a random half of the candidates (drawn with `--draw-seed` and the island; with kinds, the strongest half of the sample). The islands then score against different opponents and are pulled toward different designs, and a migrant has to hold up against another panel. The holdout stays one for all, the first warriors of the shuffled folder that are in no island's panel (fewer than `--holdout` when not enough are left), so that holdout scores compare between islands. Refused when the candidates are fewer than twice the panel: every island would choose from almost the same ones. Each island's event `pick` names its panel; the event `islands` has `islandPanels` |
| `--panel-kind paper\|imp\|scanner\|stone\|all` | all | with `--island-panels kinds` (#184), as an `--island-variant`: the island's panel is the strongest warriors of that kind in the pick's sample, by their average in its round robin, the same panel for every island of the kind; the style of the pick (the one of `--panel-choice kinds`, against the first 3 of the sample) gives the kinds of the whole sample then (imp is its kind "runs copies of its code, few processes", a moving stone too). An island without it gets the panel `own` gives it with the same seed; the holdout is one for all, in no panel. Refused with how many there are when the sample has fewer of the kind than the panel, and without `--island-panels kinds`. On the '94 hill (seed 1) the 30 papers of a paper panel were among the 62 strongest of the sample of 300, while a mixed panel reaches down to rank 148. The start event has `panelKind`, the state its number (0 all, 1 paper, 2 imp, 3 scanner, 4 stone) |
| `--draw-seed S` | the seed | the order of the opponent folder, so which warriors are the panel and the holdout; the islands share it |
| `--panel-rounds N` | 500, at least `--rounds` | rounds of a match against a panel warrior, at least `--rounds`: less noise in the panel's columns. Matches are played in blocks of at most 100 rounds, so the threads end a step together |
| `--screen-stop z`, `--screen-check z` | 3 | the screen in steps of 5 rounds: a child stops when its score plus z standard errors cannot get past (below). `--screen-stop 0` plays every screen to its end. `--screen-check` plays everything and logs what `--screen-stop` would have done. Both also go with a run that continues |
| `--reintroduce p` | 0.02 | chance that a candidate is a warrior that was pushed off earlier (one of the last 256), unless its code is a member's or came back in the same batch. Also goes with a run that continues (event `reintroduce`). In a list that has settled they are most of what stays: in kd1a (483 batches from batch 7,453) 1,139 of 1,296 passed the screen and 201 of the 222 warriors still in after their batch had come back, 940 of 1,141 left in their batch, 12 stayed 10 batches; 204 were copies of a member, before that check. About three quarters of the completions went to them |
| `--list N` on a run that continues | | the list grows to N (a smaller N is refused); `--fill` goes off, so children of the members fill the new places, not random warriors. Event `list` |
| `--start <dir>` | | the first batch starts from the warriors of the folder (as they are, then mutants of them) instead of random ones; each starts a family; an operand that points into the warrior's code becomes a reference. With `--islands`, island NN starts from `<dir>/island-NN` instead when the folder has one, the others from the folder itself: a run of islands that starts from the lists of another run, island by island (the members of each island as `.gen` files, from the `gen` of their `enter` events). Every start warrior (up to `--batch` of them) enters the list in the first batch, also more than `--survivors` and also one the screen would stop, and the push-off cuts the list to `--list`: before 18th November 2026 they went through the cut of the survivors like any candidate, and a merge of the best warriors of 80 islands kept 13 of them With `--genome gen` the folder's `.gen` files start the run too, generators as `42gen` reads them (the `best.gen` of a run): each enters with its structure, under its file's name; one that does not read or does not fit the rules is left out with a message |
| `--parents value\|duel` | value | the tournament of two that picks a parent: the higher push-off value, or the one with more points in their match against each other (a draw by value). `--parents yield` (#248), the parents by what their children did, lost its gate and was removed in #271 ("Parents by what their children did") |
| `--stage N` | the screen rounds | 0 for none; else at least the screen rounds: every match is played as its first N rounds and the rest, and 42evolve keeps both results. A survivor of the screen plays only the first N rounds against everyone in and enters with them; the push-off then runs on everyone's first-N results, the same noise for all. A newcomer among the 8 weakest members there leaves at once (`leave` with `early`), unless its nearest warrior is weaker still (mostly its first parent: then the whole results decide which of the two goes). Every other newcomer plays the rest of its rounds first (event `complete`), and the push-off decides on the whole results, so no newcomer pushes out a member on the noise of its few rounds |
| `--fill`, `--no-fill` | fill | new random warriors until the list is full, not only in the first batch: with a list of 80 about 5 batches of them, and the push-off keeps the most different ones |
| `--changes name=w,...` | see below | how often each kind of change is drawn, weights of any scale; a kind not named is never drawn. The names are those of the dashboard's Operators tab and of `42spectrum`: `opcode`, `modifier`, `a-mode`, `b-mode`, `a-operand`, `b-operand`, `org`, `replace`, `insert`, `delete`, `duplicate`, `move`, `crossover-insert`, `crossover-replace`, `related-opcode`, `related-mode`, `shared-constant`, `tune`, `random-loop`, `shared-target`. The default is `opcode=81,modifier=81,a-mode=54,b-mode=54,a-operand=108,b-operand=108,org=27,replace=27,insert=100,delete=100,duplicate=70,move=70,crossover-insert=60,crossover-replace=60`, the rates from before the option (since the option, 15th November 2026, a seed gives another run than before, also with these rates: a change that does not fit is drawn again instead of becoming the next kind). The one evolution option a run that continues takes: from then on its children get the new weights (event `changes`, and the state keeps them), and the run is no longer the one it would have been without a break |
| `--changes-learn`, `--learn-every E`, `--learn-window W` | off; 20, 100 | the weights of the changes follow what stays, per island (#251): no list of weights is best for both phases of a run (the fourth comparison: the spectrum mix was 6.6 points better from our warriors and 7.5 worse from random code). Per kind over the last W batches: its evaluated children (a child with several changes counts once for each of its kinds, the second number of the kind in the batch event) and the successes among them (still in the list after their batch and no twin of their first parent, `count_children()`; a child of no member when it stayed). Every E batches the rate of a kind, pulled toward the rate r of all kinds while it has few children, is (s + 200 r) / (n + 200), and its weight that of `--changes` times that rate over r, between a quarter and 4 times it and at least 1 (no kind drawn goes to 0, one of weight 0 stays 0; `genome_mix_learn()`). No step while the window has no success. Event `changes` with `learned` and `rate`. The state keeps the window (`learn` lines) and the weights of `--changes` (`changes-base`); a run that continues with `--changes` learns relative to the new ones. W at most 1000 |
| `--more-changes P` | 35 | the chance in percent of one more change after each change of a child, up to 6 changes (#275): with 35, 65% of the children get one change and 23% two. A whole number from 0 (one change each) to 100 (six each); goes into an island variant. `42spectrum` stays at 35 |
| `--graft W --donors <dir>` | 0, none | the change `graft` (#308) with the weight W next to those of `--changes`, lists only (`--genome list`): the live part of a warrior of the folder and an `SPL` to its start, inserted into the child (`genome_graft()`, as `42spectrum --donors` makes them, "Grafts" below). The live part of each donor is computed at the start, with the watch, in one round against each of the first 20 holdout warriors (else panel warriors), and goes into the start event (`donorWarriors`: `from`, `lines`); the lines a child executes, for the place of the `SPL`, against the same 20. The state keeps the folder and a hash of the donors: a run continues only with the same. |
| `--join W` (with `--donors <dir>`) | 0 | the change `join` (#327) with the weight W next to those of `--changes` and `--graft`, lists only: a warrior of the donors' folder, whole, in front of the child, and a boot behind it that copies it 100 to core size − 100 cells away (`--length` cells at least) and starts both (`genome_join()`, as `42spectrum --changes join` makes them, "Joins" below). It does not apply when the child would be longer than `--length`. The donors, their hash in the state and the refusals are those of `--graft`; either option or both go with `--donors` |
| `--mutable from-to,...` | all | only these lines of the start warriors change (#339), counted from 0 as `tools/asm.mjs` lists them; the others are held still, each line of a genome carries the flag (`gene.fixed`), new lines may change. A change picks only lines that may change: a point change, `delete`, `move` and the block of `duplicate`, the far values of `shared-constant`, `shared-target` and `tune`; `insert`, `duplicate`, `random-loop` and crossover put their lines next to a line that may change, crossover takes its block from the lines of the second parent that may change and `crossover-replace` replaces lines that may; `org` moves the start only when its line may change. References of the lines held still follow their targets. With `--start` and `--genome list`, not with `--graft` or `--join`; goes into an island variant. The start event has it as `mutable`, the state as a line `mutable` and the flags in its genomes (the fifth number of a line, `aref`, plus 2); a migrant keeps the flags of its island. With every line, or without the option, a run draws the same numbers as before. `42spectrum --mutable` holds the lines the same way |
| `--bench-every N`, `--bench-rounds N` | 10, 100 | the best member against the panel plays the holdout every N batches |
| `--init-length N` | 10 | the longest random warrior of the start |
| `--size --cycles --processes --length --distance` | pMARS's | the rules, e.g. `--size 800 --cycles 8000 --processes 800 --length 20 --distance 20` for the tiny hill |
| `--seed N`, `--threads N`, `--batches N`, `--seconds S` | 1, all | |

The defaults are the settings of the best run of the E5 comparisons (the eighth, 119.1 against the 1,107 '94nop Koenigstuhl warriors after an hour): a list of 80, a picked panel of 20 at 500 rounds a match, the push-off's SD-score over the panel only, 10 members in the screen, `--stage` at the screen rounds and `--fill`; since then mirrored positions, the push-off pareto-sd and `--screen-stop 3` (20th November 2026: it stopped 10,639 of 17,025 children of kd1 in the screen, 22% of all rounds, and missed none of the 2,400 survivors). A run started before keeps its own settings; the comparisons below name theirs.

The run folder gets `events.jsonl` (everything that happened, one JSON object per line, a batch's events when it ends; a newcomer that left in its batch in a brief line, `--events`), `state.txt` (to continue) and `best.red` (the best warrior against the holdout so far). After each batch the event `parents` has, for every member that was a first parent in it, how far its children got: `[id, bred, evaluated, past the screen, still in after the batch]`.

## How it works

**The list.** Like YACE: a list of evolved warriors (80 by default), and each newcomer plays the whole list. The list is kept by the diversity push-off of [Tournament Weekend 2026](https://corewar.co.uk/tournamentweekend2026a.htm): each warrior's value is its average score times the lowest SD-score between its row of scores and the row of any other warrior; when the list has 21, the lowest value leaves. A close clone of a strong warrior has a distance near 0 and goes first, so the rule keeps the list diverse. The math is [`tools/diversity.js`](../tools/diversity.js) and [`evolver/pushoff.c`](../evolver/pushoff.c), the same operations in the same order; [`tools/pushoff.mjs`](../tools/pushoff.mjs) ranks a whole tournament that way. The SD-score is from [Ismael 2025](https://doi.org/10.1186/s40537-025-01091-z), whose Eq. 6 (`--sd sum`: sum of differences over sum of standard deviations, the order of plain Manhattan distance) and pseudocode (`--sd opponent`: each column divided by its own standard deviation) differ.

**The matrix.** Rows and columns are the panel (20 picked hill warriors by default, they never leave) and the members. So a warrior's row is its score against the panel and the other members, and the distance to the nearest panel warrior counts too: copying a hill warrior does not pay either.

**A batch.** 4 candidates per thread are bred from the list (tournament of two on the push-off value). The screen plays each against the panel and 10 members of the list for 20 rounds. Those with at least 0.8 of the weakest member's average against the same opponents, at most batch / 8 of them, play 20 rounds against every member and every survivor before them, and enter one by one with those results (`--stage`, by default at the screen rounds). The push-off on everyone's first 20 rounds sends a newcomer among the 8 weakest away at once, about 80% of them in a long run; every other one plays the rest of its 100 rounds against everyone, and the push-off on the whole results decides. Without `--stage` (`--stage 0`) every survivor plays all 100 rounds before it enters. Candidates whose warrior is one of the last 16,384 that were tried are skipped. Every match uses the seed of its opponent, so all candidates meet an opponent at the same positions and differ by their code, not by their luck.

**The genome.** [`evolver/genome.c`](../evolver/genome.c): a list of instructions whose operands are typed, a reference to an instruction of the genome or a value. A reference becomes a relative offset only when the genome becomes a warrior, so inserting, deleting or moving instructions keeps what it points at; with raw offsets every insertion breaks the references that cross it. Changes: a field of one instruction (opcode, modifier, mode, operand, start, the whole instruction), insert new instructions, delete, duplicate or move a block, and crossover, a block of another member inserted or put over a block; and four small steps, off by default: an opcode or mode of the same family, a far value set to another one of the warrior, a far value moved a little (see the mutation spectrum below); and `random-loop`, off by default too: 2 to 5 new random instructions, the last a jump back to the first (`DJN`, `JMN`, `JMZ`, or `SEQ`/`SNE` and a `JMP`), in place of as many old ones as the length limit needs (#201); and `shared-target`, off by default: a far value set to point at the cell another far value points at, its value plus the distance between the two instructions (#172, from RedRace). A child gets 1 change, and one more with probability 0.35 each time, up to 6; each is drawn by the weights of `--changes`, and drawn again when it does not fit (an insert at the longest length, a crossover without a second parent). A copied block keeps its references inside the block; references out of it go to the original (duplicate) or become plain offsets (crossover). No strategy is built in: no qscan, paper or stone templates.

**Names.** Each warrior that enters gets a name of its own adjective and its family's noun. The family is its first parent's: a child of "Crimson Mantis" may be "Sneaky Mantis". It starts a family of its own, with a new noun, when it plays clearly unlike its first parent: its scores against everyone else in differ from the parent's by more than 30 points per 100 rounds on average (`parentDifference` and `newFamily` in its `enter` event; in the runs of 15th November 2026 the median was 1 to 9, and 0.1 to 2.3% of the children were above 30). Without that rule every run ended with one noun, the descendants of one early warrior, whatever they played. A warrior bred from nothing starts a new family too. A name given before gets a Roman numeral ("Sneaky Mantis II"), so names are unique in a run. 128 adjectives and 128 nouns ([`evolver/names.c`](../evolver/names.c)); the dashboard colors a family alike, a new family in a new color. Names change nothing else; the number of a warrior (`id`) stays the key in the events.

**All cores.** One thread per hardware thread, each with its own `m42_ctx`, takes matches from one shared queue; the main thread plays too. A match is one pair and one block of rounds, at most 100 rounds, so the queue has no long tail at the end of a phase. On the run below, 16 threads were 97.7% busy over 600 s, measured as time inside `m42_match()` over threads times wall time. The plan in #142 had batches bred one batch behind so that no thread waits at the end of a batch; with matches this small that was not needed.

**Two answers to the long run below** (`--select value`, `--rotate N`, `--race N` and `--fractions p` were removed in #193). `--select value` picked the survivors of the screen by an estimate of their push-off value instead of their strength: the screen gives a candidate's row against the panel, so its SD-score to every warrior in can be computed on the panel columns. Every newcomer logs its `estimate` and its `screenPoints`, also with `--select screen`. `--rotate N` replaces the oldest panel warrior every N batches with the next one of the folder (those that leave go to the end of that queue), so the list cannot tune itself to 40 fixed opponents; the event `rotate` has the new warrior and its matches. Whether they help is E5: measured against the holdout at equal time. `--fractions p` comes from YACE (2000, GPL): half of its numbers are a small value plus 1/2, 1/3 or 1/4 of the core, the distances of bombers and replicators, which a uniform far value almost never hits. Its source was read by a separate agent that wrote down the ideas in prose; nobody who writes 42evolve read it. YACE has no crossover, no references that survive insertions and no start that changes; its other ideas (a hill with a spare slot and a cached score matrix, a cheap screen before a precise test, champions brought back, replacement of a similar member) are here in some form already. Not taken yet: a test against a one-line `spl 0` before the screen, which throws out warriors that die at once. `--race N` makes the screen cheaper: on the tiny hill (batches 2 to 9 of 10, batch 128), `--race 4` played 1,082,400 instead of 1,548,000 rounds and 10.1 instead of 12.3 million instructions per candidate, 18% less. The survivors' full matches cost more than the screen, so it pays most together with fewer survivors.

**RedRace.** [RedRace](https://corewar.co.uk/hillis/) by Dave Hillis (2001, C) evolved `h1_36`, the first evolved warrior to win a tournament. It started as Jason Boer's ga_war and keeps some of its code; its author calls the rest not copyrighted, except the calls of the exhaust simulator (GPL). Its source was read in a session that wrote no code; this paragraph and [#172](https://github.com/martinus/42mars/issues/172) are what 42evolve takes from it. A population of 100 plays a hill of 8 evolved warriors, 50 rounds for each pair, so the opponents are evolved warriors only and move all the time: the race of the Red Queen. In each generation, all members are scored again on new start positions, the same for every member against one hill warrior. 100 children replace the weakest member one at a time (tournaments of 2, crossover in 70%). The best member goes into an archive of 50, and it replaces the weakest hill warrior if it scores more over 200 rounds. A child that is an exact copy of a member is bred again. A child with the same score as a member in every hill column dies; if it is shorter, the member dies instead (parsimony). A far value is a random cell in half of the cases; in the other half it points at the same cell as another field of the warrior, its offset adjusted by the distance between the two lines. Most of its other ideas are here in some form already: the archive brought back (`--reintroduce`), a start where each random warrior must beat the one before (the screen and `--fill`), more MOV and SPL (`--prior hill`), offsets repaired after an insertion (references in the genome). From #172: a far value with the same target as another field (the change `shared-target`; `shared-constant` copies the value, not the target) and the shorter of two warriors with equal results (`--parsimony`), both off by default until runs measure them. Not taken yet: several lists that play one shared hill, and a warrior back from the archive with changes (below).

**What it does not have yet.** An LLM as mutation operator, MSVC (it needs POSIX threads and `dirent.h`).

## The dashboard

[`ui/evolver.html`](../ui/evolver.html), on the events of a run: live through `node tools/serve.mjs --run <folder>`, or `?log=<url of an events.jsonl>`, or an `events.jsonl` dropped on the page. A switch to a run keeps the picture of the one before until the new run's history is in (the server's event `live`), then draws it in one go: rows in their places, nothing flaring. Live events are applied every 2 seconds (`?every=<seconds>`, 0 at once); in between the matrix stands still, nothing moves or glows (a newcomer takes its place at once), and the newcomers that came and went in one update are one line in the ticker. A run with `--stage` on 32 threads writes about 4 batches a second, and drawn as they come the matrix took a core of its own. A history longer than 16 MB goes out compacted: without the warriors that left (except each that set a new best against the holdout, so that the ★ best chip names the warrior of `best.red`), with only the last `values` event, and with the progress chart of every batch computed from the whole history (the event `compacted` carries it); a continued run of 7,453 batches had 463 MB of events, of which 5 MB are left that way, and the page showed nothing while it read them all. The server keeps the compacted history for the next page (the first took 21 s for 463 MB on a busy machine) and makes it again once the run has grown by another 16 MB; `serve.mjs --full` sends everything.

The page (21st November 2026): the list of runs on the left; the matrix the whole height, beside it the selected warrior (always in view; its results against the members and its matches below it in a box that scrolls on its own), and on the right the arena, progress and the tabs (Kinds, Lineage, Events, Operators, How it works). A switch to a run selects its best member against the panel, until the user selects something. The selected warrior goes into the arena as its first, red warrior, against the opponent chosen below the arena (remembered): a dummy that sits still (`JMP $0`, the default, to see what the warrior does on its own), the Imp, the Dwarf, a stone, a paper or a scanner (not matches of the run, seed 1; the last three are `warriors/lantern.red`, `origami.red` and `seeker.red` with their constants from the core size, since those assert a core of 8000; a standard warrior that does not assemble under the run's rules is not offered), or its match: the member that beats it most clearly, else the panel warrior it does worst against. A click on a matrix cell or a ▶ plays that match of the run; a warrior selected then plays the same opponent if they have a match, else its worst one. ↑ and ↓ select the warrior above or below in the matrix. Esc, the × of the warrior or a click beside the warriors of the lineage selects none. Only code is in a fixed-width font. The novelty map is gone.

- **Score matrix**: the members by push-off value, against each other and the panel, points per 100 rounds. Above it the setup of the run (of the island) in three lines from its `start` event, the numbers bold: the list, the panel and how it was chosen, the seed, generators or lists; the batch, the screen and the full match; the push-off. Between the members' columns and the panel's, **vs panel**: each member's average against the panel (numbers where the rows are high enough for names, else a strip of colors); a click on its heading sorts the rows by it. A click on a cell plays that match in the arena. The selected warrior's row (its matches) and column (the others' matches against it) have a gold frame. After each member's name come its length in instructions, its age (the batches since it entered), its score (the push-off's average; over the panel columns only with `--average panel`), its SD-score to the nearest and its push-off value; a click on one of those headings sorts the evolved warriors (rows and their columns) by it, a second click turns the order around. Each number, also those over the panel, is colored by where it lies between the lowest and the highest of its column: blue, grey, amber. Hovering a heading explains its number. Over the panel columns are three bands: the panel warrior's strength (its own average against the rest of the panel), the evolved warriors' average score against it, and their SD (the standard deviation of their scores against it, what the SD-score divides the column by). Where the columns are 9 pixels wide or more the bands are numbers written upright, else strips from dark (lowest) to bright (highest); hovering one shows all three numbers, a click selects that panel warrior. A click on a band's heading sorts the panel columns by it, again the other way round (by SD first: the columns that tell the list apart).
- **Lineage** (tab): every warrior that stayed past its batch, by its batch and its score against the panel, large while in the list; a ring where a new family starts (its scores were more than 30 points per 100 rounds from its first parent's, on average over everyone in). A click on a warrior shows its line: its first parents in yellow, crossover parents dashed in cyan, its descendants in white, everything else dimmed. Without a click there are no lines: the faint lines from every member to its parents did not say which one was meant.
- **Operators** (tab): per kind of change its children, the share past the screen, the share kept after their own batch with a bar (the longest bar: the change whose children were kept most often), how many stayed 5 batches, and the mean change against the first parent.
- **Progress**: the best and mean member against the panel, and the best against the holdout, over the batches.
- **★ best** in the header is the best warrior against the holdout warriors so far, also after the push-off removed it from the list (the same warrior as `best.red`); **strongest now** is the member with the highest average against the panel. A click selects it. The best one has a ★ in the matrix.
- **The selected warrior** is always shown, next to the matrix: its scores (against the panel, the holdout, the other members, and how many members beat it), parents, nearest warrior, its style (below), generator and code, its result against each panel warrior and against each member (red where the member wins more rounds), every match worst first with a ▶ that plays it in the arena, and its line of first parents back to where its family came from.
- **Arena**: the selected match in the visualizer's core view, in the page: `ui/index.html?embed`, the battle view with only its clock (round, cycle and a bar of the round's cycles) over the core, without the title, cast, legend, timeline and the texts over the core, paused until play, at the watch speed (2,500 instructions a second) with its speed slider. It is loaded once; a new match changes only its `#battle=`, which it loads in place, so nothing flashes and the speed stays; the speed set is also kept for the next page (`localStorage`). "larger" lays it over the whole page, Esc back.
- **Kinds** (tab): the members by kind of style (the style of a newcomer, below), as shares stacked over the batches: what the list is made of and when that changes. A compacted history carries it like the progress chart (`kindCounts()` of `tools/progress.js`).
- **Designs** (tab, #222): for a run of islands, the designs at its last score against the whole opponent folder (`--score-designs`, from `islands.jsonl` through `/run/<n>/scores`): one row per design (family noun and kind of style) over all islands, with its islands, members, the score of its best warrior, a line of that score over the scores, and that warrior's score against each kind of hill warrior where `node tools/hill-kinds.mjs <folder>` has a cache (the server never measures: the first time takes minutes). A design that was not in the score before is marked new. A click picks a design, a second click another: the two side by side, the opponents where each is better by more than 10 points per 100 rounds (with their kinds, the largest difference first) and the best-of bound, the mean over the opponents of the better of the two, what a warrior made of both could reach at most. "larger" lays the tab over the page (Esc: back). The computing is in [`tools/designs.js`](../tools/designs.js), for `run-report` too.

**Several runs**: `node tools/serve.mjs --run ~/42evolve.a ~/42evolve.b ...` (one `--run`, any number of folders, so `--run ~/42evolve.*` works; `--watch ~/42evolve.` takes every folder whose path starts with that, also runs started later) serves each run's events; the folders are looked at again every time the list is asked for, so a run started after the server, and the islands of a run of islands once its pick wrote `islands.txt`, join the end of the list without a restart; `ui/evolver.html` is then one dashboard for all of them: a list on the left names each run with its batch, the age of its `best.red` (batches since it was found) and its score against the holdout, colored from red for the lowest of the runs to green for the highest (a click on a heading sorts by that column, a second one turns the order around; a grey dot when the run has not written for 3 of its batch times: such a stopped run goes into the second part, "stopped", below the part "running" (each with its count, also when it is empty), and its cores busy chip says stopped; the islands of a run, which take turns, count as running while any of them writes, apart from those the score stopped (0 in the `live` line of `islands.txt`); a field above the list shows only the runs whose name contains its text), a click or `[` and `]` switches the page to another run, and `?run=<n>` keeps which (0 is the first); the list comes from `/runs`, every 5 seconds. Besides, [`ui/runs.html`](../ui/runs.html) shows them all on one page: the best against the holdout and the best member against the panel over the minutes of each run (the fair axis when runs share a machine), and a table with the settings in which they differ, where each stands, the speed, the families and the opcodes of the list.

The arena loads `ui/index.html?embed&paused&speed=9#battle=...`, which carries both warriors, the rules, the seed and the rounds; opened by itself, without `embed`, that page starts in the grid layout at learn speed, every step explained (`?layout=ring` and `?speed=` before the `#` still win). The visualizer plays the same rounds as the evolver did: the WebAssembly build gives the same results as the native one, and stepping a match round by round with a watch gives the same rounds as `m42_match()`. `test/evolver.test.js` replays logged matches in the WebAssembly engine.

## The status of a run: `tools/run-report.mjs`

```sh
node tools/run-report.mjs ~/42evolve.a [~/42evolve.b ...] [--full] [--json] [--at 50,150,950]
node tools/run-report.mjs ~/42evolve.a --bench --opponents warriors/koenigstuhl/94nop [--rounds 100] [--jobs N]
```

What took many commands per look, from the run folders alone (a run folder or a folder of islands; no games without `--bench`):

- **The islands**: per island its last batch and list, the best against the whole opponent folder at each score of `islands.jsonl` (the best of best.red and the 3 best by panel average; up to 8 of the scores, the last one is the score now; `--at` the scores of the batches given, `–` where there is none, to compare runs at the same batches), the best of all scores and its batch, the best member against the panel now and the best against the holdout so far, and under the islands the best and the mean of each score. `*` marks an island the score stopped.
- **The 3 best by panel average of each island now**: name (its noun is the family), kind of style (a word for each kind of `tools/style.js`) and opcodes, then the opcode sequences most of them share and on how many islands: one design that took every island shows at once.
- **New designs**: a family or kind of style the first time it holds a place among the 3 best of an island for 10 batches in a row, with the batch it came in (without `--full` the last 6). Without the 10 batches the list is noise: the 3 best are often tied with others, and an island of 6,500 batches had 150 families there for a batch or two.
- **The line of best.red**: its first parents back to a random or start warrior, across islands (a migrant goes on in the island it came from: of the warriors of its `migrate` event, the first with its code that was a member then, as 42evolve plays them; a step `?` where none is known, or where one before it is not known and may have had the same code), the changes that made each step and how often each kind of change is on the line. Without `--full` only the steps that changed the opcodes or the island, and the last 3.
- **Several runs**: each as above, then the same numbers side by side at the last batch all of them have.

`--bench` plays the folder's best.red and, of each island, its best.red and the 3 best by panel average against every warrior of `--opponents`, under the rules of the run, as `tools/tournament.mjs --bench` plays one warrior (the same positions, so the same result), all of them in one task list on all threads: the warriors the rule of a look scores. `--json` gives everything as JSON.

It reads `events.jsonl` with `RunDigest` of `tools/progress.js`, one worker thread per island: only the event types it needs, an enter event only up to the warrior's code, and of the warriors only those that can be ancestors (those that stayed past their batch or had children). On 25th November 2026, with a load of 76 on the 32 threads (runs in the idle class and other agents): `~/42evolve.94-own16` (16 islands, 870 batches, 1.5 GB of events) in 10 s with at most 620 MB, 9.7 s of CPU time; `~/42evolve.tiny-own16` (16 islands, 6,560 batches, 9.7 GB) in 36 s with at most 1.1 GB, 41 s of CPU time, so about 3 s on an idle machine; one island of it alone (614 MB) 2.5 s of CPU time and 140 MB. Most of the memory is the 16 worker threads, each about 65 MB; `--jobs 4` keeps it near 300 MB. `--jobs` also sets the threads of `--bench`. `test/evolver-report.test.js` checks the table, the 3 best, the line and the new designs against the events read whole, on a run of 2 islands.

## The lab: experiments that run by a rule (`tools/lab.mjs`, #283)

1st December 2026. An experiment is a file, `experiments/<issue>-<name>.json`, with its question, its test bed, its arms and seeds. The rule that decides it comes with the test bed, so it is set before any result. `tools/lab.mjs` plays the runs one after the other, asks the rule at every score, stops a run that is settled and writes the verdict.

```sh
node tools/lab.mjs add experiments/283-screen.json    # into the queue of ~/42evolve.lab
systemd-run --user --unit=lab -p KillMode=mixed -p TimeoutStopSec=1h node tools/lab.mjs run    # the queue, one run at a time
node tools/lab.mjs status                             # the queue, what runs, the hours used
node tools/lab.mjs verdict 283-screen                 # the table and the verdict, as Markdown; also of a file, and of runs we have ("reuse")
node tools/lab.mjs ledger                             # the finished experiments as rows for experiments/README.md
```

**Why.** What the test beds used until now could show, recomputed from the run folders (`tools/run-report.mjs <run> --json --at …`, the islands' scores against the whole folder, by a script over that JSON):

| test bed | cost on 32 threads | what it shows |
|---|---|---|
| the tiny gate: 48 islands per arm, batch 100, a rule of 1 point (#248, #251, #201, #172) | 1.5 h per arm | The 288 islands of the six arms have a standard deviation of 12.3 points, so the difference of two arms has a standard error of 2.6 (1.65 to 2.51 measured, with the islands paired by seed) and the gate shows about 7 points. The five arms ended between −1.7 and +1.4 from the control: their means have a standard deviation of 1.1, less than the 1.8 that 48 islands of one setting give. And batch 100 does not say where a run ends: over 8 tiny runs (`tiny-own16`, `tiny-groups4`, 3 seeds each, `tiny-groups2`, `tiny-learn16`) the mean of the islands at batch 100 and at batch 2,000 correlate at −0.09. `--changes-learn` passed the gate and lost the long run. |
| a tiny run to batch 2,000 | 3.1 h | The same 8 runs are in the same order at batch 500, after 1.0 h: r = 0.95 (0.64 at batch 250). `tiny-groups4` on seeds 217 and 233 and `tiny-learn16` were behind their controls there already, by 8.8 and 10.2 and by 6.5 points. |
| '94 from random code, 1,000 batches (#196) | 16 h per seed | 7.1 between seeds: 4 seeds per arm, 2.7 days, show about 10 points. The islands of a run exchange migrants and are one try. Early scores say nothing: seed 301 was at 105.9 until batch 300 and ended at 131.1. |
| '94 from Origami, 16 islands, `--migrate 0` (`origami275-k0`, #275) | 3.7 h to batch 50, 15.2 h to batch 200 | The islands are 16 tries with a standard deviation of 4.1 (3.7 inside a variant). The mean of their best was 142.0 at batch 100 and 142.4 at batch 200 (r = 0.98 between the two). The best holdout so far, the mean over the islands: 156.2 at batch 10, 161.3 at batch 50, 162.2 at batch 100, 162.7 at batch 200. |

Nothing in selection, panels or tuning moved a score beyond that noise (#183, #185, #247, #248, #249, #251, #252). The start did: from Origami a run reaches 148 to 152 in 100 batches, from random code 127 in 1,000.

**The test beds from now on**, the cheapest first:

1. **No run**: the events of runs we have, `42spectrum`, `tools/hill-kinds.mjs --bench`, a hand test (#223, #246 and #250 ended there).
2. **A sprint** (`"bed": "sprint"`), about 4 hours: '94, `--start` from a warrior, 16 islands with a panel of their own, `--migrate 0`, `--select-after 25 --batches 51`, the weights of the baseline. The arms are the island variants of one run: island i has arm (i − 1) mod arms, the first arm is the control, so with two arms 8 islands play against 8 at the same time, on the same machine. An arm may have a start of its own. With 3.7 points per island the difference has a standard error of about 1.9: one sprint shows about 5 points, two about 4.
3. **Tiny to batch 500** (`"bed": "tiny500"`), about an hour a run: the command of `tiny-own16`, the arms as runs, every arm with every seed (201, 217, 233: the controls exist, `"reuse"` names them, when the experiment's commit replays them: `tiny-own16-217` and `-233` of 29th November do, `tiny-own16` of 23rd November is older than the removal of the change loop and the island score of #220, so seed 201 plays its control again). Only for an idea about finding a design from random code, which a sprint cannot test. A run is one try there, the mean of its islands, compared with the control of its seed.
4. **A confirmation**: a longer run or the baseline's seeds. Only for an arm that won 2 or 3, and only when Martin says so.

The gate at batch 100 and '94 arms from random code are not used as tests of an option any more.

**The rule of a sprint.** z is the arm's mean minus the control's at batch 50, in standard errors of that difference:
- z ≤ 0 after the first sprint: the arm is dropped, and stays dropped.
- Otherwise the next seed is played. All sprints together (the mean of the differences) at z ≥ 2: keep, which means a confirmation is worth asking for. Below: drop.
- A sprint stops at batch 25 when every arm is at z ≤ −2 there.
- For tiny500: keep at z ≥ 2 over the differences of the seeds, and only when the arm is ahead on every seed.
- An experiment takes at most 8 hours of the machine. More needs `"approved": "<who, when>"` in its file; one that runs out of its hours ends with the verdict `budget`.

What a sprint cannot say: whether an option helps a run to find a design. It measures how far a run gets from a design that is there.

**The file.** `issue`, `name` (the runs are `42evolve.<issue>-<name>-<seed>`, with the arm's name before the seed when the arms are runs), `question`, `bed`, `commit` (the commit of `main` whose `42evolve` plays it, built once into the lab folder from `git archive`), `arms` (each `name`, `options`, for a sprint also `start`; the control first), `seeds`, and where needed `start` (a warrior, a folder, or a folder of `island-NN` folders, of which the nth island of an arm takes the nth), `islands`, `checkpoints`, `rule` (`"none"` for a table without a verdict, or other numbers for `drop`, `keep`, `stop`), `budgetHours`, `reuse` (a run of the plan that exists under another name: it is read, never started). `experiments/README.md` has an example and the ledger.

**The queue.** `lab.mjs run` plays the first experiment of `queue.txt` that has no verdict, in the idle class. At a score it logs the mean, asks the rule and sends a settled run SIGTERM, which 42evolve takes after its batch. On SIGTERM itself it stops its run the same way and exits; started again it continues that run (`--batches` with what is left), and the run is the one that never stopped. A run that fails, or a folder with the name of its run that it did not make, stops the queue with a `FAILED` line in `lab.log`. A line `STOP` in `queue.txt` ends it. A finished experiment is one line in `ledger.jsonl`. Between two runs the queue ends with exit 3 when `tools/lab.mjs` or `tools/lab.js` changed on disk, and systemd starts the new code (`RestartForceExitStatus=3`): the service runs from a worktree of its own at `origin/main`, `~/42evolve.lab/repo`, which a pass moves when it merged a change of the lab.

**Passes started by the queue.** Martin wants no machine time lost between experiments (1st December 2026), so the queue starts a `/lab` pass by itself when there is something to do. The events wait in `pending.txt`; a pass takes all of them at once, and only one pass runs at a time (`pass.pid`):

| event | when |
|---|---|
| `verdict <id> <verdict>` | an experiment has its verdict |
| `low <id>` | a run of the last experiment of the queue starts: the pass writes the next ones while it plays |
| `idle` | nothing left to play, once until the queue changes |
| `failed <text>` | the queue stopped on an error |
| `watch` | the output of the `watch` command changed since the last pass: the numbers of the open issues by Martin, every 5 minutes |
| `done <issue>-<name>` | a job a pass started outside the queue ended (an `--optimize` search, a scan): its script writes the line as its last step |
| `filed <n>` | a pass filed issue n and left it for the next pass: the watch takes its baseline after a pass, so it never sees the pass's own issues |

`config.json` in `~/42evolve.lab` says how: `pass` starts `node tools/lab.mjs pass` as a systemd unit of its own and returns, `agent` is the command of the pass (it moves the worktree `~/42evolve.lab/pass` to `origin/main` and starts a headless `claude -p "/lab $LAB_EVENTS"`), `watch` lists the open issues. The output of each pass is in `~/42evolve.lab/passes/`. `node tools/lab.mjs pass --now` starts one by hand.

**Read afterwards: the two default island variants from Origami.** `origami275-k0` ran with the two variants a run of islands has by default, so its 8 odd islands were plain and its 8 even ones had `--screen-members 80 --screen-rounds 8` (`node tools/lab.mjs verdict experiments/275-k0-screen.json`):

| batch | plain: mean / best | `--screen-members 80 --screen-rounds 8`: mean / best | difference | std. error | z |
|---|---|---|---|---|---|
| 100 | 144.1 / 147.6 | 140.0 / 146.3 | −4.1 | 1.83 | −2.22 |
| 200 | 144.3 / 148.3 | 140.4 / 147.8 | −3.9 | 1.94 | −2.00 |

Nobody planned this comparison, so it is a hypothesis: from a paper that is there, the screen against all 80 members costs about 4 points. The sprint `sprint-screen-502` (`experiments/283-screen.json`, the same command with seed 502, to batch 50) tests it.

**The calibration sprint: `283-screen`, drop.** 2nd December 2026, `sprint-screen-502`, read by the lab (`"reuse"`; seed 503 did not run):

```sh
node tools/lab.mjs verdict 283-screen
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| sprint-screen-502 | 25 | plain | 8 | 139.7 | 3.5 | 144.5 (Recursive Wyvern II, island 11) |  |  |  |
| sprint-screen-502 | 25 | screen80 | 8 | 138.9 | 3.8 | 144.4 (Jittery Pelican III, island 10) | −0.8 | 1.81 | −0.43 |
| sprint-screen-502 | 50 | plain | 8 | 142.9 | 3.5 | 145.8 (Jittery Kobold VII, island 7) |  |  |  |
| sprint-screen-502 | 50 | screen80 | 8 | 140.0 | 3.8 | 144.3 (Brazen Python V, island 12) | −2.9 | 1.84 | −1.55 |

- **The noise is as planned.** Inside an arm the islands have a standard deviation of 3.5 to 3.8 at both batches, so the difference of 8 against 8 has a standard error of 1.8, as the test bed assumed (3.7 and 1.9).
- **The screen against 80 members is behind again.** With `origami275-k0` (−4.1 ± 1.83 at batch 100, another seed) the two give −3.5 ± 1.30 (z = −2.7, weighted by their standard errors): from a paper that is there, the second default island variant costs about 3 points. All 48 warriors of the islands' top 3 are papers, `SPL SPL SPL SPL MOV MOV MOV JMP DAT` among them on 6 of the 16 islands (`run-report`, "Designs on top").
- **The best warrior** is Jittery Kobold VII (plain, island 7), 145.8 against the 1,107: paper 106.5, mover 159.5, scanner 152.8, stone 160.6, other 258.6 (`tools/hill-kinds.mjs --bench`). Iron Mole XIII (146.9) stays the best of `warriors/evolved/94nop/`.

**Verdict: drop.** `--screen-members 80 --screen-rounds 8` does not help a run from a warrior. It came in for runs from random code, where it broke up lists of `SPL`/`JMP` loops (`docs/evolver-gen.md`), and those were not measured here. Since #290 a run with `--start` has only the plain variant by default; `290-plain-tiny` measures the same from random code.

## E5, eighth comparison: diversity measured against the panel

15th November 2026, one run on 32 threads at nice 10, an hour: a list of 80, a panel of 20 warriors picked as before (the 10 of the sixth comparison plus `omms.red`, `harbinger.red`, `hfb.red`, `unpit.red`, `mandragora.red`, `forty.red`, `gigolo.red`, `perseus.red`, `outcast.red`, `geist.red`: papers, a stone with imps, a vampire, scanners), `--screen-members 10 --diversity panel --panel-rounds 500 --fill`, `--stage` at its default. The push-off's average is over everyone, its SD-score over the 20 panel columns only, each of 500 rounds.

| Run | Batches | `best.red` | 3 best by panel average | 3 best by row average |
|---|---|---|---|---|
| seventh comparison: list 90, 10 panel, distance over all | 2,884 | 93.4 | 87.7, 79.7, 88.6 | 78.7, 88.1, 79.6 |
| list 80, 20 panel, `--diversity panel --panel-rounds 500` | 3,237 | **119.1** | 119.1, 115.2, 118.8 | 113.4, 110.2, 109.4 |

The first run from random code above 102 against the 1,107: 17.5 points above the best before, near the median hill warrior of the sample (144.7) by a third of the way. The list by style (below), graded at four points of the run:

| Batch | Mean vs panel | Writes fields | Throws copies | Reads first (scanner) |
|---|---|---|---|---|
| 729 | 68.1 | 38 | 31 | 9 |
| 1,460 | 75.3 | 52 | 17 | 11 |
| 2,191 | 83.8 | 22 | 18 | 37 |
| 2,922 | 84.6 | 8 | 11 | 59 |

Until batch 1,500 the field writers of the earlier runs led; from about batch 1,700 on warriors that read far cells before they write took the list over, the scanner of the hill, with `MOV` 53% of the list's instructions. `best.red` is one of them (600 cells read, 1,232 written). The first time a run from random code changed its design to one of the hill's. It also shows the limit: the new design took the list as the old one had. Hence `--niche N`, places that a kind of style keeps.

## E5, ninth comparison: archives, specialists and a panel of every kind

15th November 2026, an hour each from random code, scored against the 1,107 '94nop Koenigstuhl warriors (`best.red`, then the 3 best by value or by panel average). Runs side by side share the machine: their numbers compare with each other, not with the 32-thread runs above.

| Run | Threads | Batches | `best.red` | 3 best |
|---|---|---|---|---|
| me1: `--map-elites`, cells by style, panel 20 picked, no margin (19 minutes) | 32 | 974 | 117.8 | |
| me2: `--map-elites`, panel 80 random at 125 rounds, margin of 2 standard errors | 32 | 885 | 106.3 | 104.3, 96.2, 94.6 |
| cr1: `--map-elites crowding`, uniform parents (stopped at 30 minutes) | 32 | 230 | 93.9 | 93.6, 94.2, 93.3 |
| cr2: crowding, parents by a tournament of 2, "far" above half the archive | 16 | 454 | 105.6 | 105.6, 101.9, 100.7 |
| pd81: the defaults (batch 64, from the thread count) | 16 | 2,441 | 88.6 | 87.2, 80.5, 79.9 |
| sp1: the defaults, `--batch 128 --panel-choice kinds --specialists` | 16 | 772 | 87.6 | 87.6, 84.7, 84.8 |
| kd1: the defaults, `--batch 128 --panel-choice kinds` | 16 | 906 | **113.2** | 107.4, 113.4, 100.9 |

- The cells by style stalled: with the margin me2 filled 40 cells by batch 600 and replaced a cell's warrior about every 5 batches at the end. Without it me1 climbed faster, but its replacements were noise (+0.66 each, about one standard error).
- Crowding with uniform parents kept a weak half (median 68 against the panel, top 100); the tournament and the floor lifted it by 12 points, still 8 below kd1 on the same machine.
- The panel of every kind lifted the list by 25 points over pd81 on the same machine. Part of that may be the batch: pd81 had 64 children a batch, kd1 128.
- `--specialists` found match-ups nobody else won (218 against Stingray, where kd1's best had 97) and the first papers (the Moose family, about 50 entries per 50 batches, 2 in the list at a time), but its 18 protected places cost 26 points: the 3 strongest by average scored 58 to 65 against the hill.
- In kd1, 434 of the 623 members that left after their own batch (second half) were pushed out by their nearest warrior in the batch it entered, 325 of them by their own child; the newcomer was stronger against the panel in 249 of 436, median +0.1 points: near twins that swap on noise.
- All lists kept the same holes: 55 to 73 of kd1's 80 members lost to each of the panel's papers (lzma2, VoyagerBullet v2, RetroQ) and imps (King of Metal, Ziggy, Ethanol vE). Hence `--sharing c`.

## E5, tenth comparison: sharing, and seeds of every kind

The night of 15th to 16th November 2026, CPU clock limited to 4 GHz (about 17% fewer instructions a second than before), scored against the 1,107 '94nop Koenigstuhl warriors (`best.red`, then the 3 best by value and the 3 strongest by panel average). All with `--panel-choice kinds --batch 128 --seed 2`, two runs side by side on 16 threads each. Seed 2 picked another panel than kd1's seed 1.

kd1 (seed 1) went on for 2 more hours on 32 threads: 7,453 batches, `best.red` 130.7, the 3 best by value 130.7, 124.4, **133.5**, the strongest by average 105.7, 101.6, 95.1. From random code nothing scored higher before (pd80: 125.0 after 2h10).

| Run | Batches | `best.red` | 3 best by value | 3 strongest by average |
|---|---|---|---|---|
| sh2: `--sharing 50`, an hour | 396 | 99.8 | 92.8, 93.6, 97.3 | 83.8, 71.8, 78.8 |
| kd2: control, an hour | 407 | 103.3 | 104.1, 87.7, 97.8 | 67.1, 73.0, 86.1 |
| ss2: `--start warriors --sharing 50`, an hour | 173 | **138.9** | 137.4, 134.2, 138.5 | 131.5, 135.5, 137.9 |
| sk2: `--start warriors`, an hour | 184 | 136.8 | 133.8, 136.0, 135.6 | 134.6, 135.7, 134.5 |

- Sharing did not help in an hour from random code (99.8 against 103.3). With c 50 the weights of the hardest and the easiest panel warrior differed by a factor of 1.92 only. The holes moved instead of closing: 12 of sh2's 80 members lost to Scanny Boy against 50 of kd2's, 70 to Valkyrie against 43.
- Both lists from random code had papers for the first time (sh2 18, kd2 8).
- The seeds alone score: Origami 134.9, Lantern 90.1, Dwarf 66.9, Imp 58.1, Seeker 55.3. The seeded runs gained 2 to 4 points over Origami in an hour, and collapsed onto it: after 170 batches 79 of 80 members were papers from Origami (the Wombat family), the 80th a stone of Lantern with an average of 24.7 that tops the push-off value by its distance alone (43).
- ss2's holdout benchmark stayed at 134.0 from batch 109 on: it runs when the strongest member against the panel changes, and the top against the panel stayed at 103.7 from 03:00 to 06:00. The papers changed families (Kraken took 38 of 80 places), not strength.

ss2 went on until 06:45 on 16 threads (1,005 batches in all): `best.red` still 138.9, the 3 best by value 137.4, 138.4, 132.6. The same seeds with `--specialists` instead of `--sharing` (sps2, 04:00 to 06:45, 322 batches): `best.red` 136.0, the 3 best by value 131.2, 132.9, 133.3; 78 of its 80 members were papers of one family, and 14 of the 20 protected members papers: Origami's descendants were the best against the imps and scanners of the panel too.

Without Origami (np2: Dwarf, Lantern, Imp, Seeker, `--sharing 50`, 2.5 hours on 16 threads, 2,611 batches) the stones of Dwarf and Lantern took the list (58 stones, 18 scanners at batch 1,400) and got better: `best.red` 112.9, the 3 best by value **113.0**, 103.8, 105.1, the strongest by average 88.2, 80.3, 104.1, 23 points above Lantern. `best.red` is the classic stone loop of `SPL`, `ADD #1891`, `MOV.I $7, >8` and `DJN`, with lots of code that never runs after it.

## E5, twelfth comparison: the push-offs on the '94 and the tiny hill

18th November 2026, pareto-sd became the default. Each arm is one process of islands with one panel of 30 picked by kinds, `--batch 128 --screen-stop 3 --positions mirror`; after 100 batches each island's `best.red` and its 3 members best against the panel play the whole folder (100 rounds), the best of the four is the island's score, and the 2 best islands go on. The same seed gives an island the same start in every arm, so the arms are compared island by island.

'94nop, 8 islands each (seeds 101 to 108), 4 arms at the same time, against the 1,107:

| push-off | mean | standard deviation | worst, best island |
|---|---|---|---|
| value | 97.9 | 9.1 | 80.2, 106.2 |
| pareto-age | 100.7 | 7.8 | 88.0, 110.3 |
| **pareto-sd** | **104.0** | 2.9 | 98.4, 106.2 |
| pareto-sd, `--difference ahead` | 97.2 | 10.1 | 82.7, 105.8 |

The tiny hill (`--size 800 --cycles 8000 --processes 800 --length 20 --distance 20`), 16 islands each (seeds 201 to 216), 5 arms on 6 threads each, against 429 of the tiny warriors:

| push-off | mean | standard deviation | worst, best island | minutes of batches to batch 100 |
|---|---|---|---|---|
| value | 88.7 | 9.8 | 76.5, 109.7 | 116 |
| pareto | 88.7 | 15.5 | 63.5, 123.0 | 171 |
| pareto-age | 91.9 | 13.9 | 74.4, 119.8 | 174 |
| pareto-sd | 91.2 | 13.2 | 81.3, 125.6 | 146 |
| pareto-sd, `--difference ahead` | 85.9 | 9.5 | 73.9, 113.8 | 172 |

- On '94 pareto-sd is 6.1 ahead of value island by island (t 2.0, ahead on 6 of 8) and has the smallest spread: its worst island is close to the best of value. On the tiny hill it is 2.5 ahead (t 0.7, 9 of 16); pareto-age is 3.2 ahead there.
- `--difference ahead` is last on both hills. It was removed in #193, as was pareto-age.
- The start decides more than the push-off in 100 batches: island 16 was the best island of all five tiny arms (116 on average, the other islands 81 to 101).
- After the selection pareto-sd goes on and value stops: the island of seed 216 of value had 110 at batch 200, 130 at 500 and 134 at 1,300 (132 to 135 from batch 600 on); the same island of pareto-sd 137 at batch 200 and 146 at 500. In about the same minutes of batches (175 and 176) value ran 1,300 batches, pareto-sd 500, and the two islands of pareto-sd averaged 142.5 against 134.9. One pair of islands.
- The pareto push-offs take 25 to 50% longer per batch at the same instructions per round.

pareto-sd keeps fewer families than value: at batch 99 the median island had 9 against 12 on the tiny hill, 6.5 against 14 on '94 (pareto and pareto-age 1 to 2.5), and its members were half as far apart in points against the panel. `--clear` (clearing) was to give that back; pareto-sd with `--clear 5` and `--clear 10` on the same 16 seeds, the same panel:

| | value | pareto-sd | `--clear 5` | `--clear 10` |
|---|---|---|---|---|
| families at batch 60, median of 16 islands | 11 | 9 | **16** | 13 |
| nearest member, points per panel warrior | 9.1 | 5.2 | **9.7** | 5.0 |
| batch 100, mean of 16 islands | 88.7 | **91.2** | 87.1 | 89.9 |
| the 2 islands that went on, batch 500 | 129.9 | **142.6** | 125.0 | 128.5 |
| batch 1,000 | 133.6 | **147.5** | 138.3 | 134.6 |
| batch 2,000 | 139.9 | **150.9** | 150.5 | 135.8 |

- `--clear 5` keeps the diversity of value and reaches the score of pareto-sd, later: 17 points behind at batch 500, level at 2,000. The island of seed 216, the best in every arm: pareto-sd 145.6 at batch 500 and 150.1 at 2,000, `--clear 5` 122.2 and 150.2.
- `--clear 10` clears almost every member (the median SD-score to the nearest was 3.3) and then ranks the cleared ones by plain NSGA-II; its island of seed 216 stayed between 122 and 127 for 1,800 batches.
- So the default is pareto-sd without clearing. Two islands per arm after the selection.

## E5, thirteenth comparison: an SD-score without the level, `--difference shape`

`--difference` (shape and ahead) was removed in #193: shape made no difference here, ahead was last on both hills in the twelfth comparison.

19th and 20th November 2026, #167. The SD-score to the nearest goes against strength in every list, and the idea was that `|a_k - b_k|` mixes how strong a warrior is with against whom it does better. `--difference shape` counts `|a_k - b_k - c|` with the c that makes the sum smallest, the weighted median of the differences (weights 1/σ_k): two rows that differ by a constant are at distance 0.

**Offline first.** The lists of 16 islands of pareto-sd on the tiny hill at batch 99 (the seeds 217 to 232 below, without shape), every member's distance to its nearest both ways:

- The distance goes against the panel average the same with shape: median rank correlation -0.72 both ways (-0.90 to -0.56), and the two distances correlate 0.99 to 1.00. So do the other distances that ignore the level, computed on the same lists: the shift by the mean (-0.72), b scaled and shifted onto a by least squares (-0.70), 1 minus the correlation of the two rows (-0.73).
- The level is not why the weak members are far. Of the weakest quarter, 16 to 19 of 20 have their nearest in the weakest quarter too (6 islands). Their distance to the nearest of the strongest half is 15 to 35% smaller with shape, and still 15 to 18, against about 8 to their nearest. The list packs the strong members into one design (on island 07 the 20 strongest are clones of one family, distances 0 to 0.5) and the weak ones lie far from it and from each other: it is density, not level.
- Who the far weak ones are, on island 07: other designs, mostly. Scanners of two families (17 to 46 points against the panel) next to the field writers of the strong family; one member of 3.6 is near broken.

**The runs.** The setting of the twelfth comparison: 16 islands per arm, one panel of 30 picked by kinds, `--batch 128 --screen-stop 3 --positions mirror --pushoff pareto-sd`, the score at batch 100 against the 429 tiny warriors, the 2 best islands go on. Three blocks of seeds, 201 to 216 (the twelfth comparison's; abs gives its numbers again exactly, also those of its islands that went on), 217 to 232 and 233 to 248, so 48 pairs of islands with the same start:

| | mean | standard deviation | worst, best island | families at batch 99, median of each block |
|---|---|---|---|---|
| pareto-sd | 89.9 | 10.3 | 79.7, 128.7 | 9, 10, 10 |
| pareto-sd, `--difference shape` | 90.7 | 10.8 | 76.6, 132.0 | 8.5, 8, 10 |

- shape - abs, island by island: +0.8 (standard deviation 9.6, t 0.55), shape ahead on 22 of 48; per block +3.0, -1.7 and +0.9. No difference.
- The islands that went on (2 per arm and block, the first two blocks), against the folder: abs 143.1 at batch 2000 and 143.5 at 2500 (mean of 4), shape 145.5 and 147.8. Different islands except two; on those two, seed 216: abs 150.1, shape 147.3 at batch 2000; seed 227: abs 143.7, shape 149.8.
- The seeds 201 to 232 with a third objective that does not go with strength by construction: the share of the 9 members nearest in panel average with a smaller SD-score (`--sd-rank 10`, tried on a branch, not in the code). 88.2 against 90.6 of abs on the same seeds, -2.5 island by island (standard deviation 9.8, t -1.4), ahead on 10 of 32; the families at batch 99 fell to a median of 2 and 1.5 from 9 and 10. The distance that goes against strength is what keeps other designs in the list: it is how pareto-sd keeps the weak ones that are different, and taking it out leaves one or two families.
- A batch took 16 to 23% longer with shape: its push-off sorts the differences of every pair for the median, on one thread. An insertion sort in place of `qsort` made that twice as fast since (`pushoff_values` on 110 warriors and 30 columns: 19.9 to 10.4 ms, abs 2 to 3 ms, on a busy machine).

Not kept: abs stays the default; `--difference shape` stays an option. The SD-score goes against strength because of where the list puts its members, not because of the level of a row, and that is what keeps other designs in a pareto-sd list.

## The panel by kinds and the batch of 128, at the same number of children

20th November 2026. The twelfth comparison ran `--panel-choice kinds` and `--batch 128` together. Each alone on the tiny hill: 16 islands per arm from seed 201, the defaults otherwise (a panel of 20, `--screen-stop 3`), 400 batches of 32 or 100 of 128, so 12,800 children per island, scored against the 429 tiny warriors (`--islands 16 --select-after`; a run with `--batches` equal to `--select-after` ends before it scores, one more batch does it).

| panel, batch | mean | sd | worst | median | best |
|---|---|---|---|---|---|
| picked, 32 | 89.5 | 10.4 | 71.7 | 87.5 | 106.1 |
| kinds, 32 | 84.7 | 8.9 | 73.8 | 82.6 | 99.8 |
| picked, 128 | 84.2 | 8.1 | 73.3 | 82.8 | 105.9 |
| kinds, 128 | 87.8 | 12.5 | 75.1 | 83.2 | 123.8 |

- Neither shows an effect: kinds less picked is -0.6 over both batch sizes (t -0.23, 32 islands each), a batch of 128 less one of 32 is -1.1 over both panels (t -0.42). The single differences go both ways, -4.8 and +3.6 for kinds, -5.3 and +3.2 for the batch, each within the noise (t between -1.6 and 1.0).
- The one island far ahead (123.8) has both, the setting of the twelfth comparison. One island is no evidence.
- 16 islands per arm see about 7 points. A smaller effect of either would need the 48 pairs of the thirteenth comparison.

The same pair on '94nop for `--average panel` against pareto-sd was stopped at batch 35 and 43 of 100 and gave nothing.

## Stages around evolved warriors

20th November 2026. Every evolved warrior so far is one phase: an `SPL` loop and one to three `MOV` streams of 2 to 7 instructions. Strong hill warriors are often several: a boot, a quick scan, the main loop, a clear. Would a stage written by hand lift an evolved one? Five warriors of `warriors/evolved/94nop` with stages written for this test (none taken from another warrior), each against the 1,107 '94nop Koenigstuhl warriors, 100 rounds (`tools/tournament.mjs --bench`, the same seed; about 0.4 points of standard error):

| | Cranky Mongoose VI | Twisted Jackal II | Restless Gremlin | Humble Sloth V | Scarlet Dodo II |
|---|---|---|---|---|---|
| as evolved | **142.7** | **139.7** | **139.3** | **135.3** | **125.0** |
| boot: the body copied 2000 / 4000 cells on and run there, the original left as a decoy | 135.3 / 138.0 | 136.6 / 138.5 | 130.4 / 136.2 | 133.5 / 133.6 | 124.9 / 123.9 |
| an imp, `MOV.I #0, 1`, in a process of its own | 134.3 | 125.8 | 133.6 | 128.2 | 115.9 |
| boot and imp | 128.1 | 85.5 | 131.3 | 118.1 | 110.1 |
| a quick scan in front (pairs of cells compared over the core, 20 `DAT` bombs around a find), 50 / 100 / 200 pairs | 126.8 / 127.4 / 127.9 | 127.8 / 130.3 / 133.7 | 126.4 / 126.8 / 128.5 | 128.4 / 129.7 / 130.9 | 78.9 / 104.0 / 113.7 |
| the same 16 instructions of the scan in front, never run | 122.5 | 120.5 | 121.8 | 120.8 | 14.3 |
| the body booted 4000 on, without / with the quick scan of 200 pairs first | 136.8 / 131.7 | 138.9 / 138.7 | 130.0 / 128.3 | 134.3 / 134.4 | 125.1 / 121.5 |

Two different designs in parallel (an `SPL` to the second, booted 4000 on) scored 88.4 to 126.4, below both of their warriors each time.

- No stage lifted a warrior. The imp turns wins into ties: an imp that runs into the opponent's code makes its processes imps too, which do not die (Cranky Mongoose VI: wins 46,301 to 38,737, ties 19,052 to 32,508). Two designs halve each other's turns and bomb each other.
- The quick scan wins a few hundred to 1,500 more games than the same layout without it, and loses more ties: the body starts up to 800 cycles later.
- Evolved warriors depend on what lies next to them: 16 instructions placed in front and never run cost 15 to 20 points, Scarlet Dodo II 111. They read the empty core around them as data (Twisted Jackal II: `MOV.I @-1, <3515` reads the cell before it). A stage that runs before the body, and changes its own counters next to it, changes the body. A composition of evolved parts has to give each part empty core around it, by booting it away.
- These stages are simple. Human quick scans find where the opponent is before they attack, and human decoys are built to stall scanners. The test says that adding a stage does not lift what evolution finds now; it does not say that stages cannot pay.

**A decoy left behind.** A small warrior is hard to find. The body booted on, with D cells of decoy left where it started (`DAT.F #i, #(37 i mod 800)`, all different, so that a scanner comparing two cells sees them):

| | boot | D 0 | D 20 | D 50 | D 85 | as evolved |
|---|---|---|---|---|---|---|
| Twisted Jackal II | 4000 | 138.5 | 138.8 | 139.7 | **140.5** | 139.7 |
| Humble Sloth V | 4000 | 133.6 | 134.2 | 134.8 | **135.8** | 135.3 |
| Scarlet Dodo II | 4000 | 123.9 | 125.1 | 125.6 | **127.3** | 125.0 |
| Cranky Mongoose VI | 2000 / 3000 / 6000 | 135.3 / 136.5 / 140.9 | | | 137.6 / 138.4 / **143.7** | 142.7 |
| Restless Gremlin | 2000 / 3000 / 6000 | 130.4 / 133.4 / 138.7 | | | 132.9 / 135.2 / **139.8** | 139.3 |

- 85 cells of decoy lift every warrior by 1.1 to 3.4 points over the same boot without one, rising with the size where measured. Against the warrior as evolved: +0.5 to +2.3.
- Where the body goes matters as much: Cranky Mongoose VI 135.3 booted 2000 on, 140.9 at 6000. At 4000 its streams (`MOV.I <0, <3989`) write onto the decoy it left behind, and the decoy cost it 3.8 points, Restless Gremlin 15.
- So a warrior that keeps most of its length behind as a decoy and runs a small part elsewhere gains a few points; the gap to the median hill warrior (145) and its top is much larger. Evolution could reach it with a change that wraps the running part in a boot to an evolved offset, the rest of the genome staying behind; not built. What came of it instead is a genome that can say such things in general, a program that writes the warrior: [`evolver-gen.md`](evolver-gen.md).

## E5, eleventh comparison: islands, the average over the panel, and a loop that stops early

16th and 17th November 2026, all scored against the 1,107 '94nop Koenigstuhl warriors, `--panel-choice kinds --batch 128 --screen-stop 3` unless said otherwise.

**Islands.** 8 runs from random code, seeds 11 to 18, 4 threads each, 2 hours:

| Island | Batches | Best holdout | Best of 7 against the 1,107 |
|---|---|---|---|
| isl11 | 709 | 142.5 | **139.3** |
| isl15 | 370 | 111.8 | 111.9 |
| isl13 | 288 | 114.3 | 111.3 |
| isl16 | 186 | 107.1 | 105.8 |
| isl12 | 117 | 107.4 | 103.5 |
| isl14 | 444 | 107.6 | 103.0 |
| isl17 | 204 | 108.5 | 100.2 |
| isl18 | 110 | 96.2 | 96.3 |

- The same settings ended between 96.3 and 139.3: which design a run finds is the largest effect measured so far. kd1 had 130.7 after 3 hours on 16 threads.
- In the same time the islands ran 110 to 709 batches: lists of long warriors with many processes play slow batches.

**A merge collapses with the average over the list.** The best warrior of each island as `--start` for one run (seed 19, `--specialists`):

| | mrg1: average over the list | mrg2: `--average panel` |
|---|---|---|
| Time, batches | 70 min on 32 threads, 1,789 | 27 min on 28 threads, 625 |
| `best.red` | 142.7 | **142.9** |
| 3 best by value | 134.6, 134.9, 130.9 | 140.1, 139.9, 142.2 |
| 3 strongest by average | 120.1, 118.4, 121.1 | 140.1, 139.9, 142.2 |
| The seed of isl14 (103.0) left at | batch 12, average 37.8, list median 147 | batch 28, average 79.8, list median 121 |
| Members by seed | isl11 79, isl12 1 | isl11 69, isl12 11 |

- In mrg1 the seed of isl14 had an SD-score of 5.8 to its nearest warrior against a median of about 4, and a quarter of the list's average: with 70 of 80 members scanners of isl11 that beat it, the average over the list is how well a warrior beats the majority. The SD-score of one warrior unlike 79 others stays small too: the column's standard deviation is taken over everyone in.
- The average over the panel slowed the takeover and did not stop it: 10 of the 11 descendants of isl12's seed in mrg2 were scanners.
- `best.red` of mrg1 (Cranky Mongoose VI, 4 instructions: `SPL.I #-3830, >-20`, `MOV.I *1, <1`, `MOV.I <0, <3989`, `DJN.X $-2, {1781`) copies cells in three streams that count down, 1,940 cells written after 4,000 instructions, 63 processes. `--optimize` took no step on it, against 20 warriors at 100 rounds and against 200 at 200.

**`--average panel` against the list average**, seeds 21 to 24 from random code, 4 threads each:

| Seed | al, 4 h | ap, 4 h | ap, 8 h | ap, 12 h | an, 4 h | an, 8 h | Batches in 4 h: al, ap, an |
|---|---|---|---|---|---|---|---|
| 21 | 99.4 | 99.3 | 119.1 | 119.1 | 99.5 | 105.3 | 609, 200, 1,225 |
| 22 | 106.2 | 106.0 | 105.6 | 105.6 | 104.6 | 104.6 | 262, 232, 1,417 |
| 23 | 114.7 | **126.8** | 126.8 | 126.8 | 109.4 | 109.4 | 1,664, 1,333, 2,675 |
| 24 | 103.4 | **118.0** | **139.7** | 139.7 | 99.9 | 101.3 | 1,161, 514, 2,128 |
| Mean | 105.9 | 112.5 | 122.8 | 122.8 | 103.4 | 105.2 | |

al: the average over the list. ap: `--average panel`. an: `--average panel --member-games none`. Each number is `best.red`.

- ap is ahead by 6.6 points after 4 hours with 33 to 89% of al's batches. Its 3 strongest by average score 102 to 120 on average, al's 70 to 92: the panel average ranks the list more like the hill does.
- ap concentrates families: at equal batches one family held 52 to 74 of the 80 places in three of the four ap runs, 6 to 39 in al. The fourth, ap23, had 53 families and the best score at 4 hours.
- ap stopped gaining between 8 and 12 hours.
- an plays 2 to 6 times the batches and ends 17.6 points below ap after 8 hours. In seed 23 its list is better against the panel than ap's (median 118 against 113) and 17 points worse against the hill.
- Games between members are 48% of the rounds of a batch (ap23: 154,280 rounds a batch, of them 13,789 in the screen, 25,600 in the first stage and 34,813 in the rest of the rounds).
- One parent of ap23 had 1,485 children past the screen; the 10% of parents with the most such children had 54 to 69% of them, and the children that stay fell from 2.4 to 3.0 a batch in the first quarter of a run to 0.9 to 1.7 in the last. Children of a crossover stay as often as those of a mutation (0.88% against 0.95% of 241,000 and 1,514,000).

**`--simple` on developed lists.** The final lists of ap21 to ap24 and an21 to an24 as `--start`, one thread each, 4 h 40 min. r: the run goes on as it was. s3, s1: `--simple` with z 3 and z 1 on the list's own panel. w1: `--simple`, z 1, a panel of about 55 at 200 rounds. The best of `best.red` and the 3 strongest by panel average:

| | Start | r | s3 | s1 | w1 |
|---|---|---|---|---|---|
| Mean of the 8 lists | 115.8 | 116.6 | 116.2 | 117.1 | 116.9 |
| Batches a run in the first 2 h 20 min | | | 40 | 263 | 274 |
| Of about 85 candidates a batch, those that play all rounds | | | 34.2 | 2.9 | 1.0 |
| Rounds a child that stays | | | 43,500 | 43,700 | 82,000 |

- No arm moved a developed list: all end within 1.3 points of the start. The one step of the slot, about 10 points on the list of ap22, was found by r, s1 and w1.
- How sure a stop is does not matter: z 3 and z 1 need the same rounds for a child that stays. With z 3 about 4 of 10 candidates of a developed list cannot be ruled out before their last round: a child of a member is good enough to enter, it just does not stay.
- `--simple` is no loss and no gain here. From random code it is not measured.
- `--simple` was removed in #193.

**The value bound stopped children that replace a member (#162, 19th November 2026).** The cut compares a candidate with the members' values from before it entered. A near twin of a member has a small distance and so a small value; once it enters, the member's value falls too, the push-off drops one of the two, and the other gets its old distance back. With `--screen-check 3` (the 164 warriors of `warriors/evolved/94nop` as `--start`, seed 162, 28 threads, 40 batches) the bounds of the average and of the distance held in every stop, but 136 of the 920 candidates the value bound would have stopped stayed past their batch: 23% of the 603 children that stayed. On the tiny hill with 2000 cycles it was 15 of 50 in 30 batches, each in the place of the member it was nearest to. Now the distance's upper bound leaves out the members whose panel average the candidate may still reach. The same run: 424 value stops, 8 of them stayed, and the batches play 51.7% of the rounds of whole matches instead of 42.0%. The 8 come from the cut itself: after a push-off with many newcomers the `--list`-th value can be far below the one before (520 against a cut of 790 in one batch). s3 and s1 above ran with the old bound.

**The panel as a yardstick.** The 80 members of ap24's list against the 1,107, and their panel averages:

| Panel | Correlation with the score against the 1,107 | Error of a line through it |
|---|---|---|
| 20 by kinds, 500 rounds | 0.77 | 7.1 points |
| 53 (three such panels), 200 rounds | **0.91** | 4.5 points |

The scores of the 80 spread by 11.1 points. 7 of the 20 columns do not go with the score at all (correlation -0.09 to 0.05: warriors the list beats anyway), the 20 columns are 7.2 independent directions, and 5 pairs correlate above 0.8, mostly the papers.

## A ring, a tree with restarts, nemesis islands: `--migrate-to next|tree`, `--leaf-restart N`, `--nemesis-every N`

Removed in #193: the ring (`tiny-ring16`) was 11.7 points behind its control at batch 1,000, the root of the tree stayed at 152 (below), and the nemesis islands (`tiny-nem16`) grew the same `SPL`/`MOV` design and were 3 to 5 points behind. What they were:

`--migrate-to next` sent to the next live island only (a ring, the last to the first). `--migrate-to tree`: the islands as a binary tree, island 1 its root, the children of island i are 2i and 2i + 1; each island takes one member of each of its children, the best by default, and the leaves take from none, so warriors only climb toward island 1 (Hierarchical Fair Competition, Hu and Goodman 2002: a new design meets the strong ones only once it has climbed). With 3 islands or more.

`--leaf-restart N`: with `--migrate-to tree` and migration, not with `--start` (a list that starts over would take the start warriors again): every N batches each leaf of the tree starts over. Every member leaves (event `restart`, then a `leave` for each), the archive is forgotten, and the next batch fills the list with random warriors as the first batch did; its `best.red` and scores stay. The leaves take turns: leaf j of L at the batches b > 0 with b mod N = j N / L, so there are always young lists of every age (the bottom layer of ALPS, Hornby 2006, which starts again from random warriors). On the tiny hill a list of random warriors needs about 100 batches to reach 120 against the hill. One run there (`tiny-tree16`, 22nd November 2026: `--island-panels own --migrate 5 --migrate-to tree --leaf-restart 200`, seed 201) had 15 families on top of 16 islands but its root stayed at 152 from batch 700 to 1350, against 159.5 at batch 1000 for the same run with `--migrate-to random` (`tiny-own16`): what the leaves found did not climb past the islands above them.

`--nemesis-every N`: with `--islands` (2 or more) and `--select-after` S, N a multiple of S; not with `--keep`, `--migrate-to tree` or `--start`. At the score every N batches the island with the lowest score stops (not the champion's, not a nemesis island younger than 2 N batches; its folder stays) and a new island takes its place: the next number, the settings of the one it replaces, the seed + its number − 1, the same holdout, and as its panel the warriors of the folder the champion (the best warrior of that score) does worst against, from the score's matches, none of the holdout. It starts from random warriors at the batch of the others and takes no migrants for its first N batches (a strong migrant would take over its list before anything new grows). The pressure follows the champion's weak spots: on the tiny hill in November 2026 that was imps and moving stones (38 of the 60 warriors Fickle Mosquito XLIV did worst against). Event `nemesis` in `islands.jsonl`; `serve.mjs` lists an island that starts later only after a restart.

## Specialists and a panel of every kind: `--specialists`, `--panel-choice kinds`

`--specialists` was removed in #193: its protected places cost 26 points against the hill (sp1 in the ninth comparison). `--panel-choice kinds` stayed, and is the default.

An hour of the defaults (pd81, 15th November 2026, 16 threads) kept 80 members whose rows against the panel differed, but 75 of them were the same design: SPL, MOV, DJN and ADD, a median of 825 processes and 1 copy of their own code. All 80 lost to King of Metal (6 points on average), 76 to procoptodon, 75 to Mirage 2: 6 of the 20 panel warriors beat everything evolved. A child that did a little better against one of them but worse overall left at once.

`--specialists`: for each panel warrior, the member that does best against it does not leave when its score there is ahead of the members' median by more than 2 standard errors of that score. Against a panel warrior that every member loses to, the best is luck, and nobody is protected for it. A quarter of the parents are drawn from the protected members, without a tournament: their push-off value is often low, and a protected member without children holds a place for nothing. Event `specialists` after each batch: for each panel warrior with a protected member, the panel warrior, the member, its score, its standard error and the members' median. The dashboard marks a protected member with ◆ and outlines its cell in the column of the panel warrior it is protected for.

`--panel-choice kinds`: the round robin of `picked`, then each warrior of the strongest half gets its kind of style (`tools/style.js`, against the first 3 of the sample), and the kinds take turns: the kind with the fewest picks first (on a tie the one with the strongest warrior left), within a kind its strongest first, then the one with the largest SD-score to the nearest picked one. Warriors that die at once are not picked. The event `pick` names each one's kind.

## Stopping hopeless children early: `--screen-stop z`

In kd1 a batch played about 120,000 rounds, 57% of them in the screen: 114 children, 20 rounds against each of 30 opponents, for 16 survivors. The mutation spectrum (below) found about half of all children fatal or identical to their parent. `--screen-stop z` plays the screen in steps of 5 rounds and stops a child after a step when it cannot get past. After n of the F rounds against each of the q opponents, x is its mean over the opponents of its points per 100 rounds. A round against opponent k gives 300, 100 or 0 points; from its wins, ties and losses there, each counted once more (5 losses in 5 rounds are not a certain loss), comes the variance v_k of one round, and one round's mean over the opponents has variance s2 = sum v_k / q^2. Its score after all F rounds lies around x with a standard deviation of sqrt(s2 (F - n) / (F n)): the rounds still to come, and the error of x. hi and lo are x plus and minus z of those. A child stops when hi is below the survivors' threshold (known before the screen), or below the 16th largest lo of the children still in (the survivors are the best 16 by screen score, so that many others end above it). With z 3 a bound fails in 0.13% of the cases of a normal distribution; the decisions are made in the batch, the same on any thread count.

`--screen-check z` plays the whole screen as before, in the same steps, and logs per batch whom `--screen-stop z` would have stopped, every bound, the stopped children's whole screen and how many of the survivors it would have missed (event `screen`); the run is the one without it. On a copy of kd1 at batch 7,453, 150 batches with `--screen-check 3`: 10,639 of 17,025 children would have stopped, the screen would have played 61% of its rounds, 22.0% of all rounds of those batches, and of the 2,400 survivors none would have been missed.

## Tuning new designs: `--tune-novel N`

`--tune-novel N` was removed in #193: on the real hill it did not pay (below).

`--optimize` gained nothing on warriors evolution had tuned: the best of E5, a tuned hill warrior, and Humble Sloth V (135.3 against the 1,107; its constants 107, -2638 and 106, about 30 candidates each, none 2 standard errors ahead against kd1b's panel). It took a stone with a bad step from 12.5 to 70.9 against its panel. A child of a new design is in the second situation: it competes with untuned constants against members that have been tuned for thousands of batches. `--tune-novel N` gives it the search: every N batches, of the survivors of the screen that entered and left again in the batch, the one with the largest SD-score to the nearest warrior in (from its screen against the panel), 2 passes at most over its constants, each step confirmed as with `--optimize`. With a step the tuned warrior waits in the state and is the first candidate of the next batch (ops `tuned`), and has to win its place in the push-off like any child. On the tiny hill, seeded with the bad stone, 3 of 7 survivors were tuned (20.4 to 59.0, 27.8 to 46.1, 40.4 to 52.9 against the panel) and 2 of the tuned warriors stayed past their batch. On the real hill it did not pay (16th November 2026, from random code, seed 4, 16 threads each, the same time): the run with `--tune-novel 5` had a best holdout of 120.3 against 128.5 of the run without and 20 to 32% fewer batches; 15% of its searches found a step, and 2 of 26 tuned warriors stayed past their batch. The search does not close the gap of a new design, and it costs batches.

## Competitive fitness sharing: `--sharing c`

`--sharing c` was removed in #193: from random code it did not help (sh2 99.8 against 103.3 of its control in the tenth comparison).

An hour with a panel of every kind (kd1, 15th November 2026) left papers and imps that 58 to 73 of the 80 members lost to. `--specialists` kept one place per such panel warrior, at a price of 26 points against the hill. `--sharing c` changes the value instead: the average of the push-off value is a weighted one, panel warrior j weighing 1 / (m_j + c), m_j the members' mean score against it in points per 100 rounds, a member's column the mean of the panel's weights. A child that does a little better against a paper is worth more at once, without a protected place. Each member's average stays linear in its own scores: luck in one match moves it by that match's weight only, unlike shares of a resource (score / sum of all scores against j), where a member alone in a column of near zeros takes it all. c bounds the weights: with c 50 the hardest panel warrior weighs at most about 4 times the easiest. The weights come from the list at the end of a batch and hold for the whole next batch, so a newcomer does not change everybody's value; the distance is unchanged, and so is the plain average in the events' sixth number and on the hill. Event `sharing` after each batch: the panel warriors' weights and means, and the weight of a member's column. Not with `--rotate` or `--map-elites`.

## MAP-Elites: `--map-elites`

`--map-elites` was removed in #193: no run reached the scores of the push-off lists.

In the list, every design competes with every other for 80 places, and the push-off's distance keeps odd warriors without regard to age: in the best run of E5, 65 of 80 members were older than 1,000 batches, and one of them had had 1,431 children enter the list, 4 of which stayed. `--map-elites` (#147) keeps an archive instead: a cell for each kind of style (`tools/style.js`), 4 bins of copies of its own code (under 20, 200, 600, more) × 4 of processes (1, under 50, under 250, more) × 3 of cells read far from home (under 50, 300, more), 48 cells. Each cell keeps the warrior with the best average against the panel over all panel rounds. Its defaults: a panel of 80 drawn at random, 125 rounds a match. A batch breeds children of random occupied cells (crossover with another random one; random warriors while fewer than 4 cells are filled with `--fill`), measures each child's style, which gives its cell (none for one that dies at once), plays the screen rounds against the panel, and only a child that beats its cell's warrior there, over the same rounds with the same seeds, or whose cell is empty, plays the rest; it takes a filled cell only when the mean of its differences to the cell's warrior per panel warrior (the same seeds) is more than 2 standard errors above 0: without that, the average of a cell rose by 0.66 per replacement, about its standard error, and the cells kept their luckiest children. A child in another cell than its parent's starts a new family. No warrior competes with another design, a new kind keeps its cell while it is weak, and parents come from all kinds evenly. There is no self-play: no member plays another. Event `elite` (the cell, the warrior, its style, its matches against the panel, the one it replaced); the dashboard shows the archive as a grid in place of the matrix. The benchmark plays the best cell's warrior against the holdout every `--bench-every` batches.

Warriors of different cells often score alike: a style says how a warrior uses the core, not whom it beats. `--map-elites crowding` drops the cells and keeps `--list` places (80). "Alike" is the SD-score of two rows against the panel: the sum over panel warriors of the difference in points divided by the standard deviation of the archive's results against that panel warrior, taken once a batch. A child nearer to its nearest member than the archive's closest pair are to each other competes with that member and takes its place by the same margin of 2 standard errors. A child farther than that plays like none of them: it takes the place of the weaker of the closest pair when its average is higher, and starts a new family. So a warrior competes only with warriors that play like it, and the places spread over what the panel can tell apart. The screen lets through a child ahead of its nearest member (by the screen rows) or of the weaker of the closest pair, over the same rounds. With `--fill` the first batches are random warriors until all places are filled. Event `elite` adds `rule` (`empty`, `near`, `far`), `distance` (to the nearest) and `pair` (of the closest pair); the dashboard shows the matrix of the archive.

## The constants of a warrior: `--optimize`

`build/42evolve <folder> --optimize <warrior.red> --opponents <dir> [--panel N | --panel-files ...] [--rounds 100]` tunes the constants of one warrior against a panel drawn from the folder (no run): the operand values that are not references into the warrior and more than 16 away from 0, and the start. For each constant in turn the candidates are its value ±1 to ±8, ±1% and ±5%, 1/2, 1/3, 2/3, 1/4 and 3/4 of the core, the other constants of the warrior and their negatives, and the nearest values coprime to the core size. All of them play the panel at once with the seeds of the warrior's own matches, in stages: 20 rounds, then up to 50, 100 and all of them, each stage only for those still ahead of the warrior (until 4th December 2026 two stages, 20 rounds and the rest for those ahead then: "Racing the candidates of `--optimize`"). The best counts as better when the mean of its differences per panel warrior is more than 2 standard errors above 0, and again with other seeds: of about 30 candidates the best is lucky too, and on a tuned hill warrior a step of +2.2 (standard error 0.9) was +1.25 (1.6) with other seeds. An accepted value stays, and the same constant is tried again; a pass that accepts nothing ends it (8 passes at most). The folder gets `optimized.red` and `events.jsonl` (`optimize` with the panel and its seeds, `optimize-step` for each value taken, `optimize-end`), and the holdout before and after. A stone with a step of 100 in a core of 800 (8 cells bombed) went to 102 in one step, from 12.5 to 70.9 against 20 tiny panel warriors and from 27 to 89 against 20 holdout warriors.

`--optimize-moves constants,fields,pairs,field-pairs` (#249; `constants` alone by default) adds the moves that change two things together, which one constant at a time cannot find and a child's random second change almost never tries. `fields`: every single change of an opcode (17), a modifier (7), an A or B mode (8 each), and the start (with `constants` the start is one of those). `pairs`: two far constants moved together, by the same amount d (their difference stays) and by opposite ones (their sum stays), d = ±1 to ±8 and ±1/2, ±1/3, ±2/3, ±1/4, ±3/4 of the core. `field-pairs`: two fields at once, every value of each, only for warriors of up to 8 instructions (above that a message, and none). The positions of a pass are those of each move given, in that order whatever the order on the command line; each is played and confirmed as a constant's candidates are, a step is taken where it is found and the same position tried again. The events: `optimize` has `moves`; `optimize-try` for each position tried (`move`, `at`: the constant or the field, field x = 4 i + 0 to 3 for the opcode, modifier, A and B mode of instruction i, 4 len the start; `candidates`, `ahead` after the first rounds, `left` after each stage but the last, `rounds` that its candidates played against each panel warrior, without the confirmation, `step`); `optimize-step` has `move` and `changes` (`field`, `at` its instruction or -1 for the start, `from`, `to`). On the stone above `pairs` alone takes the step too: the step and the bomb's first target moved by the same amount. A warrior of 4 instructions has 17 fields, 136 pairs of them and about 11,000 field pairs, each played 20 rounds against the panel first. On the best warriors we have they found almost nothing: 2 steps in 24 searches ("Tuning by moves of two things at once").

## The style of a warrior

The SD-score sees only rows of scores. What a warrior does to the core, [`tools/style.js`](../tools/style.js) measures with the watch of the engine: a few rounds against some opponents, a look every 500 instructions, the last look while it lives counts, up to 4,000 instructions:

- copies: cells outside its code that hold a copy of one of its instructions (the bombs of a stone, the body of a paper, the trail of an imp);
- moved: cells outside its code that it executed (papers and imps run their copies);
- written, and how many of those stores were whole instructions or fields rather than increments;
- read only: cells outside its code that it read and did not write (a scanner);
- processes.

From those a rough kind: a paper (copies, runs them, 250 processes or more), a moving warrior with few processes (imps, stones that boot), a scanner (reads more than half as many cells as it copies, 50 or more), a warrior that throws copies of its code (stones, clears), one that writes fields without copies, one that damages by increments. The card of every warrior in the dashboard has the line (against the first 3 panel warriors), `node tools/style.mjs <dir>` grades a folder (against our Dwarf, Origami and Seeker), `node tools/hill-kinds.mjs <dir>` grades a hill folder once and keeps the kinds in a cache by each file's content hash (in `build/hill-kinds/`, or `--out`; then only a changed or new warrior is measured again), with `--bench <json>` (of `tools/tournament.mjs --bench ... --json`) a bench by the kinds of its opponents (#221; `--hill tiny` for the tiny rules, against Dwarf and the tiny warriors ttb and poke01, a paper and a scanner there: Origami and Seeker assert a core of 8000), and 42evolve grades every newcomer the same way ([`evolver/style.c`](../evolver/style.c), the same numbers: `test/evolver.test.js` compares them with `tools/style.js` in the WebAssembly engine) for `--niche` (removed in #193, never measured against the hill). On the 1,107 '94nop Koenigstuhl warriors, by the design their `;strategy` line names (the part after the last `->`), 15th November 2026:

| Strategy line | paper | moves, few processes | scanner | throws copies | writes fields | other |
|---|---|---|---|---|---|---|
| paper (231) | 200 | 24 | 3 | 4 | 0 | 0 |
| stone (159) | 22 | 64 | 12 | 58 | 2 | 1 |
| scanner (269) | 7 | 10 | 121 | 127 | 0 | 4 |
| clear (73) | 9 | 9 | 13 | 41 | 1 | 0 |
| imp (34) | 9 | 13 | 6 | 5 | 1 | 0 |
| all 1,107 | 321 | 178 | 219 | 360 | 17 | 12 |

The 436 tiny warriors, `--hill tiny`, 25th November 2026: 10 papers, 166 moving with few processes, 80 scanners, 133 throwing copies, 22 writing fields, 1 by increments, 17 writing little, 7 that do not fit the rules. The 1,107 '94nop warriors take 160 s on this machine under load, the tiny ones 8 s; from the cache 0.2 s.

Papers are found (87%); stones are a stone that moves or one that throws copies (77%); of the scanners, half have found their target by 4,000 instructions and throw bombs like a stone. A warrior that writes fields without copying its code is 17 of 1,107 on the hill: that is the design the lists of the sixth and seventh comparisons were full of (83 of 90 there).

## First run

10 minutes on '94nop, all defaults, `--threads 16` on an AMD Ryzen 9 7950X (16 cores, 32 threads), gcc 16.2.1 `-O3`, 14th November 2026:

| | |
|---|---|
| batches | 212 |
| candidates evaluated | 12,870 (21 per second) |
| warriors that entered the list | 554 |
| rounds played | 19,860,000 |
| instructions per second | 2.90 billion (16 threads) |
| threads busy | 97.7% |
| best member against the panel | 120.0 points per 100 rounds |
| median panel warrior against the panel | 151.0 (best 190.2, worst 27.3) |
| best member against the 100 holdout warriors | 93.1, after batch 179 (49.5 after batch 9) |

The best evolved warrior is still below the median hill warrior after 10 minutes, and it still climbs. A round took 87,600 instructions on average. (The hill warriors' numbers were 147.2, 185.4 and 26.6 in the log of that run: until #144 a panel warrior's average counted its own empty column as 0.)

## What a longer run shows

All defaults, 32 threads, the same machine, after 144 batches (21.6 minutes, 17,153 candidates evaluated), 14th November 2026:

- **The list stops improving.** Its best against the panel went 108 (batch 14), 113 (42), 121 (70), 125 (98), then stayed at 125 to batch 140. Against the holdout it was 80 at batch 19 and 83 to 86 from batch 39 on.
- **It is tuned to the panel, not to the seeds.** The 5 best members score 121 to 123 against the panel with other seeds than the evolver's (125 to 123 with its own), and 83 to 88 against 40 holdout warriors. Hill warriors of the panel lose 19 points from panel to holdout as well (137 to 118, 14 of them, the holdout sample is harder), the members 38: about 19 points are tuning to the 40 panel warriors.
- **One design took over.** 19 of 20 members are one family (Mosquito), 10 to 16 instructions, 104 of their about 250 instructions are `SPL`, against the panel about 31 wins, 39 losses and 30 ties per 100 rounds. The nearest other warrior is 14 to 29 SD-score away (median 15.8); among the hill warriors the median is 25.9.
- **The screen picks for strength, the push-off for strength times distance.** Each batch the 16 best of 128 by the screen go on (the cap, every batch; all at 1.06 times the weakest member's panel average or more). 22% of them stay past their own batch, 7% for 5 batches. Their matches are about half of all matches of a batch.
- **Most changes make a warrior a bit worse.** Against the first parent, the mean change of the panel average is -0.83 for `insert`, -0.58 for `duplicate`, -0.2 for operand, mode and modifier changes, +0.19 for `crossover-replace`; better than the parent in 23% (modifier) to 49% (`delete`, `crossover-replace`) of the warriors that entered. One panel average has a noise of about 2 points, so most of these differences are luck, and the list selects on it.

- **The lists end up with `SPL` and `DJN`.** In the members of the runs of 14th November 2026, `SPL` is 16 to 33% of the instructions and `DJN` 10 to 23%, `MOV` 6% at most; the most common modes are `#` and `<` (about 25% each), direct `$` 8 to 12%. The hill warriors of the panel: `DAT` 40%, `MOV` 16%, `JMP` 9%, `SPL` 9%, `$` 72%. Many processes survive and give ties, and decrements through `<` and `{` damage the opponent as a side effect: a local optimum that random changes find at once. A bomber or a paper needs a `MOV` loop with the right pointer and step, several right choices at once, and uniform draws give `MOV` 1 time in 17 and `$` 1 time in 8. `--prior hill` draws them as often as the hill does. `--parents duel` is YACE's way out of such an optimum: there a warrior reproduces when it wins a fight against another one, so the target moves with the population instead of staying the fixed panel; here the two candidates for a parent are compared by their match in the matrix, at no extra cost.

## E5, first comparison: four settings, one hour each

14th November 2026, all four at once, 8 threads each on the machine above, `--batch 128`, seed 1, '94nop. Score: points per 100 rounds against all 1,107 warriors of `warriors/koenigstuhl/94nop` (`tools/tournament.mjs --bench`), for the best warrior against the holdout (`best.red`) and the 3 members with the highest panel average at the end. The 1,107 include each run's own panel, which flatters `panel80` a little more than the others.

| Run | Batches | `best.red` | 3 best members | Mean of the 3 |
|---|---|---|---|---|
| `--panel 80` | 58 | 100.4 | 100.8, 97.0, 96.4 | 98.1 |
| defaults | 93 | 95.8 | 97.4, 98.8, 92.1 | 96.1 |
| `--survivors 4` | 190 | 90.4 | 92.1, 90.1, 88.0 | 90.1 |
| `--alpha 2` | 94 | 89.0 | 80.8, 82.8, 89.7 | 84.4 |

On the same yardstick, 9 warriors of the folder (every 120th file) score 60.2, 93.9, 125.5, 137.8, 144.7, 158.4, 162.5, 168.0 and 168.4 (median 144.7); Dewdney's Dwarf 66.9 and Imp 58.1, our Origami 134.9 and Lantern 90.1. Our evolved warriors tie in 44 to 48% of the rounds.

- One seed per setting, and warriors of one run differ by 5 to 9 points: only `--alpha 2` is clearly worse (12 points below the defaults on the 3 members). More weight on distance kept more families but weaker ones.
- `--survivors 4` ran twice the batches and is 6 points worse: the full matches of 16 survivors buy precision that more candidates do not make up for.
- `--panel 80` ran 40% fewer batches and is 2 points better: tuning to the panel costs at least as much as half the candidates.
- The defaults run is the same run as the 22-minute run on 32 threads of the section before (same seed, same batch, same survivors; the thread count does not change a run), which had 210 batches by then and the same `best.red`: from batch 79 to 210 nothing better against the holdout.

## E5, second comparison: the new options, one hour each

14th November 2026, the same way as the first, all four with `--panel 80` (the best of the first comparison) and therefore the same 100 holdout warriors.

| Run | Batches | `best.red` | 3 best members | Mean of the 3 | Opcodes of the list | `$` |
|---|---|---|---|---|---|---|
| `--panel 80` | 163 | 101.0 | 98.9, 103.0, 99.7 | 100.5 | DJN 25%, SPL 23% | 3% |
| `--prior hill --fractions 0.5` | 172 | 101.4 | 102.2, 100.4, 95.3 | 99.3 | SPL 49%, MOV 27%, DJN 10%, DAT 7% | 47% |
| `--select value --rotate 10` | 160 | 100.7 | 98.4, 98.6, 98.3 | 98.4 | SPL 36%, DJN 22%, DAT 9% | 7% |
| `--parents duel` | 123 | 90.1 | 88.4, 90.1, 91.3 | 89.9 | SPL 21%, MUL 10%, DJN 10% | 10% |

- Three settings end at the same place, 98 to 101; `--parents duel` is 10 points lower. Picking parents by their match alone pays nothing here.
- `--prior hill` changes what evolves: `MOV` 27% and `$` 47% instead of at most 6% and 12%, and fewer ties (38 to 41% of the rounds instead of 42 to 48%), at the same score. SPL with MOV and direct addressing is how papers are built.
- `--select value`, `--rotate`, `--prior` and `--fractions` were removed in #193.
- The `--panel 80` run is the same run as the one of the first comparison (the same events, also with the later build), now 163 batches instead of 58: 100.5 instead of 98.1. 
- In the first comparison the four runs had a third of the speed of these (0.46 against 1.34 G instructions per second over their first 58 batches): tests ran on the same machine. That was the same for all four of that comparison, so it compares within itself, but the two comparisons have different budgets.

About 100 against the folder, where the median hill warrior scores 145, comes out of every setting so far. More time and these options move it by 2 points.

## E5, third comparison: started from our warriors

14th November 2026, `--start warriors` (Dwarf, Imp, Lantern, Origami, Seeker), `--panel 80`, 16 threads each for an hour, the same yardstick as before (the 1,107 '94nop Koenigstuhl warriors). Origami alone scores 134.9 there.

| Run | Batches | `best.red` | 3 best members | Origami's family in the list |
|---|---|---|---|---|
| `--start warriors` | 240 | 142.8 | 142.8, 143.0, 139.1 | 19 of 20 |
| `--start warriors --prior hill --fractions 0.5` | 280 | 136.3 | 136.3, 137.1, 134.5 | 19 of 20 |

- Started from Origami, the evolver gains 8 points against the 1,107 in an hour, to 143, near the median hill warrior of the sample (144.7); from random code every setting stopped at about 100. It improves a design it is given, it does not find one.
- What it changed, in the best member at batch 121 (32 generations after Origami): the paper itself (the three `spl`, the silk loop, both bomb lines with 1773 and 1213, the bomb) is still there with small edits (one more copy line `MOV.I }3999, >-3`, `JMP` became `JMN`, modifiers), and 17 new instructions stand in front of the start, from crossover and duplication: most likely a decoy. Half of the gain against the panel came from small edits in the first 31 batches, half from three crossovers in a row at batches 91 to 94.
- With `--prior hill` (removed in #193) the gain is 1 to 2 points: Origami has the instruction mix of the hill already.
- Dwarf, Imp, Seeker and Lantern left the list; Origami's family took it over in both runs.

## E5, fourth comparison: the weights of the changes

15th November 2026, all four at once, 8 threads each on the machine above, `--panel 80 --batch 128 --seed 1`, an hour, the same yardstick as before (the 1,107 '94nop Koenigstuhl warriors). The spectrum mix is the result of the mutation spectrum below as weights: `opcode=30,modifier=20,a-mode=30,b-mode=30,a-operand=90,b-operand=100,org=5,replace=15,insert=70,delete=40,duplicate=110,move=40,crossover-insert=140,crossover-replace=40,related-opcode=30,related-mode=30,shared-constant=160,tune=20`; the default mix is the rates from before `--changes`.

| Run | Batches | `best.red` | 3 best members | Opcodes of the list |
|---|---|---|---|---|
| random code, default mix | 158 | 101.6 | 101.6, 96.2, 96.6 | SPL 32%, DJN 22%, ADD 10% |
| random code, spectrum mix | 152 | 93.3 | 93.3, 89.5, 92.0 | SPL 38%, DJN 19%, ADD 12% |
| `--start warriors`, default mix | 114 | 134.9 | 134.7, 134.4, 131.9 | SPL 39%, MOV 25%, JMP 8% |
| `--start warriors`, spectrum mix | 124 | 141.7 | 141.7, 138.7, 140.5 | SPL 31%, MOV 31%, JMP 17% |

- From our warriors the spectrum mix is 6.6 points better (mean of the 3: 140.3 against 133.7); its benchmark against the holdout climbed from batch 69 on, the default's stayed at 130 to 133 all hour. The changes that keep a design and move its constants pay once there is a design.
- From random code it is 7.5 points worse (91.6 against 98.1): fewer opcode, mode and delete changes slow the search for a design. Both lists are the `SPL`/`DJN` swarm with `<` and `#` and no `MOV`, as in every run from random code.
- One seed per setting. The third comparison's `--start warriors` run (16 threads, 240 batches) reached 142.8, the same as the spectrum mix here in half the batches.

So no mix is best for both: a search for a design wants the big changes, a design that is there wants the small ones. Neither gets a run from random code off the swarm.

## E5, fifth comparison: a list that plays itself

15th November 2026, all four at once, 8 threads each (nice 19 for the last 30 minutes, all four alike), an hour, the same yardstick. YACE scored a newcomer against its list of evolved warriors only, and the list moved with itself; 42evolve scored it mostly against the fixed panel (80 of 99 columns), where the `SPL`/`DJN` swarm is a local optimum. Here the panel is 5 warriors (`--panel-files pst_v4.red,recon2.red,stingray.red,monowire.red,digitalis2003.red`, picked by measurement: a round robin of every third of the 1,107, the strongest quarter, then greedily the one farthest by SD-score from those picked; paper/stone, scanner, oneshot and clear, oneshot, qscan and clear and imps), and `--screen-members 15`: the screen plays the 5 and 15 members, so the score is mostly against the list. The references are the first and third runs of the fourth comparison (the default mix, `--panel 80`, list 20). "By row": the 3 members with the highest average over everyone in, a choice that does not depend on 5 panel warriors.

| Run | Batches | `best.red` | 3 best by panel average | 3 best by row average | Opcodes of the list | Ties in the list |
|---|---|---|---|---|---|---|
| reference, random code | 158 | 101.6 | 98.1 | | SPL 32%, DJN 22%, ADD 10% | 44 to 48% |
| `--list 20` | 547 | 99.1 | 98.2 | 98.6 | MOV 33%, SPL 17%, ADD 11%, JMP 10% | 17% |
| `--list 100` | 396 | 86.5 | 83.2 | 80.8 | MOV 27%, MOD 15%, SPL 12%, SEQ 11% | 7% |
| `--list 100 --alpha 2` | 284 | 71.5 | 71.1 | 70.3 | MOV 15%, SPL 12%, JMP 10%, MUL 10% | 16% |
| reference, `--start warriors` | 114 | 134.9 | 133.7 | | SPL 39%, MOV 25%, JMP 8% | |
| `--list 100 --start warriors` | 69 | 131.1 | 132.5 | 137.8 | SPL 29%, MOV 21%, JMP 9% | 49% |

- Against itself the list leaves the swarm: from random code `MOV` is 15 to 33% of the instructions and the members tie in 7 to 17% of their rounds against each other, instead of `SPL` and `DJN` and 44 to 48% ties. The first time a run from random code ended with another design.
- Against the hill that design is not better yet: the list of 20 ends where the reference ends (98 to 99), the lists of 100 below it, `--alpha 2` lowest again. A list of 100 costs a survivor 105 matches instead of 25 and evaluates fewer candidates; started from our warriors it ran 69 batches and ends near its reference.
- The family names (one noun per list) are from the binary before the names follow behavior.

## E5, sixth comparison: 90 evolved, 10 panel warriors, and the noise of the distance

`--noise z` was removed in #193: `--noise 1` brought the tie swarm back, with batches 6 times as long.

15th November 2026, all four at once, 8 threads each at nice 19, an hour, the same yardstick. `--list 90 --screen-members 10` and 10 panel warriors, picked as the 5 before (the same 5 plus `borg.red`, `macromagic.red`, `toxicspirit2.red`, `twinstorms.red`, `goonie.red`: a qscan with a replicator, three scanners, a stone). `--noise z` (#148) subtracts z standard errors from each column's difference.

| Run | Batches | `best.red` | 3 best by panel average | 3 best by row average | Families in the list | Ties in the list | Seconds per batch |
|---|---|---|---|---|---|---|---|
| `--noise 0` | 415 | 87.3 | 83.7, 72.5, 80.9 | 88.5, 86.1, 87.4 | 30 | 7% | 8 |
| `--noise 1` | 81 | 94.7 | 79.6, 79.8, 79.6 | 75.1, 76.9, 69.0 | 6 | 81% | 47 |
| `--noise 2` | 207 | 89.9 | 88.9, 89.9, 69.9 | 61.7, 52.6, 69.0 | 36 | 24% | 15 |
| `--noise 1 --start warriors` | 77 | 134.8 | 134.3, 134.2, 139.7 | 128.4, 129.1, 131.4 | 2 | 64% | 53 |

- None is better than the list of 20 of the fifth comparison (99.1) or its reference (101.6); started from our warriors, none better than 134.9.
- `--noise 1` brings the tie swarm back. A match whose rounds all end alike has a standard error of 0, one of wins and losses a large one: the correction shrinks the differences of warriors that win and lose most, they look like clones and leave first, and the ties stay. A tied round runs all 80,000 cycles, so its batches took 6 times as long. The standard error of a score is the wrong measure of what two warriors share; the second variant of #148 (the round-by-round differences of a and b on the same positions) does not have this bias.
- With the names that follow behavior a list of 90 holds 30 families instead of 1.
- Where the time goes, the same in all four: the screen is 22% of the rounds, the full matches of the survivors 78%, and 48 to 75% of the survivors are pushed off in their own batch. Hence `--stage`.

The ground truth of #148: the final list of the `--noise 0` run (90 members and the 10 panel warriors) played again with 1,000 rounds per match (`tools/tournament.mjs`, its own positions), the SD-score between the members from that against the one from the run's 100-round matrix:

| Distance from the 100-round matrix | Nearest neighbor as with 1,000 rounds | Rank correlation over the 4,005 pairs | The 30 closest pairs: estimate / truth | Their error after scaling to the truth's mean |
|---|---|---|---|---|
| plain | 50 of 90 (56%) | 0.931 | 1.40 | 10.9 |
| `--noise 1` | 50 of 90 (56%) | 0.932 | 0.57 | 8.4 |
| `--noise 2` | 47 of 90 (52%) | 0.928 | 0.20 | 17.1 |

The plain distance overstates the closest pairs by 40%, as #148 measured; `--noise 1` shrinks them more than that, and neither finds the true nearest neighbor of more than 56% of the members. With the tie swarm it brings back, `--noise` stays at 0. The variant that #148 names second (the round-by-round differences of two warriors on the same positions) is not built.

## E5, seventh comparison: in stages, on all threads

15th November 2026, one run alone on 32 threads at nice 10, an hour, the same settings as the `--noise 0` run of the sixth comparison plus `--stage 20 --fill`. Two runs before it were stopped and changed: in the first, a newcomer entered with its 20-round results against everyone else's 100-round results, and noisier rows look more different, so 48% of the newcomers stayed on that noise for one batch and pushed out a member each (against 3% without stages); in the second, a newcomer left early only when it was the weakest of all on the first 20 rounds, 24% of them. The rule of `--stage` now (the 8 weakest, unless its nearest is weaker) came from the second run's log: 37% early, and 5% of the newcomers that stayed would have been sent away.

| Run | Threads | Batches | Seconds per batch at the end | Rounds per batch | Newcomers away early | `best.red` | 3 best by panel average | 3 best by row average |
|---|---|---|---|---|---|---|---|---|
| sixth comparison, `--noise 0` | 8 | 415 | 7.8 | 216k | | 87.3 | 79.0 | 87.3 |
| `--stage 20 --fill` | 32 | 2,884 | 1.0 | 106k | 80% | 93.4 | 85.3 | 82.1 |

- 7 times the batches in the hour: 3.3 times from the threads, the rest from the stages (half the rounds per batch) and from a list with fewer ties.
- `--fill` started from 700 random warriors, and the list began as a tie swarm (73% ties at batch 88, 6.5 s per batch); by batch 339 it was gone (8% ties), and the list held 58 to 61 families, none with more than 7 members.
- Against the hill 93.4 at best: more than the slower run, less than the lists of 20 (99 to 102). The list is diverse by its scores, not by its design: 83 of its 90 members run hundreds of processes that overwrite the fields of the core (`MOV.BA $5, }1` walking through it) and hardly copy their own instructions (median 3 cells after 2,000 instructions), where 84 of 93 hill warriors do (median 340: bombs, papers). The SD-score sees only the rows of scores, and among warriors of one design those differ by small details. A diversity of behavior, as MAP-Elites (#147) keeps it, is the next step.
- The defaults since then: `--panel 80` (better than 40 in the first comparison) and `--stage` at the screen rounds.

## What one change does: the mutation spectrum

`build/42spectrum` (`evolver/spectrum.c`) gives a warrior 250 children per kind of change (`--changes name,...`: only those kinds, each child the same as in a run of all), each with exactly that one change, and plays them against 40 panel warriors with the same seeds as the parent, 50 rounds each. A child is *identical* (the same result in every round: the change hit code that does not matter), *fatal* (20 points per 100 rounds or more below the parent), *worse* (2 to 20), *the same* (within 2) or *better*; every better child plays again against the parent with other seeds and 200 rounds and is *confirmed* when it is still 1 point or more above. Besides the 14 changes of the default `--changes` four small steps: `related-opcode` (ADD/SUB, JMZ/JMN/DJN, SEQ/SNE/CMP/SLT, SPL/JMP, MUL/DIV/MOD, DAT/NOP), `related-mode` (`$ @ *`, `< > { }`), `shared-constant` (a far value set to another far value of the warrior or its negative), `tune` (a far value moved by up to 2%). 14th November 2026, 32 threads, 8 minutes:

| Change | Origami: fatal | confirmed | Infinite Locust XLIII: fatal | confirmed | Volatile Tardigrade XVIII: fatal | confirmed |
|---|---|---|---|---|---|---|
| opcode | 74% | 0.8% | 29% | 0 | 11% | 0 |
| modifier | 8% (72% identical) | 0 | 2% (58% identical) | 0 | 5% (53% identical) | 0 |
| A mode, B mode | 46%, 23% | 0, 0 | 23%, 21% | 0, 0 | 16%, 9% | 0, 0 |
| A operand, B operand | 56%, 28% | 0, 1.6% | 24%, 12% | 0, 0 | 0%, 3% | 0, 0.8% |
| org | 90% | 0 | 84% | 0 | 66% | 0 |
| replace | 87% | 0 | 34% | 0 | 12% | 0 |
| insert | 61% | 0.8% | 28% | 1.2% | 4% | 0 |
| delete | 94% | 0 | 41% | 0 | 43% | 0 |
| duplicate | 51% | 3.6% | 25% | 2.8% | 3% | 0 |
| move | 72% | 0 | 52% | 0.4% | 13% | 0 |
| crossover-insert | 57% | 3.2% (best +14.0) | 36% | 0 | 1% | 0 |
| crossover-replace | 94% | 1.2% | 48% | 0 | 43% | 0.4% |
| related-opcode | 66% | 0 | 30% | 0 | 33% | 0 |
| related-mode | 36% | 0 | 14% | 0 | 11% | 0 |
| shared-constant | 28% | **4.0%** | 5% | 0 | 0% | **15.2%** |
| tune | 0% | 0 | 0% | 0 | 0% | 0 |

Origami (9 instructions, 149.2 against this panel), Infinite Locust XLIII (the best of the run started from it, 23 instructions, 161.2), Volatile Tardigrade XVIII (the best from random code in the second comparison, 7 instructions, 120.4). Crossover took its second parent from the next warrior of the three.

- Changes that break: `org` is fatal for 66 to 90% of the children, `delete`, `replace`, `crossover-replace` and `opcode` for up to 94% on Origami. A modifier changes no result in 53 to 72%. About half of what a batch evaluates is such children.
- Improvements are rare, and at a local optimum none: for Infinite Locust no change is confirmed better in more than 2.8% (duplicate) of its children, and by 2.3 points at most.
- Of the new small steps only `shared-constant` pays: the most confirmed improvements for Origami and for the warrior from random code, rarely fatal. `tune` is never fatal and never confirmed better: a constant needs another value, not a near one. `related-opcode` and `related-mode` are less fatal than a random opcode or mode, but bring no improvement.
- `crossover-insert` gives the largest steps (+14.0 for Origami with a block of its improved relative).

So: shift the rates of the changes (less `org`, `delete`, `replace`, `opcode`, `modifier`; more `shared-constant`, `crossover-insert`, `duplicate`), or let the evolver learn them from the counts per change; the constant optimizer (#146) should try the values of the warrior itself and core fractions rather than near values; and a list at a local optimum needs moves of several changes or several designs at once (#147).

**Damaged copies** (#275): `42spectrum --damage K --write <dir> [--damaged 16] <warrior.red>` (and the options above) writes copies of one warrior with exactly K changes instead of the table. The changes are drawn by the default weights as `genome_breed()` draws them; `--changes` limits the kinds, and crossover is with the warrior itself. Of the `--children` candidates it keeps the first `--damaged` that are fatal against the panel and differ from each other, one per folder `<dir>/island-NN`, for `42evolve --islands N --start <dir>`. Each file's `;strategy` lines name the candidate, its changes and its average against the panel. It exits with 1 when fewer are found. On Origami with K = 2, the first 16 fatal ones were among the first 21 candidates, at 20 to 149 points below it, in 47 s on the loaded machine.

**Grafts** (#308): `42spectrum --donors <dir> [--write <dir>] <warrior.red> ...` adds the change `graft` to the table (only it with `--changes graft`). Each warrior of the folder is a donor. Its live part runs from the first to the last of its lines that its own code executes or points at with an A or B pointer, also as a copy, in one round against each of the first 20 panel warriors (with the watch, as #279 counted dead code). A graft child is the live part of a donor drawn, inserted at a place drawn (`genome_graft()`: relative operands kept, as `crossover-insert` keeps them), and an `SPL` to the donor's start right after a line drawn among those the warrior executes in the same rounds, no `DAT` or `JMP`: the process that executes that line runs into the `SPL` next. In front of the line it would not run on a paper, which enters its lines by indirect jumps (`SPL @0`). A confirmed graft child plays those rounds once more with the watch: the line under the table says how many run their grafted part, and `--write` puts the confirmed ones into a folder. In a run it is `--graft W --donors <dir>` (lists only), in the table of options.

**Joins** (#327): with `--donors <dir>`, `--changes join` adds the change `join` to the table (never by default, so a table with `--donors` alone stays as it was). A join child is a donor drawn, whole, in front of the warrior, and behind the warrior a boot that becomes its start (`genome_join()`): one `MOV.I {src, <dst` per line of the donor (it is copied last line first), `SPL.B` to the warrior's start, `ADD.AB #s, dst` when the donor's start s is not its first line, `JMP.B @dst` to the copy's start, and the two `DAT`s `src` (the line after the donor) and `dst` (the distance after that line). The distance is drawn from `--length` to core size − `--length`, so the copy stays clear of the warrior. It does not apply when the child would be longer than `--length`: a donor of k lines costs 2k + 4 lines, 2k + 5 with the `ADD`. The join of Scarlet Heron into Wobbly Djinn III, optimized at distance 2,000 is exactly the code of Twin (#323; `test/c/evolver-test.c`). A confirmed join child plays the rounds of the live parts once more with the watch: does the donor run, as its copy? `--write` keeps the confirmed ones as `<warrior>-join-<n>.red`, with the donor and the distance in their `;strategy` line. In a run it is `--join W --donors <dir>` (lists only), in the table of options.

**A part held still** (#339): `42spectrum --mutable from-to,... [--write <dir>]` changes only those lines of each warrior, as `42evolve --mutable` does (not with `graft` or `join`). Each child is drawn from the same random numbers as without the option, so the two tables differ only by where the changes land; with every line in the list the table is the one without it. `--write` (with `--mutable` or `--donors`) keeps every confirmed child, of any kind, as `<warrior>-<kind>-<n>.red`.

**The change `loop`** (#182) was removed in #193: fatal on the tiny hill, and on '94 (`94-loop16`, 700 batches) no best line contained a `loop` step. What it was: it copied a loop of a donor into the child: an instruction that jumps back (`JMP`, `JMZ`, `JMN` or `DJN` with a direct A operand) to an instruction before it, everything between, and the cells of the donor that those instructions point at (not `#`), and theirs: the data the loop works through (copied without it, the stun carpet's loop pointed at whatever lay before it in the child); on a generator the units of the donor's top level that write it, as `crossover-insert` copies them. Where it does not fit, it replaces as many units. The donors are the warriors that left the list (its archive) and, in a run of islands, a copy of the best member against the panel of every other island, made before each round; an island that takes no migrants (an explorer, a young nemesis island, a leaf of the tree) gets none of those. A donor is drawn only when `loop` is, so a mix without it breeds as before. Weight 0 by default. `42spectrum` (24th November 2026), 250 children each on the tiny hill, 100 on '94: on the tiny hill, where every strong warrior has the 20 instructions of the limit, the stun carpet's loop with its data (8 instructions) replaced part of the backbone and was fatal in 100% (the best of `tiny-own16`) and 74% (Zealous Yeti CCLV) of the children, against 62% and 55% for `crossover-replace`. On '94, with room for it, no child was fatal: Zesty Coyote with Eager Ferret II's loop 57% the same, 18% better at first (none confirmed), mean +0.04; Eager Ferret II with Zesty Coyote's 47% the same, mean −4.65; `crossover-insert` was fatal in 39% and 40%, `insert` in 56% and 64%. So it gives children that carry a second loop at no cost, where the length limit leaves room.

**The change `random-loop`** (#201): a small loop in one step, the part of a scanner or a paper that no single change makes. 2 to 5 new random instructions (operands as `insert` draws them), the last a jump back to the first, `$` and a reference: `DJN`, `JMN` or `JMZ`, or a `JMP` behind a `SEQ` or `SNE`, each a fifth of the time. Where the warrior is at the length limit the loop takes the place of as many old instructions as it needs, at the same place. Weight 0 by default. `42spectrum` (25th November 2026; Infinite Locust XLIII and Volatile Tardigrade XVIII of the table above are not kept, so their places take Giddy Locust XX, 27 instructions from a run started from our five warriors (`s-seeded`), and Humble Sloth V, 7 from random code (`kd1b`); Origami's row reproduces the table's):

```sh
build/42spectrum --opponents warriors/koenigstuhl/94nop --changes insert,duplicate,random-loop \
  warriors/origami.red warriors/evolved/94nop/giddy-locust-xx.red warriors/evolved/94nop/humble-sloth-v.red
build/42spectrum --opponents warriors/koenigstuhl/tiny --size 800 --cycles 8000 --processes 800 --length 20 --distance 20 \
  --changes replace,crossover-replace,random-loop warriors/evolved/tiny/zealous-adder-cxxvii.red warriors/evolved/tiny/vengeful-kitten-ccxc.red
```

| Warrior | Change | identical | fatal | worse | same | better | confirmed | mean Δ |
|---|---|---|---|---|---|---|---|---|
| Origami (9, 149.2) | insert | 0 | 60.8% | 20.0% | 17.2% | 2.0% | 0.8% | −44.2 |
| | duplicate | 0 | 51.2% | 25.6% | 19.6% | 3.6% | 3.6% (best +4.3) | −29.1 |
| | random-loop | 0 | **71.6%** | 14.0% | 12.8% | 1.6% | 1.6% (best +1.3) | −53.2 |
| Giddy Locust XX (27, 160.3) | insert | 0 | 23.2% | 23.6% | 52.8% | 0.4% | 0 | −20.8 |
| | duplicate | 0 | 22.4% | 21.6% | 56.0% | 0 | 0 | −21.4 |
| | random-loop | 0 | **29.2%** | 31.6% | 38.4% | 0.8% | 0 | −27.2 |
| Humble Sloth V (7, 146.4) | insert | 0 | 42.0% | 49.2% | 8.8% | 0 | 0 | −36.7 |
| | duplicate | 0 | 21.6% | 68.8% | 9.6% | 0 | 0 | −18.9 |
| | random-loop | 0 | **47.6%** | 49.2% | 3.2% | 0 | 0 | −46.9 |
| tiny: Zealous Adder CXXVII (20 of 20, 161.4) | replace | 0 | 50.8% | 46.8% | 2.4% | 0 | 0 | −33.4 |
| | crossover-replace | 0 | 60.0% | 38.4% | 1.6% | 0 | 0 | −31.1 |
| | random-loop | 0 | **76.4%** | 23.2% | 0.4% | 0 | 0 | −47.9 |
| tiny: Vengeful Kitten CCXC (20 of 20, 137.4) | replace | 0 | 43.2% | 40.0% | 16.8% | 0 | 0 | −26.0 |
| | crossover-replace | 0 | 54.4% | 34.4% | 11.2% | 0 | 0 | −25.5 |
| | random-loop | 0 | **64.8%** | 34.0% | 1.2% | 0 | 0 | −41.9 |

250 children per change, 40 panel warriors, 50 rounds; mean Δ in points per 100 rounds over the children that are not identical. On the tiny hill `insert` and `duplicate` do not apply at the limit, so the changes that replace stand there.

- `random-loop` is the most fatal change on every warrior: 6 to 11 points more than `insert` on '94, 10 and 16 more than `crossover-replace` on the tiny hill, and no child is identical (a loop changes what runs, or what the warrior's streams read next to it). On '94 it is fatal for 29 to 72% of the children, not for most of them on two of the three warriors; on the tiny hill, where a loop pushes out working code, for 65 and 76%.
- It found improvements only on Origami, the paper: 4 children confirmed better, at most +1.3, against 9 of `duplicate`. On the two tuned warriors none, as for `insert` and `duplicate`.
- So, as #201 asks, the run decides: on '94, where the spectrum is not mostly fatal, against the baseline of #196 with the same seeds, and whether a best line contains the change. On the tiny hill it is mostly fatal, like `loop` was.

Ideas from this, to measure in E5 (#142) against the holdout at equal time: survivors by an estimate of their push-off value (the distance to the members on the panel columns, which the screen has), a panel that rotates (a new hill warrior every few batches costs one match per member), islands with migration against the takeover by one family, and fewer `insert` and `duplicate`.

## Ideas from RedRace: `shared-target`, `--parsimony` (#172)

Of the four ideas of #172 (RedRace in prose, the paragraph above; its source was not read here), two are built, off by default until runs with several seeds measure them.

**`shared-target`**, a change kind (weight 0 by default): a far value of the warrior (not a reference, more than 16 from 0) is set to point at the cell another far value points at, its value plus the distance between the two instructions; `shared-constant` copies the value, which points at another cell unless both are on one instruction. Two lines that work on one far cell need it: two lines of a scan that compare one pair of cells, a bomb and its pointer. On a generator it takes the operands that are one number, at the first instance of their lines. `42spectrum` (25th November 2026, the warriors of the `random-loop` table):

```sh
build/42spectrum --opponents warriors/koenigstuhl/94nop --changes a-operand,b-operand,shared-constant,shared-target \
  warriors/origami.red warriors/evolved/94nop/giddy-locust-xx.red warriors/evolved/94nop/humble-sloth-v.red
```

| Warrior | Change | identical | fatal | worse | same | better | confirmed | mean Δ |
|---|---|---|---|---|---|---|---|---|
| Origami (9, 149.2) | a-operand | 8.0% | 56.4% | 31.6% | 4.0% | 0 | 0 | −46.7 |
| | b-operand | 6.4% | 27.6% | 12.4% | 48.8% | 4.8% | 1.6% (best +5.8) | −26.8 |
| | shared-constant | 0 | 28.4% | 33.2% | 29.6% | 8.8% | 4.0% (best +4.3) | −13.9 |
| | shared-target | 0 | **8.0%** | 42.8% | 34.0% | 15.2% | **10.4%** (best +3.6) | −3.6 |
| Giddy Locust XX (27, 160.3) | a-operand | 6.4% | 18.8% | 11.6% | 63.2% | 0 | 0 | −19.6 |
| | b-operand | 5.2% | 8.8% | 8.0% | 76.8% | 1.2% | 0.4% (best +2.2) | −10.9 |
| | shared-constant | 3.2% | 6.8% | 20.4% | 68.4% | 1.2% | 1.2% (best +2.3) | −4.8 |
| | shared-target | 0 | **3.2%** | 25.2% | 70.8% | 0.8% | 0 | −3.4 |
| Humble Sloth V (7, 146.4) | a-operand | 13.2% | 44.0% | 20.4% | 21.6% | 0.8% | 0.8% (best +2.1) | −31.2 |
| | b-operand | 4.0% | 58.0% | 10.4% | 27.6% | 0 | 0 | −50.2 |
| | shared-constant | 0 | 28.0% | 28.4% | 43.6% | 0 | 0 | −21.4 |
| | shared-target | 0 | 33.6% | 18.0% | 48.4% | 0 | 0 | −30.0 |

- On Origami, the paper, `shared-target` is the best change measured so far: fatal for 8% of the children (`shared-constant` 28%), and 26 children confirmed better (10.4%; `shared-constant` 4.0%, `duplicate` 3.6%). Origami's bomb lines and copy pointers work on cells that other lines name.
- On Giddy Locust XX, from batch 169 of a run started from our five warriors, it is the least fatal change too (3.2%), with no child confirmed better; on Humble Sloth V, 7 instructions from random code, a little more fatal than `shared-constant` (33.6% and 28.0%) and nothing better, as for every change but one child of `a-operand`.
- Next, as #172 asks: runs with and without it, several seeds each.

**`--parsimony`**, an option (off by default, the table at the top): of a newcomer and a member with the same results, the longer one leaves. Twins are told exactly: every match uses the seed of its opponent, so the newcomer and the member played the panel and the members that were in when the member entered at the same positions, and twins have the same wins, losses and ties there. The rule comes before the push-off: the push-off has no reason to prefer either (equal rows give equal values), and the shorter warrior is a smaller target and easier to read. At the size of a test (the tiny hill with 8000 cycles, a panel of 10 drawn, a list of 30, batches of 64, lists, 16 batches, seeds 31 to 33 with and without, 25th November 2026) it applied to 2, 5 and 3 of the 128 newcomers of a run, each time to a newcomer at least as long as its twin; the members' mean length after batch 16 was 10.6, 11.8 and 10.5 with it and 10.9, 9.0 and 11.6 without, which says nothing after 16 batches of mostly random warriors. Next, as #172 asks: the mean length, how often the rule applies and the score, in runs of several seeds per arm.

**Not built:**
- Idea 3, several lists that play one shared hill (islands that also play the best members of the other islands): only runs can say anything about it, islands with and without the shared opponents at equal time, and #172 puts it after ideas 1 and 2 are measured. Those runs wait for the machine (the baseline of #196).
- Idea 4, a warrior back from the archive with changes in half of the cases: not cheap here. Such a child has a parent that is no member (the archive's), so its line (`origin`), the counts per change of the batch event, the Operators tab and the line of best.red in `tools/run-report.mjs` would each need a case for it, and a test. It can come with the runs of idea 1 or 2 if those show that the list needs more new material.

## Two warriors joined with one `SPL`: the hand test (#223)

25th November 2026. `94-own16` (16 islands, own panels, seed 301, '94nop) held two designs that complement each other: Kernels (`SPL`/`MOV`/`MOV`/`DJN`, 5 lines, Undying Kernel IX) and papers (84 lines, a salvo of far `MOV`s then a `SPL`/`MOV` copy loop, Scarlet Ant III). #223 proposed a change `join` that builds `[SPL to B] [A] [B]` from two members. Its first step was a test by hand: if no hand-made join beats the Kernel alone, the change is not built.

The joins, written by hand from the two warriors' code in the run's events: line 0 `SPL` to the start of the second part, line 1 `JMP` to the start of the first (the Kernel starts at its line 1, so the `SPL` cannot sit right before it without moving its relative references), then both parts unchanged. 91 lines. Each against the 1,107 '94nop Koenigstuhl warriors, 100 rounds, `tools/tournament.mjs --bench`, by the kinds of `tools/hill-kinds.mjs` (#221):

| Warrior | score | vs paper (321) | vs mover (178) | vs scanner (219) | vs stone (360) |
|---|---|---|---|---|---|
| Undying Kernel IX alone | **127.5** | 48.7 | 125.5 | 156.3 | 171.1 |
| Scarlet Ant III alone | 113.5 | 88.2 | 123.0 | 107.8 | 125.1 |
| Kernel first, `SPL` to the paper | 107.1 | 79.8 | 120.8 | 98.9 | 119.2 |
| paper first, `SPL` to the Kernel | 103.2 | 75.4 | 119.2 | 94.1 | 115.0 |
| the better of the two per opponent (bound) | 146.9 | | | | |

Both joins score below both parts. They play like a weaker paper: against scanners and stones, where the Kernel scores 156 and 171, they drop to the paper's level or below. The paper's processes take the cycles, and the Kernel, one of many processes, no longer does its work in time. Against single opponents the join beats the better of its parts by more than 10 points per 100 rounds 29 times and is below the weaker part by as much 239 times; its mean, 107.1, is below even the mean of the two parts (120.5). The best-of bound (146.9, 149 in #223 with other seeds) is no estimate of a join.

Verdict: the change `join` is not built (#223 closed as not planned). A combination of two designs would need a share of the processes for each, which one `SPL` does not give: a paper splits until its share swamps the other part. If that comes back, it is a different change (the second part started only after the first has made its processes, or a paper whose copy carries the Kernel), and the hand test above is its baseline.

## The push-off's survivors and a child in its parent's place: `tiny-pv-dc16`

`tiny-pv-dc16` (26th November 2026) is `tiny-own16` (16 islands, panels of their own, `--migrate 5 --migrate-to random`, seed 201, the `--changes` of #196) with `--survivors-by pushoff` and `--replace-parent`. It was stopped at batch 1,510, about 14 s a batch next to another run. Against the 429 warriors of the folder (100 rounds), best island / mean of the 16 / worst island:

| batch | `tiny-own16` | `tiny-pv-dc16` |
|---|---|---|
| 250 | 148.6 / 142.8 / 137.6 | 118.6 / 107.6 / 97.2 |
| 500 | 154.5 / 151.6 / 148.5 | 119.2 / 114.1 / 110.7 |
| 750 | 157.3 / 154.7 / 152.4 | 139.0 / 119.2 / 113.2 |
| 1000 | 159.5 / 156.6 / 153.0 | 144.3 / 133.1 / 116.4 |
| 1250 | 159.3 / 157.0 / 153.0 | 145.9 / 137.3 / 117.0 |
| 1500 | 160.1 / 157.9 / 153.7 | **147.4** / 140.0 / 117.2 |

The diversity did not pay: 13 points behind at the end, 35 behind at batch 250. The islands stayed at 113 to 120 for 500 to 1,100 batches each. Each one then jumped to 139 to 147 within 50 to 150 batches, when one design came in by migration: `SPL`, `SPL`, then 14 `MOV.I` that write fields and scan (kinds scanner and writes fields; the Adder family, from island 3 at batch 475). best.red, Quantum Hamster (147.4), is one of them. At batch 1,500, 13 islands have it on top. The 3 that do not stayed at 117 to 122, with an `SPL #`, `DJN #` loop on top: islands 1, 12 and 15. Of all members, 47% start with `SPL`, `SPL`, 16% with `SPL`, `MOV`, and 10% with the `SPL #`, `DJN #` loop (21% at batch 1,000).

The duels:
- About half of all leaves were duels: 57% in the first 250 batches, 42% in the last.
- The child won 33% of them at first and 14 to 15% at the end, as the lists matured.
- New designs (a family or kind of style among the 3 best of an island for 10 batches): 7 islands found 39 to 57 each and island 12 found 27. The other 8 found 5 to 11, most of them before batch 300. In `tiny-own16` almost every island ended with stones.

The child in its parent's place keeps lines alive but does not make them climb. A design climbs on an island only once a better one comes in from outside. The baseline converges on stones in 250 batches and gets there first.

**One panel of 100 and no games among members: `tiny-p100-none16`.** The same settings with `--island-panels shared --panel 100 --panel-choice kinds --pick-sample 1000 --member-games none --pushoff pareto-sd` and the variants `""` and `"--screen-rounds 8"`, stopped at batch 262. Each batch took about 50 s against 14 s, since every survivor plays 100 panel warriors for 500 rounds. Against the hill it went as `tiny-pv-dc16` went: best / mean 104.3 / 96.5 at batch 150 (110.5 / 96.6) and 118.2 / 108.5 at batch 250 (118.6 / 107.6). The island leaders had four kinds of style (scanner, stone, mover, writes fields), but one design: from batch 100 on, 46 to 59% of all members started with `SPL #`, `DJN #y, <z` (a `SPL 0` that floods a self-looping `DJN`, which decrements the core), and so did 14 of the 16 leaders. Those two instructions alone, the rest turned to `DAT 0, 0`, scored 74 to 84 against the hill. The whole warriors scored 102 to 109, so evolution refined the loop and did not leave it. Without games among members, a design is never punished for being common. The panel average rewards this cheap loop with its many ties, and the SD-score keeps a few `MOV`/`MOV` field writers without making them better.

**The lists of `tiny-pv-dc16` on one panel of 100 without member games: `dc16-p100`.** Island NN started from the 80 members of `tiny-pv-dc16`'s island NN after its batch 1,342 to 1,363 (`--start` with folders `island-NN`, the members as `.gen` files), with the settings of `tiny-p100-none16`. Stopped at batch 134:

| batch | best | mean | worst |
|---|---|---|---|
| start (`tiny-pv-dc16`, 1,500) | 147.4 | 140.0 | 117.2 |
| 50 | 147.2 | 145.7 | 142.6 |
| 100 | 147.7 | 146.3 | 143.7 |

The islands that had kept the `SPL`/`DJN` loop on top caught up within 50 batches, and the mean rose by 6. The best did not move: 0.3 points in 134 batches, with every island between 143.7 and 147.7. Two thirds of all members start with `SPL`, `SPL` (66%, 6% with the `SPL #`/`DJN #` loop). The large panel spreads the best design over all islands, but it does not lift it: on the tiny hill these settings top out at about 147, 13 points under `tiny-own16`.

## The baseline on the '94 hill: 4 seeds of the best setting (#196)

Every comparison on '94nop before this was one run per setting. These are 4 runs of the best setting of the tiny hill, seeds 301 to 304, 1,000 batches each (27th November 2026; seed 301 is `94-own16`). Seeds 303 and 304 took about 16 hours each on the 32 threads:

```sh
chrt -i 0 nice -n 19 build/42evolve ~/42evolve.94-base-<seed> --opponents warriors/koenigstuhl/94nop --islands 16 --island-panels own \
  --select-after 100 --seed <seed> --batches 1000 --threads 32 --changes <the defaults without loop>
```

That is 16 islands with panels of their own, a migrant from a random island every 5 batches, `--stage 20` and `pareto-sd`: the defaults otherwise, from `main` at 8b242aa. Against the 1,107 warriors of the folder, 100 rounds each, the best and the mean of the 16 islands' best (best.red and the 3 best by panel average of each island):

| seed | b100 | b300 | b500 | b700 | b800 | b1000 | best warrior at the end |
|---|---|---|---|---|---|---|---|
| 301 | 105.9 / 100.4 | 105.9 / 104.2 | 110.6 / 106.3 | 121.5 / 111.5 | 129.6 / 118.6 | 131.1 / 128.0 | Humble Kernel XVI, 5 instructions (131.4 at batch 1,100) |
| 302 | 115.6 / 99.5 | 122.2 / 119.4 | 133.9 / 129.9 | 134.1 / 132.2 | 134.1 / 132.3 | **134.5** / 133.2 | Wiry Bumblebee XX, island 3, 4 instructions |
| 303 | 108.4 / 98.3 | 112.1 / 107.5 | 114.4 / 109.0 | 117.9 / 113.8 | 117.9 / 114.6 | 120.6 / 116.0 | Ancient Vole XVII, island 3, 75 instructions |
| 304 | 103.8 / 95.8 | 116.7 / 109.8 | 119.1 / 115.8 | 120.1 / 117.5 | 120.1 / 117.8 | 120.8 / 118.9 | Turbo Leech II, island 6, 50 instructions (5 others at 120.8 too) |

The runs score every 100 batches, and a run of 1,000 batches (0 to 999) has its last score at 900. The column b1000 of seeds 302 to 304 is therefore their lists at the end, scored afterwards the same way (`node tools/run-report.mjs <run> --bench --opponents warriors/koenigstuhl/94nop --rounds 100`, 2 minutes on the idle machine); seed 301 has its own score at batch 1,000.

**The spread.** At batch 1,000 the best of a seed is between 120.6 and 134.5: mean 126.8, standard deviation 7.1. The mean of the islands' best is between 116.0 and 133.2. At batch 500 the best was between 110.6 and 133.9. A single run per setting therefore says nothing below about 15 points. With 4 seeds per setting the standard error of a difference of the means is about 5, so a difference needs about 10 points to count. This is the yardstick for every later comparison on '94; an arm runs from the same seeds 301 to 304.

**The designs on top** (the 48 best of 16 islands at the end, grouped by their first 5 opcodes):
- 302: `SPL MOV MOV DJN`, 45 of 48 on 15 islands, from batch 500 on. The other 3 are one paper of 72 to 75 instructions on one island.
- 301: the same body, 36 of 48: 13 with a `DAT` in front, 10 plain, the rest behind one more instruction (`JMN`, `SEQ`, `SPL`). It got there only between batches 700 and 1,000.
- 303: the 3-instruction `SPL MOV DJN` and its variants, 27 of 48, and the "Gibbon" `SPL SPL MOV MOV MOV DAT`, 12. The `SPL MOV DJN` came up on island 13 at batch 122 and spread to the other islands by migration.
- 304: no `DJN` among the 48. 44 of them are stones: a `SPL MOV MOV SUB JMN` loop with rows of `SPL #0, >0` around it (17), long rows of `SPL` (12), `MOV SPL MOV SPL` (8), rows of `MOV` (3).

The two seeds that found the clear of 4 or 5 instructions (`SPL`, two `MOV`s whose pointers move on every pass, `DJN`) scored 131 to 135. The two that did not stopped at 121: 303 with the 3-instruction clear, one `MOV` that bombs through a decrementing pointer, several changes away from the other; 304 with stones that never found the clear at all. Which design a run finds decides it, as with the 8 runs of 16th November (96.3 to 139.3).

**Panels of their own are not comparable.** With `--island-panels own` each island has its own 30 panel warriors; only the 100 of the holdout are the same for all. In seed 304, the mean of holdout minus panel average over all benches of an island ranged from 13.5 (island 11) to 42.4 (island 13). Panel averages rank the members of one island, never warriors of different islands: Nervous Lynx X (island 13) had 77.7 against its panel and 133.3 against the holdout, Undying Leech II (island 11) 105.3 and 117.4.

**Against the hill's own warriors** (a round robin of the 1,107 warriors, the best warrior of each seed and Eager Ferret II, 100 rounds: `node tools/tournament.mjs warriors/koenigstuhl/94nop <the 5 .red files> --rounds 100 --json rr.json`): Wiry Bumblebee XX ranks 729th of 1,112 with 134.6 points per 100 rounds, Humble Kernel XVI 752nd (131.3), Turbo Leech II 805th (121.4), Ancient Vole XVII 814th (120.2); Eager Ferret II, the best evolved warrior before, 717th (135.9). The median of the 1,112 is 150.9, its best quartile starts at 165.7 and its best warrior, Arvon, has 187.5. So the best of the baseline beats about a third of the hill and is 16 points under its median. The round robin took 19 minutes on 32 threads.

Verdict: none of the 4 beats Eager Ferret II (135.6 against the 1,107, `warriors/evolved/94nop/`), so no warrior is added. The baseline of '94 is 126.8 ± 7.1 for the best of a run of 1,000 batches with these settings, and 124.0 for the mean of the islands' best.

## The hill's own scores, and where our best lose their points (#245)

28th November 2026. The aim is warriors that rival the ones people write, so this is what those score on our bench, and where our best are behind. One round robin of the 1,107 warriors of `warriors/koenigstuhl/94nop` (100 rounds; the one of the baseline above, its 5 evolved warriors left out) and a bench of each of ours:

```sh
node tools/tournament.mjs warriors/koenigstuhl/94nop <the 5 .red files> --rounds 100 --json rr.json        # 19 minutes on 32 threads
node tools/tournament.mjs warriors/koenigstuhl/94nop --rounds 100 --bench <ours.red> --json <ours>.json    # 15 s each
node tools/hill-kinds.mjs warriors/koenigstuhl/94nop --round-robin rr.json --bench <ours>.json ... --worst 60
```

**The hill against itself.** A hill warrior's score against the other 1,106 is its score on our bench:

| | best | best tenth from | best quarter from | median | lowest quarter below | lowest tenth below |
|---|---|---|---|---|---|---|
| points per 100 rounds | 187.1 | 172.2 | 165.7 | 151.0 | 116.1 | 68.0 |

The best 20, with the kind `tools/hill-kinds.mjs` measures (a paper/stone or a paper with imps that boots away measures as a mover): Arvon 187.1 (mover), Azathoth 186.5 (paper), Excalibur 186.2 (mover), pst_v4 186.2 (mover), Kusanagi 182.8 (scanner), King Cobra 182.6 (mover), Hullab3loo 182.3 (mover), Kaitain 181.4 (mover), Tolypeutes 181.4 (mover), Discord (decoy) 181.0 (scanner), The Collective 181.0 (mover), Ghost Murmur 180.5 (scanner), Hullabaloo 180.3 (paper), Borgir 179.9 (mover), Escaped Experiment 179.7 (scanner), lzma2 179.7 (paper), HazyLazy C 11 179.6 (scanner), King of Metal 179.3 (mover), clrsrc 179.3 (scanner), Shadow Weaver 179.2 (paper). 10 movers, 6 scanners, 4 papers, no stone.

**Kind against kind:** the mean of a row's warriors against a column's (other: 17 that write fields, 11 that write little, 1 that damages by increments):

| | paper | mover | scanner | stone | other | all |
|---|---|---|---|---|---|---|
| paper (321) | 111.8 | 156.3 | 160.6 | 171.6 | 242.1 | **151.5** |
| mover (178) | 88.0 | 129.4 | 128.7 | 132.6 | 194.0 | 120.0 |
| scanner (219) | 113.9 | 154.7 | 145.6 | 150.2 | 200.6 | 140.8 |
| stone (360) | 99.4 | 148.1 | 139.1 | 143.7 | 196.5 | 132.0 |
| other (29) | 36.4 | 83.2 | 88.6 | 90.9 | 139.0 | 74.6 |

Papers are the strongest kind on average, and the hardest opponents for every kind: the column of the papers is the lowest of every row. The movers are two groups, the best of the hill and many weak ones (10 of the best 20, and the lowest mean of the four).

**Ours by the kind of the opponent.** The 8 best from random code of `warriors/evolved/94nop/` (benched for this: the 40 best by holdout, now in the column "whole hill" of `warriors/evolved/README.md`; left out are the Locusts and Wombats, whose runs started from our warriors, and Jagged Glitch, 140.4, and Salty Gecko, 140.0, of whose runs `w1-ap24` and `s1-ap24` nothing says what they started from), the best of the baseline (Wiry Bumblebee XX), and the mean of the hill's best 20:

| warrior | paper | mover | scanner | stone | other | all |
|---|---|---|---|---|---|---|
| Spiky Mongoose XVI | 53.9 | 119.6 | 190.3 | 199.1 | 213.8 | **142.9** |
| Cranky Mongoose VI | 52.5 | 123.2 | 190.3 | 197.4 | 222.0 | 142.7 |
| Twisted Jackal II | 109.1 | 146.2 | 140.7 | 156.0 | 228.6 | 139.7 |
| Restless Gremlin | 58.0 | 124.8 | 175.8 | 190.2 | 220.4 | 139.3 |
| Eager Ferret II | 46.9 | 122.7 | 180.0 | 186.8 | 228.7 | 135.7 |
| Rowdy Stingray | 47.2 | 121.9 | 177.9 | 188.2 | 226.9 | 135.6 |
| Humble Sloth V | 106.7 | 146.6 | 134.0 | 148.7 | 224.9 | 135.3 |
| Zesty Coyote | 52.5 | 120.5 | 159.7 | 181.3 | 224.9 | 131.0 |
| Wiry Bumblebee XX (#196) | 47.7 | 122.3 | 172.7 | 185.9 | 245.1 | 134.5 |
| mean of the hill's best 20 | 151.2 | 187.0 | 191.7 | 195.0 | 249.4 | 181.8 |

- The best evolved warriors from random code are the two Mongooses (142.9 and 142.7; the column had no number for them, so Eager Ferret II at 135.6 counted as the best). 652 of the 1,107 hill warriors score more than 142.9 on the same bench: 8 points under the hill's median and 39 under the mean of its best 20.
- Seven of the nine are one design, the clear of 4 or 5 instructions, and have one profile: 47 to 58 against papers, 120 to 125 against movers, and against scanners and stones up to what the best 20 score (the Mongooses 190 and 198).
- Two are different, Twisted Jackal II and Humble Sloth V: 107 to 109 against papers and 146 against movers, paid with 40 to 50 points against scanners and stones. Both have a `MOV.I` whose source is their own `SPL #` line, so they throw `SPL` instructions through the core; the clears of the other seven throw `DAT`s (what comes out of their moving pointers). A paper hit by an `SPL` keeps its processes busy there, one hit by a `DAT` loses one of thousands.

**The gap in points**, for Spiky Mongoose XVI: (the best 20's mean against a kind − ours) × the kind's share of the hill:

| kind | share of the hill | best 20 | ours | gap |
|---|---|---|---|---|
| paper | 29.0% | 151.2 | 53.9 | **28.2** |
| mover | 16.1% | 187.0 | 119.6 | 10.8 |
| other | 2.6% | 249.4 | 213.8 | 0.9 |
| scanner | 19.8% | 191.7 | 190.3 | 0.3 |
| stone | 32.5% | 195.0 | 199.1 | −1.3 |

Of the 38.9 points to the best 20, 28.2 are papers and 10.8 movers. Against scanners and stones, half of the hill, nothing is left to gain. A tie with every paper (100) would already be 13 points: 156.3, above the hill's median.

**The 60 warriors Spiky Mongoose XVI scores least against** (4 to 26 points per 100 rounds): 55 measure as papers and 5 as movers, and all 60 name a paper in their `;strategy` lines (silk, Moore-style, imp paper, paper/stone; 27 with a quick scan in front, 14 with imps). The files of `warriors/koenigstuhl/94nop/`, the worst first: `yatima`, `twotrickpony`, `tyrant`, `kitchensink21`, `carboniteMarcia`, `shrubbery`, `cacodemon097`, `silkwarrior13`, `marcia`, `pulp`, `614235`, `bravo2`, `cheephalfoff`, `puff`, `headortail`, `reamopt3-aaae`, `soldierofsilk`, `disincentive`, `firestorm`, `paperdream2`, `papery`, `ryooki`, `alwayscoop`, `paperparty`, `papertowel`, `avamppaper`, `ep802`, `halcyon`, `largepaper`, `papyrus13`, `rust`, `forjohn`, `netpaper`, `redconquerer`, `skin`, `xerox01ah`, `diffopws`, `linalg`, `paperdream`, `timescape10`, `azathoth`, `godsofdestiny`, `implication`, `doughnut`, `labomba`, `polypap2`, `pst_v4`, `siriussunset-jeyi`, `artofcorewar`, `maelstrom`, `metal`, `neith`, `paradiddle`, `pppc`, `pyronaut`, `ringworm14`, `sith`, `tican`, `unreqlove`, `arvon`.

What follows for the order of the work: the clear we have is finished against half of the hill, and what it lacks is one match-up, papers, then the movers that are papers with a stone or imps. An idea should be judged by its score against the 321 papers first. The runs that put papers in front of the clear (the groups of #183 that start from Kernels and from our evolved papers, a panel of one kind, #184) aim at the 28 points; the two warriors above say that a design that holds against papers exists within a few changes of the clear and costs it its lead against scanners and stones, so the open question is a warrior that does both.

## Children that play like their parent: twins on the screen (#246, step 1)

28th November 2026. #246 proposed that a child with the same screen results as a member takes no survivor place (`--twins drop`), or takes its parent's place without playing (`--twins replace`). Its first step was a measurement on runs we have, and it decided against both.

The measurement: the full events of `94-own16` (seed 301) and `94-base-302`, 16 islands each, batches 1 to 1,000. A child is an enter line with a first parent that is no migrant, no reintroduced and no random warrior. A screen twin has the `screenPoints` of its first parent's enter line: the same points against every panel warrior on the screen's rounds (20 on the odd islands, 8 on the even ones; every match uses the seed of its opponent, so these are the same rounds). The whole matches are the `complete` lines of both, 500 rounds against each panel warrior.

| | seed 301, batches 1 to 200 | 301, 600 to 1,000 | seed 302, 1 to 200 | 302, 600 to 1,000 |
|---|---|---|---|---|
| children past the screen | 47,555 | 90,874 | 47,592 | 89,428 |
| screen twins of their first parent | 20.9% | 22.4% | 18.3% | 20.4% |
| on a screen of 20 rounds / of 8 rounds | 14.8% / 26.9% | 14.3% / 30.4% | 14.1% / 22.4% | 15.6% / 25.3% |
| screen twins that played their whole matches | 7,074 | 13,217 | 6,452 | 10,286 |
| of those: a result against the panel differs in the whole match | 70.3% | 75.8% | 65.9% | 57.8% |
| of those: whole panel average within 0.25 points of the parent's | 98.0% | 98.2% | 99.2% | 98.4% |
| of those: 1 point or more above the parent | 0.0% | 0.0% | 0.0% | 0.0% |
| screen twins that stayed past their batch | 37.9% | 25.8% | 36.2% | 16.9% |
| other children that stayed past their batch | 58.3% | 33.2% | 57.3% | 25.3% |

- **Screen twins are a fifth of the survivors**, 3 to 4 of the 16 of a batch, not half. Half (43 to 58% here) is the share of all completed children within 0.25 points of their parent after the whole matches ("After step 2b" in `docs/evolver-gen.md` had 51 and 72% on the tiny hill); most of those differ from their parent on the screen already.
- **The screen tells "as its parent within the noise", not "exactly as its parent".** Of the screen twins that completed, 58 to 76% have another result against at least one panel warrior in the whole match. The differences are 0.03 points in the median and about 0.1 at the 90th percentile, and none gained a point. A twin on the 20 rounds of the first stage is the same set (9,914 against 9,918 in the first row).
- **By kind of change** (seed 302, batches 600 to 1,000; seed 301 within a few points): `modifier` 54% screen twins, `b-mode` 31%, `opcode` 27%, `a-mode` 25%, `a-operand` 21%, `b-operand` 20%, `expression` 18%, `index` 14%, `constant` and `move` 10%; `insert`, `delete`, `duplicate`, `repeat` and `crossover-insert` 0.5 to 1.5%.
- **The best lines go through twins.** Of the 80 steps with a known parent on the line of best.red of seed 302, 11 are screen twins (5 of them twins in the whole matches too); of the 139 of seed 301, 20 (7). The line of every island's best by panel average has 8 to 25 such steps, 10 to 23% of it. The exact twins on the lines are `modifier` and `b-mode` steps; the others (`a-operand`, `b-operand`, `a-mode`, `constant`) are real changes that 600 screen rounds do not show.
- Seen on the way: reintroduced warriors (`--reintroduce 0.02`) are 9 to 12% of the enter lines after batch 200 and 4% before, 1.5 to 2 of the 16 survivors, and a third of them stay past their batch.

Verdict on the rule: `--twins replace` fails its own bar (the screen twins that differ later should be below 1% and are 58 to 76%: the twin would keep results that are not its own). `--twins drop` would free a fifth of the survivor places and would have cut 11 of 80 and 20 of 139 steps of the two best lines, more than half of them real changes. A fifth more search per batch is under a point on '94 (the best of the baseline's seeds moved by 0.4 to 2.7 points from batch 800 to 1,000), where 4 seeds resolve 10. `--parsimony` handles exact twins after their whole matches. What stays useful is the test itself: after the first stage a newcomer and its parent have played the same 20 rounds against the panel, so "no twin of its parent" is exact and free there, for a definition of success (#248, #251).

## The tiny hill as a nursery: tiny champions scaled to the '94 core (#250, step 1)

28th November 2026. On the tiny hill evolution gets to 160 and a batch costs a fraction of one on '94. If its warriors worked on '94 with their distances scaled, tiny runs could be the first phase of every '94 run. A test by hand first, as for the join of #223.

The 20 best of `warriors/evolved/tiny/` by the table of `warriors/evolved/README.md`, at most 2 per family (its first 20 rows). Scaled: every operand value that is no reference into the warrior and more than 16 away from 0 (what `--optimize` calls a constant) times 10, since the tiny core has 800 cells and the '94 core 8,000. Each against the 1,107 warriors of `warriors/koenigstuhl/94nop`, 100 rounds, as it is and scaled, by the kind of its opponents (`tools/hill-kinds.mjs --bench`); the tiny hill column is the same bench against the 429 tiny warriors under the tiny rules. `--optimize` (a panel of 100 drawn, 100 rounds) on the 7 best scaled ones:

```sh
node tools/tournament.mjs warriors/koenigstuhl/94nop --rounds 100 --bench <scaled.red> --json <scaled>.json
node tools/hill-kinds.mjs warriors/koenigstuhl/94nop --bench <scaled>.json --bench ...
build/42evolve <folder> --optimize <scaled.red> --opponents warriors/koenigstuhl/94nop --panel 100 --rounds 100
```

| warrior | instructions | tiny hill | on '94 as it is | scaled | vs paper | mover | scanner | stone | after `--optimize` |
|---|---|---|---|---|---|---|---|---|---|
| Clever Llama MCCXLV | 8: `DJN SPL 4 MOV DJN DJN` | 159.2 | 80.7 | **123.7** | 47.4 | 112.3 | 149.5 | 173.6 | 123.7 (0 steps) |
| Furious Stoat | 5: `SPL MOV MOV JMP SLT` | 145.1 | 92.4 | **116.5** | 30.0 | 98.6 | 155.4 | 170.0 | 117.9 (1 step) |
| Lone Adder | 4: `SPL MOV MOV DJN` | 129.3 | 67.7 | **115.1** | 33.9 | 104.7 | 146.4 | 165.3 | 115.1 (0 steps) |
| Chaotic Lynx MDCXVI | 17: `DAT JMP DAT SPL 7 MOV JMN SPL JMP DIV DIV DAT` | 152.3 | 65.7 | 114.8 | 63.0 | 122.5 | 108.7 | 151.9 | 114.8 (0 steps) |
| Quirky Eel | 10: `SPL MOV MOV 4 DJN SLT SLT JMP` | 142.7 | 98.5 | 112.7 | 40.6 | 101.8 | 131.0 | 161.6 | 112.7 (0 steps) |
| Mighty Dodo CCLIX | 9: `DIV SPL 5 MOV DJN DJN` | 151.4 | 91.9 | 112.0 | 36.6 | 98.8 | 127.9 | 166.8 | 112.0 (0 steps) |
| Twisted Falcon LIV | 20: `SPL SPL 3 MOV DAT SNE ADD JMN NOP JMZ 4 MOV SPL 3 MOV DAT` | 149.3 | 44.5 | 111.8 | 45.8 | 111.3 | 122.3 | 154.2 | 111.8 (0 steps) |
| Rabid Hedgehog IV | 5: `SPL SPL MOV MOV DJN` | 116.1 | 103.9 | 111.6 | 60.3 | 131.9 | 115.3 | 137.8 |  |
| Neon Salamander CLIX | 7: `JMP SPL 4 MOV DJN` | 148.7 | 92.6 | 110.8 | 34.6 | 95.8 | 134.1 | 163.9 |  |
| Zealous Adder CXXVII | 20: `MOV SPL MOV MOV SPL 8 MOV SPL 5 MOV DJN` | 166.7 | 53.1 | 108.6 | 69.0 | 119.7 | 102.5 | 131.7 |  |
| Overclocked Kitten CCCXXIII | 20: `JMP ADD 3 SPL MOV SPL 6 MOV SPL 3 MOV JMP MOV SNE` | 150.1 | 95.4 | 105.6 | 75.4 | 123.7 | 99.1 | 118.4 |  |
| Toxic Octopus II | 8: `JMN 3 SPL MOV MOV DJN MUL` | 108.3 | 95.8 | 102.6 | 60.5 | 128.4 | 95.3 | 123.7 |  |
| Lunar Squid CLXXXIX | 20: `SPL 3 MOV SPL 4 MOV MOD NOP CMP SPL MOV MOV SPL CMP MOV SPL MOV` | 146.1 | 55.2 | 101.3 | 55.6 | 109.3 | 103.9 | 127.0 |  |
| Fearless Lobster MCCCXXXVII | 20: `SPL SPL 11 MOV SPL 6 MOV` | 160.3 | 63.3 | 99.5 | 65.3 | 114.6 | 93.7 | 115.9 |  |
| Salty Jackal XIV | 20: `SPL SPL 3 MOV SPL 3 MOV SPL SPL MOV 3 SPL MOV 3 SPL JMN` | 141.3 | 79.6 | 96.2 | 82.8 | 110.4 | 80.3 | 101.9 |  |
| Lunar Kitten XLIII | 20: `NOP SPL JMZ SPL MUL SUB SNE MUL DJN SPL MOV SPL JMP SPL DJN JMN MUL ADD ADD MOV` | 110.0 | 99.5 | 95.1 | 83.2 | 105.3 | 77.4 | 104.7 |  |
| Blazing Gibbon | 8: `MOV SPL SPL 5 MOV` | 107.9 | 89.9 | 90.2 | 40.7 | 99.1 | 92.5 | 119.0 |  |
| Jittery Hornet XII | 16: `SPL SPL 5 MOV DJN JMN MOV SPL JMN MOV DJN JMN MOV` | 123.0 | 58.7 | 88.6 | 65.1 | 111.0 | 75.5 | 94.8 |  |
| Zesty Raptor XXVII | 18: `SPL JMP SPL 10 MOV DJN CMP ADD DAT DJN` | 121.2 | 82.7 | 87.3 | 51.5 | 103.5 | 83.8 | 103.5 |  |
| Bitter Mummy XXXVI | 8: `SPL DAT SPL SPL MOV MOV DJN DJN` | 137.7 | 69.3 | 80.6 | 71.5 | 90.3 | 65.2 | 88.4 |  |

- **Scaling is needed and is not enough.** As they are the 20 score 79.0 on average on '94, scaled 104.2 (138.3 on their own hill). None reaches 125. The best, Clever Llama MCCXLV with 123.7, is 19 points under the best '94 warrior from random code (Spiky Mongoose XVI, 142.9) and under the baseline's 126.8.
- **What carries over is the design '94 finds by itself.** The three best scaled warriors are the clear of 4 to 8 instructions (`SPL`, two to four `MOV` with moving pointers, a `DJN` or `JMP` back): the design that three of the baseline's four seeds had on top. They have its profile too: 30 to 47 against papers, 146 to 174 against scanners and stones.
- **The tiny hill's own designs do not carry over.** The 10 warriors of 16 to 20 instructions (the Adder family with its rows of `MOV`, the Lobster, the Falcon) score 100.9 scaled, the 10 of up to 10 instructions 107.6. The long ones do better against papers (65.7 against 45.6) and much worse against scanners and stones (94.7 and 120.4 against 121.3 and 147.0): on '94 a warrior of 20 lines is a target, as the 16 unused instructions of "Stages around evolved warriors" were. Salty Jackal XIV and Lunar Kitten XLIII, with 83 against papers, are the best of all 20 there and score 96 and 95 in all.
- **`--optimize` repairs nothing here.** One step on seven warriors (Furious Stoat, 116.5 to 117.9 on the bench), none on the other six with 4 to 17 constants each. Constants times 10 are no worse a start than single moves can tell.

Verdict: step 2 of #250, a '94 run started from the scaled warriors, is not run. Its bar was a scaled warrior at 125 or more, or one of a design that no '94 run has on top: the best has 123.7, and the ones that score are the clear that '94 runs find by themselves. The tiny hill is no nursery for '94 as the warriors stand. What the table adds to the papers question of #245: 20 lines of `SPL` and `MOV` hold 65 to 83 against papers where the clear holds 30 to 58, and pay for it against everything else.

## When rounds are decided: shorter rounds (#252, step 1)

28th November 2026. #252 proposes a run whose rounds are a tenth as long, where only a fast kill wins and a batch costs much less. Its first step is a measurement with `tools/tournament.mjs --cycles`: when are rounds decided, and does a hill under shorter rounds rank as the real one does?

100 warriors of `warriors/koenigstuhl/94nop` (every 11th file) in a round robin, 4,950 pairs, 100 rounds, at five limits. "Decided" is a round that is no tie. The start positions are the same at every limit, so a round decided by cycle 5,000 is the same round at 80,000:

```sh
node tools/tournament.mjs <the 100 files> --rounds 100 --cycles <limit> --json rr-<limit>.json
node tools/tournament.mjs warriors/koenigstuhl/94nop --rounds 100 --cycles <limit> --bench <ours.red> --json <ours>-<limit>.json
```

| `--cycles` | decided, of all rounds | of those decided at 80,000 | rank correlation of the scores with 80,000 | of the best 20 at 80,000 in the best 20 | instructions per round |
|---|---|---|---|---|---|
| 5,000 | 18.6% | 28.4% | 0.30 | 7 | 8,312 |
| 10,000 | 23.8% | 36.3% | 0.32 | 7 | 15,918 |
| 20,000 | 31.5% | 48.1% | 0.40 | 7 | 29,963 |
| 40,000 | 51.2% | 78.3% | 0.80 | 12 | 52,883 |
| 80,000 | 65.5% | 100% | 1 | 20 | 83,198 |

The five best from random code of `warriors/evolved/94nop/`, each against the 1,107, at 5,000 / 10,000 / 20,000 / 40,000 / 80,000 cycles:

| warrior | score | decided, of those decided at 80,000 | wins of 110,700 rounds |
|---|---|---|---|
| Spiky Mongoose XVI | 139.3 / 144.0 / 146.3 / 147.4 / 142.9 | 38% / 54% / 71% / 90% / 100% | 25,927 / 32,685 / 38,456 / 44,847 / 46,259 |
| Cranky Mongoose VI | 138.9 / 144.2 / 147.0 / 147.3 / 142.7 | 37% / 54% / 71% / 91% / 100% | 25,417 / 32,796 / 38,961 / 44,989 / 46,301 |
| Restless Gremlin | 136.7 / 143.9 / 146.6 / 144.9 / 139.3 | 33% / 48% / 66% / 89% / 100% | 23,016 / 30,282 / 36,427 / 42,470 / 43,845 |
| Eager Ferret II | 138.2 / 144.8 / 140.8 / 141.5 / 135.7 | 37% / 53% / 65% / 89% / 100% | 25,372 / 33,041 / 35,301 / 43,042 / 44,285 |
| Twisted Jackal II | 103.8 / 104.6 / 102.3 / 95.1 / 139.7 | 15% / 24% / 33% / 56% / 100% | 5,464 / 8,285 / 9,824 / 13,224 / 41,634 |

- **The hill decides late.** Of the rounds decided at 80,000 cycles, 28% are decided by cycle 5,000, half by 20,000 and 78% by 40,000. The premise of #252, that hill warriors decide most of their wins in the first few thousand cycles, does not hold for the hill as a whole.
- **Under short rounds the hill is another game.** The ranks of the 100 warriors correlate with the real ones at 0.30 to 0.40 up to 20,000 cycles, and 7 of the best 20 are still among the best 20. Only 40,000 cycles keep the order (0.80, 12 of 20).
- **Our clears are the fast ones.** They decide 33 to 38% of their rounds by cycle 5,000 against the hill's 28%, 89 to 91% by 40,000, and they win 21 to 23% of all rounds within 5,000 cycles. At 10,000 to 40,000 cycles they score more than at 80,000 (141 to 147 against 136 to 143): what they lose, they lose late. A run under short rounds would not push them out, it would suit them.
- **The one that is slow is the one that holds against papers.** Twisted Jackal II (109 against papers, the section of #245) wins two thirds of its rounds after cycle 40,000 and scores 95 to 105 under any shorter limit.
- **The screen with fewer cycles** (the second question of #252) does not pay. Its bar was 90% of the decided rounds by cycle 20,000: the hill has 48% and our clears 65 to 71%. At 40,000 it would be 78% and 89 to 91%, for 36% fewer instructions per round.

What follows for step 2: the rule of #252 for the limit (the shortest at which the hill's ranks correlate above 0.8) gives 40,000 at best, which is no other pressure, since our clears score more there. At 8,000 cycles the run selects for a game whose ranks have little to do with the hill's, in which the clears we have are strong already. The run is queued as #252 asks, `94-short-301` (the command of the baseline with `--cycles 8000`, seed 301, 1,000 batches), to see which designs come up; its warriors are scored again under the real rules.

## A run with short rounds: `94-short-301` (#252, step 2)

29th November 2026. The command of the baseline (#196) with `--cycles 8000`, seed 301 as in `94-base-301`, 1,000 batches, binary at 377f158. It took 4 hours 24 minutes on the 32 threads in the idle class, 227 batches an hour. Seeds 303 and 304 of the baseline made about 62. Its own scores (`--select-after`) are against the 1,101 warriors of the folder under the same 8,000 cycles. Afterwards each island's best.red and the 3 best by panel average were benched under the real rules, 80,000 cycles against the 1,107:

```sh
chrt -i 0 nice -n 19 build/42evolve ~/42evolve.94-short-301 <the options of the baseline> --cycles 8000 --seed 301 --batches 1001
node tools/run-report.mjs ~/42evolve.94-short-301 --json > short.json      # the 3 best of each island with their code
node tools/tournament.mjs warriors/koenigstuhl/94nop --rounds 100 --bench <each of the 64 files>
```

| island | best.red: holdout at 8,000 | best.red at 80,000 | the 3 best by panel at 80,000 |
|---|---|---|---|
| 1 | 142.4 | 96.3 | 97.7, 97.5, 97.6 |
| 2 | 142.8 | 96.6 | 101.1, 95.2, 94.2 |
| 3 | 141.2 | 101.3 | 97.2, 97.0, 96.7 |
| 4 | 143.8 | 96.0 | 96.2, 96.0, 96.0 |
| 5 | 144.5 | 97.9 | 98.1, 98.1, 98.0 |
| 6 | 144.8 | 97.7 | 95.5, 97.7, 95.0 |
| 7 | 139.9 | 91.7 | 96.0, 96.0, 96.1 |
| 8 | 143.2 | 96.1 | 98.9, 96.1, 98.8 |
| 9 | 144.3 | 96.5 | 97.9, 98.1, 97.9 |
| 10 | 140.3 | **103.3** | 95.7, 94.3, 95.2 |
| 11 | 141.2 | 96.5 | 97.3, 97.3, 97.3 |
| 12 | 143.5 | 97.0 | 96.8, 96.2, 98.0 |
| 13 | 137.8 | 93.4 | 96.2, 96.2, 96.2 |
| 14 | 143.1 | 97.2 | 96.7, 94.6, 94.2 |
| 15 | 140.6 | 94.6 | 96.6, 96.5, 96.5 |
| 16 | 143.4 | 96.6 | 95.1, 95.1, 95.1 |

Against the 1,101 at 8,000 cycles the best of the run was 131.8 at batch 100, 137.2 at 300, 138.1 at 500 and 138.5 at 800, the mean of the islands' best 128.3, 134.3, 136.6 and 137.5.

- **Under the real rules all 64 score 91.7 to 103.3**, mean 96.7. The best of the run is 103.3 and the mean of the islands' best 98.1, against 126.8 ± 7.1 and 124.0 for the baseline at batch 1,000. Even seed 301 of the baseline at batch 100 had more, 105.9 and 100.4.
- **The order does not carry over.** Islands 3 and 10 are the only ones above 100 at 80,000 cycles and among the lowest against the holdout at 8,000. This is the rank correlation of step 1 (0.32 at 10,000 cycles) in the run.
- **Other designs on top, but no clear.** All 48 best of the 16 islands are scanners of 47 to 97 instructions, in 34 designs, the largest 3 of 48 on one island. No `SPL`/`MOV`/`DJN` clear came up, although step 1 found that they suit short rounds. The families on top now (Raccoon, Basilisk) took their islands between batches 100 and 978. Before them other families held those places (Leech on 11 islands, Mongoose, Sloth, Stingray and others), with stones on 4 islands and a paper on one.
- **They lose where our clears win.** Silver Basilisk II (island 10, 84 instructions, 103.3) scores 58.0 against papers, 124.6 against movers, 100.0 against scanners and 124.7 against stones (`tools/hill-kinds.mjs`). Spiky Mongoose XVI scores 53.9, 119.6, 190.3 and 199.1 (#245). Against papers and movers the two are close, and against the other half of the hill the scanner is 75 to 90 points behind. Keen Basilisk, the best.red of batch 500, scored the same way: 96.0 in all, 46.0 against papers.

Verdict. Rounds of 8,000 cycles select warriors that are 23 to 26 points below the baseline under the real rules, so no warrior of the run goes into `warriors/evolved/`. Step 3 is not run, although the designs on top differ from the baseline's, as its rule asks. It would start a run under the real rules from lists whose best scores 103 there. Against papers, which is the gap of #245, these lists have nothing the clears lack (58 against 54). The run is 4 times as fast, but that does not make up for a game whose ranks are not the hill's. Islands with rounds of their own length (the follow-up of step 3) are not taken up.

## Islands where the backbone cannot grow: `--no-spl` on the explorers (#185)

28th November 2026. Every run on the tiny hill ends with the same `SPL`/`MOV` backbone on top. #185 asks whether evolution brings anything else near 150 when that backbone cannot grow. `tiny-nospl16` is `tiny-own16` (seed 201, 16 islands with a panel of their own, 4 explorers) with `--no-spl` on its 4 explorers, islands 13 to 16. They take no migrants; the other 12 take from them. The run went to batch 2,000:

```sh
42evolve ~/42evolve.tiny-nospl16 <the options of tiny-own16> --batches 2001 --explorers 4 <16 variants>
#   islands 1 to 12, 6 times: --island-variant "" --island-variant "--screen-members 80 --screen-rounds 8"
#   islands 13 to 16, twice:  --island-variant "--no-spl" --island-variant "--screen-members 80 --screen-rounds 8 --no-spl"
node tools/run-report.mjs ~/42evolve.tiny-nospl16 ~/42evolve.tiny-own16 --at 250,500,1000,1500,2000
```

Best / mean of each group of islands against the 429 warriors of `warriors/koenigstuhl/tiny`, 100 rounds. `tiny-own16`'s explorers are normal islands:

| islands | batch 250 | 500 | 1,000 | 1,500 | 2,000 |
|---|---|---|---|---|---|
| `tiny-nospl16`, 1 to 12 | 146.6 / 144.1 | 158.0 / 155.9 | 167.4 / 165.0 | 168.8 / 166.9 | **169.5 / 167.4** |
| `tiny-nospl16`, 13 to 16 without `SPL` | 85.4 / 73.2 | 117.8 / 82.6 | 124.0 / 84.2 | 129.2 / 97.5 | 133.2 / 98.5 |
| `tiny-own16`, 1 to 12 | 148.6 / 142.6 | 152.8 / 151.8 | 159.5 / 157.0 | 160.1 / 158.3 | 161.6 / 159.7 |
| `tiny-own16`, 13 to 16 | 145.4 / 143.5 | 154.5 / 151.3 | 156.2 / 155.5 | 157.8 / 156.5 | 161.3 / 157.6 |

What the 4 islands without `SPL` evolved (the best by panel average at batch 2,000, its kind of style, and the island's best on the hill):
- **Island 13:** `DJN JMP JMP DJN DJN DJN JMP DJN …`, loops of jumps (fields). It has been at 71.1 since batch 200.
- **Island 14:** `SNE JMZ DAT MOV MOV MOV MOV JMP …`, a scanner. It has been at 124.2 since batch 1,250.
- **Island 15:** `JMP DJN DJN DJN DJN JMN SNE DJN …` (fields). It has been at 65.6 since batch 100.
- **Island 16:** `ADD MOV MOV MOV MOV DJN MOV MUL …`, a scanner. It stayed at 76.1 until batch 1,000, then reached 129.2 at 1,500 and 133.2 at 2,000.

- **Without `SPL` nothing gets near 150.** The best of the four is 133.2, and two of them stopped under 72 by batch 200. Islands 13 and 15 have loops of jumps, the kind of design that #185 started from (`SLT`/`MUL`/`DJN` loops at 55), and they stayed where they began.
- **Nothing of them stays on the other islands.** They sent 105 to 152 of the 400 migrants of each normal island, about a third. The line of best.red has 250 steps with 14 migrations, and none of its steps is on islands 13 to 16. All 12 normal islands end with `SPL SPL MOV …`.
- **The normal islands of this run ended 7.7 points above those of `tiny-own16` with the same seed.** The means were 167.4 against 159.7, and the bests 169.5 against 161.6. The lead began by batch 500, at 155.9 against 151.8. The two runs differ only in the explorers: those of `tiny-own16` send the backbone to the others, those here send weak warriors of other designs. This is one seed, and runs with the same settings differ by that much (the decision rule on #183), so it does not tell whether the explorers caused the lead.
- **Jolly Kobold XXXVI** (island 11, batch 1,641) is the best tiny warrior so far: 170.2 against the whole hill, 3.0 above Zealous Adder CXXVII, which `tiny-own16` found at batch 6,194. It is ahead against every kind, most against papers (`tools/hill-kinds.mjs --bench`, the 436 warriors of the folder):

| warrior | paper | mover | scanner | stone | other | all |
|---|---|---|---|---|---|---|
| Jolly Kobold XXXVI | **153.9** | 150.2 | 207.0 | 159.2 | 222.2 | 170.4 |
| Zealous Adder CXXVII | 136.1 | 146.8 | 203.6 | 155.3 | 217.9 | 166.4 |

**Verdict.** The restricted islands stay far below 150: they reach 66 to 133 by batch 2,000. By the rule of #185, the backbone is the best that this representation finds on the tiny hill, and the work belongs in the representation. `--no-spl` stays, since the run with it is the best tiny run so far. Only a second seed can tell whether explorers without `SPL` make the other islands better.

**Another seed** (30th November 2026). `tiny-nospl16-217` is the same command with `--seed 217`; its control is `tiny-own16-217`. The rule, set before the results: the mean of islands 1 to 12 at batch 2,000 against the control's, with explorers without `SPL` ahead on both new seeds and 4 points ahead in the mean over all three to go on to a '94 run. Being behind on one seed means the lead was noise. Against the 429 warriors of the folder, 100 rounds (`tools/run-report.mjs --at 2000 --bench`):

| seed | `tiny-own16`, islands 1 to 12 | `tiny-nospl16`, islands 1 to 12 | best of `tiny-nospl16` |
|---|---|---|---|
| 201 | 159.7 | 167.4 | 169.5 |
| 217 | 157.2 | **154.9** | 158.8 |

On seed 217 the normal islands end 2.4 points behind their control, and the 4 islands without `SPL` end at 70 to 122. That decides the rule, so the run of seed 233 was stopped at batch 803. **The lead of seed 201 was the noise of one seed:** explorers without `SPL` do not make the other islands better, and there is no '94 run of them. `--no-spl` stays as a tool to test a representation.

## Groups of islands that play each other: `--groups` (#183)

29th and 30th November 2026. A panel of hill warriors gives a fixed pressure, and runs settle on one design. With `--groups K` the 16 islands form K groups. Migration stays within a group, and part of each island's panel is the current best of the other groups, with a hall of fame of earlier ones. The runs are `tiny-own16` with `--groups 2` or `--groups 4`, to batch 2,000, against `tiny-own16` without groups on the same seed:

```sh
42evolve ~/42evolve.tiny-groups4-217 <the options of tiny-own16> --seed 217 --batches 2001 --groups 4
node tools/run-report.mjs ~/42evolve.tiny-own16-217 ~/42evolve.tiny-groups4-217 --at 2000 --bench --opponents warriors/koenigstuhl/tiny
```

The rule, set before the results: a groups run is worth it if it beats 169.5 (`tiny-nospl16`), or if the best of one group scores more against the hill's papers than Jolly Kobold XXXVI (153.9). It is not worth it if it ends below its control. In between, Martin decides. After seed 201 ended in between, he chose 2 more seeds, with the rule per seed. Best / mean of the islands at batch 2,000, against the 429 warriors of the folder, 100 rounds:

| seed | `tiny-own16` | `tiny-groups4` | `tiny-groups2` |
|---|---|---|---|
| 201 | 161.6 / 159.2 | 163.1 / 155.8 | 158.8 / 156.0 |
| 217 | 161.6 / 157.7 | **156.6 / 151.6** | |
| 233 | 160.4 / 157.2 | **155.9 / 149.9** | |

The best.red of every island against the hill by kind (`tools/hill-kinds.mjs --bench`, the 436 warriors of the folder), the range of each group of `tiny-groups4`:

| seed | group | islands | paper | all |
|---|---|---|---|---|
| 217 | 1 | 1 to 4 | 117 to 126 | 154.7 to 155.0 |
| 217 | 2 | 5 to 8 | 110 to 117 | 154.0 to 157.3 |
| 217 | 3 | 9 to 12 | 99 to 116 | 148.2 to 152.3 |
| 217 | 4 | 13 to 16 | 108 to 113 | 143.4 to 145.3 |
| 233 | 1 | 1 to 4 | 95 to 126 | 143.5 to 150.5 |
| 233 | 2 | 5 to 8 | 121 to 127 | 151.1 to 154.1 |
| 233 | 3 | 9 to 12 | 101 to 109 | 145.6 to 149.5 |
| 233 | 4 | 13 to 16 | 97 to 108 | 142.4 to 145.5 |

- **With groups, both new seeds end 4.5 to 5 points below their control,** best and mean alike. The groups differ in level: on both seeds group 4 ends 9 to 12 points below the best island. A likely cause, not measured: a group whose panel holds the warriors of a weak group learns against weak warriors.
- **Against papers they score less, not more.** The best against papers is 127.1, 27 points below Jolly Kobold XXXVI. On seed 201 Humble Kitten II reached 154.3, the only time.
- **Different designs on top, as on seed 201** (32 families among the 48 best on seed 217, against 30 without groups), but none of them is better on the hill.

**Verdict.** By the rule, groups are not worth it: on 2 of 3 seeds they end below the control, and on the third within the noise. #183 is closed, and there is no '94 run. `--groups` stays as an option.

## Tuning by moves of two things at once: `--optimize-moves` (#249)

29th November 2026. `--optimize` moves one constant at a time, and it found nothing on warriors that evolution had tuned ("The constants of a warrior"). #249 adds the moves that change two things together, `--optimize-moves fields,pairs,field-pairs`. On warriors of a few instructions this neighborhood can be searched completely. The test covers the six '94 warriors of #196 (the five best from random code and Wiry Bumblebee XX, the best of the baseline) and two tiny warriors, under the tiny rules for those. Each warrior was run once per kind of move, against a panel of 200 drawn from the folder, at 200 rounds. Afterwards `optimized.red` was benched against the whole folder:

```sh
42evolve <folder> --optimize <warrior.red> --opponents warriors/koenigstuhl/94nop --panel 200 --rounds 200 --seed 1 --threads 32 --optimize-moves <kind>
node tools/tournament.mjs warriors/koenigstuhl/94nop --rounds 100 --bench <folder>/optimized.red
```

Candidates are what the passes played (the `optimize-try` events); all are on the 20 rounds of the first stage, and those ahead of the warrior get the rest. Steps is the number of accepted steps, panel is the average against the 200 before and after, and hill is the bench against the 1,107 '94 or the 429 tiny warriors, before and after. The times are for 32 threads in the idle class:

| warrior | constants | `fields`: candidates, steps | `pairs` | `field-pairs` | panel | hill | time of `field-pairs` |
|---|---|---|---|---|---|---|---|
| Cranky Mongoose VI | 5 | 147, 0 | 270, 0 | 10,020, 0 | 147.2 | 142.7 | 7.6 min |
| Twisted Jackal II | 3 | 147, 0 | 45, 0 | 10,020, 0 | 137.5 | 139.7 | 10.7 min |
| Restless Gremlin | 4 | 184, 0 | 135, 0 | 15,945, 0 | 143.0 | 139.3 | 15.2 min |
| Rowdy Stingray | 4 | 147, 0 | 135, 0 | 10,020, 0 | 137.9 | 135.6 | 6.7 min |
| Eager Ferret II | 4 | 147, 0 | 135, 0 | 10,020, 0 | 138.8 | 135.7 | 6.7 min |
| Wiry Bumblebee XX | 6 | 147, 0 | 945, **1** | 10,020, 0 | 134.4 → 135.7 (`pairs`) | 134.5 → 134.7 | 6.8 min |
| tiny: Clever Llama MCCXLV | 6 | 295, 0 | 450, 0 | 41,928, 0 | 158.5 | 159.2 | 3.1 min |
| tiny: Furious Stoat | 4 | 184, 0 | 135, 0 | 32,002, **1** | 145.2 → 145.4 (`field-pairs`) | 145.1 → 145.1 | 2.4 min |

`fields` and `pairs` take under a quarter of a minute each, except the pass after Wiry Bumblebee's step (2.7 minutes).

- **22 of the 24 searches took no step.** Each of these warriors is a local optimum for one field, for two constants moved together and for two fields at once, as far as a panel of 200 at 200 rounds can tell.
- **The two steps are noise on the hill.** Wiry Bumblebee XX moved two constants together and gained 1.3 against the panel and 0.2 against the hill. Furious Stoat's step of two fields gained 0.2 against the panel and nothing against the hill: 145.1 before and after, with 11 more wins in 42,900 rounds.
- **The neighborhood is small.** Some 10,000 to 42,000 pairs of fields per warrior play their first 20 rounds in 2 to 15 minutes, so the search is not limited by time.

Verdict. No warrior gained 2 points, so none goes into `warriors/evolved/`, and the second step of #249 (the search inside a run, on each island's best) is not built. The gap to the hill is not in the constants or the fields of the designs we have, so it has to come from other designs (#245). The moves stay in, as the test of whether a design is tuned out: a new design that takes steps here was not done yet.

## A panel that climbs the hill: `tiny-ladder16` (#247)

29th November 2026. `--ladder` replaces a panel warrior that the list beats with a stronger hill warrior of the same kind, every 10 batches, so the panel climbs the hill with the list. `tiny-ladder16` is `tiny-own16` (seed 201) with `--ladder` at its defaults, run to batch 1,500. Best / mean of the 16 islands against the 429 warriors of `warriors/koenigstuhl/tiny`, 100 rounds:

```sh
node tools/run-report.mjs ~/42evolve.tiny-ladder16 ~/42evolve.tiny-own16 --at 250,500,750,1000,1500
```

| batch | 250 | 500 | 750 | 1,000 | 1,500 |
|---|---|---|---|---|---|
| `tiny-own16` | 148.6 / 142.8 | 154.5 / 151.6 | 157.3 / 154.7 | 159.5 / 156.6 | 160.1 / 157.9 |
| `tiny-ladder16` | 143.0 / 139.0 | 151.7 / 148.1 | 155.1 / 152.0 | 158.0 / 155.9 | 160.6 / 158.0 |

- **The ladder starts slower and is even by batch 1,500.** The island bests end between 155.4 and 160.6. best.red is Quantum Hamster XV (island 15), 161.8 at batch 1,450.
- **Other openings are on top.** Among the 48 best of 16 islands, `DAT SPL MOV MOV SPL MOV …` is on 6 islands, as fields, scanners, movers and stones. `SUB SPL MOV MOV SPL MOV …` is on 3 islands, as stones, and there are 10 designs more. `tiny-own16` had `MOV SPL MOV MOV MOV SPL …` and `SPL MOV SPL MOV …` on top. Behind the openings, all of them are the same `SPL`/`MOV` backbone.
- **The gap is where it was.** By the kind of the opponent (`tools/hill-kinds.mjs --bench`), Quantum Hamster XV scores 136.0 against papers, 139.6 against movers, 195.8 against scanners and 146.0 against stones, 159.9 in all. Jolly Kobold XXXVI (#185) scores 153.9, 150.2, 207.0 and 159.2.

**Verdict.** The panel that climbs gives the same score, with other openings on the same backbone, and no gain against papers. By #247 the '94 runs follow only if the tiny run changes the designs on top. The openings changed and the score did not, so the '94 runs are not made (Martin, 29th November 2026). `--ladder` stays in, off by default.

## Parents by what their children did: the gate of `--parents yield` (#248)

28th November 2026. `--parents yield` drew the parents by what their children did instead of by push-off value. Each member counted its evaluated children and the successes among them: a child that is still in the list after its batch and is no twin of its parent. Each of the two in a tournament drew from Beta(1 + successes, 1 + failures), and the higher draw won (Thompson sampling). The idea was that the value says how good and how different a member is, not whether its children get anywhere. On developed lists the 5 members best against the panel had 6 to 8% of the children, and only 1.6 to 2.5% of those passed the screen.

The gate was 48 independent tiny islands per arm: seeds 201, 217 and 233, 16 islands each, no migration, one variant. Each island was scored at batch 100 against the 429 warriors of `warriors/koenigstuhl/tiny`, as the best of best.red and the 3 members best against the panel. The rule: the mean must not be more than 1 point below the control's.

```sh
42evolve ~/42evolve.gate-<arm>-<seed> --opponents warriors/koenigstuhl/tiny --size 800 --cycles 8000 --processes 800 --length 20 --distance 20 \
  --islands 16 --select-after 100 --migrate 0 --island-variant "" --threads 32 --batches 101 --changes <the weights of #196> --seed <seed> [--parents yield]
node tools/run-report.mjs ~/42evolve.gate-<arm>-<seed> --at 100
```

| arm | mean | median | best | per seed (201, 217, 233) |
|---|---|---|---|---|
| control `gate-ctl-*` | 90.28 | 86.9 | 132.2 | 87.3, 96.5, 87.0 |
| `--parents yield` | 88.95 | 86.6 | 121.4 | 85.9, 88.0, 93.0 |

The arm was 1.33 below the control per island, with a standard error of 2.35, and ahead on 23 of 48 islands. By seed the difference was −1.4, −8.5 and +6.0, so most of it is noise between seeds. The gate failed by its rule, and no long run followed. `--parents yield` and `--yield-half` were removed in #271 (Martin, 29th November 2026). The success of a child stayed in, since `--changes-learn` (#251) learns from it, and that gate passed: +0.23 on the same 48 islands.

## Change weights that follow what stays: `--changes-learn` (#251)

30th November 2026. With `--changes-learn` each island sets the weights of the changes itself. Every 20 batches, over the last 100, it counts for each kind the evaluated children that had a change of that kind and the successes among them. A success is the one of `--parents yield` (#248): still in the list after its batch, and no twin of its first parent. The rate of a kind, pulled toward the mean rate while it has few children, scales its weight of `--changes`, kept between a quarter and 4 times that weight. The idea comes from the fourth comparison above: a search for a design wants the big changes, a design that is there wants the small ones.

**The gate** (the 48 islands of #248, batch 100) passed: 90.51 against the control's 90.28, +0.23 per island with a standard error of 1.65, ahead on 22 of 48.

**The long run.** `tiny-learn16` is `tiny-own16` (seed 201, 16 islands with a panel of their own, 4 explorers) with `--changes-learn` at its defaults, to batch 2,000. Best / mean of the islands against the 429 warriors of `warriors/koenigstuhl/tiny`, 100 rounds (`tools/run-report.mjs --at …`, the end with `--bench`):

| run | batch 400 | 800 | 1,200 | 1,600 | 2,000 |
|---|---|---|---|---|---|
| `tiny-own16` | 152.3 / 149.1 | 157.2 / 155.4 | 159.3 / 156.7 | 160.3 / 158.1 | 161.6 / 159.2 |
| `tiny-learn16` | 147.4 / 143.8 | 151.3 / 148.6 | 156.5 / 152.6 | 156.9 / 155.0 | **157.2 / 155.3** |

**The weights over the run**, as multiples of the weight of `--changes`: the mean over the 16 islands, with the lowest and the highest island. The first row is the share of the draws that change only fields (modes, modifiers, operands, constants, `org`); with the weights of `--changes` it is 36%:

| | batch 100 | 500 | 1,000 | 2,000 |
|---|---|---|---|---|
| share of field changes | 40% (37 to 43) | 43% (38 to 51) | 45% (37 to 52) | 43% (37 to 49) |
| `constant` | 1.42 (1.23 to 1.63) | 2.01 (1.48 to 2.48) | 1.95 (1.45 to 2.23) | 1.85 (1.27 to 2.42) |
| `a-operand` | 1.23 | 1.10 | 1.12 | 1.12 |
| `opcode` | 0.89 | 0.48 (0.27 to 0.64) | 0.55 | 0.46 (0.26 to 0.73) |
| `replace` | 0.84 | 0.52 | 0.54 | 0.48 |
| `insert` | 0.82 | 0.73 | 0.64 | 0.69 (0.45 to 1.38) |
| `delete` | 0.74 | 0.56 | 0.70 | 0.67 |
| `crossover-insert` | 0.93 | 0.96 (0.50 to 1.63) | 0.84 | 0.95 (0.58 to 1.50) |
| `org` | 0.61 | 0.58 | 0.53 | 0.65 |

- **The weights move from instruction changes to number changes by batch 500 and then stay.** `constant` doubles, `opcode` and `replace` halve. That is what a design that is there wants, as expected. 1.8 to 3% of the children count as a success.
- **The islands differ in details, not in direction.** Island 7 had `crossover-insert` at 1.35 at batch 500 and 0.63 at the end. By batch 1,600, 37 of the 48 best shared one `SPL MOV MOV MOV …` design, against 31 families among the 48 best of `tiny-own16` at the same batch. So islands with different designs could not be compared at the end.
- **The run fell behind from the start and never caught up.** At batch 100 its mean was 14 points below the control's, and it ended 4.4 below on the best and 3.9 on the mean. The learned weights tune what is there, and the run settled on one design sooner.

**Verdict** (Martin, 30th November 2026): below the control, so the weights stay fixed. There is no '94 run, and `--changes-learn` stays as an option. A success of "stayed in the list" rewards the changes that tune the design on top. A change that starts a better design rarely stays in one step (#275), so no weights learned from that signal can favour it.

## Repairing a damaged paper: `origami275-k0` to `k2` (#275)

30th November to 1st December 2026. Can evolution climb back to a paper it was knocked off by k random changes? Origami (`warriors/origami.red`, 134.9 against the 1,107; 106.4 against papers, 149.6 movers, 129.5 scanners, 147.3 stones) was damaged by `42spectrum --damage k --write` (#276): 16 copies per k, each 20 or more points below Origami against a panel of 40. Each island of a run started from its own copy: the command of the baseline (#196) with `--start origami275/k<k> --migrate 0 --seed 501`, binary 377f158, the two default island variants. Recovered: the island's best (of best.red and the 3 best by panel average) scores 132.9 or more against the 1,107 and is a paper by style. The runs followed one another as the rule needed them and stopped when a count was settled (k = 4 was dropped, k = 3 did not run).

| k | start copies against the 1,107 (median) | recovered at batch 100 | left the paper | Origami again | best island | mean of the islands' best |
|---|---|---|---|---|---|---|
| 0 | 134.9 (Origami) | 16 of 16 | 0 | | 147.6 (148.3 at batch 200) | 142.0 |
| 1 | 36.0 to 109.8 (59) | 13 of 16 | 0 | 2 | 146.9 (Iron Mole XIII) | 135.1 |
| 2 | 1.0 to 110.6 (49) | **8 of 16** | 4 (a scanner, 3 stones with a clear) | 1 | 152.3 (Unruly Bumblebee) | 121.8 |

Most start copies were no paper any more: a single change mostly breaks the copy loop or the `SPL`s, and what is left runs as an imp. Verdict: **rule 1**, the changes cross a gap of 2. Its follow-up, more changes per child, lost as a sprint (`275-more-changes`, below), and so did a damaged start against an intact one (`275-damaged`, below).

**One step or several.** The line of each recovered island's best at batch 100 back to its start copy (first parents, from the islands' `enter` events), every step benched against the 1,107 at 20 rounds (about ±3), the start copy, the largest step and the first step at the bar again at 100 rounds. "Share" is how much of the gap from the start copy to the bar the largest step closed:

| island | start copy | largest step: batch, changes | its score | share | at the bar from batch | score | Origami again |
|---|---|---|---|---|---|---|---|
| k = 1, island 1 | 46.0 | 0, `duplicate` | 46.0 to 106.3 | 69% | 70 (32 steps) | 134.3 |  |
| k = 1, island 3 | 56.0 | 1, `delete` | 85.2 to 127.2 | 55% | 3 (3 steps) | 134.9 | yes, batch 3 |
| k = 1, island 4 | 81.3 | 0, `b-operand duplicate` | 81.3 to 125.6 | 86% | 16 (10 steps) | 134.2 |  |
| k = 1, island 5 | 82.2 | 0, `crossover-insert` | 82.2 to 126.7 | 88% | 35 (9 steps) | 135.6 |  |
| k = 1, island 6 | 53.6 | 0, `delete` | 53.6 to 118.1 | 81% | 99 (38 steps) | 136.3 |  |
| k = 1, island 8 | 49.3 | 4, `crossover-insert crossover-replace` | 78.6 to 128.2 | 59% | 85 (20 steps) | 135.6 |  |
| k = 1, island 9 | 45.6 | 0, `b-operand move` | 45.6 to 103.8 | 67% | 30 (9 steps) | 139.6 |  |
| k = 1, island 10 | 109.8 | 98, `count` | 121.9 to 144.6 | 98% | 98 (25 steps) | 144.6 |  |
| k = 1, island 11 | 76.2 | 2, `b-operand duplicate modifier` | 85.2 to 125.8 | 72% | 10 (9 steps) | 137.4 |  |
| k = 1, island 12 | 89.4 | 0, `delete` | 89.4 to 134.9 | 105% | 0 (1 steps) | 134.9 | yes, batch 0 |
| k = 1, island 13 | 60.7 | 0, `crossover-replace` | 60.7 to 90.0 | 41% | 51 (28 steps) | 133.0 |  |
| k = 1, island 14 | 48.0 | 1, `opcode move` | 52.9 to 120.9 | 80% | 22 (11 steps) | 135.7 |  |
| k = 1, island 15 | 78.6 | 1, `move` | 86.6 to 126.0 | 73% | 23 (9 steps) | 136.7 |  |
| k = 2, island 3 | 91.1 | 4, `crossover-replace` | 78.0 to 102.7 | 59% | 21 (11 steps) | 133.7 |  |
| k = 2, island 5 | 51.9 | 0, `delete` | 51.9 to 134.9 | 102% | 0 (1 steps) | 134.9 | yes, batch 0 |
| k = 2, island 6 | 52.3 | 35, `a-operand` | 94.4 to 127.9 | 42% | 40 (11 steps) | 132.7 |  |
| k = 2, island 10 | 110.6 | 0, `modifier delete` | 110.6 to 127.7 | 77% | 18 (9 steps) | 133.5 |  |
| k = 2, island 11 | 73.2 | 0, `delete` | 73.2 to 131.6 | 98% | 11 (7 steps) | 133.9 |  |
| k = 2, island 13 | 30.1 | 27, `a-mode index` | 83.8 to 109.3 | 25% | 80 (27 steps) | 134.9 |  |
| k = 2, island 14 | 51.4 | 0, `delete` | 51.4 to 131.3 | 98% | 5 (4 steps) | 133.5 |  |
| k = 2, island 16 | 62.8 | 0, `crossover-insert` | 62.8 to 85.3 | 32% | 45 (26 steps) | 139.2 |  |

- **The break is mostly undone in one step, at once.** In 17 of the 21 islands one step closed more than half of the gap, in 16 of them in batch 0 to 4 (the copies of batch 0 already carry one change). Island 10 of k = 1 started at 109.8, nearly whole; its largest step, at batch 98, was tuning.
- **The last points take tuning.** After that step those 16 islands reached the bar at a median batch of 20 (0 to 99), 1 to 38 steps from the start copy.
- **Exact repair is rare.** Origami itself came back on 3 islands. In two of them a `delete` at batch 0 did it: it removed the line that the damage had inserted (k = 1, island 12), or the duplicated line that also carried the changed B-mode, so one step undid both changes (k = 2, island 5). The others recovered onto variants of the design.
- **4 islands climbed slowly** (k = 1 island 13; k = 2 islands 6, 13 and 16): the largest step closed 25 to 42% of the gap, and the bar came at batch 40 to 80 after 11 to 28 steps. Island 16 of k = 2 is Unruly Bumblebee's, and island 3 of k = 2 (59%, the bar at batch 21) is Brazen Kernel III's. The two best warriors of #275 come from islands that did not undo the damage. They built longer papers around it instead, with 41 and 42 lines.

**The warriors.** Benched by themselves against the 1,107 (100 rounds), by kind (`tools/hill-kinds.mjs --bench`):

| warrior | paper | mover | scanner | stone | other | all |
|---|---|---|---|---|---|---|
| Unruly Bumblebee (`k2`, island 16, batch 89) | 97.7 | 150.1 | 169.7 | 183.2 | 256.4 | 152.3 |
| Brazen Kernel III (`k2`, island 3, batch 59) | 97.5 | 146.8 | 165.8 | 180.9 | 255.8 | 150.2 |
| Grumpy Jellyfish (`k2`, island 3, batch 76, a descendant of Brazen Kernel III) | 97.3 | 148.8 | 173.1 | 184.6 | 256.3 | 153.1 |
| Scarlet Heron | 118.6 | 168.3 | 138.1 | 158.5 | 271.9 | 147.5 |

They score about 21 points less than Scarlet Heron against papers and 22 to 35 more against scanners and stones: another way to the same total. Unruly Bumblebee and Brazen Kernel III are their islands' best.red and are in `warriors/evolved/94nop/`; Grumpy Jellyfish, the best of the three, was only ever a member, never a best.red, so it is not there.

## A damaged start: `275-damaged` (#275)

2nd December 2026, a sprint of the lab (`experiments/275-damaged.json`): 16 islands from batch 0, `--migrate 0`, the odd ones from Origami, the even ones from the first 8 copies of `origami275/k2` (Origami with two changes, `42spectrum --damage 2`; island 2k has copy k). The question: in #275 the two best warriors came from k = 2 (152.3 and 150.2, against 148.3 from the intact start) while its islands' mean was 20 points lower, so does a damaged start give a better best island?

```sh
node tools/lab.mjs verdict 275-damaged
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 275-damaged-511 | 25 | origami | 8 | 137.1 | 1.5 | 138.9 (Rowdy Cobra V, island 11) |  |  |  |
| 275-damaged-511 | 25 | k2 | 8 | 111.1 | 25.3 | 139.9 (Salty Basilisk, island 12) | −26.0 | 8.95 | −2.91 |

The sprint stopped at batch 25 by its rule (every arm at z ≤ −2), after 2.9 hours; seed 512 did not run.

**Each copy does what it did in #275.** The same 8 copies, on this sprint at batch 25 and in `origami275-k2` at batch 100 (`tools/run-report.mjs`), with the kind of the island's best:

| copy | `275-damaged-511`, batch 25 | `origami275-k2`, batch 100 |
|---|---|---|
| 1 | 89.4, scanner | 124.8, paper |
| 2 | 85.7, scanner | 99.6, paper |
| 3 | 134.5, paper | 151.0, paper |
| 4 | 92.5, paper | 92.7, paper |
| 5 | 134.9, paper | 140.1, paper |
| 6 | **139.9**, paper | 139.3, paper |
| 7 | 83.4, stone | 96.4, scanner |
| 8 | 128.4, paper | 128.4, paper |

Copies 3, 5 and 6 recover on both seeds, copies 1, 2, 4 and 7 on neither. Every intact island was at 134.5 to 138.9. The best damaged island (copy 6) was 1.0 above the best intact one at batch 25, which is inside the noise. In #275 the best damaged islands passed the intact ones only at batches 59 and 89, later than a sprint goes.

**The best warrior by the kind of its opponents** (`tools/tournament.mjs --bench`, then `tools/hill-kinds.mjs --bench`, points per 100 rounds against the 1,107):

| warrior | paper | mover | scanner | stone | other | all |
|---|---|---|---|---|---|---|
| Salty Basilisk (copy 6, batch 25) | 112.6 | 162.2 | 130.9 | 149.8 | 267.6 | 140.3 |
| Origami | 106.4 | 149.6 | 129.5 | 147.3 | 246.2 | 134.9 |
| Iron Mole XIII (`origami275-k1`) | 116.7 | 159.5 | 135.5 | 164.4 | 271.7 | 146.9 |

**Verdict: drop.** A start with two changes cost 26 points of mean, and whether an island recovered depended on the copy, not on the seed: 4 of the 8 copies were lost on both seeds. The damaged arm of #281's step 2 waited for this sprint.

## `shared-target` and `random-loop` from Origami: `172-target-loop` (#172, #201)

2nd December 2026, a sprint of the lab (`experiments/172-target-loop.json`): 24 islands from Origami, `--migrate 0`, to batch 50, three arms as island variants (island i has arm (i − 1) mod 3). The arms add `shared-target=40` (#172) or `random-loop=30` (#201) to the weights of the baseline.

```sh
node tools/lab.mjs verdict 172-target-loop
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 172-target-loop-521 | 25 | control | 8 | 137.0 | 2.2 | 139.9 (Merry Drone, island 13) |  |  |  |
| 172-target-loop-521 | 25 | shared-target | 8 | 138.3 | 4.0 | 146.7 (Plucky Wasp II, island 23) | +1.4 | 1.60 | +0.85 |
| 172-target-loop-521 | 25 | random-loop | 8 | 136.2 | 2.3 | 139.6 (Crispy Worm III, island 3) | −0.7 | 1.12 | −0.64 |
| 172-target-loop-521 | 50 | control | 8 | 138.8 | 3.0 | 142.6 (Electric Cobra IV, island 1) |  |  |  |
| 172-target-loop-521 | 50 | shared-target | 8 | 139.9 | 3.6 | 146.4 (best.red, island 23) | +1.1 | 1.65 | +0.68 |
| 172-target-loop-521 | 50 | random-loop | 8 | 137.5 | 2.0 | 140.5 (Yawning Griffin III, island 18) | −1.2 | 1.27 | −0.97 |

The 24 islands ran 5.5 hours, so the second seed (522) does not fit into the 8 hours of an experiment: the verdict is `budget`, with `random-loop` dropped and `shared-target` open.

- **The lead of `shared-target` is one island.** Island 23 has 146.4 at batch 50; the other 7 islands of the arm average 138.9, as the control's 138.8. The line of best.red (Plucky Wasp II, island 23) has a `shared-target` step at batch 15, next to `count`, `b-operand`, `expression` and `insert`.
- **Every island stayed a paper**: all 72 warriors of the islands' top 3 are papers, Origami's `SPL SPL SPL SPL MOV MOV MOV JMP DAT` among them on 7 of the 24 islands, most others with a fourth `MOV`, a `JMN` for the `JMP` or a line in front.
- **The best warrior by the kind of its opponents** (`tools/tournament.mjs --bench`, then `tools/hill-kinds.mjs --bench`, points per 100 rounds against the 1,107):

| warrior | paper | mover | scanner | stone | other | all |
|---|---|---|---|---|---|---|
| Plucky Wasp II (`shared-target`, island 23, batch 25) | 120.2 | 168.4 | 133.3 | 155.9 | 270.4 | 146.1 |
| Origami | 106.4 | 149.6 | 129.5 | 147.3 | 246.2 | 134.9 |
| Iron Mole XIII (`origami275-k1`) | 116.7 | 159.5 | 135.5 | 164.4 | 271.7 | 146.9 |

Plucky Wasp II has more points against papers than Iron Mole XIII (120.2 against 116.7) and 8.5 fewer against stones.

**Verdict: `random-loop` drop, `shared-target` budget.** `random-loop` was behind at both scores, so it stays at weight 0 for runs from a warrior; whether it helps a run from random code to find a loop is the open part of #201. For `shared-target` the rule asks for a second sprint, which needs more than the 8 hours: that waits for Martin on #172. Martin's decision (2nd December 2026): no second sprint, `shared-target` is dropped and stays at weight 0. Its lead was island 23 alone (the other 7 islands of the arm 138.9, the control 138.8), and a second sprint would have had to bring about +3.9.

## Dead code in the members (#279, step 1)

2nd December 2026. #279 proposed to trim the code of members that never runs (`--trim`), or to aim the changes at live lines, once a measurement showed that members carry much of it. Its rule 1, set before: a median of under 20% dead lines on '94 stops it. The measurement stops it.

The measurement: the 3 best by panel average of each island (the `values` event of the batch), 48 warriors per row. Each plays one round against each of 20 warriors of its run's folder (evenly spaced by file name), with the watch. A line is used in a round when the warrior's own code executes it in its place (before anything stored over it), points at it with an operand (the A and B pointer of the trace, and the pointer cell of an indirect operand), or when the warrior executes a copy of it. "Never" is the definition of #279: no round uses the line. It is too strict: in Looping Mammoth X (`origami275-k0`, island 7), only 12 of the 32 lines that `ORG 32` skips are never used; the other 20 are used in 1 to 3 of the 20 rounds, against 6 of the opponents, when a process strays there. With all 32 replaced by `DAT 0, 0` it scores 146.8 against 146.0 (#279). So the table also has "at most 2": lines used in at most 2 of the 20 rounds.

| run, batch | warriors | lines, median (range) | dead "never": median / 90th percentile / warriors with any | "at most 2": median / 90th percentile / with any | "at most 2", of all lines | islands with a top-3 warrior 20% dead or more |
|---|---|---|---|---|---|---|
| `origami275-k0`, batch 100 | 48 | 13 (9 to 43) | 0% / 28% / 11 | 7% / 67% / 28 | 31% | 7 |
| `origami275-k0`, batch 200 | 48 | 14 (9 to 76) | 0% / 38% / 18 | 8% / 71% / 28 | 38% | 6 |
| `94-own16` (seed 301), batch 1,000 | 48 | 5 (4 to 6) | 0% / 0% / 0 | 0% / 0% / 3 | 1% | 0 |
| `94-base-302`, batch 1,000 | 48 | 4 (4 to 75) | 0% / 0% / 0 | 0% / 0% / 3 | 11% | 1 |
| `94-base-303`, batch 999 | 48 | 6 (2 to 95) | 0% / 0% / 0 | 0% / 0% / 1 | 0% | 0 |
| `94-base-304`, batch 999 | 48 | 82 (44 to 100) | 0% / 2% / 14 | 9% / 38% / 36 | 16% | 7 |
| `tiny-own16`, batch 2,000 | 48 | 20 (18 to 20) | 0% / 0% / 1 | 0% / 0% / 5 | 1% | 0 |

- **The median warrior has no dead code, or under a tenth.** On '94 the median is 0% by the strict definition everywhere and 7 to 9% by the loose one; rule 1 says stop.
- **The dead code sits on a few islands.** In `origami275-k0` 6 or 7 of the 16 islands have a top-3 warrior with 20% or more, and those are long: island 10's three best at batch 200 have 76 lines, 60 of them used in at most 2 rounds (Recursive Troll III). Of all lines of the 48 warriors that is a third. The runs from random code have short warriors (a median of 4 to 6 lines on seeds 301 to 303) without dead code; seed 304's are 82 lines in the median, 9% dead.
- **The tiny hill has none**: 20 lines is the limit there, and its warriors are 18 to 20 lines long with 1% of the lines dead.
- **Removing it costs nothing; keeping it costs a little.** 20 of the 47 different warriors of `origami275-k0` with dead lines ("at most 2"), those with the most first, from 8 islands, 3 to 60 dead lines each, with those lines replaced by `DAT 0, 0`, against the 1,107 warriors of `warriors/koenigstuhl/94nop`, 100 rounds (`tools/tournament.mjs --bench`): all 20 score more, by 0.1 to 1.2 points, 0.77 in the mean (Looping Mammoth X 146.0 to 146.8, Recursive Troll III 147.7 to 148.3, Pixelated Python XXV 142.0 to 143.2). So the loose definition finds no line the warrior needs. Empty cells are what a scanner passes over, so the dead lines were probably a little more target, not a decoy.

Verdict: **stop** (rule 1). `--trim` and changes on live lines are not built; `--parsimony` (#172), which was to join that sprint, stays off by default.

## Changes per child: `275-more-changes` (#275)

2nd December 2026, a sprint of the lab (`experiments/275-more-changes.json`): 16 islands from Origami, `--migrate 0`, to batch 50, `--more-changes 50` (#289) on the even islands against the default 35 on the odd ones. Rule 1 of #275 named it: 8 of the 16 islands of `origami275-k2` recovered from two changes, so the number of changes per child might be a lever. With 35, 65% of the children get one change, 23% two and 12% three or more; with 50 it is 50%, 25% and 25%.

```sh
node tools/lab.mjs verdict 275-more-changes
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 275-more-changes-531 | 25 | control | 8 | 139.8 | 4.7 | 146.8 (Scarlet Heron, island 15) |  |  |  |
| 275-more-changes-531 | 25 | more50 | 8 | 137.6 | 3.7 | 143.5 (Savage Wasp II, island 2) | −2.2 | 2.10 | −1.04 |
| 275-more-changes-531 | 50 | control | 8 | 139.1 | 4.1 | 146.2 (Fearless Heron VIII, island 15) |  |  |  |
| 275-more-changes-531 | 50 | more50 | 8 | 139.1 | 4.5 | 144.7 (Jittery Lemur III, island 16) | +0.0 | 2.17 | +0.02 |
| 275-more-changes-532 | 25 | control | 8 | 138.5 | 4.4 | 145.5 (Plucky Narwhal III, island 13) |  |  |  |
| 275-more-changes-532 | 25 | more50 | 8 | 139.1 | 4.4 | 146.2 (Brazen Kraken III, island 6) | +0.5 | 2.21 | +0.24 |
| 275-more-changes-532 | 50 | control | 8 | 140.2 | 4.0 | 146.2 (Wandering Narwhal II, island 13) |  |  |  |
| 275-more-changes-532 | 50 | more50 | 8 | 140.7 | 4.4 | 145.0 (best.red, island 6) | +0.5 | 2.10 | +0.25 |

Both seeds ran to batch 50, 7.4 hours together; the two sprints give +0.3 ± 1.5 (z = +0.19).

- **Children with more changes rarely pass the screen.** Of the children that entered an island's list after batch 0 (`enter` events, 6,400 per arm and seed), with one, two, and three or more changes:

  | seed | control (35) | more50 (50) |
  |---|---|---|
  | 531 | 86.2%, 11.6%, 2.1% | 78.6%, 16.8%, 4.6% |
  | 532 | 86.5%, 11.4%, 2.1% | 77.0%, 17.4%, 5.6% |

  Drawn are 65/23/12 and 50/25/25. Children with three or more changes are a fifth as common among those that enter as among those drawn, so most of what 50 adds goes to children that fail the screen.
- **Every island stayed a paper.** All 96 warriors of the islands' top 3 are papers, the most common design Origami's own `SPL SPL SPL SPL MOV MOV MOV JMP DAT` (5 on 3 islands in seed 531, 10 on 6 islands in seed 532), next to one with a fourth `MOV` and one with `JMN` for the `JMP`. The longest line of a best.red, Wandering Narwhal II (seed 532, control), took 21 steps to 77 lines, 6 of them `duplicate`.
- **The best warrior by the kind of its opponents** (`tools/tournament.mjs --bench`, then `tools/hill-kinds.mjs --bench`, points per 100 rounds against the 1,107):

| warrior | paper | mover | scanner | stone | other | all |
|---|---|---|---|---|---|---|
| Scarlet Heron (control, island 15, batch 25) | 118.6 | 168.3 | 138.1 | 158.5 | 271.8 | 147.5 |
| Origami | 106.4 | 149.6 | 129.5 | 147.3 | 246.2 | 134.9 |
| Iron Mole XIII (`origami275-k1`) | 116.7 | 159.5 | 135.5 | 164.4 | 271.7 | 146.9 |

Scarlet Heron is Origami with a fourth `MOV` and other constants, 10 lines, found at batch 18 of a control island. At 147.5 it passes Iron Mole XIII (146.9) and is now the best of `warriors/evolved/94nop/` by the whole hill; it gains against papers, movers and scanners and loses 5.9 against stones.

**Verdict: drop.** One more change with 50% instead of 35% moved the mean by +0.3 ± 1.5. `--more-changes` stays at 35 by default.

## Plain islands from random code: `290-plain-tiny` (#290)

2nd December 2026, a `tiny500` experiment of the lab (`experiments/290-plain-tiny.json`): from random code on the tiny hill, 16 islands, `--island-panels own --migrate 5 --migrate-to random`, to batch 500. The arm `plain` gives all 16 islands the plain variant (`--island-variant ""`); the control has the default two, the even islands screening against 80 members (`--screen-members 80 --screen-rounds 8`). From Origami that variant lost twice, and runs with `--start` have been plain by default since #294; this asks the same from random code. The control of seed 201 was played again on 37a09ce, those of seeds 217 and 233 are `tiny-own16-217` and `tiny-own16-233`.

```sh
node tools/lab.mjs verdict 290-plain-tiny
```

The rows of the scores of the rule (the reused controls go on to batch 2,000):

| run | batch | arm | tries | mean | std. dev. | best | minus control |
|---|---|---|---|---|---|---|---|
| seed 201 | 250 | control | 16 | 145.7 | 2.4 | 150.0 (Jittery Golem II, island 16) |  |
| seed 201 | 250 | plain | 16 | 138.6 | 1.5 | 140.4 (Quirky Pangolin, island 10) | −7.1 |
| seed 201 | 500 | control | 16 | 153.5 | 2.0 | 156.2 (best.red, island 11) |  |
| seed 201 | 500 | plain | 16 | 147.9 | 2.3 | 152.5 (Fearless Cobra XIX, island 16) | −5.6 |
| seed 217 | 250 | control | 16 | 132.1 | 6.9 | 142.0 (Unruly Drone III, island 13) |  |
| seed 217 | 250 | plain | 16 | 138.6 | 6.2 | 143.7 (best.red, island 1) | +6.4 |
| seed 217 | 500 | control | 16 | 148.1 | 3.2 | 152.1 (Icy Drone XXXV, island 5) |  |
| seed 217 | 500 | plain | 16 | 146.6 | 2.3 | 150.0 (Rusty Wasp XXXIX, island 5) | −1.5 |
| seed 233 | 250 | control | 16 | 138.6 | 2.5 | 144.4 (Golden Golem XII, island 11) |  |
| seed 233 | 250 | plain | 16 | 134.7 | 3.0 | 138.8 (Wiry Wasp XIX, island 9) | −3.8 |
| seed 233 | 500 | control | 16 | 150.7 | 3.4 | 153.0 (Glitchy Golem VI, island 4) |  |
| seed 233 | 500 | plain | 16 | 148.9 | 5.4 | 153.8 (Stubborn Wasp LV, island 6) | −1.9 |

`plain` against `control` at batch 500, 3 seeds: −3.0 ± 1.33, z = −2.26, ahead on none. 4.3 hours.

- **The screened islands help their neighbours.** Inside a control run, the plain islands (odd) and the screened ones (even) end close at batch 500: 153.8 and 153.2 (seed 201), 147.6 and 148.5 (217), 149.6 and 151.8 (233). The plain islands of a mixed run average 150.3, those of an all-plain run 147.8. So the variant does not win by its own islands' scores; with `--migrate 5 --migrate-to random` what the screened islands find reaches the others.
- **Both arms found the same design.** The top 3 of every island of seed 201 (both arms) and of seed 217's `plain` open with `SPL SPL` and fill the rest of the 20 lines with `MOV` through `<` and `{` operands, whatever kind `tools/style.js` gives them (scanner, stone, paper, mover). In seed 233's `plain` most islands put two to four lines (`ADD`, `SNE`, `JMZ`, `NOP`, ...) in front of the same block. No arm reached another design.
- **The best warrior** is the control's best.red of seed 201, Clever Scorpion VIII (island 11, batch 500), 154.9 against the 429 benched by itself; the best of `warriors/evolved/tiny/`, Jolly Kobold XXXVI, has 170.7, so it is not added. By the kind of its opponents (`tools/tournament.mjs --bench`, then `tools/hill-kinds.mjs --bench`, points per 100 rounds):

| warrior | paper (10) | mover (166) | scanner (80) | stone (133) | other | all |
|---|---|---|---|---|---|---|
| Clever Scorpion VIII (control, seed 201) | 125.3 | 131.1 | 192.4 | 144.4 | 216.8 | 154.5 |
| Stubborn Wasp LV (`plain`, seed 233) | 127.1 | 132.0 | 189.0 | 138.9 | 212.9 | 152.2 |
| Jolly Kobold XXXVI (`tiny-nospl16`) | 153.9 | 150.2 | 207.0 | 159.2 | 222.2 | 170.4 |

Against Jolly Kobold XXXVI the gap is largest against movers (−19.1 on 166 of the 429, 7.4 points of the total), then stones (−14.8 on 133, 4.6 points).

**Verdict: drop.** Runs from random code keep both variants by default; runs with `--start` stay plain (#294).

## A random loop from random code: `201-loop-tiny` (#201)

2nd December 2026, a `tiny500` experiment of the lab (`experiments/201-loop-tiny.json`): from random code on the tiny hill, 16 islands with the default two variants, `--island-panels own --migrate 5 --migrate-to random`, to batch 500. The arm `random-loop` adds `random-loop=30` to the weights of the changes. The sprint from Origami (`172-target-loop`) had dropped it, but a paper already has its loop; this asks whether it helps a run that has none yet. The controls are reused: `290-plain-tiny-control-201` (played on 37a09ce), `tiny-own16-217` and `tiny-own16-233`.

```sh
node tools/lab.mjs verdict 201-loop-tiny
```

The rows of the scores of the rule (the reused controls go on to batch 2,000):

| run | batch | arm | tries | mean | std. dev. | best | minus control |
|---|---|---|---|---|---|---|---|
| seed 201 | 250 | control | 16 | 145.7 | 2.4 | 150.0 (Jittery Golem II, island 16) |  |
| seed 201 | 250 | random-loop | 16 | 145.4 | 1.4 | 148.5 (Unstable Kernel II, island 15) | −0.3 |
| seed 201 | 500 | control | 16 | 153.5 | 2.0 | 156.2 (best.red, island 11) |  |
| seed 201 | 500 | random-loop | 16 | 149.8 | 2.0 | 152.5 (Crispy Kernel XXI, island 1) | −3.7 |
| seed 217 | 250 | control | 16 | 132.1 | 6.9 | 142.0 (Unruly Drone III, island 13) |  |
| seed 217 | 250 | random-loop | 16 | 138.6 | 1.1 | 139.8 (Fuzzy Wasp, island 8) | +6.5 |
| seed 217 | 500 | control | 16 | 148.1 | 3.2 | 152.1 (Icy Drone XXXV, island 5) |  |
| seed 217 | 500 | random-loop | 16 | 147.6 | 1.8 | 150.0 (best.red, island 1) | −0.5 |
| seed 233 | 250 | control | 16 | 138.6 | 2.5 | 144.4 (Golden Golem XII, island 11) |  |
| seed 233 | 250 | random-loop | 16 | 139.3 | 4.3 | 145.4 (Frantic Jackal VIII, island 7) | +0.8 |
| seed 233 | 500 | control | 16 | 150.7 | 3.4 | 153.0 (Glitchy Golem VI, island 4) |  |
| seed 233 | 500 | random-loop | 16 | 150.8 | 1.0 | 152.4 (best.red, island 1) | +0.0 |

`random-loop` against `control` at batch 500, 3 seeds: −1.4 ± 1.16, z = −1.19, ahead on 1 of 3. 3.0 hours.

- **The change is on every best line, but rarely.** The lines of the three best.red have 1 `random-loop` step of 110 (seed 201), 2 of 151 (217, both before batch 21) and 3 of 127 (233, the last at batch 73); a-operand and b-operand have 24 to 28 each.
- **No new design.** The top 3 of every island are the design of the controls and of `290-plain-tiny`: `SPL` or `SPL SPL`, then `MOV` through `<`, `{`, `>` and `}` operands to the 20 lines (`run-report`'s "Designs on top"). The best.red of seeds 201 and 217 end with a jump back to the top of that block (`JMP $-18`, `SPL $-13`), which the controls' best.red lack, and score no more for it.
- **The best warrior of the arm** is Crispy Kernel XXI (seed 201, island 1, batch 500), 151.2 against the 429 benched by itself; the best of `warriors/evolved/tiny/`, Jolly Kobold XXXVI, has 170.7, so it is not added. By the kind of its opponents, next to the experiment's best, the control's Clever Scorpion VIII (`290-plain-tiny`):

| warrior | paper (10) | mover (166) | scanner (80) | stone (133) | other (47) | all |
|---|---|---|---|---|---|---|
| Clever Scorpion VIII (control, seed 201) | 125.3 | 131.1 | 192.4 | 144.4 | 216.8 | 154.5 |
| Crispy Kernel XXI (`random-loop`, seed 201) | 116.6 | 129.9 | 180.2 | 146.0 | 199.6 | 151.2 |

It loses its points against scanners (−12.2 on 80) and the rest (−17.2 on 47); against movers and stones it is level.

**Verdict: drop.** `random-loop` stays off by default; with the sprint from Origami (−1.2 ± 1.3) it lost from a warrior and from random code.

## All islands screened from random code: `297-screen-tiny` (#297)

3rd December 2026, a `tiny500` experiment of the lab (`experiments/297-screen-tiny.json`): from random code on the tiny hill, 16 islands, `--island-panels own --migrate 5 --migrate-to random`, to batch 500. The arm `screen` screens all 16 islands against 80 members (`--island-variant "--screen-members 80 --screen-rounds 8"`); the control has the default two variants, the odd islands plain and the even ones screened. In the controls of `290-plain-tiny` the plain islands of the mix scored about 2.5 points more than those of all-plain runs, so the screened islands seemed to help the others through migration. The controls are reused: `290-plain-tiny-control-201` (played on 37a09ce), `tiny-own16-217` and `tiny-own16-233`.

```sh
node tools/lab.mjs verdict 297-screen-tiny
```

The rows of the scores of the rule (the reused controls go on to batch 2,000):

| run | batch | arm | tries | mean | std. dev. | best | minus control |
|---|---|---|---|---|---|---|---|
| seed 201 | 250 | control | 16 | 145.7 | 2.4 | 150.0 (Jittery Golem II, island 16) |  |
| seed 201 | 250 | screen | 16 | 130.6 | 2.9 | 136.2 (Zany Panther, island 16) | −15.0 |
| seed 201 | 500 | control | 16 | 153.5 | 2.0 | 156.2 (best.red, island 11) |  |
| seed 201 | 500 | screen | 16 | 134.3 | 2.9 | 137.0 (Lazy Sloth III, island 4) | −19.2 |
| seed 217 | 250 | control | 16 | 132.1 | 6.9 | 142.0 (Unruly Drone III, island 13) |  |
| seed 217 | 250 | screen | 16 | 145.2 | 1.9 | 147.0 (Feral Scanner, island 5) | +13.1 |
| seed 217 | 500 | control | 16 | 148.1 | 3.2 | 152.1 (Icy Drone XXXV, island 5) |  |
| seed 217 | 500 | screen | 16 | 151.9 | 1.7 | 154.1 (Molten Minotaur, island 13) | +3.9 |
| seed 233 | 250 | control | 16 | 138.6 | 2.5 | 144.4 (Golden Golem XII, island 11) |  |
| seed 233 | 250 | screen | 16 | 131.7 | 3.7 | 135.1 (Bouncy Heron, island 7) | −6.9 |
| seed 233 | 500 | control | 16 | 150.7 | 3.4 | 153.0 (Glitchy Golem VI, island 4) |  |
| seed 233 | 500 | screen | 16 | 136.0 | 3.9 | 141.3 (best.red, island 15) | −14.7 |

`screen` against `control` at batch 500, 3 seeds: −10.0 ± 7.05, z = −1.42, ahead on 1 of 3. 2.7 hours.

- **Two seeds stalled, one did not.** The runs of seeds 201 and 233 gained only 3.7 and 4.3 points from batch 250 to 500; their best member against the panel had 114.0 and 117.0 at batch 500, the controls' 134.0 and 133.8. Seed 217 went the other way: ahead at both batches, and the best island mean of the six runs.
- **The stalled runs kept changing their top.** 45 and 35 of the 48 warriors on top of the islands belong to different families (the controls: 29, 27 and 24), and seed 233's leaders are of 5 kinds. Seed 217 settled on one design: 41 of the 48 are the same `SPL SPL` then `MOV` scanner on 14 islands, 44 families but one kind (`run-report`'s "Designs on top").
- **The best warrior of the arm** is Molten Minotaur (seed 217, island 13, batch 500), 153.0 against the 429 benched by itself; Jolly Kobold XXXVI, the best of `warriors/evolved/tiny/`, has 170.7, so it is not added. By the kind of its opponents, next to the control's Clever Scorpion VIII (`290-plain-tiny`, 154.9 by itself) (`tools/tournament.mjs --bench` with the tiny rules, then `tools/hill-kinds.mjs --bench`, points per 100 rounds):

| warrior | paper (10) | mover (166) | scanner (80) | stone (133) | other (47) | all |
|---|---|---|---|---|---|---|
| Clever Scorpion VIII (control, seed 201) | 125.3 | 131.1 | 192.4 | 144.4 | 216.8 | 154.5 |
| Molten Minotaur (`screen`, seed 217) | 112.8 | 122.1 | 188.2 | 154.5 | 212.7 | 152.7 |

It is ahead against stones (+10.1 on 133, 3.1 points of the total) and behind against movers (−9.0 on 166, 3.4 points); against the rest it is a little behind.

**Verdict: drop.** Runs from random code keep the default mix. With `290-plain-tiny` (all plain: −3.0 ± 1.33) neither half alone beat the mix, though all-screened missed z ≤ −2, the mark the issue set for saying so.

## Seeds of our own with two parts (#281, step 1)

3rd December 2026. #281 proposed to write seeds with the structure of the hill's best kinds (a paper with imps, a paper with a stone, a quick scan in front of a paper, a stone with imps) and let the evolver tune them. Its rule 1, set before: a seed below 120 against the 1,107 or below 110 against papers is rewritten once, and dropped when it is still below. All four are dropped.

The seeds are Origami (`warriors/origami.red`) with a second part, written from the ICWS'94 draft and our own warriors (Lantern's stone, Seeker's scan); the sources are in the comment on #281. Points per 100 rounds against the 1,107 of `warriors/koenigstuhl/94nop` (`tools/tournament.mjs --bench`, `tools/hill-kinds.mjs --bench`), the rewrite:

| seed | second part | first version | rewrite | paper | mover | scanner | stone |
|---|---|---|---|---|---|---|---|
| Origami | none | | 134.9 | 106.4 | 149.6 | 129.5 | 147.3 |
| Pinwheel | an imp ring of 7, step 1143 | 128.2 | 132.6 | 104.4 | 149.0 | 126.7 | 143.9 |
| Paperweight | a stone, `DAT` bombs with step 3364 | 130.4 | 133.7 | 105.4 | 149.3 | 127.7 | 146.1 |
| Lookout | Seeker's scan for 100 steps, then the paper | 131.4 | 132.5 | 98.6 | 142.8 | 138.6 | 145.9 |
| Millstone | a stone and an imp ring, no paper | 72.1 | 79.3 | 53.7 | 89.0 | 78.7 | 91.7 |
| Pinwheel's lines, the ring never started | | | 132.9 | 105.2 | 148.6 | 125.9 | 145.0 |

- **No second part adds points; the lines cost them.** Pinwheel with its ring scores 132.6, with the same lines and the ring never started 132.9: the ring itself is worth nothing measurable, its 15 lines cost 2 points. The first versions had the second part behind the paper and lost 1 to 5 points more (the ring's lines behind the paper, never started: 127.9; in front: 132.9), likely because Origami's copies then carry those lines in place of empty cells.
- **The quick scan trades papers for scanners**: +9.1 against scanners, −7.8 against papers, as the paper starts about 400 cycles later.
- **Origami's bomb is an anti-imp bomb**: `DAT >2667, >5334` decrements cells 2667 apart, the step of a ring of 3. Pinwheel's first ring had that step; the rewrite uses 7 points of 1143.
- **A ring of 7 needs its processes in order**: eight processes in lockstep (`SPL 1` three times) take the next entry of a table of jumps (`JMP >tp`), so the seven imps take their first step in one round.
- **The bar of 110 against papers is above Origami's own 106.4.** A seed built on Origami's paper cannot pass rule 1 without a part that wins against papers; none of these does.

Verdict: **all four dropped** (rule 1). No sprint is run for them.

**A part that wins against papers: Sickle** (`warriors/sickle.red`, 3rd December 2026). The four seeds left one open way: a second part that beats papers rather than tying them. The textbook counter to a paper is a scanner whose bombs stall it, so Sickle compares two cells 4000 apart on a grid of 20 cells, lays `SPL 0` on 13 cells at each pair that differs, and after one lap fills the core with `SPL 0` and then clears it with `DAT` again and again. Written from the draft and Seeker, about 60 variants benched alone (each a few seconds):

| warrior | paper | mover | scanner | stone | all |
|---|---|---|---|---|---|
| Sickle | 85.5 | 113.5 | 132.1 | 124.3 | 114.7 |
| Origami | 106.4 | 149.6 | 129.5 | 147.3 | 134.9 |
| Seeker | 4.1 | 31.4 | 103.6 | 81.1 | 55.3 |

- **The scan is where the points are.** The same code with a lap of 1 step scores 61.9, of 50 steps 84.2, of 199 (one lap of the grid) 113.5. Two laps on a grid of 40 cells, which needs 8 more lines, score 106.7; four laps 105.3.
- **The carpet comes next**: 1 cell per pair 82.5, 3 cells 96.8, 8 cells 111.0, 12 or 13 cells 113.5 to 113.9. The scan step does not matter (3260, 3140, 2980, 1820, 2220: within a point).
- **The grid keeps the scan off its own code.** Its only point inside the code is its start, which the scan reaches only at step 400. The first version counted only the steps without a find, so a scan with many finds ran past the end of its lap and stalled itself (52.9).
- **Against papers it is still 21 points below Origami.** Sickle is twice Seeker, and 3 points ahead of Origami against scanners, but a scanner that stalls papers one pair at a time does not outrun a paper that copies itself. It does not pass rule 1 (114.7 overall, 85.5 against papers), so it is no seed for a sprint either; it is a sample warrior.

With that, step 1 has no candidate left. Step 4, a change that takes a block from a warrior of another kind, would search for the combination the hand-written seeds did not find.

## Islands with a panel of papers: `184-paper-panel` (#184)

3rd December 2026, a sprint of the lab (`experiments/184-paper-panel.json`): 16 islands from Scarlet Heron, `--island-panels kinds --migrate 0`, to batch 50. The even islands have `--panel-kind paper` (#302): their panel is the 30 strongest papers of the pick's sample, all among its 62 strongest. The odd islands have the mixed panel `--island-panels own` gives them. #184 asks whether a panel of one kind pushes an island toward a counter to that kind.

```sh
node tools/lab.mjs verdict 184-paper-panel
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 184-paper-panel-561 | 25 | mixed | 8 | 146.6 | 1.1 | 148.0 (Vengeful Otter III, island 1) |  |  |  |
| 184-paper-panel-561 | 25 | paper | 8 | 146.8 | 1.0 | 148.6 (Bouncy Otter VI, island 16) | +0.1 | 0.52 | +0.26 |
| 184-paper-panel-561 | 50 | mixed | 8 | 146.1 | 2.5 | 148.0 (Brazen Mole VI, island 5) |  |  |  |
| 184-paper-panel-561 | 50 | paper | 8 | 146.2 | 2.2 | 148.8 (Thorny Otter VII, island 16) | +0.1 | 1.17 | +0.08 |
| 184-paper-panel-562 | 25 | mixed | 8 | 147.0 | 0.6 | 147.7 (Undying Raccoon II, island 1) |  |  |  |
| 184-paper-panel-562 | 25 | paper | 8 | 146.1 | 3.0 | 148.6 (Plucky Crab II, island 16) | −0.9 | 1.08 | −0.84 |
| 184-paper-panel-562 | 50 | mixed | 8 | 147.2 | 0.9 | 148.8 (Thorny Vulture IV, island 3) |  |  |  |
| 184-paper-panel-562 | 50 | paper | 8 | 147.0 | 2.1 | 150.3 (Lucky Werewolf V, island 12) | −0.2 | 0.80 | −0.25 |

Both seeds ran to batch 50, 7.3 hours together; the two sprints give −0.1 ± 0.71 (z = −0.07).

- **The tuning moved, the total did not.** The `best.red` of all 32 islands against the 1,107 (`tools/tournament.mjs --bench`, then `tools/hill-kinds.mjs --bench`), the mean of each arm by the kind of the opponent, 16 warriors each:

  | arm | paper | mover | scanner | stone | other | all |
  |---|---|---|---|---|---|---|
  | mixed | 117.6 | 166.9 | 137.2 | 157.8 | 269.7 | 146.4 |
  | paper | 122.3 | 173.0 | 130.9 | 154.0 | 273.4 | 146.4 |
  | paper − mixed | +4.7 ± 1.1 | +6.1 ± 1.0 | −6.3 ± 1.7 | −3.7 ± 1.2 | +3.7 ± 0.8 | −0.0 ± 0.7 |

  The papers of the panel bought points against papers and movers, paid for with almost as many against scanners and stones. As with `--nemesis-every`, a panel of one kind changed the tuning against that kind and not the structure.
- **Every island stayed a paper.** All 96 warriors of the islands' top 3 are papers in both seeds, most of them Scarlet Heron's `SPL SPL SPL SPL MOV MOV MOV MOV JMP DAT` with a few more lines. No island of either arm found a scan or a stone.
- **The best warrior by the kind of its opponents**, Lucky Werewolf V (seed 562, paper arm, island 12, batch 50) benched by itself, next to the best island of the mixed arm:

| warrior | paper | mover | scanner | stone | other | all |
|---|---|---|---|---|---|---|
| Lucky Werewolf V (paper, seed 562, best.red) | 131.0 | 179.6 | 129.1 | 155.8 | 278.9 | 150.4 |
| Salty Vulture IV (mixed, seed 562, island 3) | 119.2 | 168.3 | 141.6 | 161.3 | 274.9 | 149.3 |
| Scarlet Heron (the start) | 118.6 | 168.3 | 138.1 | 158.5 | 271.8 | 147.5 |

At 150.4 it is below Unruly Bumblebee (152.3), the best of `warriors/evolved/94nop/`, so it is not added. The two are the same trade as the arms: 12 more points against papers, or 3 more against scanners and stones.

**Verdict: drop.** A panel of papers moved the mean by −0.1 ± 0.7. `--panel-kind` stays off by default. Not measured: the other kinds, and migration from the paper islands to the mixed ones (#184 asks Martin).

## Our papers under `--optimize` (#309)

3rd and 4th December 2026. #249 found the warriors from random code tuned out: 22 of 24 searches took no step. Since #275 our best warriors are papers of 10 to 68 lines that grew from Origami, and the first search on one of them, Unruly Bumblebee, took 4 steps worth 4.4 points against the 1,107 (#309). The question: is that the rule for our papers, or Unruly Bumblebee's own? Five searches, each capped at 90 minutes (SIGTERM ends one after its current position and writes `optimized.red`), as a user service, then each warrior before and after benched against the 1,107 at 100 rounds with seeds 1 to 3:

```sh
42evolve <folder> --optimize <warrior.red> --opponents warriors/koenigstuhl/94nop --panel 200 --rounds 200 --seed 1 --threads 32 --optimize-moves constants,fields,pairs
node tools/tournament.mjs warriors/koenigstuhl/94nop --rounds 100 --seed <1, 2, 3> --bench <folder>/optimized.red
```

Tried is the number of positions played (`optimize-try`), ended says whether the search finished its passes or hit the cap; panel and holdout are the search's own, before and after; hill is the mean of the three benches:

| warrior | lines | tried | steps | ended | panel | holdout | hill before | hill after | gain |
|---|---|---|---|---|---|---|---|---|---|
| Unruly Bumblebee with its 4 steps | 41 | 375 | 0 | done | 160.0 | 166.2 | 156.27 | 156.27 | 0 |
| Grumpy Jellyfish (`origami275-k2`, island 3, batch 76) | 68 | 587 | 0 | cap | 157.3 | 164.1 | 153.33 | 153.33 | 0 |
| Brazen Kernel III | 42 | 510 | 3 | cap | 152.6 → 161.0 | 156.8 → 166.2 | 150.13 | 157.63 | **+7.50** |
| Iron Mole XIII | 15 | 195 | 1 | done | 147.0 → 148.7 | 158.5 → 158.7 | 146.73 | 148.30 | +1.57 |
| Scarlet Heron | 10 | 125 | 1 | done | 147.0 → 148.3 | 156.9 → 155.6 | 147.40 | 147.30 | −0.10 |

- **One of the four took a large step.** Brazen Kernel III's three steps all move the far B operands of its `SPL @0, }N` lines, which say where the copies of the paper go: one constant (line 6, 2358 to 1213, +3.4 against the panel) and two pairs (lines 0 and 4, 2365 and −3852 to 2364 and −3851, +3.5; lines 0 and 11, 2364 and 3565 to −2969 and 898, +1.5). Its search was still in its first pass when the cap ended it. A second search from the optimized warrior, with the same cap, took no step: 416 positions (all 29 constants, all 168 fields, 219 pairs) before the cap, 161.0 against the panel and 157.7, 157.5, 157.7 on the hill, as before. Whether a sprint climbs from it is #314.
- **The others are tuned out, or nearly.** Grumpy Jellyfish, a descendant of Brazen Kernel III, took no step in 587 positions; Unruly Bumblebee none after its 4; the steps of Iron Mole XIII and Scarlet Heron are 1.6 and −0.1 on the hill.
- **The gain is against scanners and stones**, as Unruly Bumblebee's was (`tools/hill-kinds.mjs --bench`):

  | warrior | paper | mover | scanner | stone | other | all |
  |---|---|---|---|---|---|---|
  | Brazen Kernel III | 97.5 | 146.8 | 165.8 | 180.9 | 255.8 | 150.2 |
  | Brazen Kernel III, optimized | 100.6 | 152.0 | 179.6 | 189.9 | 260.0 | 157.7 |
  | Unruly Bumblebee | 97.7 | 150.1 | 169.7 | 183.2 | 256.4 | 152.3 |
  | Unruly Bumblebee, optimized | 99.0 | 150.8 | 176.4 | 189.8 | 262.4 | 156.5 |

  Where the copies land decides how many of them a scanner or a stone finds first. Against papers the gap stays: Brazen Kernel III was 53.4 below the mean of the hill's best 20 there (#281), and the steps moved it by 3.1.

**Verdict: rule 2.** One of warriors 2 to 5 gained 2 points or more, so what Unruly Bumblebee had is not the rule for our papers. `--optimize` stays a tool for the end of a run: a pass of the lab runs it on the best warrior of each finished experiment (`.claude/skills/lab/SKILL.md`, step 2), and nothing is built into a run. By rule 3 the two optimized warriors are in `warriors/evolved/94nop/`: Brazen Kernel III, optimized (157.7, the best we have) and Unruly Bumblebee, optimized (156.5).

## Grafts on our papers: `42spectrum --donors` (#308, step 1)

4th December 2026. #308 asks whether the evolver can join a second part of another kind to a paper, which no warrior of #281 written by hand did with a gain. Step 1, without a run: the change `graft` ("Grafts", in the mutation spectrum above) on our three best papers then, 400 children each, with the panel, rounds and seed of #308's table of crossover. The donors are the 41 warriors of `warriors/evolved/94nop/` that `tools/hill-kinds.mjs` measures as scanners (25) or stones (16), and Lantern, Seeker, Sickle, Dwarf and Imp: 46 warriors of our own.

```sh
42spectrum --opponents warriors/koenigstuhl/94nop --changes graft --donors <46 donors> --panel 100 --children 400 --rounds 50 --seed 7 --write <dir> <warrior.red>
```

| warrior | lines it executes | fatal | worse | same | better | confirmed | of those, the part runs | mean Δ |
|---|---|---|---|---|---|---|---|---|
| Unruly Bumblebee | 25 of 41 | 30.8% | 21.5% | 41.2% | 6.5% | 3 (+1.2, +1.3, +1.9) | 3 | −15.8 |
| Lucky Werewolf V | 11 of 19 | 82.5% | 14.0% | 3.5% | 0.0% | 0 | | −46.1 |
| Scarlet Heron | 10 of 10 | 93.2% | 6.8% | 0.0% | 0.0% | 0 | | −52.2 |

The confirmed three graft Giddy Ghoul (3 lines), Quirky Puffin (7) and Wicked Locust IX (23), whose parts run in 3, 6 and 15 of the 20 rounds. Against the 1,107 they score 151.8, 152.3 and 153.3, against Unruly Bumblebee's 152.3; all three still measure as papers (`tools/style.mjs`). The first version put the `SPL` in front of a line the paper executes, as #308 proposed: there it never ran, because a paper enters its lines by indirect jumps (`SPL @0`), so it goes right after such a line.

- **Graft is less fatal than crossover on the long paper and more fatal on the short ones.** Crossover-insert between the two papers made 17.2% fatal children of Unruly Bumblebee and 35.8% of Lucky Werewolf V, 0 confirmed of 1,600 (#308). A graft adds the donor's processes to every copy loop it is placed after: on a paper of 10 lines that runs all of them, that is fatal 93% of the time.
- **3 of 1,200 confirmed, all with a part that runs.** That is rule 2 of #308: step 2, a sprint from Unruly Bumblebee with `--graft 60 --donors` against the same without (`experiments/308-graft.json`), on lists, since `--graft` has no generator form.

## Grafts in a run: `308-graft` (#308, step 2)

4th December 2026, a sprint of the lab (`experiments/308-graft.json`): 16 islands from Unruly Bumblebee on lists, to batch 50, seeds 581 and 582. The even islands have `--graft 60 --donors` with the 46 donors of step 1, the odd islands the same weights without it.

```sh
node tools/lab.mjs verdict 308-graft
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 308-graft-581 | 25 | plain | 8 | 152.6 | 0.4 | 153.2 (Lone Bison III, island 9) |  |  |  |
| 308-graft-581 | 25 | graft | 8 | 152.6 | 0.7 | 153.6 (Twisted Dingo III, island 10) | +0.0 | 0.30 | +0.03 |
| 308-graft-581 | 50 | plain | 8 | 153.0 | 0.9 | 154.5 (Blazing Bison IX, island 9) |  |  |  |
| 308-graft-581 | 50 | graft | 8 | 153.4 | 1.4 | 155.4 (Zany Squid XI, island 4) | +0.3 | 0.58 | +0.59 |
| 308-graft-582 | 25 | plain | 8 | 152.8 | 0.6 | 153.7 (Toxic Ghoul II, island 15) |  |  |  |
| 308-graft-582 | 25 | graft | 8 | 152.9 | 0.5 | 153.6 (Polite Leech V, island 12) | +0.1 | 0.28 | +0.29 |
| 308-graft-582 | 50 | plain | 8 | 153.3 | 1.2 | 155.6 (Orbital Ghoul V, island 15) |  |  |  |
| 308-graft-582 | 50 | graft | 8 | 153.0 | 0.7 | 154.3 (Ancient Leech VIII, island 12) | −0.3 | 0.50 | −0.68 |

Both seeds ran to batch 50, 6.9 hours together; the two sprints give +0.0 ± 0.39 (z = 0.00).

- **Grafts enter, and they stay.** The graft islands tried 8,286 grafts (5.4% of their children), and 258 entered the list: 3.1%, against 7.0% for all their changes. In 9 of the 16 graft islands (5 of seed 581, 4 of 582) the 3 best by panel average have a graft among their ancestors, from batch 0 to batch 45.
- **No island got a second part that counts.** All 96 warriors of the islands' top 3 measure as papers in both arms, as the three confirmed children of step 1 did. The best of the graft arm, Zany Squid XI (155.4), has no graft on its line. Whatever part a graft left still running did not change the kind or the score, which is the answer of this sprint to #281's question: a second part does not come from a graft of our own scanners and stones onto Unruly Bumblebee.
- **The best warrior by the kind of its opponents**, Orbital Ghoul V (seed 582, plain arm, island 15, batch 39), benched by itself against the 1,107, next to its start:

| warrior | paper | mover | scanner | stone | other | all |
|---|---|---|---|---|---|---|
| Orbital Ghoul V (plain, seed 582, island 15) | 108.2 | 153.2 | 164.9 | 184.2 | 261.9 | 155.4 |
| Unruly Bumblebee (the start) | 97.7 | 150.1 | 169.7 | 183.2 | 256.4 | 152.3 |

It traded 4.8 points against scanners for 10.5 against papers, the other way round from what `--optimize` did to Unruly Bumblebee (+6.7 against scanners, +1.3 against papers). At 155.4 it is below Brazen Kernel III, optimized (157.7), so it is not added; by step 2 of the lab it gets the `--optimize` search, at the next idle queue.

The `--optimize` search on it (the job `lab-314-optimize`, 90 minutes, `--optimize-moves constants,fields,pairs`, log `~/42evolve.lab/optimize-314/log.txt`) took 2 steps, three bomb offsets of its copy loop (`>-2325` to `>-1617`, `>-3487` to `>-3488` and `>-3486`): 157.4 to 160.3 against its panel, 164.8 to 168.5 against its holdout. Benched against the 1,107 at seeds 1 to 3, 155.4, 155.0, 155.4 before and 156.9, 156.7, 157.0 after, so +1.6: under the 2 points of step 2 and below Wobbly Djinn III (158.8), so the optimized warrior is not added either.

**Verdict: drop.** Grafts moved the mean by +0.0 ± 0.4. `--graft` stays off by default.

## A sprint from our best optimized paper: `314-optimized-start` (#314)

4th December 2026. `--optimize` found 7.5 points on Brazen Kernel III that evolution had left (#309), and a second search took no step. #314 asks whether a sprint from the optimized warrior climbs further, or whether the optimizer left it on a peak that one change at a time does not leave. The control starts from Brazen Kernel III itself, which also says whether evolution finds what the optimizer found. S, the optimized start against the 1,107, is 157.7 (the mean of seeds 1 to 3); the rules of #314, set before: M ≥ S + 2 a sprint climbs past the optimizer (rule 1); M below, but an island benched by itself ≥ S + 2 (rule 2); no island ≥ S + 2 (rule 3), the optimized paper is a peak for a sprint.

```sh
node tools/lab.mjs verdict 314-optimized-start
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 314-optimized-start-591 | 25 | original | 8 | 151.2 | 0.5 | 152.2 (Vengeful Leech III, island 3) |  |  |  |
| 314-optimized-start-591 | 25 | optimized | 8 | 158.2 | 0.5 | 159.1 (Crispy Djinn II, island 12) | +6.9 | 0.27 | +25.55 |
| 314-optimized-start-591 | 50 | original | 8 | 151.6 | 1.3 | 154.5 (Infinite Gargoyle V, island 3) |  |  |  |
| 314-optimized-start-591 | 50 | optimized | 8 | 158.3 | 0.5 | 158.9 (Wandering Ghoul VI, island 6) | +6.7 | 0.47 | +14.19 |

3.1 hours. M is 158.3, 0.6 above S. The ten warriors of the optimized arm that scored 158.2 or more in the run, benched by themselves at seeds 1 to 3 (`tools/tournament.mjs warriors/koenigstuhl/94nop --rounds 100 --seed <s> --bench <file>`), give 158.2 to 158.8; the best is Wobbly Djinn III (island 12, batch 19, the island's `best.red`): 158.8, 158.6 and 158.9, a mean of 158.8, 1.1 above S.

- **The optimized arm stays where it started.** Its islands gained 0.6 on average in 50 batches, the control's 1.5. Wobbly Djinn III is Brazen Kernel III, optimized, 7 lines shorter (35), with three of its lines moved to its end and one copy aimed elsewhere (`MOV.I }-1, >1336` to `>1984`).
- **Evolution does not find what the optimizer found.** The control's best island reached 154.5 against the 1,107, 3.2 short of the optimized warrior it started next to.
- **All 48 warriors on top of the islands are papers**, in both arms (`tools/run-report.mjs`), as in every sprint from a paper so far.
- **The gain is against scanners and stones again** (`tools/hill-kinds.mjs --bench`, seed 1):

| warrior | paper | mover | scanner | stone | other | all |
|---|---|---|---|---|---|---|
| Wobbly Djinn III | 99.7 | 152.5 | 182.7 | 191.7 | 262.0 | 158.8 |
| Brazen Kernel III, optimized | 100.6 | 152.0 | 179.6 | 189.9 | 260.0 | 157.7 |

- **Against papers the difference is in the rounds that end.** Wobbly Djinn III against the 321 papers: 11.3 wins, 23.0 losses and 65.7 ties per 100 rounds. Arvon, Azathoth and pst_v4 (186.6, 186.1, 185.8 on the same bench) tie as often, 61.8 to 62.1, but win 26.7 to 27.3 and lose 10.8 to 11.5. Excalibur and Kusanagi tie in 14 to 15 and win 54 to 57. So a paper of the hill's top does not avoid the ties against papers; it wins the rounds that end, where ours loses two of three.

**Verdict: rule 3.** No island of the optimized arm is 2 points above S against the 1,107. The optimized paper is a peak for a sprint: no more sprints only for tuning from optimized warriors, the next points have to come from a second part (#308). Wobbly Djinn III is above Brazen Kernel III, optimized, and is in `warriors/evolved/94nop/`; by step 2 of the lab it gets an `--optimize` search, after the one on Orbital Ghoul V (#308): the job `lab-314-optimize`, log `~/42evolve.lab/optimize-314/log.txt`.

The `--optimize` search on Wobbly Djinn III (the job `lab-314-optimize`, 90 minutes, `--optimize-moves constants,fields,pairs`, log `~/42evolve.lab/optimize-314/log.txt`) took 1 step, the bomb offset of one copy (`MOV.I }-1, >898` to `>907`): 161.1 to 162.7 against its panel, 165.5 to 167.2 against its holdout. Benched against the 1,107 at seeds 1 to 3, 158.8, 158.6, 158.9 before and 159.7, 159.4, 159.7 after, so +0.8: under the 2 points of step 2, but above the best of the folder, so it goes into `warriors/evolved/94nop/` as Wobbly Djinn III, optimized (159.6). By kind (seed 1) the step gives +0.9 against papers, +0.9 against scanners, +1.9 against stones and −0.5 against movers. The same search against a panel of papers only is #318.

## Our paper optimized against papers only (#318)

Against the 321 papers of the hill Wobbly Djinn III scores 99.7, 51.5 below the mean of the hill's best 20, about 15 points of the total. Does `--optimize` find those points when its panel holds papers only? The same search as `lab-314-optimize`, but on a folder with the 321 papers (`tools/hill-kinds.mjs`), 200 of them drawn with seed 1 as the panel and 100 of the other 121 as the holdout (`--panel-files` takes 2,048 characters, too few for 200 names). The job `lab-318-optimize`, 90 minutes, log `~/42evolve.lab/optimize-318/log.txt`:

```sh
42evolve opt-318-papers --optimize wobbly-djinn-iii.red --opponents papers --panel-choice random --panel 200 --rounds 200 --seed 1 --threads 32 --optimize-moves constants,fields,pairs
```

It took 2 steps, both constants: the distance of the third copy (`SPL.BA @0, }2341` to `}1984`) and the bomb offset that the mixed search moved by 9 (`MOV.I }-1, >898` to `>-1646`). 98.2 to 102.0 against the panel, 102.3 to 105.0 against the holdout. None of the 140 `fields` tries was ahead, and the 90 minutes ended in the first pass, among the `pairs`. Against the 1,107 at seeds 1 to 3:

| warrior | seeds 1 to 3 | paper | mover | scanner | stone | other |
|---|---|---|---|---|---|---|
| Wobbly Djinn III (the start) | 158.8, 158.6, 158.9 | 99.7 | 152.5 | 182.7 | 191.7 | 262.0 |
| optimized against the mixed panel (#314) | 159.7, 159.4, 159.7 | 100.6 | 152.0 | 183.6 | 193.6 | 259.7 |
| optimized against papers | 151.6, 151.3, 151.2 | 103.0 | 149.1 | 166.8 | 178.2 | 261.0 |

So P = +3.3 and T = −7.4. Per 100 rounds against the papers (seed 1) the start has 11.3 wins, 23.0 losses and 65.7 ties, the result 10.7, 18.4 and 70.9: the two steps turned losses into ties, not into wins, and paid for it with 15.9 points against scanners and 13.5 against stones. The 121 papers outside the panel gained as much as the panel (+2.6 and +3.8), so it is not an overfit to the panel.

How the rounds against papers end (a scratch script on the watch, 10 rounds against each of the 321 papers, the time in instructions of both warriors, 160,000 at most):

| warrior | wins | losses | ties | median time of its death | its deaths before 20,000 | median time of the opponent's death |
|---|---|---|---|---|---|---|
| Wobbly Djinn III | 10.8 | 22.1 | 67.1 | 84,061 | 1 of 710 | 73,244 |
| optimized against papers | 10.2 | 17.4 | 72.4 | 91,277 | 2 of 558 | 81,030 |
| Arvon | 20.1 | 8.8 | 71.2 | 23,803 | 133 of 281 | 87,202 |
| Azathoth | 21.2 | 5.4 | 73.4 | 23,893 | 76 of 172 | 84,366 |
| pst_v4 | 20.6 | 9.6 | 69.8 | 23,093 | 148 of 309 | 89,770 |

Our paper never loses early: it loses late, in a fight that both sides drag on. The three of the hill lose almost half of the rounds they lose in the first eighth of the round and seldom after it (3.0 to 5.0 losses per 100 rounds after 20,000 instructions, ours 22.1). They win late, as we do, and twice as often. What the last process of ours executes is in half of the losses a `DAT` that no `MOV.I` ever copied, an empty cell of the core that our own `}` and `>` wrote last, and in a quarter a copy of the opponent's code; on their side 25 to 38% are `DAT`s copied from their own code. That is context, it decides nothing: in a long paper fight they keep processes alive where ours run out into empty core.

**Verdict: rule 3.** P is +3.3, under the +5 of the rule (and T is −7.4). With one or two changes at a time the paper does not win the rounds against papers that end; it can only trade losses for ties, and pays for that against scanners and stones. Those points need a part it does not have, which goes back to #281. Nothing is added to `warriors/evolved/94nop/`.

## Racing the candidates of `--optimize`

Martin asked whether `--optimize` could be faster with fewer rounds or by stopping early on candidates that are not better (4th December 2026). In the searches of #309, #308 and #314 the candidates ahead of the warrior after 20 rounds played the other 180 against each of the 200 panel warriors, and those were 18 to 70% of a search's rounds (the four below), most of them on candidates ahead by luck: of about 100,000 candidates 9 became steps, and 5 of the 8 searches ran into their 90 minutes. Fewer rounds would also miss small steps: at 100 rounds a step has to be about +1.7 to +2.5 against the panel, and #309 took steps of +1.3 and +1.7. So the candidates now play in stages: 20 rounds for all, then up to 50, 100 and all 200, each stage only for those still ahead of the warrior. The rounds of a stage are those of one go, so a candidate that plays all of them has the same scores as before: a search finds the same steps, or misses one whose candidate was behind after 50 or 100 rounds.

The old two stages built on the branch gave the events of the lab's search on Scarlet Heron line for line. Each search again with stages, the same command (`--panel 200 --rounds 200 --seed 1 --threads 32 --optimize-moves constants,fields,pairs`), its candidates' rounds against each panel warrior on the positions both searches tried (the confirmations of a best candidate, 400 rounds each, not counted):

| warrior | positions | steps, the same | rounds before | with stages | fewer | candidates / ahead after 20 / 50 / 100 |
|---|---|---|---|---|---|---|
| Scarlet Heron | 125 (the whole search) | 1, yes | 167,420 | 109,170 | 1.53× | 2,503 / 652 / 345 / 223 |
| Iron Mole XIII | 195 (the whole search) | 1, yes | 103,520 | 99,870 | 1.04× | 4,267 / 101 / 86 / 72 |
| Brazen Kernel III | 506 (60 of 90 minutes) | 3, yes | 909,260 | 659,110 | 1.38× | 17,005 / 3,162 / 2,151 / 1,166 |
| Wobbly Djinn III | 371 (45 of 90 minutes) | 1, yes | 719,140 | 497,190 | 1.45× | 11,891 / 2,674 / 1,449 / 1,067 |

No step was missed. On our papers, the warriors the lab optimizes now, a search plays 1.4 to 1.5 times fewer rounds; on Iron Mole XIII, where only 2% of the candidates were ahead after 20 rounds, the first stage was 82% of the search and stays. The first stage is now about half of the rounds of a paper's search: what is left to gain is there, and a shorter first stage drops more of the real steps (at 20 rounds a step of +1.5 is behind 1 time in 5). Wall time follows the rounds; the searches here shared the machine with the lab and are not timed. The events: `optimize-try` has `left` (the candidates after each stage but the last) and `rounds`.

## Two of our papers in one warrior: Twin under `--optimize` (#323, step 1)

5th December 2026. Twin (`warriors/twin.red`) is Wobbly Djinn III, optimized and Scarlet Heron, both unchanged: a boot of 10 `MOV`s copies the heron 2,000 cells away, then `SPL` to the djinn and `JMP` to the copy. 161.9, 161.6 and 161.6 against the 1,107 at seeds 1 to 3 (a mean of 161.7, 2.1 above our best paper); the hand tests that led to it are on #323. The constants of both parts were tuned for each alone, so step 1 lets `--optimize` tune them together, as the job `lab-323-optimize` (`42evolve` of 173d57f, with the stages of the section above), 90 minutes, log `~/42evolve.lab/optimize-323/log.txt`:

```sh
42evolve opt-323-twin --optimize twin.red --opponents warriors/koenigstuhl/94nop --panel 200 --rounds 200 --seed 1 --threads 32 --optimize-moves constants,fields,pairs
```

It took 1 step, a constant of the heron: the distance of its first copy (`SPL.B @0, }2338` to `}2339`), 163.1 to 164.3 against the panel, 169.3 to 170.4 against the holdout. The 90 minutes ended in the first pass, among the `pairs`, after 627 positions (33 `constants`, 236 `fields`, 358 `pairs`) and 20,067 candidates. Against the 1,107 (`tools/hill-kinds.mjs --bench`, by kind at seed 1; wins, losses and ties per 100 rounds against the 321 papers):

| warrior | seeds 1 to 3 | paper | mover | scanner | stone | other | wins, losses, ties against papers |
|---|---|---|---|---|---|---|---|
| Twin | 161.9, 161.6, 161.6 | 113.2 | 161.6 | 174.4 | 189.2 | 270.6 | 11.5, 9.9, 78.6 |
| Twin, optimized | 162.6, 162.3, 162.9 | 113.2 | 162.5 | 174.9 | 190.6 | 268.3 | 11.8, 10.4, 77.8 |

T = +0.9. The one step is worth about what the steps of the searches on single papers were (+0.8 on Wobbly Djinn III, #314), against stones and movers; against papers nothing moved. The two parts did not need each other's constants: the 9 points Twin loses to the djinn against scanners stay.

**Verdict: rule 2.** T is under the +1 of rule 1, so the optimized Twin does not go into `warriors/`, and step 2, the sprint `323-twin-sprint`, starts from Twin as it is, against a control from Wobbly Djinn III, optimized.

## Two of our papers in one warrior: a sprint from Twin (#323, step 2)

5th December 2026. Step 1 took one step for +0.9, so the sprint starts from Twin as it is: 8 islands from `warriors/twin.red` against 8 from Wobbly Djinn III, optimized, the test bed `sprint`, seed 601, `42evolve` of 681f1f9. Sprints from either part alone stayed where they started (#314, #184). Rule 3 of #323, set before: M (the mean of the arm's islands at batch 50) or the best island benched by itself ≥ Twin + 2 = 163.7, and the next question is a change `join` for the evolver; otherwise the join is tuned by `--optimize` only.

```sh
node tools/lab.mjs verdict 323-twin-sprint
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 323-twin-sprint-601 | 25 | djinn | 8 | 159.7 | 0.2 | 160.0 (Ghostly Termite, island 1) |  |  |  |
| 323-twin-sprint-601 | 25 | twin | 8 | 163.4 | 0.3 | 163.9 (Polite Djinn III, island 2) | +3.7 | 0.12 | +30.40 |
| 323-twin-sprint-601 | 50 | djinn | 8 | 159.9 | 0.3 | 160.3 (Tricky Mongoose II, island 13) |  |  |  |
| 323-twin-sprint-601 | 50 | twin | 8 | 163.4 | 0.7 | 164.8 (Humble Lemur VI, island 10) | +3.6 | 0.27 | +13.18 |

3.2 hours. M is 163.4, 1.7 above Twin, and all 8 islands of the arm are above their start at batch 50 (162.6 to 164.8); the control's islands gained 0.3. The climb was over by batch 25. Humble Lemur VI (island 10, batch 46, the run's `best.red`), benched by itself (`tools/tournament.mjs warriors/koenigstuhl/94nop --rounds 100 --seed <s> --bench <file>`): 164.5, 164.6 and 164.2 at seeds 1 to 3, a mean of 164.4, **2.7 above Twin** and 4.8 above Wobbly Djinn III, optimized. It is the best of 8 islands, picked by the run's own score against the same 1,107; seeds 2 and 3 play other positions and give the same.

By kind (`tools/hill-kinds.mjs --bench`, seed 1; wins, losses and ties per 100 rounds against the 321 papers):

| warrior | all | paper | mover | scanner | stone | other | wins, losses, ties against papers |
|---|---|---|---|---|---|---|---|
| Wobbly Djinn III, optimized | 159.6 | 100.6 | 152.0 | 183.6 | 193.6 | 259.7 | 11.5, 22.3, 66.2 |
| Twin | 161.7 | 113.2 | 161.6 | 174.4 | 189.2 | 270.6 | 11.5, 9.9, 78.6 |
| Humble Lemur VI | 164.4 | 112.6 | 160.6 | 181.2 | 194.1 | 270.8 | 11.9, 11.2, 76.8 |

- **The gain is the price of the join, paid back.** Twin lost 9.2 points to the djinn against scanners and 4.4 against stones; Humble Lemur VI gets back 6.8 and all of the 4.4 (and 0.5 more), and keeps the heron's gain against papers but 0.6. Against papers it still ties: 11.9 wins per 100 rounds, as Twin and the djinn.
- **What changed** (83 lines, Twin 59): the heron is unchanged, and so is its distance. The djinn's second loop writes through `>3565` seven times per pass instead of once (15 lines in place of 3), and the djinn starts after 7 of the 10 `MOV`s of the boot, 3 cycles earlier. Between the djinn and the boot 17 lines are new, among them 7 more `MOV`s like the boot's and a copy of the heron's last three lines; which of them run is not measured.
- **All 48 warriors on top of the islands are papers**, in both arms (`tools/run-report.mjs`), as in every sprint from a paper so far.

**Verdict: rule 3, the first branch.** M stays under 163.7, but the best island benched by itself is 2.7 above Twin: a sprint tunes a joined warrior where it could not tune either part. The next question is a change `join` for the evolver, the second part copied away as Twin does it. Humble Lemur VI is the best of `warriors/evolved/94nop/` and goes there; by step 2 of the lab it gets an `--optimize` search, the job `lab-323-lemur-optimize`, log `~/42evolve.lab/optimize-323-lemur/log.txt`.

The search (90 minutes, the moves of #309) took **1 step**, a field: the B-mode of `MOV.I {23, <24` to `#24`, 165.9 to 166.0 against the panel, 173.3 to 173.4 against the holdout; the cap ended it in the first pass, among the `fields`. Against the 1,107 at seeds 1 to 3 that is 164.6, 164.7, 164.3 to Humble Lemur VI's 164.5, 164.6, 164.2: **+0.1**, under the 2 points of the lab's rule, so the optimized warrior stays out of `warriors/`. Twin (+0.9) and Wobbly Djinn III (+0.8, #314) gave little too; the 7.5 points of Brazen Kernel III (#309) stay the exception.

## Joins on our papers: `42spectrum --changes join` (#327, step 1)

5th December 2026. #323 found that two of our papers in one warrior, the second copied away by a boot (Twin), beat either part, and that a sprint tunes such a join. #327 asks whether the evolver can make the join by itself: the change `join` ("Joins", in the mutation spectrum above). Step 1, without a run: our three best papers, 400 children each, with the panel, rounds and seed of #308's step 1. The donors are the 13 warriors of `warriors/evolved/94nop/` that `tools/hill-kinds.mjs` measures as papers with 9 to 27 lines (Polite Wombat VII, Humble Locust VII, Orbital Tardigrade LXXVIII, Restless Wombat XVI, Scarlet Heron, Patient Locust IX, Toxic Locust V, Iron Mole XIII, Hyper Wombat XXVI, Furious Mantis XVI, Tiny Locust III, Giddy Locust XX, Haunted Locust XLIII). `42spectrum` of e1c31ef, as the job `lab-327-spectrum` (`~/42evolve.lab/join-327/`), 10 minutes.

```sh
42spectrum --opponents warriors/koenigstuhl/94nop --changes join --donors <13 papers> --panel 100 --children 400 --rounds 50 --seed 7 --write <dir> <warrior.red>
```

| warrior | applied | fatal | worse | same | better | confirmed | of those, the donor runs | mean Δ |
|---|---|---|---|---|---|---|---|---|
| Wobbly Djinn III, optimized | 400 | 0.8% | 57.2% | 39.2% | 2.8% | 11 (+1.6 to +5.2) | 11 | −4.4 |
| Brazen Kernel III, optimized | 334 | 1.2% | 64.1% | 33.8% | 0.9% | 3 (+3.4 to +5.7) | 3 | −4.9 |
| Unruly Bumblebee | 400 | 0.2% | 24.2% | 14.5% | 61.0% | 208 (up to +8.3) | 208 | +2.2 |

On Brazen Kernel III (42 lines) the 66 children with one of the two donors of 27 lines do not apply: 42 + 2 × 27 + 5 = 101. The confirmed children by donor: Scarlet Heron 48, Toxic Locust V 35, Restless Wombat XVI 34, Polite Wombat VII 28, Humble Locust VII 26, Hyper Wombat XXVI 23, Patient Locust IX 15, Tiny Locust III 9, Giddy Locust XX 3, Iron Mole XIII 1; none with Orbital Tardigrade LXXVIII, Furious Mantis XVI or Haunted Locust XLIII.

The best confirmed child of each warrior, benched by itself (`tools/tournament.mjs warriors/koenigstuhl/94nop --rounds 100 --seed <s> --bench <file>`, seeds 1 to 3):

| child | donor, distance | seeds 1 to 3 | mean | its parent |
|---|---|---|---|---|
| Wobbly Djinn III, optimized, join 287 | Scarlet Heron, 4,134 | 163.1, 163.0, 163.1 | 163.1 | 159.6 |
| Brazen Kernel III, optimized, join 287 | Scarlet Heron, 4,134 | 161.8, 161.8, 161.5 | 161.7 | 157.7 |
| Unruly Bumblebee, join 76 | Scarlet Heron, 2,659 | 159.0, 159.3, 159.4 | 159.2 | 152.3 |

- **A join drawn at random beats the join by hand.** The djinn with the heron at 4,134 cells is 163.1, 1.4 above Twin (the same two parts at 2,000) and 1.3 under Humble Lemur VI, which a sprint made from Twin. By hand #323 had 158.7 at 4,000 cells: 134 cells further it is 4.4 more, so the distance matters and not smoothly, as #323 found, and it is worth drawing.
- **The weaker the paper, the more a second one gives.** Unruly Bumblebee, 11 points under the djinn on the panel, gets a better child from half of its joins and gains 6.9 against the 1,107 from the best; the djinn from 2.8% and 3.5.
- **222 of 1,134 confirmed, all with a donor that runs.** Graft had 3 of 1,200 (#308). By rule 1 of #327 that is step 2: a sprint from Wobbly Djinn III, optimized with `--join 60 --donors` against the same without (`experiments/327-join.json`), on lists, as `308-graft`.

## Joins in a run: `327-join` (#327, step 2)

5th December 2026, a sprint of the lab (`experiments/327-join.json`): 16 islands from Wobbly Djinn III, optimized on lists, to batch 50, seeds 611 and 612. The even islands have `--join 60 --donors` with the 13 papers of step 1, the odd islands the same weights without it.

```sh
node tools/lab.mjs verdict 327-join
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 327-join-611 | 25 | plain | 8 | 159.6 | 0.5 | 160.1 (Jolly Kobold, island 15) |  |  |  |
| 327-join-611 | 25 | join | 8 | 161.9 | 1.7 | 163.8 (Lunar Walrus V, island 14) | +2.3 | 0.61 | +3.85 |
| 327-join-611 | 50 | plain | 8 | 159.6 | 0.4 | 160.1 (Itchy Mongoose VII, island 3) |  |  |  |
| 327-join-611 | 50 | join | 8 | 162.3 | 1.1 | 163.0 (Grim Phantom V, island 4) | +2.6 | 0.41 | +6.46 |
| 327-join-612 | 25 | plain | 8 | 159.9 | 0.4 | 160.3 (Whirling Goblin III, island 11) |  |  |  |
| 327-join-612 | 25 | join | 8 | 161.5 | 1.2 | 163.5 (Lone Weasel III, island 4) | +1.6 | 0.44 | +3.71 |
| 327-join-612 | 50 | plain | 8 | 160.0 | 0.2 | 160.2 (Quantum Dingo, island 1) |  |  |  |
| 327-join-612 | 50 | join | 8 | 162.2 | 1.3 | 164.6 (Keen Weasel VIII, island 4) | +2.2 | 0.46 | +4.73 |

Both seeds ran to batch 50, 6.3 hours together; the two sprints give +2.4 ± 0.31 (z = +7.84).

- **The evolver builds the join by itself.** By rule 3 of #327: in 14 of the 16 join islands all three of the top 3 have a join on their line, in the other 2 none (island 8 of seed 611 let no join into its list, island 10 of 612 one). The plain arm stayed at its start (M 159.6 and 160.0, the djinn 159.6). Joins are rarely kept: 6,392 join children (4.2% of the children of the arm), 97 entered the list, 1.5%, against 12.5% of all children. But a join that enters stays on top.
- **Mostly Scarlet Heron again.** The best of each join island carries the heron in 10 of the 14 (by the donor whose lines match the most), Polite Wombat VII in 2, Humble Locust VII in 1, and in 1 only a third of any donor's lines are left. In step 1 the heron was the donor of all three best children.
- **As good as the join by hand and its sprint, not better.** M of the join arm (162.3, 162.2) is 1.1 under the sprint from Twin (163.4), which started with the join made. The best of the arm, Keen Weasel VIII (seed 612, island 4, batch 49, 90 lines), benched by itself: 164.5, 164.2 and 163.9 at seeds 1 to 3, a mean of **164.2**, 0.2 under Humble Lemur VI (164.4). Lunar Walrus V (seed 611, island 14) gives 163.8, 163.4, 163.5. Neither goes into `warriors/evolved/`.
- **All 96 warriors on top of the islands are papers**, in both arms and both seeds (`tools/run-report.mjs`), as in every sprint from a paper so far.

By kind (`tools/hill-kinds.mjs --bench`, seed 1; wins, losses and ties per 100 rounds against the 321 papers):

| warrior | all | paper | mover | scanner | stone | other | wins, losses, ties against papers |
|---|---|---|---|---|---|---|---|
| Wobbly Djinn III, optimized (the start) | 159.7 | 100.6 | 152.0 | 183.6 | 193.6 | 259.7 | 11.5, 22.3, 66.2 |
| Humble Lemur VI (#323) | 164.5 | 112.6 | 160.6 | 181.2 | 194.1 | 270.8 | 11.9, 11.2, 76.8 |
| Keen Weasel VIII (join, seed 612, island 4) | 164.5 | 112.2 | 162.1 | 183.3 | 192.6 | 268.3 | 10.7, 9.3, 79.9 |

Keen Weasel VIII and Humble Lemur VI came to the same place by two roads: a second paper turns losses against papers into ties (22.3 losses per 100 rounds down to 9.3), never into wins (10.7). The hill's best 20 score 151.2 against papers (#281), 39 more. A second paper does not get there; a second part that wins against papers would have to be of another kind.

By step 2 of the lab Keen Weasel VIII gets the `--optimize` search: the job `lab-327-optimize` (90 minutes, `--optimize-moves constants,fields,pairs`), log `~/42evolve.lab/optimize-327-weasel/log.txt`.

The search took **0 steps**. In 90 minutes it tried all 43 constants and all 360 fields and 272 pairs, 675 tries, 370 with a candidate left after the last stage of the race, and none of them held: 166.8 against the panel and 173.1 against the holdout at the start and at the end. Against the 1,107 at seeds 1 to 3 it stays 164.5, 164.2, 163.9, **±0**. A warrior that the join arm evolved for 50 batches leaves the search nothing, as Humble Lemur VI (+0.1, #323) did: 7.5 points for Brazen Kernel III (#309) remain the exception, and Keen Weasel VIII stays out of `warriors/`.

**Verdict: keep.** `--join 60 --donors` with our papers moves the mean by +2.4 ± 0.3 from Wobbly Djinn III, optimized. `join` stays off by default until a confirmation run, which waits for Martin.

## Joins with scanners and stones: `42spectrum --changes join` (#332, step 1)

5th December 2026. #327 found that a second paper joined to a paper turns losses against papers into ties and never into wins. #332 asks whether a second part of another kind does better: the same change `join`, with the donors 40 warriors of `warriors/evolved/94nop/` that `tools/hill-kinds.mjs` measures as scanners (24) or stones (16), 3 to 26 lines (without Rusty Tardigrade XII, 54 lines). Step 1 as #327's: the three papers of #327 and Humble Lemur VI, 400 children each, `42spectrum` of a8b8624 as the job `lab-332-spectrum` (`~/42evolve.lab/join-332/`), 5 minutes.

```sh
42spectrum --opponents warriors/koenigstuhl/94nop --changes join --donors <40 scanners and stones> --panel 100 --children 400 --rounds 50 --seed 7 --write <dir> <warrior.red>
```

| warrior | applied | fatal | worse | same | better | confirmed | of those, the donor runs | mean Δ |
|---|---|---|---|---|---|---|---|---|
| Wobbly Djinn III, optimized | 400 | 1.5% | 74.8% | 23.5% | 0.2% | 0 | | −5.6 |
| Brazen Kernel III, optimized | 400 | 2.2% | 90.5% | 7.2% | 0.0% | 0 | | −7.1 |
| Unruly Bumblebee | 400 | 0.8% | 25.0% | 49.0% | 25.2% | 10 (+1.0 to +1.6) | 10 | −0.9 |
| Humble Lemur VI | 261 | 20.7% | 78.9% | 0.4% | 0.0% | 0 | | −13.7 |

The 10 confirmed children all have a stone as donor: Salty Gecko 3, Hollow Termite CXXX 2, Twisted Jackal II 2, Nocturnal Kitten XLI, Humble Sloth V, Quirky Puffin 1 each. None has a scanner. With the papers as donors it was 222 confirmed of 1,134, 11 of them of the djinn (#327).

The two best, each benched by itself (`tools/tournament.mjs warriors/koenigstuhl/94nop --rounds 100 --seed <s> --bench <file>`, seeds 1 to 3), and by kind (seed 1; wins, losses and ties per 100 rounds against the 321 papers):

| warrior | seeds 1 to 3 | mean | paper | mover | scanner | stone | other | wins, losses, ties against papers |
|---|---|---|---|---|---|---|---|---|
| Unruly Bumblebee (the parent) | 152.3, 151.7, 151.7 | 151.9 | 97.7 | 150.1 | 169.7 | 183.2 | 256.4 | 10.6, 23.5, 65.9 |
| join 343: Twisted Jackal II, 3,663 cells | 151.8, 151.3, 151.7 | 151.6 | 101.8 | 151.3 | 166.6 | 179.0 | 257.1 | 9.2, 16.5, 74.3 |
| join 163: Humble Sloth V, 3,311 cells | 150.3, 149.8, 150.6 | 150.2 | 104.2 | 149.8 | 162.3 | 175.9 | 257.9 | 8.5, 12.8, 78.7 |

- **A stone joined to a paper does what a second paper does against papers.** It turns losses into ties (23.5 losses per 100 rounds down to 12.8), and the wins go down (10.6 to 8.5). The stone's processes are the ones the opponent's paper overruns, so it gets ties where the paper alone lost, not kills.
- **It costs against scanners and stones**, 7 points each for join 163, more than it gains against papers: on the whole hill both are under their parent, where the best paper join of Unruly Bumblebee was 6.9 above it (#327).
- **By rule 1 of #332 it is step 2**: 10 confirmed children is not fewer than 3. The sprint (`experiments/332-join-scanners.json`, the 13 papers of #327 as the control arm, the 40 as the other) starts from the djinn, which had no confirmed child here, so a drop is the likely end; its rule drops at z ≤ 0 after the first seed, about 3 hours.

## Joins with scanners and stones in a run: `332-join-scanners` (#332, step 2)

5th December 2026, a sprint of the lab (`experiments/332-join-scanners.json`): 16 islands from Wobbly Djinn III, optimized on lists, `42evolve` of a8b8624, seed 621. The odd islands have `--join 60 --donors` with the 13 papers of #327 (the control), the even islands `--join 60` with the 40 scanners and stones of step 1.

```sh
node tools/lab.mjs verdict 332-join-scanners
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 332-join-scanners-621 | 25 | papers | 8 | 161.5 | 1.6 | 163.2 (Tiny Troll III, island 3) |  |  |  |
| 332-join-scanners-621 | 25 | scanners | 8 | 159.9 | 0.2 | 160.1 (Infinite Werewolf III, island 10) | −1.5 | 0.59 | −2.61 |

The sprint stopped at batch 25 by its rule (every arm at z ≤ −2), 1.6 hours.

- **The joins enter, and stay at the start.** The scanner arm made 2,141 join children, 46 entered a list (2.1%); the paper arm 1,808 and 43 (2.4%). In 3 of the 8 scanner islands the best warrior carries a join (by its ancestors in `events.jsonl`), each a scanner of 4 or 5 lines: Cranky Mongoose VI (island 6), Restless Gremlin (14), Eternal Bomber XXXIII (16). None of the 40 stones, which gave all 10 confirmed children of step 1. Those three islands score 160.0, 160.0 and 159.9, the five without a join 159.5 to 160.1: the djinn is 159.7. In the paper arm the 4 islands whose best carries a join are the 4 at 162.7 to 163.2, the 4 without one 159.7 to 160.2.
- **Rule 3 of #332**, the best of the scanner arm and the best with a scanner on its line, benched by themselves at seeds 1 to 3, by kind at seed 1 (wins, losses and ties per 100 rounds against the 321 papers):

| warrior | seeds 1 to 3 | mean | paper | mover | scanner | stone | other | wins, losses, ties against papers |
|---|---|---|---|---|---|---|---|---|
| Wobbly Djinn III, optimized (the start) | | 159.7 | 100.6 | 152.0 | 183.6 | 193.6 | 259.7 | 11.5, 22.3, 66.2 |
| Quirky Werewolf VII (island 10, no join) | 160.1, 159.8, 160.3 | 160.1 | 103.4 | 151.8 | 180.2 | 194.1 | 264.0 | 14.2, 25.0, 60.8 |
| Jumpy Kitten II (island 6, Cranky Mongoose VI) | 160.1, 159.6, 159.4 | 159.7 | 101.4 | 154.3 | 182.7 | 193.2 | 262.9 | 12.2, 22.9, 64.9 |
| Pixelated Panther (island 14, Restless Gremlin) | 159.9, 160.0, 159.3 | 159.7 | 101.1 | 152.9 | 183.8 | 193.4 | 258.2 | 12.1, 23.2, 64.6 |

  4.7 points under Humble Lemur VI's 164.4. The scanners joined to the djinn add 0.6 wins against papers per 100 rounds, within the noise, where Keen Weasel VIII has 10.7 and the hill's best 20 score 151.2 against papers. Our scanners score about 54 against papers alone (#281), so a part that wins there is not among our warriors.
- **No `--optimize` for the best of the experiment**, Tiny Troll III (163.2, control arm): it is a join of two papers from the same sprint as Keen Weasel VIII, and the search left both Keen Weasel VIII (±0) and Humble Lemur VI (+0.1) where they were.

**Verdict: drop.** With scanners and stones as donors the islands score 1.5 ± 0.6 under those with papers (z = −2.61) and stay at the start. `join` with a part of another kind gives nothing that a run keeps; #332 is closed.

What next: the donors of another family than the heron are no better, but heron descendants tuned against papers are. `42spectrum --changes join` on the djinn with the 16 `best.red` of #184's paper arm as donors gave 58 confirmed better children of 400 (11 with the 13 papers of #327), the best, with Unstable Raccoon IV, 163.9 against the 1,107 at seeds 1 to 3, 0.8 above the best with the heron. Still 12.0 wins against papers per 100 rounds: a better start, not a counter to papers. #337 runs it as a sprint (`experiments/337-join-tuned.json`).

## Joins with papers tuned against papers: `337-join-tuned` (#337)

6th December 2026, a sprint of the lab (`experiments/337-join-tuned.json`): 16 islands from Wobbly Djinn III, optimized on lists, to batch 50, seeds 641 and 642, `42evolve` of a8b8624. The odd islands have `--join 60 --donors` with the 13 papers of #327 (the control, as in #332), the even islands `--join 60` with the 16 `best.red` of the even islands of `184-paper-panel-561` and `-562`: heron descendants of 11 to 18 lines that #184's paper arm tuned against papers (`~/42evolve.lab/join-337/donors`).

```sh
node tools/lab.mjs verdict 337-join-tuned
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 337-join-tuned-641 | 25 | papers | 8 | 161.9 | 1.4 | 163.5 (Iron Daemon V, island 13) |  |  |  |
| 337-join-tuned-641 | 25 | tuned | 8 | 163.0 | 1.2 | 164.5 (Glitchy Jellyfish VII, island 14) | +1.1 | 0.66 | +1.60 |
| 337-join-tuned-641 | 50 | papers | 8 | 161.9 | 1.4 | 163.6 (Spinning Cobra VIII, island 9) |  |  |  |
| 337-join-tuned-641 | 50 | tuned | 8 | 163.6 | 0.7 | 164.6 (Jagged Automaton IV, island 12) | +1.7 | 0.55 | +3.02 |
| 337-join-tuned-642 | 25 | papers | 8 | 161.4 | 0.7 | 162.4 (Haunted Golem IV, island 9) |  |  |  |
| 337-join-tuned-642 | 25 | tuned | 8 | 163.0 | 0.6 | 163.9 (Neon Salamander IV, island 10) | +1.6 | 0.34 | +4.63 |
| 337-join-tuned-642 | 50 | papers | 8 | 161.5 | 0.7 | 162.4 (Doomed Golem VIII, island 9) |  |  |  |
| 337-join-tuned-642 | 50 | tuned | 8 | 163.2 | 0.4 | 163.8 (Mighty Cobra III, island 8) | +1.7 | 0.28 | +5.96 |

Both seeds ran to batch 50, 7.2 hours together; the two sprints give +1.7 ± 0.31 (z = +5.38).

- **Every tuned island keeps a join, and five of the 16 donors carry them** (rule 3 of #337). All 16 `best.red` of the tuned arm have one to three joins on their line (`events.jsonl`). By the longest run of the donor's lines in the warrior (opcode, modifier and modes; the run the djinn itself has subtracted): Unstable Raccoon IV in 5 islands (10 of its 12 lines), Sleepy Vampire II in 4 (9 of 10), Wandering Owl III in 2 (9 of 11), Vicious Raptor V in 1 (9 of 11), Keen Daemon V in 1 (10 of 12); in the other 3 at most half of any donor's lines are left, Keen Daemon V's the most. The hand test had named Unstable Raccoon IV too.
- **The tuned arm reaches the sprint from Twin, not more.** M of the tuned arm (163.6, 163.2) is about the sprint from Twin (163.4, #323), which started with the join made, and 1.3 over the join arm of `327-join` (162.3, 162.2). The control arm repeats `327-join` (161.9, 161.5).
- **All 96 warriors on top of the islands are papers**, in both arms and both seeds (`tools/run-report.mjs`).
- **The best of the tuned arm**, Jagged Automaton IV (seed 641, island 12, warrior 887 of batch 47, 80 lines, Sleepy Vampire II joined to the djinn), benched by itself: 164.3, 164.6, 164.6 at seeds 1 to 3, a mean of **164.5**. Humble Lemur VI, benched again next to it: 164.5, 164.6, 164.2, a mean of 164.4. That is a tie within the noise of the seeds; by rule 2 of #337 it is above, so Jagged Automaton IV goes into `warriors/evolved/94nop/` (185.8 against its run's holdout). Glitchy Jellyfish VII (seed 641, island 14) gives 163.9, 163.7, 163.7.

By kind (`tools/hill-kinds.mjs --bench`, seed 1; wins, losses and ties per 100 rounds against the 321 papers):

| warrior | all | paper | mover | scanner | stone | other | wins, losses, ties against papers |
|---|---|---|---|---|---|---|---|
| Wobbly Djinn III, optimized (the start) | 159.7 | 100.6 | 152.0 | 183.6 | 193.6 | 259.7 | 11.5, 22.3, 66.2 |
| Djinn Raccoon (join 85 of the hand test) | 163.9 | 113.0 | 161.8 | 179.8 | 192.5 | | 12.0, 10.9, 77.1 |
| Humble Lemur VI (#323) | 164.5 | 112.6 | 160.6 | 181.2 | 194.1 | 270.8 | 11.9, 11.2, 76.8 |
| Jagged Automaton IV (tuned, seed 641, island 12) | 164.3 | 114.1 | 163.5 | 177.5 | 192.9 | 272.9 | 11.4, 8.7, 79.9 |
| Glitchy Jellyfish VII (tuned, seed 641, island 14) | 163.9 | 114.3 | 163.5 | 177.4 | 191.5 | 272.3 | 11.9, 9.4, 78.7 |

The same trade as every join so far: losses against papers become ties (22.3 to 8.7 per 100 rounds), the wins stay at 11 to 12, and a few points against scanners go. Against the hill's best 20 (#281) Jagged Automaton IV is 37.1 points short against papers: 10.8 points of the total, of 18.0 over the four kinds (movers 3.8, scanners 2.8, stones 0.7).

**No `--optimize` for Jagged Automaton IV.** Rule 2 of #337 asked for it. The two searches on warriors of the same kind, the best of a sprint with a join, left Keen Weasel VIII at ±0 (#327) and Humble Lemur VI at +0.1 (#323); the issue has 0.8 of its 8 hours left, and the search runs only while the queue has nothing to play. It is a gain to expect from nothing we measured.

**Verdict: keep.** `--join 60` with the papers that #184 tuned against papers as donors moves the mean by +1.7 ± 0.3 over `--join 60` with our 13 papers, from Wobbly Djinn III, optimized. The confirmation run waits for Martin, together with `327-join`'s.

## A join whose donor evolves inside it: `339-mutable` (#339)

6th December 2026, a sprint of the lab (`experiments/339-mutable.json`): 16 islands from Djinn Raccoon (`warriors/djinn-raccoon.red`, join 85 of #337's hand test: Unstable Raccoon IV in front of Wobbly Djinn III, optimized, with a boot that copies it 3,889 cells away; 163.9 against the 1,107 at seeds 1 to 3) on lists, with the changes of `327-join` without `--join`, seed 651, `42evolve` of c3b73c4. The odd islands change the whole warrior (the control), the even ones only the raccoon and the boot (`--mutable 0-11,47-63`, the djinn held still). The question behind it is the wins against papers: every join so far turned losses against papers into ties, and a donor tuned inside the join, with the rest held still, might learn to win.

```sh
node tools/lab.mjs verdict 339-mutable
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 339-mutable-651 | 25 | whole | 8 | 164.2 | 0.2 | 164.4 (Iron Daemon V, island 3) |  |  |  |
| 339-mutable-651 | 25 | range | 8 | 163.9 | 0.3 | 164.4 (Jagged Worm IV, island 8) | −0.3 | 0.13 | −2.17 |

The sprint stopped by its rule at batch 25 (both arms at z ≤ −2 is the stop; the range arm was alone and at −2.17), 1.8 hours. The range arm stays at its start (M 163.9), the whole arm gains 0.3 in 25 batches.

- **All 48 warriors on top of the islands are papers** (`tools/run-report.mjs`).
- **The best of each arm**, benched by itself at seeds 1 to 3: Iron Daemon V (whole, island 3, warrior 507, 72 lines) 164.2, 164.6, 164.8, a mean of **164.5**; Jagged Worm IV (range, island 8, warrior 418, 68 lines) 164.1, 164.1, 164.3, a mean of 164.2. Jagged Automaton IV, benched again next to them: 164.3, 164.6, 164.6. Iron Daemon V ties it to the second decimal (164.52 both), so it isn't added to `warriors/evolved/94nop/` and gets no `--optimize`: rule 3 of #339 named Humble Lemur VI's 164.4 because it was the best when the issue was written, and the best is 164.5 now.

By kind (`tools/hill-kinds.mjs --bench`, seed 1; wins, losses and ties per 100 rounds against the 321 papers):

| warrior | all | paper | mover | scanner | stone | other | wins, losses, ties against papers |
|---|---|---|---|---|---|---|---|
| Djinn Raccoon (the start) | 163.9 | 113.0 | 161.8 | 179.8 | 192.5 | | 12.0, 10.9, 77.1 |
| Iron Daemon V (whole, island 3) | 164.2 | 112.4 | 162.1 | 181.1 | 192.5 | 269.8 | 11.7, 11.0, 77.3 |
| Jagged Worm IV (range, island 8) | 164.1 | 112.3 | 161.4 | 179.9 | 193.4 | 270.7 | 11.7, 11.1, 77.3 |
| Jagged Automaton IV (#337) | 164.3 | 114.1 | 163.5 | 177.5 | 192.9 | 272.9 | 11.4, 8.7, 79.9 |

**Rule 2 of #339, the wins: no.** The range arm's best has 11.7 wins against papers, 0.3 below the start, where the rule asked for 2 above. A raccoon tuned inside the join, the djinn held still, doesn't learn to win against papers in 25 batches; the hand test had said as much (one change in the range is worse 56% of the time, against 36% on the whole warrior). So the alternating sprint that rule 2 would have opened isn't run.

**Verdict: drop.** Changes held to the donor and the boot of a join score 0.3 ± 0.13 below changes on the whole warrior after 25 batches, and win no more against papers. `--mutable` stays, off by default.

## Scanners with a panel of papers: `343-scissors` (#343)

6th December 2026, a sprint of the lab (`experiments/343-scissors.json`): 16 islands from 8 of our scanners, `--island-panels kinds --migrate 0` with the base of `184-paper-panel`, to batch 50, seed 661, `42evolve` of b6e0e26. Islands 2n−1 and 2n start from the nth scanner; the odd islands have the mixed panel of `own` (the control), the even ones `--panel-kind paper`, the 30 strongest papers of the pick's sample. Our scanners lose to papers (2.4 to 11.1 wins and 38 to 85 losses per 100 rounds), so #332 had no wins against papers to bring into a join. The question: does a panel of papers make a scanner into scissors, 20 or more wins per 100 rounds against papers and 120 or more in total (rule 1 of #343)?

```sh
node tools/lab.mjs verdict 343-scissors
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 343-scissors-661 | 25 | mixed | 8 | 134.8 | 8.3 | 143.3 (Zesty Mammoth III, island 5) |  |  |  |
| 343-scissors-661 | 25 | paper | 8 | 119.1 | 9.0 | 133.8 (Glitchy Phantom III, island 6) | −15.7 | 4.33 | −3.63 |
| 343-scissors-661 | 50 | mixed | 8 | 135.2 | 8.1 | 143.4 (Jagged Mammoth III, island 5) |  |  |  |
| 343-scissors-661 | 50 | paper | 8 | 120.6 | 8.2 | 133.8 (best.red, island 6) | −14.5 | 4.09 | −3.56 |

1.4 hours, `"rule": "none"`. The 16 `best.red` against the 1,107 at seed 1, by kind (`tools/hill-kinds.mjs --bench`; wins, losses and ties per 100 rounds against the 321 papers), each scanner with its two islands:

| start | arm | best.red | lines | all | paper | mover | scanner | stone | other | wins, losses, ties against papers |
|---|---|---|---|---|---|---|---|---|---|---|
| Spiky Mongoose XVI (142.9) | mixed | Lunar Puffin VI | 4 | 142.4 | 44.7 | 118.7 | 197.3 | 201.4 | 220.1 | 7.7, 70.7, 21.6 |
| | paper | Cunning Porcupine V | 84 | 125.4 | 81.2 | 121.3 | 133.1 | 154.9 | 214.8 | 4.3, 27.5, 68.2 |
| Cranky Mongoose VI (142.7) | mixed | Gilded Troll IV | 4 | 142.4 | 52.1 | 123.0 | 189.5 | 197.4 | 220.5 | 7.8, 63.4, 28.8 |
| | paper | Jade Gecko VIII | 25 | 123.7 | 73.7 | 124.2 | 128.3 | 158.0 | 215.0 | 4.3, 34.8, 61.0 |
| Restless Gremlin (139.3) | mixed | Tiny Mammoth II | 4 | 142.5 | 52.4 | 119.7 | 191.6 | 198.0 | 219.4 | 7.5, 62.7, 29.8 |
| | paper | Glitchy Phantom III | 26 | 133.9 | 71.1 | 125.2 | 148.8 | 177.7 | 227.1 | 7.4, 43.7, 49.0 |
| Eager Ferret II (135.7) | mixed | Recursive Ferret | 4 | 135.7 | 46.9 | 122.7 | 180.0 | 186.8 | 228.7 | 6.3, 65.7, 28.0 |
| | paper | Keen Termite VI | 17 | 122.8 | 68.3 | 124.6 | 126.2 | 159.8 | 229.4 | 5.3, 42.3, 52.4 |
| Rowdy Stingray (135.6) | mixed | Eternal Bumblebee III | 4 | 133.4 | 45.2 | 120.4 | 176.6 | 185.0 | 222.9 | 5.6, 65.9, 28.5 |
| | paper | Jagged Eel II | 9 | 114.5 | 88.3 | 134.3 | 107.1 | 123.4 | 226.5 | 9.9, 31.5, 58.5 |
| Zesty Coyote (131.0) | mixed | Spinning Zombie V | 4 | 133.1 | 45.6 | 122.2 | 174.0 | 184.4 | 224.0 | 5.7, 65.8, 28.5 |
| | paper | Crimson Python VI | 27 | 115.2 | 86.7 | 121.9 | 103.9 | 136.2 | 215.2 | 2.6, 18.6, 78.8 |
| Scarlet Dodo II (125.0) | mixed | Rabid Hornet VI | 4 | 129.8 | 39.8 | 121.7 | 167.9 | 183.0 | 226.1 | 5.8, 71.7, 22.5 |
| | paper | Iron Squid V | 13 | 120.1 | 91.0 | 127.2 | 109.4 | 140.9 | 219.5 | 8.4, 25.8, 65.8 |
| Undying Imp (115.6) | mixed | Velvet Gecko | 3 | 118.5 | 39.6 | 119.5 | 153.6 | 159.4 | 212.9 | 4.1, 68.6, 27.3 |
| | paper | Unruly Termite V | 18 | 106.6 | 70.3 | 118.3 | 100.8 | 128.4 | 208.4 | 3.2, 36.0, 60.8 |

The paired difference, paper minus mixed, mean ± std. error over the 8 scanners:

| | paper | mover | scanner | stone | other | all | wins against papers | losses | ties |
|---|---|---|---|---|---|---|---|---|---|
| mixed | 45.8 | 121.0 | 178.8 | 186.9 | 221.8 | 134.7 | 6.3 | 66.8 | 26.9 |
| paper | 78.8 | 124.6 | 119.7 | 147.4 | 219.5 | 120.3 | 5.7 | 32.5 | 61.8 |
| paper − mixed | +33.0 ± 4.2 | +3.6 ± 1.7 | −59.1 ± 3.3 | −39.5 ± 4.7 | −2.3 ± 2.0 | −14.5 ± 1.5 | −0.6 ± 1.0 | −34.3 ± 3.7 | +34.9 ± 3.9 |

- **No scissors.** The most wins against papers in the paper arm are Jagged Eel II's 9.9 per 100 rounds, at 114.5 in total; rule 1 asked for 20 and 120. Over the 8 scanners the wins moved by −0.6 ± 1.0: the panel of papers took 34 losses per 100 rounds and made them ties, the same trade as every join and sprint on our papers (#327 to #339), and paid for it with 59 points against scanners and 40 against stones.
- **How they tie: more processes.** Every `best.red` of the paper arm grew, from 3 to 5 lines to 9 to 84, and 7 of the 8 have about 240 processes after 4,000 instructions where the mixed arm's have 58 (`tools/style.mjs`; Iron Squid V has 59 and ties with 814 copies of its code instead). A warrior that a paper's bombs can't kill in time ties. 6 of the 8 still measure as scanners; Jagged Eel II is a stone, Unruly Termite V writes fields without copies. The top 3 of islands 8 and 10 are stones and those of island 12 papers (`tools/run-report.mjs`).
- **The mixed arm kept its designs.** All 8 `best.red` are the 3- or 4-line scan of their start (`SPL MOV MOV DJN`, `SPL MOV DJN`), within 4.8 points of it; Restless Gremlin's mixed island went from 5 lines to 4 and from 139.3 to 142.5.
- **No `--optimize`**: the best of the experiment, Tiny Mammoth II (142.5), is 22 points under Jagged Automaton IV, more than any search has found (7.5 at most, #309).

**Verdict: report, and rule 2 of #343: drop.** A panel of papers doesn't turn our scanners into scissors in 50 batches; it turns them into warriors that tie papers with many processes, and the total falls by 14.5 ± 1.5. Wins against papers are what neither a panel nor a join has found so far; #345 (`--tie-points 0.5`) asks whether a selection that pays less for a tie looks for them.

## Our best and the hill's best 20 by wins, losses and ties

6th December 2026, without a run: the hill's best 20 (#245) and Jagged Automaton IV, each benched against the 1,107 at seed 1 (`tools/tournament.mjs --bench --json`), wins, losses and ties per 100 rounds against each kind (the kinds of `tools/hill-kinds.mjs`). The best 20 fall into two groups by their wins against papers: 10 with 17 to 28 (Arvon, Azathoth, pst_v4, Borgir, Hullabaloo, Hullab3loo, King of Metal, Tolypeutes, lzma2, Shadow Weaver; 182.0 on average) and 10 with 41 to 57 (Kaitain, King Cobra, The Collective, Kusanagi, Excalibur, Discord (decoy), clrsrc, Ghost Murmur, Escaped Experiment, HazyLazy C 11; 181.3).

| warrior | against papers | movers | scanners | stones |
|---|---|---|---|---|
| Jagged Automaton IV (164.5) | 11.4, 8.7, 79.9 | 35.9, 8.4, 55.7 | 52.8, 28.2, 18.9 | 56.5, 20.1, 23.4 |
| the 10 of the best 20 with fewer wins against papers | 25.5, 15.1, 59.4 | 45.8, 11.7, 42.5 | 63.9, 25.3, 10.8 | 63.5, 22.2, 14.3 |
| the other 10 | 47.4, 28.4, 24.3 | 59.9, 26.0, 14.0 | 57.7, 35.4, 6.9 | 58.8, 32.7, 8.6 |

- **Our best loses no more than the hill's best; it kills less.** Against every kind Jagged Automaton IV has as few losses as the first group or fewer (8.7 against papers where they have 15.1), and against papers, movers and stones fewer than both groups. The whole gap is ties that the hill's best turn into wins: 20 more ties per 100 rounds against papers, 13 against movers, 8 against scanners, 9 against stones.
- **Every gain of the lab so far went the other way.** Joins (#327, #337) and the sprints from them turned losses into ties, and a panel of papers did the same to our scanners (`343-scissors`, +34.9 ties, −0.6 wins). The selection pays a tie a third of a win, and a warrior that ties 80 rounds of 100 has no cheap step left there; #345 (`--tie-points 0.5`) asks whether paying less for a tie makes the evolver look for kills.
- Arvon, Azathoth and pst_v4 give the same wins, losses and ties against every kind to the tenth.

## Ties worth half a point in the selection: `345-ties` (#345)

6th December 2026, a sprint of the lab (`experiments/345-ties.json`): 16 islands from Jagged Automaton IV (164.5 against the 1,107; 11.4 wins, 8.7 losses, 79.9 ties per 100 rounds against the 321 papers) on lists, with the changes of `339-mutable`, to batch 50, seed 671, `42evolve` of db9e133. The odd islands select with a tie worth 1 (the control), the even ones with `--tie-points 0.5` (the screen, the push-off, the estimate; the bench stays 3/1/0). The question behind it is the wins against papers: our best ties where the hill's best win (the section above), and the default selection gives a win only 2 points more than a tie.

```sh
node tools/lab.mjs verdict 345-ties
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 345-ties-671 | 25 | tie1 | 8 | 164.5 | 0.4 | 165.0 (Nervous Hornet II, island 3) |  |  |  |
| 345-ties-671 | 25 | tie05 | 8 | 164.4 | 0.4 | 164.8 (Eternal Squid VI, island 4) | −0.1 | 0.20 | −0.50 |
| 345-ties-671 | 50 | tie1 | 8 | 164.5 | 0.4 | 165.2 (Cosmic Hornet V, island 3) |  |  |  |
| 345-ties-671 | 50 | tie05 | 8 | 164.3 | 0.4 | 165.0 (Unruly Python II, island 2) | −0.2 | 0.20 | −0.83 |

One seed, 3.5 hours: z ≤ 0 after the first sprint drops the arm.

- **Neither arm moves.** M is 164.5 and 164.3 at batch 50, the start 164.5: 50 batches from Jagged Automaton IV change nothing, with either selection. All 48 warriors on top of the islands are papers of 78 to 97 lines, the start's design (`tools/run-report.mjs`).
- **The best of each arm**, benched by itself at seeds 1 to 3: Cosmic Hornet V (tie1, island 3, warrior 883 of batch 47) 164.28, 164.58, 164.62, a mean of **164.49**; Unruly Python II (tie05, island 2, warrior 845 of batch 44) 164.25, 163.90, 164.01, a mean of 164.05. Jagged Automaton IV, benched again next to them: 164.33, 164.62, 164.60, a mean of 164.52. No new best, so nothing goes into `warriors/evolved/94nop/` and no `--optimize` (rule 3 of #345).
- **Rule 2 of #345, the wins: no.** The 16 `best.red` against the 1,107 at seed 1, wins, losses and ties per 100 rounds against the 321 papers, mean ± std. error over the 8 islands of each arm:

| arm | all | wins against papers | losses | ties | most wins |
|---|---|---|---|---|---|
| tie1 | 164.2 | 11.4 ± 0.19 | 8.5 | 80.1 | 11.8 |
| tie05 | 164.0 | 11.6 ± 0.09 | 8.8 | 79.6 | 11.9 |

  The rule asked for 13.4 wins for the tie arm's best; Unruly Python II has 11.4 (11.2 and 11.4 at seeds 2 and 3), and no island of the arm has more than 11.9. Against movers, scanners and stones the two bests are within 1.3 of Jagged Automaton IV (by kind at seed 1: 114.0 and 114.2 against papers, its 114.1).

The selection was different: the panel averages of the tie arm's top members are 99 to 112, those of the control 126 to 132, so a tie counted for less there. The children it chose from were the same, and none of them won more. What a selection pays for wins doesn't help when no change makes them.

**Verdict: drop.** A tie worth 0.5 in the selection ends 0.2 ± 0.2 below the default after 50 batches from Jagged Automaton IV and adds 0.2 ± 0.2 wins against papers per 100 rounds. `--tie-points` stays at 1 by default.

## The confirmation of the joins: `337-join-confirm` (#337)

6th–7th December 2026, a confirmation of the lab on Martin's word (`experiments/337-join-confirm.json`, test bed 4): one sprint from Wobbly Djinn III, optimized, on lists, 15 islands, 5 per arm, to batch 200, seed 643, `42evolve` of a8b8624 as in `327-join` and `337-join-tuned`. Island i has arm (i − 1) mod 3: `plain` (the control), `papers` (`--join 60` with the 13 papers of #327) and `tuned` (`--join 60` with the 16 papers that #184 tuned against papers, `~/42evolve.lab/join-337/donors`).

```sh
node tools/lab.mjs verdict 337-join-confirm
```

| run | batch | arm | tries | mean | std. dev. | best | minus control | std. error | z |
|---|---|---|---|---|---|---|---|---|---|
| 337-join-confirm-643 | 25 | plain | 5 | 159.9 | 0.1 | 160.1 (Jolly Automaton III, island 10) |  |  |  |
| 337-join-confirm-643 | 25 | papers | 5 | 161.7 | 0.9 | 163.2 (Cunning Tardigrade III, island 2) | +1.8 | 0.43 | +4.28 |
| 337-join-confirm-643 | 25 | tuned | 5 | 163.1 | 0.6 | 163.5 (Bouncy Basilisk IV, island 6) | +3.2 | 0.28 | +11.66 |
| 337-join-confirm-643 | 50 | plain | 5 | 159.9 | 0.2 | 160.2 (Merry Automaton VI, island 10) |  |  |  |
| 337-join-confirm-643 | 50 | papers | 5 | 162.3 | 0.5 | 163.2 (Cunning Tardigrade III, island 2) | +2.4 | 0.25 | +9.63 |
| 337-join-confirm-643 | 50 | tuned | 5 | 163.3 | 0.8 | 164.0 (Wild Basilisk VIII, island 6) | +3.4 | 0.35 | +9.64 |
| 337-join-confirm-643 | 75 | plain | 5 | 160.0 | 0.2 | 160.4 (Sly Automaton VIII, island 10) |  |  |  |
| 337-join-confirm-643 | 75 | papers | 5 | 162.1 | 0.3 | 162.7 (Infinite Tardigrade XI, island 2) | +2.1 | 0.17 | +12.82 |
| 337-join-confirm-643 | 75 | tuned | 5 | 163.4 | 0.7 | 164.2 (Yawning Basilisk XIV, island 6) | +3.4 | 0.34 | +10.01 |
| 337-join-confirm-643 | 100 | plain | 5 | 160.0 | 0.3 | 160.6 (Wicked Automaton VIII, island 10) |  |  |  |
| 337-join-confirm-643 | 100 | papers | 5 | 162.0 | 0.6 | 162.6 (Volatile Tardigrade XII, island 2) | +2.0 | 0.29 | +6.87 |
| 337-join-confirm-643 | 100 | tuned | 5 | 163.2 | 0.7 | 164.0 (Tiny Basilisk XIII, island 6) | +3.2 | 0.35 | +9.29 |
| 337-join-confirm-643 | 125 | plain | 5 | 160.0 | 0.3 | 160.4 (Spiky Automaton XI, island 10) |  |  |  |
| 337-join-confirm-643 | 125 | papers | 5 | 162.0 | 0.5 | 162.6 (Noble Tardigrade XII, island 2) | +2.0 | 0.26 | +7.78 |
| 337-join-confirm-643 | 125 | tuned | 5 | 163.3 | 0.7 | 164.0 (Velvet Jellyfish XIX, island 12) | +3.3 | 0.33 | +10.26 |
| 337-join-confirm-643 | 150 | plain | 5 | 160.0 | 0.2 | 160.4 (Golden Automaton XIII, island 10) |  |  |  |
| 337-join-confirm-643 | 150 | papers | 5 | 162.0 | 0.6 | 162.7 (Eternal Pangolin XV, island 5) | +2.0 | 0.28 | +7.13 |
| 337-join-confirm-643 | 150 | tuned | 5 | 163.3 | 0.7 | 164.1 (Yawning Jellyfish XIV, island 12) | +3.3 | 0.35 | +9.34 |
| 337-join-confirm-643 | 175 | plain | 5 | 160.0 | 0.3 | 160.4 (Sly Automaton XIX, island 10) |  |  |  |
| 337-join-confirm-643 | 175 | papers | 5 | 162.0 | 0.6 | 162.7 (Lunar Pangolin XIV, island 5) | +2.0 | 0.30 | +6.56 |
| 337-join-confirm-643 | 175 | tuned | 5 | 163.3 | 0.7 | 164.1 (Yawning Jellyfish XIV, island 12) | +3.3 | 0.35 | +9.48 |
| 337-join-confirm-643 | 200 | plain | 5 | 160.0 | 0.3 | 160.4 (Wild Automaton XXVI, island 10) |  |  |  |
| 337-join-confirm-643 | 200 | papers | 5 | 162.0 | 0.7 | 162.7 (Hollow Pangolin XXIII, island 5) | +2.0 | 0.32 | +6.33 |
| 337-join-confirm-643 | 200 | tuned | 5 | 163.4 | 0.8 | 164.2 (Jolly Jellyfish XXV, island 12) | +3.4 | 0.37 | +9.22 |

13.0 of the 15 hours.

- **Both joins hold on a new seed.** `papers` +2.0 ± 0.3 over plain at batch 200 (+2.4 in `327-join`), `tuned` +3.4 ± 0.4; `tuned` over `papers` is +1.4 here (+1.7 ± 0.3 in `337-join-tuned`).
- **Nothing climbs past batch 50.** The means of the arms at batches 50 and 200: plain 159.9 and 160.0, papers 162.3 and 162.0, tuned 163.3 and 163.4. After batch 50 only island 12 (tuned) gains more than 0.5 (163.5 to 164.2), and no arm's mean moves by more than 0.3. From a design that is there, a sprint has what it finds by batch 50, and 150 more batches are 9.5 hours for nothing.
- **All 45 warriors on top of the islands are papers** (`tools/run-report.mjs`).
- **The best of the run**, Jolly Jellyfish XXV (tuned, island 12, 164.2 at batch 200), benched by itself: 163.9, 163.4, 163.9 at seeds 1 to 3, a mean of 163.7, below Jagged Automaton IV's 164.5. Nothing goes into `warriors/evolved/94nop/`, and no `--optimize` (three searches on the best of a sprint with a join found nothing, #337).

By kind (`tools/hill-kinds.mjs --bench`, seed 1; wins, losses and ties per 100 rounds against the 321 papers), the `best.red` of the best island of each arm:

| warrior | all | paper | mover | scanner | stone | other | wins, losses, ties against papers |
|---|---|---|---|---|---|---|---|
| Sly Automaton VIII (plain, island 10) | 159.7 | 100.4 | 152.2 | 183.6 | 193.9 | 259.8 | 11.4, 22.4, 66.3 |
| Toxic Pangolin X (papers, island 5) | 161.9 | 110.5 | 159.6 | 178.3 | 190.1 | 268.9 | 10.3, 10.0, 79.7 |
| Jolly Jellyfish XXV (tuned, island 12) | 163.9 | 114.9 | 163.3 | 177.4 | 190.9 | 272.8 | 12.1, 9.3, 78.6 |

The plain arm stays where the djinn started (100.6 against papers, 22.3 losses). Both joins make the trade of every join so far: losses against papers become ties, the wins stay at 10 to 12, and 5 to 6 points against scanners go.

**Verdict: keep, confirmed.** `--join 60` with papers tuned against papers as donors is the best way we have from a paper: +3.4 ± 0.4 over plain islands at batch 200 on a third seed. `join` stays an option, off by default, since it needs a folder of donors. Sprints from a design stop at batch 50: what comes after it is noise.

## One change at a time against papers: `42spectrum` on Jagged Automaton IV (#345)

7th December 2026, a hand test after `345-ties` (`~/42evolve.lab/ties-345/spectrum2.sh`, 55 minutes): does any single change of a list make our best win more against papers? `42spectrum` on Jagged Automaton IV against the 321 papers of the hill, one call per kind, 200 children each, the whole warrior mutable, 50 rounds and 200 to confirm:

```sh
42spectrum --opponents <the 321 papers> --panel 321 --children 200 --rounds 50 --confirm-rounds 200 \
  --seed 1 --threads 32 --changes <kind> --mutable 0-79 --write children jagged-automaton-iv.red
```

Jagged Automaton IV scores 115.1 against the papers. Children of 200 in percent, the mean change in points and the best confirmed one:

| change | identical | fatal | worse | same | better, confirmed | mean Δ | best |
|---|---|---|---|---|---|---|---|
| opcode | 7.5 | 6.5 | 16.5 | 64.5 | 5.0 | −4.7 | +3.6 |
| modifier | 45.0 | 3.0 | 13.5 | 36.5 | 2.0 | −4.0 | +3.3 |
| a-mode | 14.0 | 4.0 | 20.5 | 60.0 | 1.5 | −4.2 | +3.3 |
| b-mode | 18.5 | 5.5 | 13.0 | 62.0 | 1.0 | −4.0 | +3.1 |
| a-operand | 3.5 | 5.5 | 22.0 | 66.0 | 3.0 | −4.4 | +3.3 |
| b-operand | 2.0 | 3.0 | 18.5 | 76.0 | 0.5 | −3.4 | +2.9 |
| org | 1.0 | 84.5 | 14.5 | 0.0 | 0.0 | −90.6 | |
| replace | 0.0 | 6.5 | 28.5 | 58.5 | 6.5 | −9.1 | +3.5 |
| insert | 0.0 | 7.5 | 28.0 | 62.5 | 2.0 | −11.0 | +3.0 |
| delete | 0.0 | 5.0 | 52.5 | 36.0 | 6.5 | −10.3 | +3.3 |
| duplicate | 0.0 | 6.0 | 27.0 | 66.5 | 0.5 | −9.4 | +1.9 |
| move | 0.5 | 17.0 | 30.5 | 46.0 | 6.0 | −18.4 | +3.5 |
| crossover-insert | 0.0 | 6.0 | 25.0 | 67.5 | 1.5 | −8.3 | +3.0 |
| crossover-replace | 0.0 | 13.0 | 31.0 | 52.5 | 3.5 | −14.6 | +3.5 |
| related-opcode | 0.5 | 0.0 | 15.0 | 83.0 | 1.5 | −1.9 | +1.9 |
| related-mode | 12.5 | 3.0 | 17.5 | 64.0 | 2.5 | −4.0 | +3.3 |
| shared-constant | 0.5 | 0.0 | 12.5 | 87.0 | 0.0 | −0.7 | |
| tune | 0.0 | 0.0 | 5.0 | 95.0 | 0.0 | −0.3 | |
| random-loop | 0.0 | 9.0 | 20.5 | 70.5 | 0.0 | −11.9 | |
| shared-target | 0.0 | 0.5 | 9.0 | 90.5 | 0.0 | −1.0 | |

87 of the 3,800 children are confirmed better, by up to 3.6 points. Each benched against the 321 papers, 100 rounds, seed 1 (wins, losses, ties per 100 rounds):

| | score | wins | losses | ties |
|---|---|---|---|---|
| Jagged Automaton IV | 115.1 | 11.8 | 8.5 | 79.8 |
| the 87 children, mean | 117.9 | 11.1 | 4.3 | 84.6 |
| the most wins of the 87 | | 11.9 | | |

- **No single change wins more against papers.** All 87 gain by turning half of the losses into ties; none has 0.1 wins more than its parent.
- **83 of the 87 break the same part**: 80 change an instruction between 11 and 17 (counted from 0), the paper the boot starts, and 3 the `SPL` at 76 that starts it. A copy with that paper broken loses less to papers (PRION-6 34 losses of 100 to 8, Tyrant 32 to 9).
- **Against the hill that part is worth more than it costs.** The 8 best children by score against papers, benched against the 1,107 at seed 1: 154.3 to 157.6, where Jagged Automaton IV has 164.3. They lose 9 more rounds of 100 against scanners and stones.

So from our best, neither a single change (this test) nor the constants, fields and pairs of `--optimize` (#337, 0 steps) nor a selection that pays less for a tie (`345-ties`) gives wins against papers. What is left is a design that kills papers, the question of #281.
