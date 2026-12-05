// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl

#include "genome.h"

#include "gen-change.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NONE UINT32_MAX

static uint32_t wrap(int64_t v, uint32_t core) {
  int64_t m = v % (int64_t)core;
  return (uint32_t)(m < 0 ? m + core : m);
}

// A far value: any value of the core.
uint32_t genome_far_value(rng *r, uint32_t core) { return rng_below(r, core); }

// One of n choices: by the weights w when they are not all 0, else uniform.
uint8_t genome_pick(rng *r, const uint32_t *w, uint32_t n) {
  uint64_t total = 0;
  for (uint32_t i = 0; w && i < n; i++) total += w[i];
  if (!total) return (uint8_t)rng_below(r, n);
  uint64_t x = rng_below(r, total);
  for (uint32_t i = 0; i < n; i++) {
    if (x < w[i]) return (uint8_t)i;
    x -= w[i];
  }
  return (uint8_t)(n - 1);
}

// A random operand for an instruction of a genome with n instructions:
// a reference, a small value or a far value.
static void random_operand(rng *r, uint32_t core, uint32_t n, uint8_t *ref, uint32_t *v) {
  const uint32_t x = rng_below(r, 100);
  if (x < 40) {
    *ref = 1;
    *v = rng_below(r, n);
  } else if (x < 80) {
    *ref = 0;
    *v = wrap(rng_range(r, -16, 16), core);
  } else {
    *ref = 0;
    *v = genome_far_value(r, core);
  }
}

gene genome_random_gene(rng *r, uint32_t core, uint32_t n) {
  gene g = {0};
  g.op = (uint8_t)rng_below(r, GENOME_OPCODES);
  g.mod = (uint8_t)rng_below(r, 7);
  g.am = (uint8_t)rng_below(r, 8);
  g.bm = (uint8_t)rng_below(r, 8);
  random_operand(r, core, n, &g.aref, &g.a);
  random_operand(r, core, n, &g.bref, &g.b);
  return g;
}

void genome_random(genome *x, rng *r, uint32_t core, uint32_t len) {
  if (len < 1) len = 1;
  if (len > GENOME_MAX) len = GENOME_MAX;
  x->len = len;
  x->generated = 0;
  x->start = rng_below(r, len);
  for (uint32_t i = 0; i < len; i++) x->g[i] = genome_random_gene(r, core, len);
}

void genome_code(const genome *x, uint32_t core, m42_instruction *out) {
  for (uint32_t i = 0; i < x->len; i++) {
    const gene *g = &x->g[i];
    m42_instruction *o = &out[i];
    o->opcode = g->op;
    o->modifier = g->mod;
    o->a_mode = g->am;
    o->b_mode = g->bm;
    o->a = g->aref ? wrap((int64_t)g->a - i, core) : g->a;
    o->b = g->bref ? wrap((int64_t)g->b - i, core) : g->b;
    o->line = (int32_t)i + 1;
  }
}

void genome_from_code(genome *x, const m42_instruction *code, uint32_t len, uint32_t start, uint32_t core) {
  x->len = len;
  x->start = start;
  x->generated = 0;
  for (uint32_t i = 0; i < len; i++) {
    const m42_instruction *c = &code[i];
    gene g = {c->opcode, c->modifier, c->a_mode, c->b_mode, 0, 0, 0, c->a, c->b};
    const uint32_t ta = (uint32_t)(((uint64_t)i + c->a) % core), tb = (uint32_t)(((uint64_t)i + c->b) % core);
    if (c->a_mode != 0 && ta < len) g.aref = 1, g.a = ta;
    if (c->b_mode != 0 && tb < len) g.bref = 1, g.b = tb;
    x->g[i] = g;
  }
}

uint64_t genome_hash(const genome *x, uint32_t core) {
  m42_instruction code[GENOME_MAX];
  genome_code(x, core, code);
  uint64_t h = 0xcbf29ce484222325u;
#define MIX(v) (h = (h ^ (uint64_t)(v)) * 0x100000001b3u)
  MIX(x->len);
  MIX(x->start);
  for (uint32_t i = 0; i < x->len; i++) {
    MIX(code[i].opcode | code[i].modifier << 8 | code[i].a_mode << 16 | (uint32_t)code[i].b_mode << 24);
    MIX(code[i].a);
    MIX(code[i].b);
  }
#undef MIX
  return h;
}

static const char *const OPCODES[] = {"MOV", "ADD", "SUB", "MUL", "DIV", "MOD", "JMZ", "JMN", "DJN", "CMP",
                                      "SLT", "SPL", "DAT", "JMP", "SEQ", "SNE", "NOP", "LDP", "STP"};
static const char *const MODIFIERS[] = {"A", "B", "AB", "BA", "F", "X", "I"};
static const char MODES[] = "#$@<>*{}";

