// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl

// The evolver's genome (evolver/genome.c) and push-off (evolver/pushoff.c):
// references survive every edit, every child is a valid warrior, the text of
// a genome assembles back to its code, the state form reads back, and the
// SD-score has the values computed by hand in test/diversity.test.js, and
// warriors get names.
// Prints "ok" and exits 0, or names the first failure and exits 1.
//
//   cc -O2 -Ilib -Ievolver -o evolver-test test/c/evolver-test.c evolver/genome.c evolver/pushoff.c evolver/names.c lib/42mars.c -lm

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "42mars.h"
#include "genome.h"
#include "names.h"
#include "pushoff.h"

static int failures = 0;
#define CHECK(c, ...)                                     \
  do {                                                    \
    if (!(c)) {                                           \
      if (failures++ < 10) {                              \
        fprintf(stderr, "%s:%d: ", __FILE__, __LINE__);   \
        fprintf(stderr, __VA_ARGS__);                     \
        fputc('\n', stderr);                              \
      }                                                   \
    }                                                     \
  } while (0)

#define CORE 8000u

static int valid(const genome *g, uint32_t max_length) {
  if (g->len < 1 || g->len > max_length || g->start >= g->len) return 0;
  for (uint32_t i = 0; i < g->len; i++) {
    const gene *x = &g->g[i];
    if (x->op >= GENOME_OPCODES || x->mod > 6 || x->am > 7 || x->bm > 7) return 0;
    if (x->a >= (x->aref ? g->len : CORE) || x->b >= (x->bref ? g->len : CORE)) return 0;
  }
  return 1;
}

// A genome where instruction i carries the tag i in its B value and
// references instruction (i * 7 + 3) % len with its A operand.
static void tagged(genome *g, uint32_t len) {
  memset(g, 0, sizeof *g);
  g->len = len;
  g->start = len / 2;
  for (uint32_t i = 0; i < len; i++) {
    g->g[i].aref = 1;
    g->g[i].a = (i * 7 + 3) % len;
    g->g[i].b = 1000 + i;
  }
}

static uint32_t tag(const genome *g, uint32_t i) { return g->g[i].b - 1000; }

static void test_rebuild(void) {
  rng r = rng_seed(1, 2, 3);
  genome a, c;
  slot s[GENOME_MAX];
  for (int round = 0; round < 2000; round++) {
    const uint32_t len = 2 + rng_below(&r, 40);
    tagged(&a, len);
    // a random order of A's instructions, some left out, some new ones between
    uint32_t n = 0;
    uint8_t kept[GENOME_MAX] = {0};
    uint32_t order[GENOME_MAX];
    for (uint32_t i = 0; i < len; i++) order[i] = i;
    for (uint32_t i = len; i > 1; i--) {
      const uint32_t j = rng_below(&r, i), t = order[i - 1];
      order[i - 1] = order[j];
      order[j] = t;
    }
    for (uint32_t i = 0; i < len; i++) {
      if (rng_below(&r, 4) == 0 && n) continue; // left out
      if (rng_below(&r, 5) == 0) s[n++] = (slot){SLOT_NEW, 0};
      s[n++] = (slot){SLOT_A, order[i]};
      kept[order[i]] = 1;
    }
    genome_rebuild(&c, &a, &a, s, n, CORE, &r);
    CHECK(valid(&c, GENOME_MAX), "rebuild gave an invalid genome");
    for (uint32_t i = 0; i < n; i++) {
      if (s[i].src != SLOT_A) continue;
      const uint32_t old = s[i].idx, target = a.g[old].a;
      CHECK(c.g[i].aref, "a reference became a value");
      const uint32_t now = tag(&c, c.g[i].a);
      if (kept[target]) {
        CHECK(now == target, "a reference to a kept instruction moved: %u, not %u", now, target);
      } else {
        // the next instruction of A that is left, else the one before
        uint32_t expect = UINT32_MAX;
        for (uint32_t t = target + 1; t < len && expect == UINT32_MAX; t++)
          if (kept[t]) expect = t;
        for (uint32_t t = target; t-- > 0 && expect == UINT32_MAX;)
          if (kept[t]) expect = t;
        CHECK(now == expect, "a reference to gone %u points at %u, not %u", target, now, expect);
      }
    }
    if (kept[a.start]) CHECK(tag(&c, c.start) == a.start, "the start moved");
  }
}

static void test_duplicate_and_crossover(void) {
  rng r = rng_seed(4, 5, 6);
  genome a, b, c;
  slot s[GENOME_MAX];
  for (int round = 0; round < 2000; round++) {
    const uint32_t len = 3 + rng_below(&r, 30);
    tagged(&a, len);
    // a block [from, from + k) of b copied in front of a's instruction q
    const uint32_t k = 1 + rng_below(&r, len - 1), from = rng_below(&r, len - k + 1), q = rng_below(&r, len + 1);
    uint32_t n = 0;
    for (uint32_t i = 0; i < q; i++) s[n++] = (slot){SLOT_A, i};
    for (uint32_t i = 0; i < k; i++) s[n++] = (slot){SLOT_B, from + i};
    for (uint32_t i = q; i < len; i++) s[n++] = (slot){SLOT_A, i};
    // duplicate (b == a): copies reference copies inside the block, else the originals
    genome_rebuild(&c, &a, &a, s, n, CORE, &r);
    CHECK(valid(&c, GENOME_MAX), "duplicate gave an invalid genome");
    for (uint32_t i = 0; i < k; i++) {
      const uint32_t at = q + i, target = a.g[from + i].a;
      CHECK(c.g[at].aref && tag(&c, c.g[at].a) == target, "a duplicated reference points elsewhere");
      const int inside = target >= from && target < from + k;
      CHECK(inside == (c.g[at].a >= q && c.g[at].a < q + k), "a duplicated reference to %s the block",
            inside ? "inside" : "outside");
    }
    // crossover (b another genome): references out of the block become offsets
    tagged(&b, len);
    for (uint32_t i = 0; i < len; i++) b.g[i].b = 5000 + i;
    genome_rebuild(&c, &a, &b, s, n, CORE, &r);
    CHECK(valid(&c, GENOME_MAX), "crossover gave an invalid genome");
    m42_instruction code[GENOME_MAX], bcode[GENOME_MAX];
    genome_code(&c, CORE, code);
    genome_code(&b, CORE, bcode);
    for (uint32_t i = 0; i < k; i++) {
      const uint32_t at = q + i, target = b.g[from + i].a;
      if (target >= from && target < from + k) {
        CHECK(c.g[at].aref && c.g[at].a == q + (target - from), "an inner crossover reference is wrong");
      } else {
        CHECK(!c.g[at].aref && code[at].a == bcode[from + i].a, "an outer crossover reference lost its offset");
      }
    }
  }
}

