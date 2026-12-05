// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Martin Leitner-Ankerl

// The genome of an evolved warrior: a list of instructions whose operands
// are typed. An operand is either a reference to an instruction of the
// genome (its index) or a value mod the core size. References are resolved
// to relative offsets only when the genome becomes a warrior, so inserting,
// deleting or moving instructions keeps what every reference points at;
// raw relative offsets would change meaning with every insertion.

#ifndef EVOLVER_GENOME_H
#define EVOLVER_GENOME_H

#include <stddef.h>
#include <stdint.h>

#include "42mars.h"
#include "generator.h"
#include "rng.h"

#define GENOME_MAX 256 // most instructions; the rules may allow fewer
#define GENOME_OPCODES 17 // MOV .. NOP; no LDP and STP ('94 without p-space)

typedef struct {
  uint8_t op, mod, am, bm; // opcode 0..16, modifier 0..6, modes 0..7 (as m42_instruction)
  uint8_t aref, bref;      // 1: a (b) is the index of an instruction of the genome
  uint16_t fixed;          // 1: the line is held still (--mutable, #339): no change picks it
  uint32_t a, b; // an index below len when a reference, else a value below the core size
} gene;

// With `generated` 1 the genome is the generator p (generator.h,
// docs/evolver-gen.md), and the list is the warrior it writes, all operands
// values: genome_code(), genome_hash() and genome_text() are those of the
// warrior, genome_breed() changes the generator (gen-change.h), and
// genome_save() and genome_load() keep it. The other functions here are
// those of a list and leave `generated` 0.
typedef struct {
  uint32_t len, start; // 1 .. GENOME_MAX instructions; start is an index (ORG)
  gene g[GENOME_MAX];
  uint32_t generated;
  gen p;
} genome;

// A random genome of len instructions.
void genome_random(genome *x, rng *r, uint32_t core_size, uint32_t len);

// The instructions of the warrior: references become offsets mod core_size.
void genome_code(const genome *x, uint32_t core_size, m42_instruction *out);

// A genome from a warrior's instructions (len 1 .. GENOME_MAX, start below
// len): an operand that is not immediate (#) and points at an instruction of
// the warrior becomes a reference to it, the others stay values. genome_code()
// gives the same instructions back.
void genome_from_code(genome *x, const m42_instruction *code, uint32_t len, uint32_t start, uint32_t core_size);

// A hash of the warrior the genome gives (its code and start): equal
// warriors have equal hashes, whatever their references.
uint64_t genome_hash(const genome *x, uint32_t core_size);

// The warrior as Redcode lines (ORG, then one instruction per line, values
// between -core_size/2 and core_size/2), with a terminating 0; returns the
// full length like snprintf.
size_t genome_text(const genome *x, uint32_t core_size, char *buf, size_t n);

// A slot of genome_rebuild(): instruction idx of genome a (A), of genome b
// (B), or a new random instruction (NEW).
enum { SLOT_A, SLOT_B, SLOT_NEW };
typedef struct {
  uint8_t src;
  uint32_t idx;
} slot;

// The child made of n slots (1 .. GENOME_MAX). References of A's
// instructions follow them to their new place; a reference to an
// instruction of A that is gone points at the next one that is left. A B
// instruction that references another copied B instruction points at the
// copy; any other reference of B becomes a reference into A (b == a, a
// duplicated block) or else the value of its offset. New instructions
// reference anything in the child. The start follows A's start.
void genome_rebuild(genome *child, const genome *a, const genome *b, const slot *s, uint32_t n, uint32_t core_size,
                    rng *r);