size_t genome_text(const genome *x, uint32_t core, char *buf, size_t n) {
  m42_instruction code[GENOME_MAX];
  genome_code(x, core, code);
  size_t len = 0;
  char line[96];
  int k = snprintf(line, sizeof line, "        ORG     %u\n", x->start);
  for (uint32_t i = 0;; i++) {
    if (k > 0) {
      if (len + (size_t)k < n) memcpy(buf + len, line, (size_t)k);
      len += (size_t)k;
    }
    if (i == x->len) break;
    const m42_instruction *c = &code[i];
    const int64_t a = c->a > core / 2 ? (int64_t)c->a - core : c->a;
    const int64_t b = c->b > core / 2 ? (int64_t)c->b - core : c->b;
    char op[8];
    snprintf(op, sizeof op, "%s.%s", OPCODES[c->opcode], MODIFIERS[c->modifier]);
    k = snprintf(line, sizeof line, "        %-7s %c%lld, %c%lld\n", op, MODES[c->a_mode], (long long)a,
                 MODES[c->b_mode], (long long)b);
  }
  if (n) buf[len < n ? len : n - 1] = 0;
  return len;
}

void genome_rebuild(genome *child, const genome *a, const genome *b, const slot *s, uint32_t n, uint32_t core, rng *r) {
  uint32_t map_a[GENOME_MAX], map_b[GENOME_MAX];
  for (uint32_t i = 0; i < GENOME_MAX; i++) map_a[i] = map_b[i] = NONE;
  for (uint32_t i = 0; i < n; i++) {
    if (s[i].src == SLOT_A && map_a[s[i].idx] == NONE) map_a[s[i].idx] = i;
    if (s[i].src == SLOT_B && map_b[s[i].idx] == NONE) map_b[s[i].idx] = i;
  }
  // An instruction of A that is gone: its references go to the next one
  // left, or the one before when none is left after it.
  uint32_t next = NONE;
  for (uint32_t t = a->len; t-- > 0;) {
    if (map_a[t] != NONE) next = map_a[t];
    else map_a[t] = next;
  }
  uint32_t prev = 0;
  for (uint32_t t = 0; t < a->len; t++) {
    if (map_a[t] == NONE) map_a[t] = prev;
    else prev = map_a[t];
  }
  gene out[GENOME_MAX]; // a and b may be the child
  for (uint32_t i = 0; i < n; i++) {
    const uint32_t idx = s[i].idx;
    if (s[i].src == SLOT_NEW) {
      out[i] = genome_random_gene(r, core, n);
      continue;
    }
    gene g = s[i].src == SLOT_A ? a->g[idx] : b->g[idx];
    uint8_t *ref[2] = {&g.aref, &g.bref};
    uint32_t *val[2] = {&g.a, &g.b};
    for (int k = 0; k < 2; k++) {
      if (!*ref[k]) continue;
      const uint32_t t = *val[k];
      if (s[i].src == SLOT_A) {
        *val[k] = map_a[t];
      } else if (map_b[t] != NONE) {
        *val[k] = map_b[t];
      } else if (b == a) {
        *val[k] = map_a[t];
      } else {
        *ref[k] = 0;
        *val[k] = wrap((int64_t)t - idx, core);
      }
    }
    out[i] = g;
  }
  const uint32_t start = map_a[a->start];
  child->len = n;
  child->start = start < n ? start : 0;
  child->generated = 0;
  memcpy(child->g, out, n * sizeof *out);
}

// ---------------------------------------------------------------- the parts of a change

static void add_op(char *ops, size_t ops_n, const char *name) {
  const size_t len = strlen(ops);
  if (len + strlen(name) + 2 > ops_n) return;
  if (len) ops[len] = ' ', ops[len + 1] = 0;
  strcat(ops, name);
}

// The probabilities here, in random_operand() and in genome_mix_default() are
// described in renderAbout() of ui/evolver.js: change both together.
void genome_mutate_operand(rng *r, uint32_t core, uint32_t n, int64_t offset, uint8_t *ref, uint32_t *v) {
  const uint32_t x = rng_below(r, 100);
  if (*ref) {
    if (x < 50) *v = rng_below(r, n);
    else if (x < 75) *v = (*v + (rng_below(r, 2) ? 1 : n - 1)) % n;
    else *ref = 0, *v = wrap(offset + rng_range(r, -2, 2), core);
    return;
  }
  if (x < 35) *v = wrap((int64_t)*v + (rng_below(r, 2) ? 1 : -1) * rng_range(r, 1, 4), core);
  else if (x < 55) *v = wrap(rng_range(r, -16, 16), core);
  else if (x < 75) *v = genome_far_value(r, core);
  else if (x < 85) *v = wrap(-(int64_t)*v, core);
  else if (x < 92) *v = rng_below(r, 2) ? wrap((int64_t)*v * 2, core) : *v / 2;
  else *ref = 1, *v = rng_below(r, n);
}

// A block length for a genome of len instructions: short ones are likely.
uint32_t genome_block(rng *r, uint32_t len) {
  uint32_t k = 1;
  while (k < len && rng_chance(r, 0.6)) k++;
  return k;
}

// ---------------------------------------------------------------- one change

const char *genome_change_name(int kind) {
  static const char *const names[CH_ALL] = {
      "opcode", "modifier", "a-mode", "b-mode", "a-operand", "b-operand", "org", "replace", "insert", "delete",
      "duplicate", "move", "crossover-insert", "crossover-replace", "related-opcode", "related-mode", "shared-constant",
      "tune", "random-loop", "shared-target", "repeat", "count", "fold", "unroll", "index", "expression", "constant", "extract", "parameter", "call", "inline",
      "transplant"};
  return kind >= 0 && kind < CH_ALL ? names[kind] : "?";
}