// graft (#308): the donor's block and an SPL to its start right after a line
// the parent runs; every line of the parent keeps its references and the
// start, the block keeps its inner references and the offsets of the others.
static void test_graft(void) {
  rng r = rng_seed(7, 8, 9);
  genome a, b, c;
  { // a part without the donor's start does not apply
    tagged(&a, 5);
    tagged(&b, 6);
    b.start = 4;
    const uint8_t all[5] = {1, 1, 1, 1, 1};
    c = a;
    CHECK(!genome_graft(&c, &b, 0, 4, all, &r, CORE, GENOME_MAX, 0) && !memcmp(&c, &a, sizeof a),
          "a part without the donor's start applied");
    CHECK(genome_graft(&c, &b, 0, 5, all, &r, CORE, GENOME_MAX, 0) && c.len == 11, "a part with the start did not apply");
  }
  for (int round = 0; round < 2000; round++) {
    const uint32_t len = 1 + rng_below(&r, 30), dlen = 1 + rng_below(&r, 20);
    tagged(&a, len);
    tagged(&b, dlen);
    for (uint32_t i = 0; i < dlen; i++) b.g[i].b = 5000 + i;
    for (uint32_t i = 0; i < len; i++) a.g[i].op = (uint8_t)rng_below(&r, GENOME_OPCODES);
    const uint32_t k = 1 + rng_below(&r, dlen), from = rng_below(&r, dlen - k + 1);
    b.start = from + rng_below(&r, k);
    uint8_t run[GENOME_MAX];
    uint32_t cand = 0;
    for (uint32_t i = 0; i < len; i++) {
      run[i] = rng_below(&r, 3) != 0;
      cand += run[i] && a.g[i].op != 12 && a.g[i].op != 13;
    }
    const uint32_t max = rng_below(&r, 4) ? GENOME_MAX : len + k + rng_below(&r, 2);
    c = a;
    uint32_t at = UINT32_MAX;
    const int ok = genome_graft(&c, &b, from, k, run, &r, CORE, max, &at);
    if (!cand || len + k + 1 > max) {
      CHECK(!ok && !memcmp(&c, &a, sizeof a), "a graft without room or a line to follow applied");
      continue;
    }
    CHECK(ok && c.len == len + k + 1 && valid(&c, max) && at <= len + 1, "a graft gave an invalid genome");
    // the SPL: one line, after a line of a that runs and is no DAT or JMP, to the donor's start
    uint32_t spl = UINT32_MAX;
    for (uint32_t i = 0; i < c.len; i++)
      if (i < at || i >= at + k)
        if (c.g[i].b < 1000) spl = spl == UINT32_MAX ? i : UINT32_MAX - 1;
    CHECK(spl < c.len && spl > 0, "not one SPL");
    if (spl >= c.len || spl == 0) continue;
    const gene *g = &c.g[spl], *before = &c.g[spl - 1]; // the block goes in front of a line, never between it and the SPL
    CHECK(g->op == GENOME_SPL && g->am == 1 && g->aref && g->a == at + (b.start - from), "the SPL does not go to the start");
    CHECK(before->b >= 1000 && before->b < 5000 && run[before->b - 1000] && before->op != 12 &&
              before->op != 13,
          "the SPL is not right after a line that runs");
    // the lines of a, in order, each referencing the same line as before, and the start
    uint32_t next = 0;
    for (uint32_t i = 0; i < c.len; i++) {
      if (i == spl || (i >= at && i < at + k)) continue;
      CHECK(tag(&c, i) == next, "line %u of the parent is not in its place", next);
      CHECK(c.g[i].aref && tag(&c, c.g[i].a) == a.g[next].a, "a reference of the parent moved");
      next++;
    }
    CHECK(next == len && tag(&c, c.start) == a.start, "the start moved");
    m42_instruction code[GENOME_MAX], bcode[GENOME_MAX];
    genome_code(&c, CORE, code);
    genome_code(&b, CORE, bcode);
    for (uint32_t i = 0; i < k; i++) {
      const uint32_t target = b.g[from + i].a;
      CHECK(c.g[at + i].b == 5000 + from + i, "the block is not the donor's lines");
      if (target >= from && target < from + k) {
        CHECK(c.g[at + i].aref && c.g[at + i].a == at + (target - from), "an inner reference of the block is wrong");
      } else {
        CHECK(!c.g[at + i].aref && code[at + i].a == bcode[from + i].a, "an outer reference of the block lost its offset");
      }
    }
  }
}

// join (#327): a warrior of a file, as 42spectrum reads it (the test runs in
// the repository's root).
static int load_file(genome *g, const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  static char src[1 << 16];
  const size_t n = fread(src, 1, sizeof src - 1, f);
  fclose(f);
  m42_rules rules = m42_rules_94();
  int status;
  m42_warrior *w = m42_assemble_new(src, n, &rules, 0, 0, &status);
  const int ok = w && m42_warrior_ok(w);
  if (ok) genome_from_code(g, m42_warrior_code(w), m42_warrior_length(w), m42_warrior_start(w), CORE);
  m42_warrior_free(w);
  return ok;
}