// The kinds of change. genome_breed() draws them by the weights of a
// genome_mix; 42spectrum makes children with exactly one of them.
enum {
  CH_OPCODE, CH_MODIFIER, CH_AMODE, CH_BMODE, CH_AOPERAND, CH_BOPERAND, CH_ORG, CH_REPLACE,
  CH_INSERT, CH_DELETE, CH_DUPLICATE, CH_MOVE, CH_XINSERT, CH_XREPLACE,
  CH_RELATED_OPCODE, // another opcode of the same family (ADD/SUB, JMZ/JMN/DJN, SEQ/SNE/CMP/SLT, ...)
  CH_RELATED_MODE,   // another mode of the same family ($ @ *, < > { }; # becomes $)
  CH_SHARED,         // a far value set to another far value of the warrior, or its negative
  CH_TUNE,           // a far value moved by up to 2% of its size (at least 4)
  CH_LOOP,           // 2 to 5 new instructions, the last one a jump back to the first (#201)
  CH_SHARED_TARGET,  // a far value that points at the cell another far value points at (#172)
  CH_COUNT,          // the kinds of a list
  // The kinds that make and change the structure of a generator
  // (gen-change.h); on a list they do not apply.
  CH_REPEAT = CH_COUNT, // units into a repeat block
  CH_REPEATS,           // the count of a repeat
  CH_FOLD,              // two instructions that differ by a step become a repeat, which goes on
  CH_UNROLL,            // a repeat becomes its repetitions, one of them changed
  CH_INDEX,             // an operand in a repeat gets a step per repetition, or another one
  CH_EXPRESSION,        // an expression: a value replaced, an operation more or less
  CH_CONSTANT,          // a far number becomes a constant that every equal or near number follows; or a constant moves
  CH_EXTRACT,           // units become a function with two calls
  CH_PARAMETER,         // a number in a function becomes an argument, and one call passes another
  CH_CALL,              // one more call of a function
  CH_INLINE,            // a call becomes the function's lines, one of them changed
  CH_TRANSPLANT,        // a call of the second parent, with its function
  CH_ALL
};
const char *genome_change_name(int kind);

// One change of the given kind. Returns 0 and leaves x as it was when the
// kind does not apply (insert at the longest length, crossover without p2,
// shared-constant with fewer than two far values, ...).
//
// Lines held still (`fixed`, --mutable, #339) are never picked: a point
// change, delete, move and the block of duplicate take only lines that may
// change, as do the far values of shared-constant, shared-target and tune;
// insert, duplicate, random-loop and crossover put their new lines next to a
// line that may change (the new lines may change); crossover takes its block
// from the lines of p2 that may change and crossover-replace replaces lines
// that may; org moves the start only when its line may change, to such a
// line. References of the lines held still follow their targets, as
// genome_rebuild() has them. A genome with no line held still draws the
// numbers it always did.
int genome_change(genome *x, const genome *p2, rng *r, uint32_t core_size, uint32_t max_length, int kind);

// --mutable (#339): "from-to,from-to,..." (or a single line "n"), lines
// counted from 0, into mut[GENOME_MAX] (1: the line may change). Returns 0,
// or -1 for a malformed list, a line past GENOME_MAX or from above to.
int genome_mutable_parse(const char *text, uint8_t *mut);

// The lines of x that are not in mut are held still, the others may change.
// Returns 0, or -1 when a line of mut is past the end of x or no line of x
// may change.
int genome_hold(genome *x, const uint8_t *mut);

// The number of lines of x that are held still.
uint32_t genome_held(const genome *x);

// graft (#308): lines from .. from+k-1 of the donor d, which hold d's
// start, inserted into x at a place drawn, and an SPL to the donor's start
// in the block right after a line of x drawn among those with run[i] set
// (the lines the parent executes) that are no DAT or JMP: the process that
// executes that line goes on to the SPL, however it got there (a paper
// enters its lines by indirect jumps). Every reference of x keeps its line;
// references inside the block follow it, those of d out of it become
// values. *at: the index of the block's first line in x. Returns 0 and
// leaves x as it was when the block and the SPL do not fit max_length or no
// line is a candidate.
int genome_graft(genome *x, const genome *d, uint32_t from, uint32_t k, const uint8_t *run, rng *r, uint32_t core_size,
                 uint32_t max_length, uint32_t *at);