// The family of an opcode: a number shared by related ones, -1 alone (MOV).
int genome_opcode_family(uint8_t op) {
  static const int8_t fam[GENOME_OPCODES] = {-1, 0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 4, 5, 4, 3, 3, 5};
  return op < GENOME_OPCODES ? fam[op] : -1;
}

int genome_mode_family(uint8_t m) { return m == 1 || m == 2 || m == 5 ? 0 : m >= 3 ? 1 : -1; }

static int32_t signed_value(uint32_t v, uint32_t core) { return v > core / 2 ? (int32_t)v - (int32_t)core : (int32_t)v; }

// The far value operands (not references, more than 16 away from 0) of the
// lines that may change.
static uint32_t far_operands(const genome *x, uint32_t core, uint32_t *at) {
  uint32_t n = 0;
  for (uint32_t i = 0; i < x->len; i++) {
    if (x->g[i].fixed) continue;
    if (!x->g[i].aref && abs(signed_value(x->g[i].a, core)) > 16) at[n++] = i * 2;
    if (!x->g[i].bref && abs(signed_value(x->g[i].b, core)) > 16) at[n++] = i * 2 + 1;
  }
  return n;
}

uint32_t genome_tune(rng *r, uint32_t core, uint32_t v) {
  const int32_t sv = signed_value(v, core), most = abs(sv) / 50 > 4 ? abs(sv) / 50 : 4;
  const int32_t d = rng_range(r, 1, most) * (rng_below(r, 2) ? 1 : -1);
  return wrap((int64_t)sv + d, core);
}

static uint32_t *operand_at(genome *x, uint32_t k) { return k % 2 ? &x->g[k / 2].b : &x->g[k / 2].a; }

uint8_t genome_loop_close(uint32_t how, uint8_t *test) {
  enum { JMZ = 6, JMN = 7, DJN = 8, JMP = 13, SEQ = 14, SNE = 15 };
  static const uint8_t jump[GENOME_LOOP_WAYS] = {DJN, JMN, JMZ, JMP, JMP}, before[GENOME_LOOP_WAYS] = {0, 0, 0, SEQ, SNE};
  how %= GENOME_LOOP_WAYS;
  *test = before[how] ? before[how] : GENOME_OPCODES;
  return jump[how];
}

// CH_LOOP: how many new instructions (2 to 5, at most max_length) and how
// the loop closes; the generator's change draws them the same way.
static uint32_t loop_size(rng *r, uint32_t max_length, uint32_t *how) {
  uint32_t k = 2 + rng_below(r, 4);
  if (k > max_length) k = max_length;
  *how = rng_below(r, GENOME_LOOP_WAYS);
  return k;
}

// --mutable (#339): the lines of x held still, 1 each, into f; returns the
// number of lines that may change.
static uint32_t held_lines(const genome *x, uint8_t *f) {
  uint32_t m = 0;
  for (uint32_t i = 0; i < x->len; i++) f[i] = x->g[i].fixed != 0, m += !f[i];
  return m;
}

// Where a change of k lines goes among len lines, f[i] 1 for a line held
// still: with k 1 or more the first of k lines in a row that may all change,
// with k 0 a place before or after a line that may change. With no line held
// still that is rng_below(len - k + 1), as before --mutable. 0 when there is
// no such place, else 1 and *at.
static int pick_place(rng *r, const uint8_t *f, uint32_t len, uint32_t k, uint32_t *at) {
  if (k > len) return 0;
  uint32_t cand[GENOME_MAX + 1], n = 0;
  for (uint32_t p = 0; p + k <= len; p++) {
    int ok = 1;
    for (uint32_t j = 0; j < k && ok; j++) ok = !f[p + j];
    if (!k) ok = (p < len && !f[p]) || (p > 0 && !f[p - 1]);
    if (ok) cand[n++] = p;
  }
  if (!n) return 0;
  *at = cand[rng_below(r, n)];
  return 1;
}

