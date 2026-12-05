// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl

// 42spectrum: what one change does to a warrior. For each warrior and each
// kind of change (genome_change()), many children with exactly that one
// change play a panel of hill warriors with the same seeds as their parent,
// and are counted as identical (the same results in every round of every
// match: the change was in code that does not matter), fatal (20 points or
// more below the parent), worse (2 to 20), the same (within 2) or better (2
// or more above). Every better child is played again against the parent with
// other seeds and more rounds; it is confirmed when it is still at least 1
// point above. Points are per 100 rounds, 3 a win and 1 a tie.
//
//   42spectrum --opponents <dir> [--panel 40] [--children 250] [--rounds 50]
//              [--confirm-rounds 200] [--seed 1] [--threads N] [--json out.json]
//              [--changes name,name,...]
//              [--size 8000 --cycles 80000 --processes 8000 --length 100
//               --distance 100] <warrior.red> ...
//
// Crossover takes its second parent from the next warrior given (the same
// one if only one is given). --changes: only these kinds (the names of
// --changes of 42evolve, without weights); a child of a kind is the same
// with or without the others. POSIX threads; docs/evolver.md has results.
//
//   42spectrum --donors <dir> [--write <dir>] ... <warrior.red> ...
//
// adds the change graft (#308; only it with --changes graft): each warrior
// of <dir> is a donor, and its live part runs from the first to the last of
// its lines that it executes or points at, its own code or a copy of it, in
// one round against each of the first 20 panel warriors (with the watch).
// A graft child is the live part of a donor drawn, inserted by
// genome_graft() with an SPL to the donor's start in front of a line drawn
// among those the warrior executes in those rounds. A confirmed graft child
// is played once more with the watch: does its grafted part run? With
// --write, confirmed graft children go there as <warrior>-graft-<n>.red.
// With --changes join (#327; also among others, never by default) a join
// child is a donor drawn, whole, in front of the warrior, with a boot that
// copies it --length to core size - --length cells away and starts both
// (genome_join()); a confirmed one is played with the watch too: does the
// donor run? With --write it goes there as <warrior>-join-<n>.red.
//
// --mutable from-to,... (#339): only these lines of each warrior change
// (lines counted from 0, the others held still as 42evolve --mutable holds
// them; not with graft or join). --write <dir> without --damage also keeps
// every confirmed child of the other kinds, as <warrior>-<kind>-<n>.red.
//
//   42spectrum --damage K --write <dir> [--damaged 16] ... <warrior.red>
//
// writes damaged copies of one warrior instead (#275): of --children
// candidates, each with exactly K changes drawn by the weights of
// genome_mix_default() as genome_breed() draws them (--changes: only those
// kinds; crossover with the warrior itself), the first --damaged that are
// fatal against the panel (20 points or more below the warrior) and differ
// from each other, one per folder <dir>/island-NN, for 42evolve --islands
// --start <dir>. Exit 1 when fewer are found.

#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE

#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "42mars.h"
#include "genome.h"
#include "rng.h"

static void *xmalloc(size_t n) {
  void *p = calloc(1, n ? n : 1);
  if (!p) {
    fprintf(stderr, "42spectrum: out of memory\n");
    exit(1);
  }
  return p;
}

static char *read_file(const char *path, size_t *len) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  size_t cap = 1 << 14, n = 0;
  char *buf = xmalloc(cap + 1);
  for (size_t got; (got = fread(buf + n, 1, cap - n, f)) > 0;) {
    n += got;
    if (n == cap) {
      buf = realloc(buf, (cap *= 2) + 1);
      if (!buf) exit(1);
    }
  }
  fclose(f);
  buf[n] = 0;
  *len = n;
  return buf;
}

static m42_warrior *assemble_file(const char *path, const m42_rules *rules, int quiet) {
  size_t len;
  char *src = read_file(path, &len);
  if (!src) {
    if (!quiet) fprintf(stderr, "42spectrum: cannot read %s\n", path);
    return 0;
  }
  int status;
  m42_warrior *w = m42_assemble_new(src, len, rules, 0, 0, &status);
  free(src);
  if (!w || !m42_warrior_ok(w) || m42_warrior_length(w) > rules->max_length || m42_warrior_uses_pspace(w)) {
    if (!quiet) fprintf(stderr, "42spectrum: %s does not fit the rules\n", path);
    m42_warrior_free(w);
    return 0;
  }
  return w;
}

static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

// The .red files of a folder, sorted by name; *n how many.
static char **list_dir(const char *dir, uint32_t *n) {
  DIR *d = opendir(dir);
  if (!d) {
    fprintf(stderr, "42spectrum: cannot open %s\n", dir);
    exit(1);
  }
  uint32_t on = 0, ocap = 256;
  char **names = xmalloc(ocap * sizeof *names);
  for (struct dirent *e; (e = readdir(d));) {
    const size_t len = strlen(e->d_name);
    if (len < 5 || strcmp(e->d_name + len - 4, ".red")) continue;
    if (on == ocap) {
      names = realloc(names, (ocap *= 2) * sizeof *names);
      if (!names) exit(1);
    }
    names[on++] = strdup(e->d_name);
  }
  closedir(d);
  qsort(names, on, sizeof *names, by_name);
  *n = on;
  return names;
}