// join (#327): Scarlet Heron joined to Wobbly Djinn III, optimized at
// distance 2000 is Twin, written by hand (#323); on random genomes the
// donor's lines and the parent's keep their references, the boot copies the
// donor to `distance` cells after it and starts both.
static void test_join(void) {
  genome heron, djinn, twin, c;
  if (!load_file(&heron, "warriors/evolved/94nop/scarlet-heron.red") ||
      !load_file(&djinn, "warriors/evolved/94nop/wobbly-djinn-iii-optimized.red") ||
      !load_file(&twin, "warriors/twin.red")) {
    CHECK(0, "cannot read the warriors of Twin (run in the repository's root)");
    return;
  }
  c = djinn;
  CHECK(genome_join(&c, &heron, 2000, CORE, 100) && genome_hash(&c, CORE) == genome_hash(&twin, CORE),
        "the join of Scarlet Heron into Wobbly Djinn III, optimized is not Twin");
  c = djinn;
  CHECK(!genome_join(&c, &heron, 2000, CORE, 58) && !memcmp(&c, &djinn, sizeof c), "a join past the length applied");
  CHECK(genome_join(&c, &heron, 2000, CORE, 59) && c.len == 59, "a join of exactly the length did not apply");
  rng r = rng_seed(27, 3, 27);
  genome a, b;
  for (int round = 0; round < 2000; round++) {
    const uint32_t len = 1 + rng_below(&r, 40), k = 1 + rng_below(&r, 30), dist = 100 + rng_below(&r, CORE - 200);
    tagged(&a, len);
    tagged(&b, k);
    for (uint32_t i = 0; i < k; i++) b.g[i].b = 5000 + i;
    b.start = rng_below(&r, 2) ? 0 : rng_below(&r, k);
    const uint32_t need = len + 2 * k + 4 + (b.start != 0), max = rng_below(&r, 3) ? GENOME_MAX : need - 1 + rng_below(&r, 2);
    c = a;
    const int ok = genome_join(&c, &b, dist, CORE, max);
    if (need > max) {
      CHECK(!ok && !memcmp(&c, &a, sizeof a), "a join past max_length applied");
      continue;
    }
    CHECK(ok && c.len == need && valid(&c, max), "a join gave an invalid genome");
    for (uint32_t i = 0; i < k; i++)
      CHECK(c.g[i].b == 5000 + i && c.g[i].aref && c.g[i].a == b.g[i].a, "the donor's line %u moved or lost its reference", i);
    for (uint32_t i = 0; i < len; i++)
      CHECK(tag(&c, k + i) == i && c.g[k + i].aref && c.g[k + i].a == k + a.g[i].a, "the parent's line %u moved", i);
    const uint32_t boot = k + len, spl = boot + k, jmp = spl + 1 + (b.start != 0), src = jmp + 1, dst = src + 1;
    CHECK(c.start == boot, "the start is not the boot");
    m42_instruction code[GENOME_MAX];
    genome_code(&c, CORE, code);
    for (uint32_t j = 0; j < k; j++)
      CHECK(code[boot + j].opcode == 0 && code[boot + j].modifier == 6 && code[boot + j].a_mode == 6 &&
                code[boot + j].b_mode == 3 && boot + j + code[boot + j].a == src && boot + j + code[boot + j].b == dst,
            "boot line %u is no MOV.I {src, <dst", j);
    CHECK(code[spl].opcode == GENOME_SPL && (spl + code[spl].a) % CORE == k + a.start, "the SPL does not go to the parent's start");
    if (b.start)
      CHECK(code[spl + 1].opcode == 1 && code[spl + 1].a_mode == 0 && code[spl + 1].a == b.start &&
                spl + 1 + code[spl + 1].b == dst,
            "no ADD.AB #start, dst");
    CHECK(code[jmp].opcode == 13 && code[jmp].a_mode == 2 && jmp + code[jmp].a == dst, "no JMP @dst");
    CHECK(code[src].opcode == 12 && (src + code[src].a) % CORE == k, "src does not point behind the donor");
    CHECK(code[dst].opcode == 12 && (dst + code[dst].b) % CORE == k + dist, "dst does not point behind the copy");
  }
}

// --mutable (#339): genomes with some lines held still (each line with the
// chance 1/2, at least one of either). Every kind of change, crossover with
// another such genome, leaves the held lines as they were and in their
// order, each with its reference to a held line (the B value tags it), with
// no new line between two held lines next to each other, and
// the start on its line when that line is held; the lines that may change
// do change; the state form keeps which lines are held.
static void held_genome(genome *g, rng *r, uint32_t len) {
  genome_random(g, r, CORE, len);
  uint32_t held[GENOME_MAX], n = 0;
  for (uint32_t i = 0; i < len; i++) g->g[i].fixed = (uint16_t)rng_below(r, 2);
  g->g[rng_below(r, len)].fixed = 0;
  g->g[rng_below(r, len)].fixed = 1;
  for (uint32_t i = 0; i < len; i++)
    if (g->g[i].fixed) held[n++] = i;
  for (uint32_t i = 0; i < len; i++)
    if (g->g[i].fixed) g->g[i].aref = 1, g->g[i].a = held[rng_below(r, n)], g->g[i].bref = 0, g->g[i].b = 1000 + i;
}

static void test_mutable(void) {
  rng r = rng_seed(39, 3, 39);
  uint32_t applied = 0, changed = 0;
  for (int round = 0; round < 400; round++) {
    genome a, b, c, back;
    const uint32_t len = 2 + rng_below(&r, 40), max = len + rng_below(&r, 3) * 10;
    held_genome(&a, &r, len);
    held_genome(&b, &r, 2 + rng_below(&r, 40));
    uint32_t held[GENOME_MAX], n = 0;
    for (uint32_t i = 0; i < len; i++)
      if (a.g[i].fixed) held[n++] = i;
    for (int kind = 0; kind < CH_COUNT; kind++) {
      c = a;
      if (!genome_change(&c, &b, &r, CORE, max, kind)) {
        CHECK(!memcmp(&c, &a, sizeof a), "%s did not apply and changed the genome", genome_change_name(kind));
        continue;
      }
      applied++;
      changed += genome_hash(&c, CORE) != genome_hash(&a, CORE);
      CHECK(valid(&c, max), "%s gave an invalid genome", genome_change_name(kind));
      CHECK(genome_held(&c) == n, "%s: %u lines held, not %u", genome_change_name(kind), genome_held(&c), n);
      for (uint32_t i = 0, k = 0; i < c.len && k < n; i++) {
        if (!c.g[i].fixed) continue;
        const gene *x = &c.g[i], *y = &a.g[held[k++]];
        CHECK(x->op == y->op && x->mod == y->mod && x->am == y->am && x->bm == y->bm && !x->bref && x->b == y->b && x->aref,
              "%s changed a held line", genome_change_name(kind));
        CHECK(x->aref && c.g[x->a].fixed && c.g[x->a].b == a.g[y->a].b, "%s moved the reference of a held line",
              genome_change_name(kind));
      }
      for (uint32_t i = 0, k = 0; i + 1 < c.len; i++) // held lines next to each other stay so: nothing comes between
        if (c.g[i].fixed) {
          k++;
          if (k < n && held[k] == held[k - 1] + 1)
            CHECK(c.g[i + 1].fixed, "%s put a line between two held lines", genome_change_name(kind));
        }
      if (a.g[a.start].fixed)
        CHECK(c.g[c.start].fixed && c.g[c.start].b == a.g[a.start].b, "%s moved a start held still", genome_change_name(kind));
      char text[GENOME_SAVE_MAX];
      genome_save(&c, text, sizeof text);
      CHECK(genome_load(&back, text, CORE, 0) == 0 && back.len == c.len && !memcmp(back.g, c.g, c.len * sizeof *c.g),
            "the state form lost which lines are held");
    }
  }
  CHECK(changed > applied / 2, "only %u of %u changes changed a warrior", changed, applied);
  uint8_t mut[GENOME_MAX];
  CHECK(genome_mutable_parse("0-3,7", mut) == 0 && mut[0] && mut[3] && !mut[4] && mut[7] && !mut[8], "0-3,7 read wrong");
  const char *bad[] = {"", "3-1", "1-256", "1,", "a", "1-", "-1", "1--2", "2 3"};
  for (size_t i = 0; i < sizeof bad / sizeof *bad; i++)
    CHECK(genome_mutable_parse(bad[i], mut) != 0, "--mutable '%s' read", bad[i]);
  genome g;
  tagged(&g, 8);
  genome_mutable_parse("2-4,7", mut);
  CHECK(genome_hold(&g, mut) == 0 && genome_held(&g) == 4 && g.g[1].fixed && !g.g[2].fixed && g.g[5].fixed && !g.g[7].fixed,
        "genome_hold held the wrong lines");
  genome_mutable_parse("2-8", mut);
  CHECK(genome_hold(&g, mut) != 0, "a line past the end held");
}