int genome_change(genome *x, const genome *p2, rng *r, uint32_t core, uint32_t max_length, int kind) {
  if (max_length > GENOME_MAX) max_length = GENOME_MAX;
  const uint32_t len = x->len;
  slot s[GENOME_MAX];
  uint32_t n = 0;
  uint32_t at[2 * GENOME_MAX];
  uint8_t f[GENOME_MAX];
  const uint32_t m = held_lines(x, f); // the lines that may change: len without --mutable
  if (kind <= CH_REPLACE) {
    uint32_t i;
    if (!pick_place(r, f, len, 1, &i)) return 0;
    gene *g = &x->g[i];
    switch (kind) {
      case CH_OPCODE: g->op = (uint8_t)rng_below(r, GENOME_OPCODES); break;
      case CH_MODIFIER: g->mod = (uint8_t)rng_below(r, 7); break;
      case CH_AMODE: g->am = (uint8_t)rng_below(r, 8); break;
      case CH_BMODE: g->bm = (uint8_t)rng_below(r, 8); break;
      case CH_AOPERAND: genome_mutate_operand(r, core, len, (int64_t)g->a - i, &g->aref, &g->a); break;
      case CH_BOPERAND: genome_mutate_operand(r, core, len, (int64_t)g->b - i, &g->bref, &g->b); break;
      case CH_ORG:
        if (f[x->start] || !pick_place(r, f, len, 1, &i)) return 0; // the start stays where it is held still
        x->start = i;
        break;
      default: *g = genome_random_gene(r, core, len);
    }
    return 1;
  }
  switch (kind) {
    case CH_INSERT: {
      uint32_t q;
      if (len >= max_length) return 0;
      const uint32_t k = genome_block(r, max_length - len);
      if (!pick_place(r, f, len, 0, &q)) return 0;
      for (uint32_t i = 0; i < q; i++) s[n++] = (slot){SLOT_A, i};
      for (uint32_t i = 0; i < k; i++) s[n++] = (slot){SLOT_NEW, 0};
      for (uint32_t i = q; i < len; i++) s[n++] = (slot){SLOT_A, i};
      genome_rebuild(x, x, x, s, n, core, r);
      return 1;
    }
    case CH_DELETE: {
      uint32_t p;
      if (m < 2) return 0;
      const uint32_t k = genome_block(r, m - 1);
      if (!pick_place(r, f, len, k, &p)) return 0;
      for (uint32_t i = 0; i < len; i++)
        if (i < p || i >= p + k) s[n++] = (slot){SLOT_A, i};
      genome_rebuild(x, x, x, s, n, core, r);
      return 1;
    }
    case CH_DUPLICATE: {
      uint32_t from, q;
      if (len >= max_length) return 0;
      const uint32_t k = genome_block(r, m < max_length - len ? m : max_length - len);
      if (!pick_place(r, f, len, k, &from) || !pick_place(r, f, len, 0, &q)) return 0;
      for (uint32_t i = 0; i < q; i++) s[n++] = (slot){SLOT_A, i};
      for (uint32_t i = 0; i < k; i++) s[n++] = (slot){SLOT_B, from + i};
      for (uint32_t i = q; i < len; i++) s[n++] = (slot){SLOT_A, i};
      genome_rebuild(x, x, x, s, n, core, r);
      return 1;
    }
    case CH_MOVE: {
      uint32_t from, q;
      if (m < 2) return 0;
      const uint32_t k = genome_block(r, m - 1);
      if (!pick_place(r, f, len, k, &from)) return 0;
      uint8_t fo[GENOME_MAX] = {0}; // the lines without the block: q is a place among them
      for (uint32_t i = 0, j = 0; i < len; i++)
        if (i < from || i >= from + k) fo[j++] = f[i];
      if (!pick_place(r, fo, len - k, 0, &q)) return 0;
      uint32_t others = 0;
      int placed = 0;
      for (uint32_t i = 0; i < len; i++) {
        if (i >= from && i < from + k) continue;
        if (others == q && !placed) {
          for (uint32_t j = 0; j < k; j++) s[n++] = (slot){SLOT_A, from + j};
          placed = 1;
        }
        s[n++] = (slot){SLOT_A, i};
        others++;
      }
      if (!placed)
        for (uint32_t j = 0; j < k; j++) s[n++] = (slot){SLOT_A, from + j};
      genome_rebuild(x, x, x, s, n, core, r);
      return 1;
    }
    case CH_XINSERT:
    case CH_XREPLACE: {
      if (!p2) return 0;
      uint8_t f2[GENOME_MAX];
      const uint32_t m2 = held_lines(p2, f2);
      if (!m || !m2) return 0;
      uint32_t from, q;
      const uint32_t k = genome_block(r, m2 < max_length ? m2 : max_length);
      if (!pick_place(r, f2, p2->len, k, &from)) return 0;
      uint32_t cut = kind == CH_XREPLACE ? genome_block(r, m) : 0;
      if (cut >= m) cut = m - 1;
      if (len - cut + k > max_length) cut = len + k - max_length;
      if (kind == CH_XINSERT && cut) return 0; // no room to insert
      if (!pick_place(r, f, len, cut, &q)) return 0;
      for (uint32_t i = 0; i < q; i++) s[n++] = (slot){SLOT_A, i};
      for (uint32_t i = 0; i < k; i++) s[n++] = (slot){SLOT_B, from + i};
      for (uint32_t i = q + cut; i < len; i++) s[n++] = (slot){SLOT_A, i};
      genome_rebuild(x, x, p2, s, n, core, r);
      return 1;
    }
    case CH_RELATED_OPCODE: {
      uint32_t cand[GENOME_MAX], cn = 0;
      for (uint32_t i = 0; i < len; i++)
        if (!f[i] && genome_opcode_family(x->g[i].op) >= 0) cand[cn++] = i;
      if (!cn) return 0;
      gene *g = &x->g[cand[rng_below(r, cn)]];
      uint8_t same[GENOME_OPCODES];
      uint32_t sn = 0;
      for (uint8_t o = 0; o < GENOME_OPCODES; o++)
        if (o != g->op && genome_opcode_family(o) == genome_opcode_family(g->op)) same[sn++] = o;
      g->op = same[rng_below(r, sn)];
      return 1;
    }
    case CH_RELATED_MODE: {
      uint32_t i;
      if (!pick_place(r, f, len, 1, &i)) return 0;
      uint8_t *m = rng_below(r, 2) ? &x->g[i].am : &x->g[i].bm;
      if (*m == 0) {
        *m = 1;
        return 1;
      }
      uint8_t same[8];
      uint32_t sn = 0;
      for (uint8_t o = 1; o < 8; o++)
        if (o != *m && genome_mode_family(o) == genome_mode_family(*m)) same[sn++] = o;
      *m = same[rng_below(r, sn)];
      return 1;
    }
    case CH_SHARED: {
      const uint32_t fn = far_operands(x, core, at);
      if (fn < 2) return 0;
      const uint32_t to = rng_below(r, fn);
      uint32_t from = rng_below(r, fn - 1);
      if (from >= to) from++;
      const uint32_t v = *operand_at(x, at[from]);
      *operand_at(x, at[to]) = rng_below(r, 2) ? v : wrap(-(int64_t)v, core);
      return 1;
    }
    case CH_SHARED_TARGET: { // as CH_SHARED, the value plus the distance from its instruction to the other one
      const uint32_t fn = far_operands(x, core, at);
      if (fn < 2) return 0;
      const uint32_t to = rng_below(r, fn);
      uint32_t from = rng_below(r, fn - 1);
      if (from >= to) from++;
      *operand_at(x, at[to]) = wrap((int64_t)*operand_at(x, at[from]) + at[from] / 2 - at[to] / 2, core);
      return 1;
    }
    case CH_TUNE: {
      const uint32_t fn = far_operands(x, core, at);
      if (!fn) return 0;
      uint32_t *v = operand_at(x, at[rng_below(r, fn)]);
      *v = genome_tune(r, core, *v);
      return 1;
    }
    case CH_LOOP: { // k new instructions at q, in place of `cut` old ones where the length limit leaves no room
      if (max_length < 2) return 0;
      uint32_t how;
      const uint32_t k = loop_size(r, max_length, &how), cut = len + k > max_length ? len + k - max_length : 0;
      uint32_t q;
      if (!pick_place(r, f, len, cut, &q)) return 0;
      for (uint32_t i = 0; i < q; i++) s[n++] = (slot){SLOT_A, i};
      for (uint32_t i = 0; i < k; i++) s[n++] = (slot){SLOT_NEW, 0};
      for (uint32_t i = q + cut; i < len; i++) s[n++] = (slot){SLOT_A, i};
      genome_rebuild(x, x, x, s, n, core, r);
      uint8_t test;
      gene *jump = &x->g[q + k - 1];
      jump->op = genome_loop_close(how, &test);
      jump->am = 1; // $: to the first new instruction
      jump->aref = 1;
      jump->a = q;
      if (test < GENOME_OPCODES) x->g[q + k - 2].op = test;
      return 1;
    }
    default: return 0;
  }
}