// ---------------------------------------------------------------- matches on all threads

typedef struct {
  const m42_warrior *w0, *w1;
  int64_t seed;
  uint32_t rounds;
  m42_score s;
} unit;

static struct {
  pthread_mutex_t mutex;
  unit *units;
  uint32_t n, next;
  const m42_rules *rules;
} work = {PTHREAD_MUTEX_INITIALIZER, 0, 0, 0, 0};

static void *worker(void *arg) {
  (void)arg;
  int status;
  m42_ctx *m = m42_new(work.rules, &status);
  if (!m) {
    fprintf(stderr, "42spectrum: %s\n", m42_status_text(status));
    exit(1);
  }
  for (;;) {
    pthread_mutex_lock(&work.mutex);
    const uint32_t i = work.next < work.n ? work.next++ : UINT32_MAX;
    pthread_mutex_unlock(&work.mutex);
    if (i == UINT32_MAX) break;
    unit *u = &work.units[i];
    m42_match_options o = m42_match_options_default();
    o.rounds = u->rounds;
    o.seed = u->seed;
    const m42_warrior *ws[2] = {u->w0, u->w1};
    m42_score s[2];
    if (m42_match(m, ws, 2, &o, s, 0) != M42_OK) {
      fprintf(stderr, "42spectrum: match failed\n");
      exit(1);
    }
    u->s = s[0];
  }
  m42_free(m);
  return 0;
}

static void run_units(unit *units, uint32_t n, uint32_t threads) {
  work.units = units;
  work.n = n;
  work.next = 0;
  pthread_t *t = xmalloc(threads * sizeof *t);
  for (uint32_t i = 0; i < threads; i++)
    if (pthread_create(&t[i], 0, worker, 0) != 0) {
      fprintf(stderr, "42spectrum: cannot start a thread\n");
      exit(1);
    }
  for (uint32_t i = 0; i < threads; i++) pthread_join(t[i], 0);
  free(t);
}

static double points(m42_score s, uint32_t rounds) { return (3.0 * s.wins + s.ties) * 100.0 / rounds; }

// ---------------------------------------------------------------- main

static m42_warrior *make(const genome *g, const m42_rules *rules) {
  m42_instruction code[GENOME_MAX];
  genome_code(g, rules->core_size, code);
  const size_t size = m42_warrior_make_size(g->len);
  m42_warrior *w = m42_warrior_make(code, g->len, g->start, 0, xmalloc(size), size);
  if (!w) exit(1);
  return w;
}

static int64_t seed_of(uint64_t seed, uint64_t salt, uint32_t j, const m42_rules *r) {
  return (int64_t)(rng_mix(seed * 0x9e3779b97f4a7c15u ^ rng_mix(salt * 1000003u + j)) % (r->core_size - 2 * r->min_distance + 1));
}

// ---------------------------------------------------------------- graft (#308)

#define GRAFT CH_COUNT       // the kind of a graft child here, after those of genome_change()
#define JOIN (CH_COUNT + 1)  // the kind of a join child (#327)
#define KINDS (CH_COUNT + 2)
#define LIVE_OPPONENTS 20    // the panel warriors of the live part, one round each

static const char *kind_name(int k) { return k == GRAFT ? "graft" : k == JOIN ? "join" : genome_change_name(k); }

// The lines warrior w uses in one round against each of the n opponents
// (genome_lines_used()), with the position seeds of the live part.
static void lines_used(m42_ctx *m, const m42_watch *wa, const m42_warrior *w, m42_warrior *const *opp, uint32_t n,
                       uint64_t seed, const m42_rules *rules, uint32_t *exec, uint32_t *used) {
  int64_t seeds[LIVE_OPPONENTS];
  for (uint32_t o = 0; o < n; o++) seeds[o] = seed_of(seed, 3, o, rules);
  if (genome_lines_used(m, wa, w, (const m42_warrior *const *)opp, n, seeds, exec, used) != M42_OK) {
    fprintf(stderr, "42spectrum: cannot load a round with the watch\n");
    exit(1);
  }
}

typedef struct {
  genome g;
  char name[64];
  uint32_t from, k; // the live part
} donor;