static void test_breed(void) {
  rng r = rng_seed(7, 8, 9);
  genome p1, p2, c;
  char ops[96];
  m42_instruction code[GENOME_MAX];
  static unsigned char mem[1 << 16];
  const uint32_t limits[] = {1, 5, 20, 100, GENOME_MAX};
  for (int k = 0; k < 5; k++) {
    const uint32_t max = limits[k];
    genome_random(&p1, &r, CORE, 1 + rng_below(&r, max));
    genome_random(&p2, &r, CORE, 1 + rng_below(&r, max));
    for (int round = 0; round < 4000; round++) {
      genome_breed(&c, &p1, rng_below(&r, 2) ? &p2 : 0, &r, CORE, max, 0, ops, sizeof ops);
      CHECK(valid(&c, max), "a child of length %u is invalid (max %u, %s)", c.len, max, ops);
      CHECK(ops[0], "a child without the name of a change");
      genome_code(&c, CORE, code);
      const m42_warrior *w = m42_warrior_make(code, c.len, c.start, 0, mem, sizeof mem);
      CHECK(w && m42_warrior_ok(w), "m42_warrior_make refused a child");
      if (rng_below(&r, 2)) p1 = c;
      else p2 = c;
    }
  }
}

static void test_text(void) {
  rng r = rng_seed(10, 11, 12);
  m42_rules rules = m42_rules_94();
  rules.max_length = GENOME_MAX;
  genome g, p2;
  char text[GENOME_MAX * 48 + 64], ops[96];
  static char src[GENOME_MAX * 48 + 128];
  m42_instruction code[GENOME_MAX];
  genome_random(&g, &r, CORE, 8);
  genome_random(&p2, &r, CORE, 8);
  for (int round = 0; round < 1500; round++) {
    genome_breed(&g, &g, &p2, &r, CORE, GENOME_MAX, 0, ops, sizeof ops);
    const size_t len = genome_text(&g, CORE, text, sizeof text);
    CHECK(len < sizeof text, "text cut");
    const int n = snprintf(src, sizeof src, ";redcode-94nop\n;name t\n%s", text);
    int status;
    m42_warrior *w = m42_assemble_new(src, (size_t)n, &rules, 0, 0, &status);
    CHECK(w && m42_warrior_ok(w), "the text of a genome does not assemble:\n%s", src);
    if (!w || !m42_warrior_ok(w)) {
      m42_warrior_free(w);
      continue;
    }
    genome_code(&g, CORE, code);
    CHECK(m42_warrior_length(w) == g.len && m42_warrior_start(w) == g.start, "length or start differs");
    const m42_instruction *c = m42_warrior_code(w);
    for (uint32_t i = 0; i < g.len && i < m42_warrior_length(w); i++) {
      CHECK(c[i].opcode == code[i].opcode && c[i].modifier == code[i].modifier && c[i].a_mode == code[i].a_mode &&
                c[i].b_mode == code[i].b_mode && c[i].a == code[i].a && c[i].b == code[i].b,
            "instruction %u differs after assembling:\n%s", i, src);
    }
    m42_warrior_free(w);
    // the state form
    genome back;
    char saved[GENOME_MAX * 40 + 64];
    genome_save(&g, saved, sizeof saved);
    CHECK(genome_load(&back, saved, CORE, 0) == 0 && genome_hash(&back, CORE) == genome_hash(&g, CORE) &&
              memcmp(back.g, g.g, g.len * sizeof *g.g) == 0,
          "the state form does not read back");
    if (g.len > 40) genome_random(&g, &r, CORE, 8);
  }
  genome bad;
  CHECK(genome_load(&bad, "2 2 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0", CORE, 0) != 0, "a start past the end loads");
  CHECK(genome_load(&bad, "1 0 0 0 0 0 1 1 0 0", CORE, 0) != 0, "a reference past the end loads");
}

static void test_hash(void) {
  // the same warrior from a reference and from a value hashes the same
  genome a, b;
  tagged(&a, 4);
  b = a;
  for (uint32_t i = 0; i < 4; i++) {
    b.g[i].aref = 0;
    b.g[i].a = (a.g[i].a + CORE - i) % CORE;
  }
  CHECK(genome_hash(&a, CORE) == genome_hash(&b, CORE), "equal warriors hash differently");
  b.g[2].a = (b.g[2].a + 1) % CORE;
  CHECK(genome_hash(&a, CORE) != genome_hash(&b, CORE), "different A fields hash the same");
  b = a;
  b.g[1].b = (b.g[1].b + 1) % CORE;
  CHECK(genome_hash(&a, CORE) != genome_hash(&b, CORE), "different B fields hash the same");
  b = a;
  b.start = (b.start + 1) % b.len;
  CHECK(genome_hash(&a, CORE) != genome_hash(&b, CORE), "different starts hash the same");
}