// ---------------------------------------------------------------- --mutable (#339)

int genome_mutable_parse(const char *text, uint8_t *mut) {
  memset(mut, 0, GENOME_MAX);
  const char *p = text;
  for (;;) {
    char *e;
    if (*p < '0' || *p > '9') return -1;
    const unsigned long from = strtoul(p, &e, 10);
    unsigned long to = from;
    p = e;
    if (*p == '-') {
      if (*++p < '0' || *p > '9') return -1;
      to = strtoul(p, &e, 10);
      p = e;
    }
    if (from > to || to >= GENOME_MAX) return -1;
    for (unsigned long i = from; i <= to; i++) mut[i] = 1;
    if (!*p) return 0;
    if (*p++ != ',') return -1;
  }
}

int genome_hold(genome *x, const uint8_t *mut) {
  uint32_t m = 0;
  for (uint32_t i = x->len; i < GENOME_MAX; i++)
    if (mut[i]) return -1;
  for (uint32_t i = 0; i < x->len; i++) x->g[i].fixed = !mut[i], m += mut[i] != 0;
  return m ? 0 : -1;
}

uint32_t genome_held(const genome *x) {
  uint32_t n = 0;
  for (uint32_t i = 0; i < x->len; i++) n += x->g[i].fixed != 0;
  return n;
}

// ---------------------------------------------------------------- graft (#308)

static int round_over(const m42_ctx *m) {
  m42_state s;
  m42_get_state(m, &s, sizeof s);
  return s.round_over != 0;
}

// The line of warrior 0's code that cell c holds a copy of (its own code or
// one that MOV.I made), else -1.
static int32_t line_of(const m42_watch *wa, uint32_t c) {
  const int32_t o = wa->origin[c];
  return o >= 0 && (o >> 16) == 0 ? (o & 0xffff) : -1;
}