// join (#327): the donor d whole in front of x, and behind x a boot that
// becomes the start: one MOV.I {src, <dst per line of d (d copied, last line
// first, to `distance` cells after d's own place), SPL.B to x's start, for a
// donor whose start is not its first line ADD.AB #start, dst, JMP.B @dst (the
// copy's start), then src DAT.F $<the line after d>, $0 and dst DAT.F $0,
// <distance cells after that line>. References of x and of d keep their
// lines. Returns 0 and leaves x as it was when the result is longer than
// max_length (or x or d is a generator). No numbers drawn: the caller draws
// the donor and the distance.
int genome_join(genome *x, const genome *d, uint32_t distance, uint32_t core_size, uint32_t max_length);

// The lines warrior w uses in one round against each of the n opponents
// (seeds[o] the position seed of the round against opponent o), with the
// watch wa attached to m: exec[i] the rounds in which its own code executed
// line i or a copy of it, used[i] those in which it executed it or pointed at
// it with an A or B pointer (as #279 counted dead code). len(w) entries each.
// M42_OK, or the status of a round that did not load.
int genome_lines_used(m42_ctx *m, const m42_watch *wa, const m42_warrior *w, const m42_warrior *const *opponents,
                      uint32_t n, const int64_t *seeds, uint32_t *exec, uint32_t *used);

// The parts of a change that the changes of a generator share
// (gen-change.c), so that both draw the same numbers: one of n choices by
// the weights w (uniform when they are all 0 or w is 0); a new instruction
// for a genome of n instructions; a changed operand, `offset` the distance a
// reference stands for (its target less its own index); the length of a
// block of up to len; the family of an opcode and of a mode (-1: none).
uint8_t genome_pick(rng *r, const uint32_t *w, uint32_t n);
uint32_t genome_far_value(rng *r, uint32_t core_size); // any value
gene genome_random_gene(rng *r, uint32_t core_size, uint32_t n);
void genome_mutate_operand(rng *r, uint32_t core_size, uint32_t n, int64_t offset, uint8_t *ref, uint32_t *v);
uint32_t genome_block(rng *r, uint32_t len);
uint32_t genome_tune(rng *r, uint32_t core_size, uint32_t v); // a far value moved by one step of CH_TUNE
// CH_LOOP: the opcode of the jump back (DJN, JMN, JMZ or JMP) for the way
// `how` (0 .. GENOME_LOOP_WAYS-1) a loop closes; *test the opcode of the
// instruction before the jump, SEQ or SNE, when the jump is a JMP behind a
// test, else GENOME_OPCODES (none).
#define GENOME_LOOP_WAYS 5
uint8_t genome_loop_close(uint32_t how, uint8_t *test);
int genome_opcode_family(uint8_t op);
int genome_mode_family(uint8_t m);

// The generator of x becomes its genome: p is the list line for line, a
// reference a label (gen_from_genome()), and `generated` is 1.
void genome_as_generator(genome *x);

// x is the generator p: the list is the warrior p writes, `generated` 1.
void genome_from_generator(genome *x, const gen *p, uint32_t core_size, uint32_t max_length);

// How often genome_breed() picks each kind of change: weights, any scale.
typedef struct {
  uint32_t w[CH_ALL];
} genome_mix;

// The rates before there was a mix (14th November 2026): 54% a point change
// (opcode 15%, modifier 15%, A mode 10%, B mode 10%, A operand 20%, B operand
// 20%, org 5%, replace 5% of those), insert 10%, delete 10%, duplicate 7%,
// move 7%, crossover-insert 6%, crossover-replace 6%; the four small steps 0.
genome_mix genome_mix_default(void);

// --changes-learn (#251): new weights *out from those of base and, per kind,
// n its evaluated children and s their successes. The rate r of all kinds
// is the sum of s over the sum of n; a kind's rate, pulled toward r while it
// has few children, is (s + GENOME_LEARN_PULL r) / (n + GENOME_LEARN_PULL),
// and its weight base times its rate over r, kept between a quarter and 4
// times base and at least 1: no kind drawn goes to 0, since a kind that pays
// nothing now may pay later. A kind of weight 0 stays 0. Returns r; with no
// success at all 0, and *out is as it was.
#define GENOME_LEARN_PULL 200.0
double genome_mix_learn(const genome_mix *base, const double *n, const double *s, genome_mix *out);