static void test_pushoff(void) {
  // the matrix of test/diversity.test.js; the diagonal is never read
  const double S[16] = {0, 10, 20, 30, 5, 0, 25, 35, 0, 15, 0, 40, 1, 2, 3, 0};
  const uint32_t all[4] = {0, 1, 2, 3};
  double sigma[4];
  pushoff_sigma(S, 4, all, 4, sigma);
  CHECK(fabs(pushoff_distance(S, 4, all, 4, 0, 1, sigma, 0, SD_OPPONENT) - 1.7557391154451805) < 1e-12, "SD-score 0 1");
  CHECK(fabs(pushoff_distance(S, 4, all, 4, 2, 3, sigma, 0, SD_OPPONENT) - 2.890943994708568) < 1e-12, "SD-score 2 3");
  CHECK(fabs(pushoff_distance(S, 4, all, 4, 0, 1, sigma, 0, SD_SUM) - 0.7408076421173693) < 1e-12, "Eq. 6, 0 1");
  CHECK(fabs(pushoff_distance(S, 4, all, 4, 2, 3, sigma, 0, SD_SUM) - 1.8630962205724457) < 1e-12, "Eq. 6, 2 3");
  // --diversity panel: only the marked columns (test/diversity.test.js); the two add up to the whole
  const uint8_t only2[4] = {0, 0, 1, 0}, only3[4] = {0, 0, 0, 1};
  CHECK(fabs(pushoff_distance(S, 4, all, 4, 0, 1, sigma, only2, SD_OPPONENT) - 0.5309942440535915) < 1e-12, "column 2");
  CHECK(fabs(pushoff_distance(S, 4, all, 4, 0, 1, sigma, only3, SD_OPPONENT) - 1.224744871391589) < 1e-12, "column 3");
  // a clone of the strongest goes first; kept indices never go
  const double C[25] = {0, 100, 250, 260, 240, 100, 0, 250, 260, 240, 10, 10, 0, 150, 90,
                        5, 5, 140, 0, 160, 20, 20, 80, 170, 0};
  const uint32_t five[5] = {0, 1, 2, 3, 4};
  double sg[5];
  pushoff_value v[5];
  pushoff_values(C, 5, five, 5, SD_OPPONENT, 1, 0, sg, v);
  CHECK(v[0].distance == 0 && v[1].distance == 0, "clones have distance 0");
  CHECK(pushoff_weakest(v, 5, 0) == 1, "the higher index of two equal clones goes");
  const uint8_t keep[5] = {0, 1, 0, 0, 0};
  CHECK(pushoff_weakest(v, 5, keep) == 0, "a kept warrior went");
  // alpha 0: the average alone (test/diversity.test.js: 3 goes first)
  pushoff_values(S, 4, all, 4, SD_OPPONENT, 0, 0, sigma, v);
  CHECK(pushoff_weakest(v, 4, 0) == 3, "alpha 0 is not the average");
  // three equal strong warriors and one that loses to all: the SD-score
  // keeps the weak one (it differs) and pushes off a strong one
  const double W[16] = {0, 150, 150, 250, 150, 0, 150, 250, 150, 150, 0, 250, 50, 50, 50, 0};
  double sw[4];
  pushoff_values(W, 4, all, 4, SD_OPPONENT, 1, 0, sw, v);
  CHECK(v[3].distance > 0 && pushoff_weakest(v, 4, 0) == 2, "the weak one stays");
  // a weak warrior of another profile stays, and so does the weaker copy of a profile
  const double WS[25] = {0, 150, 200, 100, 150, 100, 0, 150, 50, 100, 150, 200, 0, 120, 140,
                         180, 220, 160, 0, 130, 60, 90, 40, 200, 0};
  pushoff_values(WS, 5, five, 5, SD_OPPONENT, 1, 0, sg, v);
  CHECK(v[1].distance > 0 && pushoff_weakest(v, 5, 0) != 1, "the weaker copy stays");
  // --pushoff pareto: 0, 1 and 2 are not dominated, 3 is (by 0), 4 is a
  // copy of 0. Crowding of 0: by the first objective 2, 0, 4, 1 gives
  // (1 - 0) / 2, by the second 1, 0, 4, 2 gives (1 - 0) / 2; the copy 0
  const double O[10] = {1, 1, 2, 0, 0, 2, 0.5, 0.5, 1, 1};
  uint32_t fr[5];
  double cr[5];
  pareto_fronts(O, 5, 2, fr, cr);
  CHECK(fr[0] == 0 && fr[1] == 0 && fr[2] == 0 && fr[3] == 1 && fr[4] == 0, "fronts %u %u %u %u %u", fr[0], fr[1], fr[2], fr[3], fr[4]);
  CHECK(cr[0] == 1 && isinf(cr[1]) && isinf(cr[2]) && isinf(cr[3]) && cr[4] == 0, "crowding %g %g %g %g %g", cr[0], cr[1], cr[2], cr[3], cr[4]);
  // three objectives, one front of five on a line: the inner ones by their two gaps over the range 4, three times
  const double L[15] = {0, 4, 0, 1, 3, 1, 2, 2, 2, 3, 1, 3, 4, 0, 4};
  pareto_fronts(L, 5, 3, fr, cr);
  CHECK(fr[0] == 0 && fr[2] == 0 && fr[4] == 0 && fabs(cr[1] - 1.5) < 1e-12 && fabs(cr[2] - 1.5) < 1e-12 && isinf(cr[0]), "a line: %g %g", cr[1], cr[2]);
}

static void test_names(void) {
  char a[64], b[64];
  for (uint32_t i = 0; i < NAME_ADJECTIVES; i++)
    for (uint32_t j = 0; j < i; j++) CHECK(strcmp(name_adjective(i), name_adjective(j)) != 0, "adjective %u twice", i);
  for (uint32_t i = 0; i < NAME_NOUNS; i++)
    for (uint32_t j = 0; j < i; j++) CHECK(strcmp(name_noun(i), name_noun(j)) != 0, "noun %u twice", i);
  const struct {
    uint32_t v;
    const char *text;
  } roman[] = {{1, "I"}, {2, "II"}, {4, "IV"}, {9, "IX"}, {14, "XIV"}, {40, "XL"}, {90, "XC"}, {400, "CD"}, {1994, "MCMXCIV"},
               {3999, "MMMCMXCIX"}, {4000, "4000"}};
  for (size_t i = 0; i < sizeof roman / sizeof *roman; i++) {
    name_roman(a, sizeof a, roman[i].v);
    CHECK(strcmp(a, roman[i].text) == 0, "%u is %s, not %s", roman[i].v, a, roman[i].text);
  }
  name_text(a, sizeof a, 0, 0, 0);
  CHECK(strcmp(a, "Crimson Mantis") == 0, "first name %s", a);
  name_text(b, sizeof b, 0, 0, 1);
  CHECK(strcmp(b, "Crimson Mantis II") == 0, "second name %s", b);
  name_text(b, sizeof b, 0, 0, 3);
  CHECK(strcmp(b, "Crimson Mantis IV") == 0, "fourth name %s", b);
}