int genome_lines_used(m42_ctx *m, const m42_watch *wa, const m42_warrior *w, const m42_warrior *const *opp, uint32_t n,
                      const int64_t *seeds, uint32_t *exec, uint32_t *used) {
  const uint32_t len = m42_warrior_length(w), step = M42_TRACE_SIZE / 2;
  memset(exec, 0, len * sizeof *exec);
  memset(used, 0, len * sizeof *used);
  uint8_t e[GENOME_MAX], u[GENOME_MAX];
  for (uint32_t o = 0; o < n; o++) {
    const m42_warrior *pair[2] = {w, opp[o]};
    m42_match_options opt = m42_match_options_default();
    opt.seed = seeds[o];
    int status = m42_load(m, pair, 2, &opt);
    if (status == M42_OK) status = m42_start_round(m);
    if (status != M42_OK) return status;
    memset(e, 0, len), memset(u, 0, len);
    uint64_t t = 0; // instructions of the round so far; trace entry t + 1 is the next one
    while (!round_over(m)) {
      const uint64_t ran = m42_run(m, step);
      for (uint64_t i = t + 1; i <= t + ran; i++) {
        const m42_trace_entry *te = &wa->trace[i % M42_TRACE_SIZE];
        if ((te->meta & 0xff) != 0) continue;
        const int32_t pc = line_of(wa, te->pc), a = line_of(wa, te->a), b = line_of(wa, te->b);
        if (pc >= 0 && (uint32_t)pc < len) e[pc] = u[pc] = 1;
        if (a >= 0 && (uint32_t)a < len) u[a] = 1;
        if (b >= 0 && (uint32_t)b < len) u[b] = 1;
      }
      t += ran;
      if (!ran) break;
    }
    for (uint32_t i = 0; i < len; i++) exec[i] += e[i], used[i] += u[i];
  }
  return M42_OK;
}

int genome_graft(genome *x, const genome *d, uint32_t from, uint32_t k, const uint8_t *run, rng *r, uint32_t core,
                 uint32_t max_length, uint32_t *at) {
  if (max_length > GENOME_MAX) max_length = GENOME_MAX;
  const uint32_t len = x->len;
  if (!k || from >= d->len || k > d->len - from || d->start < from || d->start >= from + k || len + k + 1 > max_length)
    return 0;
  uint32_t cand[GENOME_MAX], cn = 0;
  for (uint32_t i = 0; i < len; i++)
    if (run[i] && x->g[i].op != 12 && x->g[i].op != 13) cand[cn++] = i; // no DAT, no JMP
  if (!cn) return 0;
  const uint32_t e = cand[rng_below(r, cn)], q = rng_below(r, len + 1);
  slot s[GENOME_MAX];
  uint32_t n = 0, spl = 0, first = 0;
  for (uint32_t i = 0; i <= len; i++) {
    if (i == q) {
      first = n;
      for (uint32_t j = 0; j < k; j++) s[n++] = (slot){SLOT_B, from + j};
    }
    if (i == len) break;
    s[n++] = (slot){SLOT_A, i};
    if (i == e) spl = n, s[n++] = (slot){SLOT_A, i}; // a second copy of e: no reference goes to it, the SPL below
  }
  genome_rebuild(x, x, d, s, n, core, r);
  x->g[spl] = (gene){.op = GENOME_SPL, .mod = 1, .am = 1, .bm = 1, .aref = 1, .a = first + (d->start - from), .b = 0};
  if (at) *at = first;
  return 1;
}

// ---------------------------------------------------------------- join (#327)

int genome_join(genome *x, const genome *d, uint32_t distance, uint32_t core, uint32_t max_length) {
  if (max_length > GENOME_MAX) max_length = GENOME_MAX;
  const uint32_t len = x->len, k = d->len, s = d->start;
  if (x->generated || d->generated || !k || len + 2 * k + 4 + (s != 0) > max_length) return 0;
  slot sl[GENOME_MAX];
  uint32_t n = 0;
  for (uint32_t j = 0; j < k; j++) sl[n++] = (slot){SLOT_B, j};
  for (uint32_t i = 0; i < len; i++) sl[n++] = (slot){SLOT_A, i};
  genome_rebuild(x, x, d, sl, n, core, 0); // no new lines: no numbers drawn
  const uint32_t child = x->start, boot = n, spl = boot + k, jmp = spl + 1 + (s != 0), src = jmp + 1, dst = src + 1;
  for (uint32_t j = 0; j < k; j++) // MOV.I {src, <dst: the donor, last line first
    x->g[boot + j] = (gene){.op = 0, .mod = 6, .am = 6, .bm = 3, .aref = 1, .a = src, .bref = 1, .b = dst};
  x->g[spl] = (gene){.op = GENOME_SPL, .mod = 1, .am = 1, .bm = 1, .aref = 1, .a = child}; // SPL.B child's start, $0
  if (s) // ADD.AB #s, dst: the copy's start
    x->g[spl + 1] = (gene){.op = 1, .mod = 2, .am = 0, .bm = 1, .a = s, .bref = 1, .b = dst};
  x->g[jmp] = (gene){.op = 13, .mod = 1, .am = 2, .bm = 1, .aref = 1, .a = dst}; // JMP.B @dst, $0
  x->g[src] = (gene){.op = 12, .mod = 4, .am = 1, .bm = 1, .aref = 1, .a = k}; // DAT.F $<the donor's end>, $0
  x->g[dst] = (gene){.op = 12, .mod = 4, .am = 1, .bm = 1, .a = 0, .b = wrap((int64_t)k + distance - dst, core)};
  x->len = dst + 1;
  x->start = boot;
  return 1;
}