// "name=weight,name=weight,..." with the names of genome_change_name(); a
// kind not named gets 0. Returns 0, or -1 for an unknown name, a weight that
// is no whole number up to 1,000,000, a name given twice or all weights 0.
int genome_mix_parse(genome_mix *m, const char *text);

// "name=weight,..." of the kinds whose weight is not 0, in CH_* order.
size_t genome_mix_text(const genome_mix *m, char *buf, size_t n);

// The chance in percent of one more change after each change of a child, up
// to GENOME_CHANGES_MAX changes: 23% of the children get 2 (--more-changes,
// #275).
#define GENOME_MORE 35
#define GENOME_CHANGES_MAX 6

// A child of p1 (p2: a second parent for crossover, may be 0) with 1 or more
// changes drawn by mix (0: genome_mix_default()), the number of changes by
// GENOME_MORE, at most max_length
// instructions. A drawn change that does not apply is drawn again, up to 16
// times. Writes the names of the changes into ops (space separated, cut at
// ops_n).
void genome_breed(genome *child, const genome *p1, const genome *p2, rng *r, uint32_t core_size, uint32_t max_length,
                  const genome_mix *mix, char *ops, size_t ops_n);

// The opcodes a child may not have, a bit per opcode (1u << GENOME_SPL:
// --no-spl, #185); 0 any.
#define GENOME_SPL 11
// genome_breed() where a change after which the warrior has an opcode of
// `forbid` is undone and drawn again, as one that does not apply, and one
// more change follows with the chance of `more` percent in place of
// GENOME_MORE; forbid 0 and more GENOME_MORE is genome_breed(), the same
// numbers drawn.
void genome_breed_forbid(genome *child, const genome *p1, const genome *p2, rng *r, uint32_t core_size,
                         uint32_t max_length, const genome_mix *mix, uint32_t forbid, uint32_t more, char *ops,
                         size_t ops_n);

// graft in a run (#308, --graft W --donors <dir>): W next to the weights of
// the mix, the donors with their live parts (from, k), and run(), which
// writes 1 for each line of x that its warrior executes, else 0. join (#327,
// --join W): its weight next to those, the same donors, whole.
typedef struct {
  uint32_t weight, n;
  const genome *donor;
  const uint32_t *from, *k;
  void (*run)(void *user, const genome *x, uint8_t *lines);
  void *user;
  uint32_t join;
} genome_grafts;

// genome_breed_forbid() where a change is graft with the chance of
// grafts->weight against the total of the mix: the live part of a donor
// drawn, on the child as it is then (genome_graft()); and join with the
// chance of grafts->join: a donor drawn, whole, copied a distance drawn from
// max_length to core_size - max_length away (genome_join()). grafts 0, or
// weights of 0, draws the same numbers as genome_breed_forbid(). Lists only:
// a generator breeds as genome_breed_forbid() does.
void genome_breed_graft(genome *child, const genome *p1, const genome *p2, rng *r, uint32_t core_size,
                        uint32_t max_length, const genome_mix *mix, uint32_t forbid, uint32_t more,
                        const genome_grafts *grafts, char *ops, size_t ops_n);

// Does the warrior of x have an instruction with an opcode of the mask ops?
int genome_has_opcode(const genome *x, uint32_t ops);

// Text form for the state file: "len start" then 8 numbers per instruction
// (the fifth, aref, plus 2 when the line is held still, #339);
// of a generator "gen" and the numbers of gen_save(). GENOME_SAVE_MAX bytes
// hold any of them.
#define GENOME_SAVE_MAX (GEN_LINES * 224 + 256)
size_t genome_save(const genome *x, char *buf, size_t n);
// Reads that form; 0 on success, -1 on a malformed or out-of-range genome.
int genome_load(genome *x, const char *text, uint32_t core_size, const char **end);

#endif