// genome_from_code() gives back the same code, with references for the
// operands that point into it.
static void test_from_code(void) {
  rng r = rng_seed(19, 20, 21);
  genome g, back;
  m42_instruction code[GENOME_MAX], again[GENOME_MAX];
  uint32_t refs = 0;
  for (int round = 0; round < 2000; round++) {
    genome_random(&g, &r, CORE, 1 + rng_below(&r, 60));
    genome_code(&g, CORE, code);
    genome_from_code(&back, code, g.len, g.start, CORE);
    CHECK(valid(&back, GENOME_MAX), "an invalid genome from code");
    genome_code(&back, CORE, again);
    CHECK(back.len == g.len && back.start == g.start, "length or start lost");
    for (uint32_t i = 0; i < g.len; i++) {
      CHECK(memcmp(&code[i], &again[i], sizeof code[i]) == 0, "instruction %u changed", i);
      refs += back.g[i].aref + back.g[i].bref;
      if (code[i].a_mode == 0) CHECK(!back.g[i].aref, "an immediate operand became a reference");
    }
  }
  CHECK(refs > 1000, "only %u references", refs);
  // inserting an instruction in front keeps a loop: jmp to itself stays jmp 0
  m42_instruction loop[2] = {{13, 1, 1, 1, 0, 0, 1}, {12, 5, 0, 0, 0, 0, 2}}; // jmp.b $0, $0; dat.f #0, #0
  genome_from_code(&g, loop, 2, 0, CORE);
  CHECK(g.g[0].aref && g.g[0].a == 0 && !g.g[1].aref, "jmp 0 is not a reference to itself");
}

// genome_change(): every kind gives a valid genome; the four small steps
// change only what they say.
static void test_changes(void) {
  rng r = rng_seed(22, 23, 24);
  static const int fam_op[GENOME_OPCODES] = {-1, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 4, 5, 4, 3, 3, 5};
  uint32_t applied[CH_COUNT] = {0};
  for (int round = 0; round < 4000; round++) {
    genome p, q, c;
    genome_random(&p, &r, CORE, 2 + rng_below(&r, 30));
    genome_random(&q, &r, CORE, 2 + rng_below(&r, 30));
    const int kind = (int)rng_below(&r, CH_COUNT);
    c = p;
    if (!genome_change(&c, &q, &r, CORE, 40, kind)) continue;
    applied[kind]++;
    CHECK(valid(&c, 40), "%s gave an invalid genome", genome_change_name(kind));
    if (kind < CH_RELATED_OPCODE || kind == CH_LOOP) continue; // the four small steps follow; random-loop: test_loop()
    CHECK(c.len == p.len && c.start == p.start, "%s changed the length or the start", genome_change_name(kind));
    uint32_t diff = 0;
    for (uint32_t i = 0; i < p.len; i++) {
      const gene *a = &p.g[i], *b = &c.g[i];
      if (memcmp(a, b, sizeof *a) == 0) continue;
      diff++;
      if (kind == CH_RELATED_OPCODE) {
        CHECK(a->op != b->op && fam_op[a->op] >= 0 && fam_op[a->op] == fam_op[b->op] && a->mod == b->mod && a->a == b->a && a->b == b->b,
              "related-opcode %u -> %u", a->op, b->op);
      } else if (kind == CH_RELATED_MODE) {
        const int am = a->am != b->am, bm = a->bm != b->bm;
        CHECK(am + bm == 1 && a->op == b->op && a->a == b->a && a->b == b->b, "related-mode changed more");
        const uint8_t from = am ? a->am : a->bm, to = am ? b->am : b->bm;
        const int ok = from == 0 ? to == 1 : (from == 1 || from == 2 || from == 5) ? (to == 1 || to == 2 || to == 5) : to >= 3;
        CHECK(ok && to != 0, "related-mode %u -> %u", from, to);
      } else {
        const int changed_a = a->a != b->a, changed_b = a->b != b->b;
        CHECK(changed_a + changed_b == 1 && a->op == b->op && a->am == b->am && a->bm == b->bm && a->aref == b->aref && a->bref == b->bref,
              "%s changed more than one value", genome_change_name(kind));
        const uint32_t was = changed_a ? a->a : a->b, now = changed_a ? b->a : b->b;
        if (kind == CH_TUNE) {
          const int32_t sw = was > CORE / 2 ? (int32_t)was - (int32_t)CORE : (int32_t)was;
          int32_t d = (int32_t)now - (int32_t)was;
          if (d > (int32_t)CORE / 2) d -= CORE;
          if (d < -(int32_t)CORE / 2) d += CORE;
          const int32_t most = abs(sw) / 50 > 4 ? abs(sw) / 50 : 4;
          CHECK(d != 0 && abs(d) <= most && abs(sw) > 16, "tune moved %d from %d", d, sw);
        } else { // shared: now equals another far value of the parent, or its negative; shared-target: it points
                 // at the cell another far value points at
          int found = 0;
          for (uint32_t j = 0; j < p.len; j++)
            for (int o = 0; o < 2; o++) {
              const uint32_t v = o ? p.g[j].b : p.g[j].a;
              const int32_t sv = v > CORE / 2 ? (int32_t)v - (int32_t)CORE : (int32_t)v;
              if ((o ? p.g[j].bref : p.g[j].aref) || (j == i && o == changed_b) || abs(sv) <= 16) continue;
              if (kind == CH_SHARED_TARGET) found |= (v + j + CORE - i) % CORE == now;
              else found |= v == now || (CORE - v) % CORE == now;
            }
          CHECK(found, "%s %u is no other value of the warrior", genome_change_name(kind), now);
        }
      }
    }
    CHECK(diff == 1, "%s changed %u instructions", genome_change_name(kind), diff);
  }
  for (int k = 0; k < CH_COUNT; k++) CHECK(applied[k] > 50, "%s applied only %u times", genome_change_name(k), applied[k]);
}