// ---------------------------------------------------------------- breeding

genome_mix genome_mix_default(void) {
  // per mille; the point changes are 540 of them
  static const uint32_t w[CH_COUNT] = {81, 81, 54, 54, 108, 108, 27, 27, 100, 100, 70, 70, 60, 60, 0, 0, 0, 0};
  genome_mix m = {{0}};
  memcpy(m.w, w, sizeof w);
  return m;
}

int genome_mix_parse(genome_mix *m, const char *text) {
  genome_mix out = {{0}};
  uint8_t named[CH_ALL] = {0};
  uint64_t total = 0;
  const char *p = text;
  for (;;) {
    const char *eq = strchr(p, '=');
    if (!eq) return -1;
    int kind = -1;
    for (int k = 0; k < CH_ALL; k++) {
      const char *name = genome_change_name(k);
      if (strlen(name) == (size_t)(eq - p) && !strncmp(p, name, (size_t)(eq - p))) kind = k;
    }
    if (kind < 0 || named[kind]) return -1;
    named[kind] = 1;
    p = eq + 1;
    if (*p < '0' || *p > '9') return -1;
    uint64_t v = 0;
    while (*p >= '0' && *p <= '9' && v <= 1000000) v = v * 10 + (uint64_t)(*p++ - '0');
    if (v > 1000000) return -1;
    out.w[kind] = (uint32_t)v;
    total += v;
    if (!*p) break;
    if (*p++ != ',') return -1;
  }
  if (!total) return -1;
  *m = out;
  return 0;
}

double genome_mix_learn(const genome_mix *base, const double *n, const double *s, genome_mix *out) {
  double N = 0, S = 0;
  for (int k = 0; k < CH_ALL; k++) N += n[k], S += s[k];
  if (!(S > 0)) return 0;
  const double rate = S / N;
  for (int k = 0; k < CH_ALL; k++) {
    const double b = base->w[k];
    if (!(b > 0)) {
      out->w[k] = 0;
      continue;
    }
    double w = b * ((s[k] + GENOME_LEARN_PULL * rate) / (n[k] + GENOME_LEARN_PULL)) / rate;
    if (w < b / 4) w = b / 4;
    if (w > 4 * b) w = 4 * b;
    const uint32_t v = (uint32_t)(w + 0.5);
    out->w[k] = v ? v : 1;
  }
  return rate;
}

size_t genome_mix_text(const genome_mix *m, char *buf, size_t n) {
  size_t len = 0;
  if (n) buf[0] = 0;
  for (int k = 0; k < CH_ALL; k++) {
    if (!m->w[k]) continue;
    const int c = snprintf(len < n ? buf + len : 0, len < n ? n - len : 0, "%s%s=%u", len ? "," : "",
                           genome_change_name(k), m->w[k]);
    if (c > 0) len += (size_t)c;
  }
  return len;
}

// The list of x from its generator: the warrior it writes.
static void generate(genome *x, uint32_t core, uint32_t max_length) {
  m42_instruction code[GEN_LINES];
  uint32_t start;
  x->len = gen_compile(&x->p, core, max_length, code, &start, 0);
  x->start = start;
  x->generated = 1;
  for (uint32_t i = 0; i < x->len; i++)
    x->g[i] = (gene){code[i].opcode, code[i].modifier, code[i].a_mode, code[i].b_mode, 0, 0, 0, code[i].a, code[i].b};
}

void genome_from_generator(genome *x, const gen *p, uint32_t core, uint32_t max_length) {
  x->p = *p;
  generate(x, core, max_length);
}

void genome_as_generator(genome *x) {
  gen_from_genome(&x->p, x);
  x->generated = 1;
}

int genome_has_opcode(const genome *x, uint32_t ops) {
  for (uint32_t i = 0; i < x->len; i++)
    if (ops >> x->g[i].op & 1) return 1;
  return 0;
}

void genome_breed(genome *child, const genome *p1, const genome *p2, rng *r, uint32_t core, uint32_t max_length,
                  const genome_mix *mix, char *ops, size_t ops_n) {
  genome_breed_forbid(child, p1, p2, r, core, max_length, mix, 0, GENOME_MORE, ops, ops_n);
}

void genome_breed_forbid(genome *child, const genome *p1, const genome *p2, rng *r, uint32_t core, uint32_t max_length,
                         const genome_mix *mix, uint32_t forbid, uint32_t more, char *ops, size_t ops_n) {
  genome_breed_graft(child, p1, p2, r, core, max_length, mix, forbid, more, 0, ops, ops_n);
}