// A file name of a child: the warrior's name in lower case, other characters
// as '-', then "-<kind>-<n>.red".
static void child_path(char *path, size_t size, const char *dir, const char *pname, const char *kind, uint32_t n) {
  char file[64];
  size_t f = 0;
  for (const char *p = pname; *p && f + 1 < sizeof file; p++)
    file[f++] = (*p >= 'A' && *p <= 'Z') ? (char)(*p - 'A' + 'a') : (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') ? *p : '-';
  file[f] = 0;
  snprintf(path, size, "%s/%s-%s-%u.red", dir, file, kind, n);
}

// --write: a confirmed child of a kind of genome_change() goes to dir.
static void write_child(const genome *g, const char *kind, uint32_t n, double d2, const char *pname,
                        const m42_rules *rules, const char *dir) {
  char path[4096], text[GENOME_MAX * 48 + 64];
  child_path(path, sizeof path, dir, pname, kind, n);
  FILE *out = fopen(path, "w");
  if (!out) {
    fprintf(stderr, "42spectrum: cannot write %s\n", path);
    exit(1);
  }
  genome_text(g, rules->core_size, text, sizeof text);
  fprintf(out, ";redcode-94\n;name %s %s %u\n;strategy 42spectrum: one change %s, %+.1f against the panel, confirmed\n%s",
          pname, kind, n, kind, d2, text);
  fclose(out);
}

// A confirmed graft child: does its grafted part (k lines from `at`) run in
// the rounds of lines_used()? A line into `report`; with `dir` the child
// goes there as <warrior>-graft-<n>.red. A join child (`distance` not 0):
// does the donor (the k = all lines from `at` = 0) run, as its copy? It goes
// there as <warrior>-join-<n>.red.
static void graft_report(const genome *g, const m42_warrior *w, const donor *d, uint32_t at, uint32_t distance,
                         uint32_t n, double d2, const char *pname, m42_ctx *m, const m42_watch *wa,
                         m42_warrior *const *opp, uint32_t no, uint64_t seed, const m42_rules *rules, const char *dir,
                         uint32_t *part_runs, char *report, size_t size) {
  uint32_t exec[GENOME_MAX], used[GENOME_MAX], best = 0;
  const uint32_t k = distance ? d->g.len : d->k;
  lines_used(m, wa, w, opp, no, seed, rules, exec, used);
  for (uint32_t i = at; i < at + k; i++) best = exec[i] > best ? exec[i] : best;
  *part_runs += best > 0;
  const size_t len = strlen(report);
  if (distance)
    snprintf(report + len, size - len, "  join child %u: %s, %u lines copied %u cells away, %+.1f confirmed; the donor runs in %u of %u rounds\n",
             n, d->name, k, distance, d2, best, no);
  else
    snprintf(report + len, size - len, "  graft child %u: %s, %u lines at %u, %+.1f confirmed; the part runs in %u of %u rounds\n",
             n, d->name, k, at, d2, best, no);
  if (!dir) return;
  char path[4096], text[GENOME_MAX * 48 + 64];
  child_path(path, sizeof path, dir, pname, distance ? "join" : "graft", n);
  FILE *out = fopen(path, "w");
  if (!out) {
    fprintf(stderr, "42spectrum: cannot write %s\n", path);
    exit(1);
  }
  genome_text(g, rules->core_size, text, sizeof text);
  if (distance)
    fprintf(out, ";redcode-94\n;name %s join %u\n;strategy 42spectrum --donors: join of %s, %u lines copied %u cells away\n"
                 ";strategy %+.1f against the panel, confirmed; the donor runs in %u of %u rounds\n%s",
            pname, n, d->name, k, distance, d2, best, no, text);
  else
    fprintf(out, ";redcode-94\n;name %s graft %u\n;strategy 42spectrum --donors: %s, %u lines at line %u, an SPL to its start\n"
                 ";strategy %+.1f against the panel, confirmed; the part runs in %u of %u rounds\n%s",
            pname, n, d->name, k, at, d2, best, no, text);
  fclose(out);
}

static void usage(void) {
  fprintf(stderr, "usage: 42spectrum --opponents <dir> [--panel 40] [--children 250] [--rounds 50] [--confirm-rounds 200]\n"
                  "         [--seed 1] [--threads N] [--json out.json] [--changes name,name,...]\n"
                  "         [--size --cycles --processes --length --distance]\n"
                  "         [--donors <dir>] [--mutable from-to,...] [--write <dir>] <warrior.red> ...\n"
                  "       42spectrum --damage K --write <dir> [--damaged 16] [the options above] <warrior.red>\n");
  exit(2);
}

static void make_dir(const char *path) {
  if (mkdir(path, 0777) && errno != EEXIST) {
    fprintf(stderr, "42spectrum: cannot make %s\n", path);
    exit(1);
  }
}

// --damage: the first `want` of `children` candidates with exactly k changes
// that are fatal against the panel and differ from the parent and from each
// other, written to <dir>/island-NN. Returns the number written.
static uint32_t damage(const genome *parent, const char *pname, const int *use, uint32_t k, uint32_t children,
                       uint32_t want, const char *dir, m42_warrior **panel, uint32_t pn, uint64_t seed, uint32_t threads,
                       const m42_rules *rules) {
  const uint32_t core = rules->core_size, rounds = rules->rounds;
  genome_mix mix = genome_mix_default();
  uint64_t total = 0;
  for (int c = 0; c < CH_COUNT; c++) total += mix.w[c] *= (uint32_t)use[c];
  genome *kid = xmalloc((size_t)(children + 1) * sizeof *kid);
  char (*ops)[160] = xmalloc((size_t)(children + 1) * sizeof *ops);
  int *ok = xmalloc((children + 1) * sizeof *ok);
  kid[0] = *parent;
  ok[0] = 1;
  const uint64_t ph = genome_hash(parent, core);
  for (uint32_t c = 1; c <= children; c++) {
    rng r = rng_seed(seed, 0x64616d616765u + k, c); // "damage"
    genome x = *parent;
    ops[c][0] = 0;
    ok[c] = total > 0;
    for (uint32_t n = 0; n < k && ok[c]; n++) {
      int applied = 0;
      for (int tries = 0; tries < 16 && !applied; tries++) {
        uint64_t d = rng_below(&r, total);
        int kind = 0;
        while (d >= mix.w[kind]) d -= mix.w[kind++];
        if ((applied = genome_change(&x, parent, &r, core, rules->max_length, kind)))
          snprintf(ops[c] + strlen(ops[c]), sizeof ops[c] - strlen(ops[c]), "%s%s", n ? " " : "", genome_change_name(kind));
      }
      ok[c] = applied;
    }
    kid[c] = x;
    if (ok[c] && genome_hash(&x, core) == ph) ok[c] = 0; // the changes undid each other
  }
  uint32_t nu = 0;
  for (uint32_t c = 0; c <= children; c++) nu += ok[c] ? pn : 0;
  unit *u = xmalloc((size_t)nu * sizeof *u);
  m42_warrior **mw = xmalloc((children + 1) * sizeof *mw);
  uint32_t *row = xmalloc((children + 1) * sizeof *row);
  nu = 0;
  for (uint32_t c = 0; c <= children; c++) {
    mw[c] = ok[c] ? make(&kid[c], rules) : 0;
    row[c] = nu;
    for (uint32_t j = 0; j < pn && ok[c]; j++) u[nu++] = (unit){mw[c], panel[j], seed_of(seed, 1, j, rules), rounds, {0, 0, 0}};
  }
  run_units(u, nu, threads);
  double parent_avg = 0;
  for (uint32_t j = 0; j < pn; j++) parent_avg += points(u[j].s, rounds);
  parent_avg /= pn;
  printf("%s (%u instructions): %.1f against %u panel warriors, %u rounds; %u changes each\n", pname, parent->len, parent_avg,
         pn, rounds, k);
  make_dir(dir);
  uint64_t *done = xmalloc((want + 1) * sizeof *done);
  uint32_t written = 0;
  for (uint32_t c = 1; c <= children && written < want; c++) {
    if (!ok[c]) continue;
    double avg = 0;
    int same = 1;
    for (uint32_t j = 0; j < pn; j++) {
      avg += points(u[row[c] + j].s, rounds);
      same &= memcmp(&u[row[c] + j].s, &u[j].s, sizeof u[j].s) == 0;
    }
    const double dv = avg / pn - parent_avg;
    const uint64_t h = genome_hash(&kid[c], core);
    int seen = 0;
    for (uint32_t i = 0; i < written; i++) seen |= done[i] == h;
    if (same || dv > -20 || seen) continue;
    done[written++] = h;
    char path[4096], text[GENOME_MAX * 48 + 64];
    snprintf(path, sizeof path, "%s/island-%02u", dir, written);
    make_dir(path);
    snprintf(path, sizeof path, "%s/island-%02u/damaged-k%u-%u.red", dir, written, k, c);
    FILE *f = fopen(path, "w");
    if (!f) {
      fprintf(stderr, "42spectrum: cannot write %s\n", path);
      exit(1);
    }
    genome_text(&kid[c], core, text, sizeof text);
    fprintf(f, ";redcode-94\n;name %s k%u %u\n;strategy damaged by 42spectrum --damage %u --seed %llu: candidate %u, %s\n"
               ";strategy %.1f against the %u panel warriors, %.1f below the warrior\n%s",
            pname, k, c, k, (unsigned long long)seed, c, ops[c], avg / pn, pn, -dv, text);
    fclose(f);
    printf("  island-%02u  candidate %4u  %+7.1f  %s\n", written, c, dv, ops[c]);
  }
  if (written < want) fprintf(stderr, "42spectrum: only %u of %u candidates were fatal and different\n", written, want);
  for (uint32_t c = 0; c <= children; c++) free(mw[c]);
  free(kid), free(ops), free(ok), free(u), free(mw), free(row), free(done);
  return written;
}

enum { IDENTICAL, FATAL, WORSE, SAME, BETTER, CLASSES };

typedef struct {
  uint32_t tried, applied, cls[CLASSES], confirmed, same_code; // same_code: identical because the code is
  uint32_t part_runs; // graft, join: confirmed children whose grafted part (donor) runs
  double sum, best_confirmed;
} tally;

int main(int argc, char **argv) {
  m42_rules rules = m42_rules_94();
  const char *opponents = 0, *json = 0, *write_dir = 0, *donors_dir = 0, *mutable_lines = 0;
  uint8_t mut[GENOME_MAX];
  uint32_t panel_n = 40, children = 250, rounds = 50, confirm_rounds = 200, threads = 0, damage_k = 0, damaged = 16;
  uint64_t seed = 1;
  const char *files[64];
  uint32_t nf = 0;
  int use[KINDS], changes_given = 0;
  for (int k = 0; k < KINDS; k++) use[k] = k != GRAFT && k != JOIN;
  for (int i = 1; i < argc; i++) {
    const char *a = argv[i];
    if (a[0] != '-') {
      if (nf == 64) usage();
      files[nf++] = a;
      continue;
    }
    if (i + 1 >= argc) usage();
    const char *v = argv[++i];
    const unsigned long u = strtoul(v, 0, 10);
    if (!strcmp(a, "--opponents")) opponents = v;
    else if (!strcmp(a, "--json")) json = v;
    else if (!strcmp(a, "--damage") && u >= 1 && u <= 16) damage_k = (uint32_t)u;
    else if (!strcmp(a, "--damaged") && u >= 1 && u <= 99) damaged = (uint32_t)u;
    else if (!strcmp(a, "--write")) write_dir = v;
    else if (!strcmp(a, "--donors")) donors_dir = v;
    else if (!strcmp(a, "--mutable")) {
      if (genome_mutable_parse(v, mut)) usage();
      mutable_lines = v;
    }
    else if (!strcmp(a, "--panel")) panel_n = (uint32_t)u;
    else if (!strcmp(a, "--children")) children = (uint32_t)u;
    else if (!strcmp(a, "--rounds")) rounds = (uint32_t)u;
    else if (!strcmp(a, "--confirm-rounds")) confirm_rounds = (uint32_t)u;
    else if (!strcmp(a, "--seed")) seed = u;
    else if (!strcmp(a, "--threads")) threads = (uint32_t)u;
    else if (!strcmp(a, "--changes")) {
      changes_given = 1;
      for (int k = 0; k < KINDS; k++) use[k] = 0;
      for (const char *q = v; *q;) {
        const size_t len = strcspn(q, ",");
        int found = 0;
        for (int k = 0; k < KINDS; k++)
          if (strlen(kind_name(k)) == len && !strncmp(q, kind_name(k), len)) use[k] = found = 1;
        if (!found) {
          fprintf(stderr, "42spectrum: --changes takes these names:");
          for (int k = 0; k < KINDS; k++) fprintf(stderr, " %s", kind_name(k));
          fputc('\n', stderr);
          return 2;
        }
        q += len + (q[len] == ',');
      }
    }
    else if (!strcmp(a, "--size")) rules.core_size = (uint32_t)u;
    else if (!strcmp(a, "--cycles")) rules.max_cycles = (uint32_t)u;
    else if (!strcmp(a, "--processes")) rules.max_processes = (uint32_t)u;
    else if (!strcmp(a, "--length")) rules.max_length = (uint32_t)u;
    else if (!strcmp(a, "--distance")) rules.min_distance = (uint32_t)u;
    else usage();
  }
  if (!opponents || !nf || !panel_n || !children || !rounds || !confirm_rounds || rules.max_length > GENOME_MAX ||
      rules.core_size <= 2 * rules.max_length)
    usage();
  // --damage: --write, one warrior, no --json, no donors; --write otherwise only with --donors or --mutable
  if ((damage_k && (!write_dir || nf != 1 || json || donors_dir)) || (write_dir && !damage_k && !donors_dir && !mutable_lines))
    usage();
  if (donors_dir && !changes_given) use[GRAFT] = 1;
  if (mutable_lines && (use[GRAFT] || use[JOIN])) {
    fprintf(stderr, "42spectrum: --mutable not with the changes graft and join\n");
    return 2;
  }
  if ((use[GRAFT] || use[JOIN]) && !donors_dir) {
    fprintf(stderr, "42spectrum: the changes graft and join need --donors <dir>\n");
    return 2;
  }
  if (!threads) threads = (uint32_t)sysconf(_SC_NPROCESSORS_ONLN);
  rules.rounds = rounds;
  rules.warriors = 2;
  work.rules = &rules;
  const uint32_t core = rules.core_size;

  // the panel: the opponents that fit the rules, shuffled with the seed
  uint32_t on;
  char **names = list_dir(opponents, &on);
  m42_warrior **panel = xmalloc(on * sizeof *panel);
  uint32_t pn = 0;
  for (uint32_t i = 0; i < on; i++) {
    char path[4096];
    snprintf(path, sizeof path, "%s/%s", opponents, names[i]);
    m42_warrior *w = assemble_file(path, &rules, 1);
    if (w) panel[pn++] = w;
  }
  rng g = rng_seed(seed, 0x70616e656cu, 0);
  for (uint32_t i = pn; i > 1; i--) {
    const uint32_t j = rng_below(&g, i);
    m42_warrior *t = panel[i - 1];
    panel[i - 1] = panel[j];
    panel[j] = t;
  }
  const uint32_t pn_all = pn;
  if (pn > panel_n) pn = panel_n;
  if (pn < 2) {
    fprintf(stderr, "42spectrum: fewer than 2 opponents fit the rules\n");
    return 1;
  }

  genome *parent = xmalloc(nf * sizeof *parent);
  char (*pname)[64] = xmalloc(nf * sizeof *pname);
  for (uint32_t i = 0; i < nf; i++) {
    m42_warrior *w = assemble_file(files[i], &rules, 0);
    if (!w) return 1;
    genome_from_code(&parent[i], m42_warrior_code(w), m42_warrior_length(w), m42_warrior_start(w), core);
    if (mutable_lines && genome_hold(&parent[i], mut)) {
      fprintf(stderr, "42spectrum: --mutable %s: a line past the end of %s\n", mutable_lines, files[i]);
      return 2;
    }
    m42_warrior_text(w, M42_NAME, pname[i], sizeof pname[i]);
    m42_warrior_free(w);
  }

  if (damage_k) {
    const uint32_t n = damage(&parent[0], pname[0], use, damage_k, children, damaged, write_dir, panel, pn, seed, threads, &rules);
    for (uint32_t i = 0; i < on; i++) free(names[i]);
    free(names);
    for (uint32_t i = 0; i < pn_all; i++) m42_warrior_free(panel[i]);
    free(panel), free(parent), free(pname);
    return n < damaged;
  }

  // graft: the donors and their live parts, the lines each warrior executes
  donor *dn = 0;
  uint32_t nd = 0;
  uint8_t(*runs)[GENOME_MAX] = xmalloc(nf * sizeof *runs);
  m42_ctx *wm = 0;
  const m42_watch *wa = 0;
  void *wmem = 0;
  const uint32_t live_n = pn < LIVE_OPPONENTS ? pn : LIVE_OPPONENTS;
  if (donors_dir) {
    int status;
    wm = m42_new(&rules, &status);
    const size_t wsize = wm ? m42_watch_size(&rules) : 0;
    wmem = wsize ? xmalloc(wsize) : 0;
    wa = wmem ? m42_watch_attach(wm, wmem, wsize, &status) : 0;
    if (!wa) {
      fprintf(stderr, "42spectrum: no engine with a watch: %s\n", m42_status_text(status));
      return 1;
    }
    uint32_t dn_files;
    char **dnames = list_dir(donors_dir, &dn_files);
    dn = xmalloc((dn_files + 1) * sizeof *dn);
    uint32_t exec[GENOME_MAX], used[GENOME_MAX];
    printf("donors of %s, the live part against %u panel warriors:\n", donors_dir, live_n);
    for (uint32_t i = 0; i < dn_files; i++) {
      char path[4096];
      snprintf(path, sizeof path, "%s/%s", donors_dir, dnames[i]);
      m42_warrior *w = assemble_file(path, &rules, 0);
      if (!w) return 1;
      donor *d = &dn[nd];
      genome_from_code(&d->g, m42_warrior_code(w), m42_warrior_length(w), m42_warrior_start(w), core);
      m42_warrior_text(w, M42_NAME, d->name, sizeof d->name);
      lines_used(wm, wa, w, panel, live_n, seed, &rules, exec, used);
      m42_warrior_free(w);
      uint32_t lo = d->g.len, hi = 0;
      for (uint32_t j = 0; j < d->g.len; j++)
        if (used[j] || j == d->g.start) lo = j < lo ? j : lo, hi = j;
      d->from = lo, d->k = hi - lo + 1;
      printf("  %-30s %3u lines, live %u to %u (%u lines), start %u\n", d->name, d->g.len, lo, hi, d->k, d->g.start);
      nd++;
      free(dnames[i]);
    }
    free(dnames);
    if (!nd) {
      fprintf(stderr, "42spectrum: no donor in %s\n", donors_dir);
      return 1;
    }
    for (uint32_t i = 0; i < nf; i++) {
      m42_warrior *w = make(&parent[i], &rules);
      lines_used(wm, wa, w, panel, live_n, seed, &rules, exec, used);
      free(w);
      uint32_t ne = 0;
      for (uint32_t j = 0; j < parent[i].len; j++) ne += runs[i][j] = exec[j] > 0;
      printf("  %s executes %u of its %u lines\n", pname[i], ne, parent[i].len);
    }
  }
  if (write_dir) make_dir(write_dir);

  FILE *out = json ? fopen(json, "w") : 0;
  if (json && !out) {
    fprintf(stderr, "42spectrum: cannot write %s\n", json);
    return 1;
  }
  if (out) fprintf(out, "{\"panel\":%u,\"children\":%u,\"rounds\":%u,\"confirmRounds\":%u,\"seed\":%llu,\"warriors\":[", pn,
                   children, rounds, confirm_rounds, (unsigned long long)seed);

  for (uint32_t w = 0; w < nf; w++) {
    // the parent and all children of all kinds, in one go
    const uint32_t total = 1 + KINDS * children;
    genome *kid = xmalloc((size_t)total * sizeof *kid);
    int *ok = xmalloc(total * sizeof *ok);
    m42_warrior **mw = xmalloc(total * sizeof *mw);
    kid[0] = parent[w];
    ok[0] = 1;
    const genome *mate = &parent[(w + 1) % nf];
    const uint64_t ph = genome_hash(&parent[w], core);
    uint32_t *graft_donor = xmalloc(total * sizeof *graft_donor), *graft_at = xmalloc(total * sizeof *graft_at);
    uint32_t *join_distance = xmalloc(total * sizeof *join_distance);
    for (int k = 0; k < KINDS; k++)
      for (uint32_t c = 0; c < children; c++) {
        const uint32_t at = 1 + (uint32_t)k * children + c;
        rng r = rng_seed(seed, (uint64_t)w * 64 + (uint64_t)k, c);
        kid[at] = parent[w];
        if (k == GRAFT) {
          const uint32_t di = use[k] ? rng_below(&r, nd) : 0;
          graft_donor[at] = di;
          ok[at] = use[k] && genome_graft(&kid[at], &dn[di].g, dn[di].from, dn[di].k, runs[w], &r, core, rules.max_length,
                                          &graft_at[at]);
        } else if (k == JOIN) { // a donor whole, copied max_length to core - max_length cells away
          const uint32_t di = use[k] ? rng_below(&r, nd) : 0;
          const uint32_t dist = use[k] ? rules.max_length + rng_below(&r, core - 2 * rules.max_length + 1) : 0;
          graft_donor[at] = di, graft_at[at] = 0, join_distance[at] = dist;
          ok[at] = use[k] && genome_join(&kid[at], &dn[di].g, dist, core, rules.max_length);
        } else {
          ok[at] = use[k] && genome_change(&kid[at], mate, &r, core, rules.max_length, k) ? 1 : 0;
        }
        if (ok[at] && genome_hash(&kid[at], core) == ph) ok[at] = 2; // the same warrior
      }
    uint32_t nu = 0;
    for (uint32_t i = 0; i < total; i++)
      if (ok[i] == 1) nu += pn;
    unit *u = xmalloc((size_t)nu * sizeof *u);
    nu = 0;
    for (uint32_t i = 0; i < total; i++) {
      mw[i] = ok[i] == 1 ? make(&kid[i], &rules) : 0;
      for (uint32_t j = 0; j < pn && ok[i] == 1; j++)
        u[nu++] = (unit){mw[i], panel[j], seed_of(seed, 1, j, &rules), rounds, {0, 0, 0}};
    }
    run_units(u, nu, threads);
    // results: Δ of each child, the parent's row first
    double parent_avg = 0;
    for (uint32_t j = 0; j < pn; j++) parent_avg += points(u[j].s, rounds);
    parent_avg /= pn;
    tally t[KINDS];
    memset(t, 0, sizeof t);
    double *delta = xmalloc(total * sizeof *delta);
    int *cls = xmalloc(total * sizeof *cls);
    uint32_t pos = pn, nb = 0;
    for (int k = 0; k < KINDS; k++)
      for (uint32_t c = 0; c < children; c++) {
        const uint32_t at = 1 + (uint32_t)k * children + c;
        t[k].tried += use[k];
        if (!ok[at]) continue;
        t[k].applied++;
        if (ok[at] == 2) {
          t[k].cls[IDENTICAL]++;
          t[k].same_code++;
          cls[at] = IDENTICAL, delta[at] = 0;
          continue;
        }
        double avg = 0;
        int same = 1;
        for (uint32_t j = 0; j < pn; j++, pos++) {
          avg += points(u[pos].s, rounds);
          same &= memcmp(&u[pos].s, &u[j].s, sizeof u[j].s) == 0;
        }
        avg /= pn;
        const double dv = avg - parent_avg;
        cls[at] = same ? IDENTICAL : dv <= -20 ? FATAL : dv <= -2 ? WORSE : dv < 2 ? SAME : BETTER;
        delta[at] = dv;
        t[k].cls[cls[at]]++;
        t[k].sum += dv;
        if (cls[at] == BETTER) nb++;
      }
    // better ones again, against the parent, with other seeds and more rounds
    unit *v = xmalloc((size_t)(nb + 1) * pn * sizeof *v);
    uint32_t nv = 0;
    for (uint32_t j = 0; j < pn; j++) v[nv++] = (unit){mw[0], panel[j], seed_of(seed, 2, j, &rules), confirm_rounds, {0, 0, 0}};
    for (uint32_t i = 1; i < total; i++)
      for (uint32_t j = 0; j < pn && ok[i] == 1 && cls[i] == BETTER; j++)
        v[nv++] = (unit){mw[i], panel[j], seed_of(seed, 2, j, &rules), confirm_rounds, {0, 0, 0}};
    run_units(v, nv, threads);
    double parent2 = 0;
    for (uint32_t j = 0; j < pn; j++) parent2 += points(v[j].s, confirm_rounds);
    parent2 /= pn;
    pos = pn;
    static char grafts[1 << 16]; // a line per confirmed graft or join child: 208 of one warrior in #327
    grafts[0] = 0;
    for (int k = 0; k < KINDS; k++)
      for (uint32_t c = 0; c < children; c++) {
        const uint32_t at = 1 + (uint32_t)k * children + c;
        if (ok[at] != 1 || cls[at] != BETTER) continue;
        double avg = 0;
        for (uint32_t j = 0; j < pn; j++, pos++) avg += points(v[pos].s, confirm_rounds);
        const double d2 = avg / pn - parent2;
        if (d2 >= 1) {
          t[k].confirmed++;
          if (d2 > t[k].best_confirmed) t[k].best_confirmed = d2;
          if (k == GRAFT || k == JOIN)
            graft_report(&kid[at], mw[at], &dn[graft_donor[at]], graft_at[at], k == JOIN ? join_distance[at] : 0, c, d2,
                         pname[w], wm, wa, panel, live_n, seed, &rules, write_dir, &t[k].part_runs, grafts, sizeof grafts);
          else if (write_dir) write_child(&kid[at], kind_name(k), c, d2, pname[w], &rules, write_dir);
        }
      }
    printf("\n%s (%u instructions): %.1f against %u panel warriors, %u rounds\n", pname[w], parent[w].len, parent_avg, pn,
           rounds);
    fputs(grafts, stdout);
    printf("  %-18s %7s %9s %7s %7s %7s %7s %10s %8s %7s\n", "change", "applied", "identical", "fatal", "worse", "same",
           "better", "confirmed", "mean Δ", "best");
    for (int k = 0; k < KINDS; k++) {
      if (!use[k]) continue;
      const tally *x = &t[k];
      const double a = x->applied ? x->applied : 1, nonid = x->applied - x->cls[IDENTICAL];
      printf("  %-18s %7u %8.1f%% %6.1f%% %6.1f%% %6.1f%% %6.1f%% %9.2f%% %+8.2f %+7.1f\n", kind_name(k),
             x->applied, 100 * x->cls[IDENTICAL] / a, 100 * x->cls[FATAL] / a, 100 * x->cls[WORSE] / a,
             100 * x->cls[SAME] / a, 100 * x->cls[BETTER] / a, 100 * x->confirmed / a,
             nonid > 0 ? x->sum / nonid : 0, x->best_confirmed);
    }
    if (use[GRAFT])
      printf("  graft: %u of %u confirmed children run their grafted part\n", t[GRAFT].part_runs, t[GRAFT].confirmed);
    if (use[JOIN])
      printf("  join: %u of %u confirmed children run their donor\n", t[JOIN].part_runs, t[JOIN].confirmed);
    if (out) {
      fprintf(out, "%s{\"name\":\"%s\",\"length\":%u,\"panelAvg\":%.4f,\"changes\":{", w ? "," : "", pname[w], parent[w].len,
              parent_avg);
      for (int k = 0, first = 1; k < KINDS; k++) {
        if (!use[k]) continue;
        fprintf(out, "%s\"%s\":{\"tried\":%u,\"applied\":%u,\"identical\":%u,\"sameCode\":%u,\"fatal\":%u,\"worse\":%u,"
                     "\"same\":%u,\"better\":%u,\"confirmed\":%u,\"meanDelta\":%.4f,\"bestConfirmed\":%.4f",
                first ? "" : ",", kind_name(k), t[k].tried, t[k].applied, t[k].cls[IDENTICAL], t[k].same_code, t[k].cls[FATAL],
                t[k].cls[WORSE], t[k].cls[SAME], t[k].cls[BETTER], t[k].confirmed,
                t[k].applied - t[k].cls[IDENTICAL] ? t[k].sum / (t[k].applied - t[k].cls[IDENTICAL]) : 0,
                t[k].best_confirmed);
        if (k == GRAFT || k == JOIN) fprintf(out, ",\"partRuns\":%u", t[k].part_runs);
        fputc('}', out);
        first = 0;
      }
      fputs("}}", out);
    }
    fflush(stdout);
    for (uint32_t i = 0; i < total; i++) free(mw[i]);
    free(kid), free(ok), free(mw), free(u), free(v), free(delta), free(cls), free(graft_donor), free(graft_at), free(join_distance);
  }
  free(dn), free(runs), free(wmem);
  m42_free(wm);
  if (out) fputs("]}\n", out), fclose(out);
  for (uint32_t i = 0; i < on; i++) free(names[i]);
  free(names);
  for (uint32_t i = 0; i < pn_all; i++) m42_warrior_free(panel[i]);
  free(panel);
  free(parent);
  free(pname);
  return 0;
}