// random-loop (#201): 2 to 5 new instructions in one block, the last a jump
// back to the first (DJN, JMN, JMZ, or SEQ/SNE and JMP); the old ones keep
// their order and references, and at the length limit the block takes the
// place of as many old ones as it needs.
static void test_loop(void) {
  enum { JMZ = 6, JMN = 7, DJN = 8, JMP = 13, SEQ = 14, SNE = 15 };
  rng r = rng_seed(31, 32, 33);
  uint32_t sizes[6] = {0}, ways[GENOME_LOOP_WAYS] = {0}, replaced = 0, inserted = 0;
  for (int round = 0; round < 6000; round++) {
    genome p, c;
    const uint32_t len = 1 + rng_below(&r, 30);
    tagged(&p, len);
    const uint32_t max = round % 3 == 0 ? len : round % 3 == 1 ? len + 1 + rng_below(&r, 3) : 40;
    c = p;
    if (!genome_change(&c, 0, &r, CORE, max, CH_LOOP)) {
      CHECK(max < 2, "random-loop did not apply to %u of %u instructions", len, max);
      continue;
    }
    CHECK(valid(&c, max), "random-loop gave an invalid genome");
    uint32_t q = UINT32_MAX, k = 0, at[GENOME_MAX], olds = 0;
    int whole = 1;
    for (uint32_t i = 0; i < c.len; i++) {
      const gene *g = &c.g[i]; // tagged(): MOV.A $ref, $tag; a new random instruction is that with a chance of about 1e-8
      const int old = !g->op && !g->mod && !g->am && !g->bm && g->aref && !g->bref && g->b >= 1000 && g->b < 1000 + len;
      if (old) {
        at[olds++] = i;
        continue;
      }
      if (q == UINT32_MAX) q = i;
      whole &= q + k == i;
      k++;
    }
    if (!(q != UINT32_MAX && whole && k >= 2 && k <= 5)) {
      CHECK(0, "random-loop: %u new instructions from %u, not in one block of 2 to 5", k, q);
      continue;
    }
    const uint32_t cut = len + k > max ? len + k - max : 0;
    CHECK(c.len == len - cut + k && olds == len - cut, "random-loop: %u instructions of %u, %u old ones", c.len, len, olds);
    for (uint32_t j = 0; j < olds; j++) { // the old ones in order, the cut ones a block at the loop
      const uint32_t t = tag(&c, at[j]), want = j < q ? j : j + cut;
      CHECK(t == want, "random-loop: old instruction %u is %u, not %u", j, t, want);
      const uint32_t ref = (t * 7 + 3) % len; // its reference, to the instruction left in place of a cut one
      const uint32_t to = ref < q ? ref : ref < q + cut ? (q + cut < len ? q + k : q - 1) : ref - cut + k;
      CHECK(c.g[at[j]].aref && c.g[at[j]].a == to, "random-loop: a reference to %u goes to %u, not %u", ref, c.g[at[j]].a, to);
    }
    const gene *jump = &c.g[q + k - 1];
    CHECK(jump->am == 1 && jump->aref && jump->a == q, "random-loop: the jump goes to %u (mode %u), not %u", jump->a, jump->am, q);
    const uint8_t before = c.g[q + k - 2].op;
    int way = jump->op == DJN ? 0 : jump->op == JMN ? 1 : jump->op == JMZ ? 2 : jump->op != JMP ? -1 : before == SEQ ? 3 : before == SNE ? 4 : -1;
    CHECK(way >= 0, "random-loop: closes with %u after %u", jump->op, before);
    if (way >= 0) ways[way]++;
    sizes[k]++;
    cut ? replaced++ : inserted++;
  }
  for (uint32_t k = 2; k <= 5; k++) CHECK(sizes[k] > 200, "random-loop: %u loops of %u instructions", sizes[k], k);
  for (uint32_t w = 0; w < GENOME_LOOP_WAYS; w++) CHECK(ways[w] > 200, "random-loop: way %u %u times", w, ways[w]);
  CHECK(replaced > 1000 && inserted > 1000, "random-loop: %u replaced, %u inserted", replaced, inserted);
}

// --changes: the text form reads back, bad texts are refused, and
// genome_breed() draws the kinds by their weights, never one of weight 0.
static void test_mix(void) {
  genome_mix m, back;
  char text[CH_COUNT * 32];
  const genome_mix def = genome_mix_default();
  uint32_t sum = 0;
  for (int k = 0; k < CH_COUNT; k++) sum += def.w[k];
  CHECK(sum == 1000 && def.w[CH_AOPERAND] == 108 && def.w[CH_XREPLACE] == 60 && def.w[CH_SHARED] == 0,
        "the default mix changed");
  genome_mix_text(&def, text, sizeof text);
  CHECK(genome_mix_parse(&back, text) == 0 && !memcmp(&back, &def, sizeof def), "the default mix does not read back: %s", text);
  CHECK(genome_mix_parse(&m, "tune=2,shared-constant=7") == 0 && m.w[CH_TUNE] == 2 && m.w[CH_SHARED] == 7 &&
            m.w[CH_OPCODE] == 0,
        "a mix of two");
  genome_mix_text(&m, text, sizeof text);
  CHECK(!strcmp(text, "shared-constant=7,tune=2"), "text %s", text);
  const char *bad[] = {"", "opcode", "opcode=", "opcode=x", "opcode=1,", "opcode=1,opcode=2", "opcodes=1",
                       "opcode=0", "opcode=1000001", "opcode=1;org=1", "opcode=-1", "=1"};
  for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
    m = def;
    CHECK(genome_mix_parse(&m, bad[i]) == -1 && !memcmp(&m, &def, sizeof def), "\"%s\" was taken", bad[i]);
  }
  // opcode 1 : org 3, both always apply
  rng r = rng_seed(25, 26, 27);
  CHECK(genome_mix_parse(&m, "opcode=1,org=3") == 0, "opcode=1,org=3");
  genome p, c;
  char ops[96];
  uint32_t n_op = 0, n_org = 0, other = 0;
  for (int round = 0; round < 4000; round++) {
    genome_random(&p, &r, CORE, 2 + rng_below(&r, 20));
    genome_breed(&c, &p, &p, &r, CORE, 40, &m, ops, sizeof ops);
    for (char *t = strtok(ops, " "); t; t = strtok(0, " "))
      if (!strcmp(t, "opcode")) n_op++;
      else if (!strcmp(t, "org")) n_org++;
      else other++;
  }
  CHECK(other == 0 && n_op > 0 && n_org > 2.6 * n_op && n_org < 3.4 * n_op, "opcode %u, org %u, other %u", n_op, n_org,
        other);
  // a kind that never applies: crossover without a second parent leaves the child as it was
  CHECK(genome_mix_parse(&m, "crossover-insert=1") == 0, "crossover-insert=1");
  genome_random(&p, &r, CORE, 10);
  genome_breed(&c, &p, 0, &r, CORE, 40, &m, ops, sizeof ops);
  CHECK(!ops[0] && !memcmp(&c, &p, sizeof c), "crossover without a second parent changed something: %s", ops);
}