void genome_breed_graft(genome *child, const genome *p1, const genome *p2, rng *r, uint32_t core, uint32_t max_length,
                        const genome_mix *mix, uint32_t forbid, uint32_t more, const genome_grafts *grafts, char *ops,
                        size_t ops_n) {
  if (p1->generated) {
    gen_breed_forbid(&child->p, &p1->p, p2 && p2->generated ? &p2->p : 0, r, core, max_length, mix, forbid, more, ops,
                     ops_n);
    generate(child, core, max_length);
    return;
  }
  if (ops_n) ops[0] = 0;
  if (max_length > GENOME_MAX) max_length = GENOME_MAX;
  const genome_mix def = genome_mix_default();
  if (!mix) mix = &def;
  uint64_t total = 0;
  for (int k = 0; k < CH_COUNT; k++) total += mix->w[k];
  const uint64_t listed = total;
  if (grafts && grafts->n) total += (uint64_t)grafts->weight + grafts->join;
  genome x = *p1;
  genome *y = forbid ? malloc(sizeof *y) : 0; // --no-spl: the change on a copy, kept when the warrior has none
  if (forbid && !y) abort();
  uint32_t changes = 1;
  while (changes < GENOME_CHANGES_MAX && rng_chance(r, more / 100.0)) changes++; // 35 / 100.0 is 0.35
  for (uint32_t c = 0; c < changes && total; c++) {
    for (int tries = 0; tries < 16; tries++) {
      uint64_t d = rng_below(r, total);
      if (d >= listed && d - listed >= grafts->weight) { // join: a donor whole, copied away
        if (core <= 2 * max_length) continue; // no distance keeps the copy clear of the warrior
        const uint32_t i = rng_below(r, grafts->n), dist = max_length + rng_below(r, core - 2 * max_length + 1);
        genome g = x;
        if (genome_join(&g, &grafts->donor[i], dist, core, max_length) && !genome_has_opcode(&g, forbid)) {
          x = g;
          add_op(ops, ops_n, "join");
          break;
        }
        continue;
      }
      if (d >= listed) { // graft: on the child as it is now
        const uint32_t i = rng_below(r, grafts->n);
        uint8_t lines[GENOME_MAX];
        grafts->run(grafts->user, &x, lines);
        genome g = x;
        if (genome_graft(&g, &grafts->donor[i], grafts->from[i], grafts->k[i], lines, r, core, max_length, 0) &&
            !genome_has_opcode(&g, forbid)) {
          x = g;
          add_op(ops, ops_n, "graft");
          break;
        }
        continue;
      }
      int kind = 0;
      while (d >= mix->w[kind]) d -= mix->w[kind++];
      int applied;
      if (!forbid) applied = genome_change(&x, p2, r, core, max_length, kind);
      else {
        *y = x;
        applied = genome_change(y, p2, r, core, max_length, kind) && !genome_has_opcode(y, forbid);
        if (applied) x = *y;
      }
      if (applied) {
        add_op(ops, ops_n, genome_change_name(kind));
        break;
      }
    }
  }
  free(y);
  *child = x;
}

// ---------------------------------------------------------------- state file

size_t genome_save(const genome *x, char *buf, size_t n) {
  if (x->generated) {
    snprintf(buf, n, "gen ");
    return 4 + gen_save(&x->p, n > 4 ? buf + 4 : 0, n > 4 ? n - 4 : 0);
  }
  size_t len = 0;
  int k = snprintf(buf, n, "%u %u", x->len, x->start);
  for (uint32_t i = 0;; i++) {
    if (k > 0) len += (size_t)k;
    if (i == x->len) break;
    const gene *g = &x->g[i];
    k = snprintf(len < n ? buf + len : 0, len < n ? n - len : 0, " %u %u %u %u %u %u %u %u", g->op, g->mod, g->am, g->bm,
                 g->aref + (g->fixed ? 2u : 0u), g->a, g->bref, g->b);
  }
  return len;
}

int genome_load(genome *x, const char *text, uint32_t core, const char **end) {
  char *e;
  const char *p = text;
  while (*p == ' ') p++;
  if (!strncmp(p, "gen ", 4)) {
    if (gen_load(&x->p, p + 4, core, end)) return -1;
    generate(x, core, GEN_LINES);
    return 0;
  }
  x->generated = 0;
  unsigned long v[8];
  unsigned long len = strtoul(p, &e, 10), start;
  if (e == p) return -1;
  p = e;
  start = strtoul(p, &e, 10);
  if (e == p || len < 1 || len > GENOME_MAX || start >= len) return -1;
  p = e;
  x->len = (uint32_t)len;
  x->start = (uint32_t)start;
  for (uint32_t i = 0; i < len; i++) {
    for (int k = 0; k < 8; k++) {
      v[k] = strtoul(p, &e, 10);
      if (e == p) return -1;
      p = e;
    }
    if (v[0] >= GENOME_OPCODES || v[1] > 6 || v[2] > 7 || v[3] > 7 || v[4] > 3 || v[6] > 1) return -1;
    const unsigned long held = v[4] >> 1; // --mutable (#339): aref plus 2 for a line held still
    v[4] &= 1;
    if (v[5] >= (v[4] ? len : core) || v[7] >= (v[6] ? len : core)) return -1;
    x->g[i] = (gene){(uint8_t)v[0], (uint8_t)v[1], (uint8_t)v[2], (uint8_t)v[3], (uint8_t)v[4], (uint8_t)v[6],
                     (uint16_t)held, (uint32_t)v[5], (uint32_t)v[7]};
  }
  if (end) *end = p;
  return 0;
}