// --more-changes (#275): the chance of one more change after each. 0 gives
// one change, 100 the most, GENOME_MORE is genome_breed() with the same
// numbers drawn, and 50 gives one change to half of the children; a
// generator (gen_breed_forbid()) the same.
static uint32_t words(const char *ops) {
  uint32_t n = 0;
  for (const char *c = ops; *c; c++) n += (c == ops || c[-1] == ' ') && *c != ' ';
  return n;
}

static void test_more_changes(void) {
  genome_mix m;
  CHECK(genome_mix_parse(&m, "opcode=1,org=3") == 0, "opcode=1,org=3"); // both always apply
  rng r = rng_seed(31, 32, 33);
  genome p, c, d;
  char ops[96], ops2[96];
  uint32_t count[GENOME_CHANGES_MAX + 1] = {0}, wrong = 0;
  for (int round = 0; round < 4000; round++) {
    genome_random(&p, &r, CORE, 2 + rng_below(&r, 20));
    if (round & 1) genome_as_generator(&p);
    const uint32_t more = round % 4 < 2 ? 0 : 100;
    genome_breed_forbid(&c, &p, &p, &r, CORE, 40, &m, 0, more, ops, sizeof ops);
    wrong += words(ops) != (more ? GENOME_CHANGES_MAX : 1);
    rng r1 = r, r2 = r;
    genome_breed_forbid(&c, &p, &p, &r1, CORE, 40, &m, 0, GENOME_MORE, ops, sizeof ops);
    genome_breed(&d, &p, &p, &r2, CORE, 40, &m, ops2, sizeof ops2);
    CHECK(r1.s == r2.s && !strcmp(ops, ops2) && genome_hash(&c, CORE) == genome_hash(&d, CORE), "more %u is not genome_breed(): '%s' '%s'",
          GENOME_MORE, ops, ops2);
    genome_breed_forbid(&c, &p, &p, &r, CORE, 40, &m, 0, 50, ops, sizeof ops);
    count[words(ops)]++;
  }
  CHECK(wrong == 0, "--more-changes 0 or 100: %u children with another number of changes", wrong);
  // 50: one change for half, two for a quarter, an eighth three
  CHECK(count[0] == 0 && count[1] > 1850 && count[1] < 2150 && count[2] > 880 && count[2] < 1120 && count[3] > 400 &&
            count[3] < 600,
        "--more-changes 50: %u, %u, %u, %u children with 0 to 3 changes", count[0], count[1], count[2], count[3]);
}

// genome_mix_learn() (--changes-learn, #251): a kind whose children never succeed falls to a quarter of its
// weight and no further, one that always succeeds rises to 4 times it and no further, a kind with few children is
// pulled to the mean, no kind drawn goes to 0, one of weight 0 stays 0, and no success at all changes nothing.
static void test_learn(void) {
  genome_mix base = {{0}}, out;
  base.w[CH_OPCODE] = 80, base.w[CH_INSERT] = 100, base.w[CH_DELETE] = 100, base.w[CH_ORG] = 2, base.w[CH_MOVE] = 40, base.w[CH_REPLACE] = 1;
  double n[CH_ALL] = {0}, s[CH_ALL] = {0};
  n[CH_OPCODE] = 1000000, s[CH_OPCODE] = 0;     // never: a quarter
  n[CH_INSERT] = 100000, s[CH_INSERT] = 50000;  // 0.5, 12 times the rate: 4 times
  n[CH_DELETE] = 100000, s[CH_DELETE] = 0;
  n[CH_ORG] = 100000, s[CH_ORG] = 0;            // a quarter of 2 is 0.5, rounded to 1
  n[CH_REPLACE] = 100000, s[CH_REPLACE] = 0;    // a quarter of 1 rounds to 0: at least 1
  n[CH_MOVE] = 0, s[CH_MOVE] = 0;               // no children: the mean, its weight
  n[CH_TUNE] = 50, s[CH_TUNE] = 50;             // weight 0: stays 0
  out = base;
  const double r = genome_mix_learn(&base, n, s, &out);
  const double N = 1400050, S = 50050;
  CHECK(fabs(r - S / N) < 1e-15, "the rate %.17g, not %.17g", r, S / N);
  CHECK(out.w[CH_OPCODE] == 20 && out.w[CH_DELETE] == 25, "a kind that never succeeds: %u, %u, not 20, 25", out.w[CH_OPCODE], out.w[CH_DELETE]);
  CHECK(out.w[CH_INSERT] == 400, "a kind 6 times as good: %u, not 400", out.w[CH_INSERT]);
  CHECK(out.w[CH_ORG] == 1 && out.w[CH_REPLACE] == 1, "weights 2 and 1, a quarter of them: %u, %u, not 1, 1", out.w[CH_ORG], out.w[CH_REPLACE]);
  CHECK(out.w[CH_MOVE] == 40 && out.w[CH_TUNE] == 0, "no children %u (40), weight 0 %u (0)", out.w[CH_MOVE], out.w[CH_TUNE]);
  // few children: pulled to the mean by 200 children of the mean rate
  for (int k = 0; k < CH_ALL; k++) n[k] = s[k] = 0;
  n[CH_OPCODE] = 1000, s[CH_OPCODE] = 100, n[CH_INSERT] = 200, s[CH_INSERT] = 40; // r = 140 / 1200
  out = base;
  genome_mix_learn(&base, n, s, &out);
  const double rr = 140.0 / 1200, ins = 100 * ((40 + 200 * rr) / 400) / rr, op = 80 * ((100 + 200 * rr) / 1200) / rr;
  CHECK(out.w[CH_INSERT] == (uint32_t)(ins + 0.5) && out.w[CH_OPCODE] == (uint32_t)(op + 0.5), "pulled: %u %u, not %.3f %.3f", out.w[CH_INSERT],
        out.w[CH_OPCODE], ins, op);
  // no success: no change
  for (int k = 0; k < CH_ALL; k++) s[k] = 0;
  genome_mix before = out;
  CHECK(genome_mix_learn(&base, n, s, &out) == 0 && !memcmp(&before, &out, sizeof out), "no success changed the weights");
}

int main(void) {
  test_rebuild();
  test_duplicate_and_crossover();
  test_graft();
  test_join();
  test_mutable();
  test_breed();
  test_text();
  test_hash();
  test_pushoff();
  test_names();
  test_from_code();
  test_changes();
  test_loop();
  test_mix();
  test_more_changes();
  test_learn();
  if (failures) {
    fprintf(stderr, "%d failures\n", failures);
    return 1;
  }
  puts("ok");
  return 0;
}
