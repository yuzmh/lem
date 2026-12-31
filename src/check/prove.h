/* prove.h - What the parts of the prover share.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_PROVE_H
#define LEM_PROVE_H

#include "lem.h"

/* Expressions.  Equal ones have the same number.  As nobody changes a value,
   an expression means the same wherever its parts are known.  */

enum shape
{
    h_value, /* Something that only its range tells about.  */
    h_const,
    h_bin,
    h_not,
    h_len
};

struct shown
{
    uint8_t shape, op;
    uint32_t a, b;
    wide_t low, high; /* What holds everywhere.  */
    uint32_t facts;   /* The last fact about it.  */
};

struct fact
{
    uint8_t op; /* o_lt, o_le, o_eq or o_ne.  */
    uint32_t a, b;
    uint32_t before[2]; /* The facts before it about A and B.  */
};

/* A place, and the expression of what is in it.  */
struct held
{
    uint32_t place, is;
};

/* A part of a list.  */
struct span
{
    uint32_t at, n;
};

struct prover
{
    mir_t *m;
    vec (struct shown) all;
    vec (struct fact) facts;
    map_t known;              /* Expressions by hash.  */
    nums_t of;                /* The expression of each local, or 0.  */
    vec (stmt_t *) sets;      /* The statement that sets each value.  */
    vec (stmt_t *) makes;     /* For a reference to a new struct, its parts.  */
    vec (struct held) memory; /* What each block knew at its end.  */
    struct span *ends;        /* Where that is.  */
    struct span held;         /* The same for this block.  */
    bool hasraw;              /* A reference became a pointer.  */
    bool isnow;         /* What is looked at reads memory as it is here, */
    const stmt_t *here; /* at this statement.  */
    uint32_t dead;      /* The facts here contradict one another.  */
    uint32_t steps;     /* What is left of the time for one condition.  */
    bool isstrict;      /* No check may stay.  */
    bool istold;        /* Its checks are shown.  */
    bool isahead; /* What is looked at is from another turn of a loop, so the
                     facts here tell nothing about it.  */
};

extern _Thread_local struct prover v;

/* The most facts about one expression that are looked at, and the most steps
   for one condition.  */
#define mostfacts 24
#define mosttries 2000

#define most(a, b) ((a) > (b) ? (a) : (b))
#define least(a, b) ((a) < (b) ? (a) : (b))

/* The numbers of 128 bits go to these ends, which mean that nothing is
   known.  */
#define nohigh ((wide_t)(~(uwide_t)0 >> 1))
#define nolow (-nohigh - 1)

/* Run what follows for each fact F about E, whose other side is X.  */
#define eachfact(e)                                                            \
    for (uint32_t i_ = v.all.at[e].facts, left_ = mostfacts; i_ && left_--;    \
         i_ = v.facts.at[i_].before[v.facts.at[i_].a != (e)])

uint32_t constof (wide_t n);

/* Set LOW and HIGH to the range of A op B, whose sides have these ranges.
   Return false if nothing is known.  */
bool combine (op_t op, const wide_t a[2], const wide_t b[2], wide_t *low,
              wide_t *high);

/* Return the expression A op B of the type T.  */
uint32_t binof (op_t op, uint32_t a, uint32_t b, type_t t, bool isexact);

/* Begin with what memory holds where block B starts.  */
void memstart (uint32_t b);

/* Return where the expression of what is in PLACE here belongs, which is 0 if
   it is not known yet, or NULL if there is no room for it.  */
uint32_t *memof (uint32_t place);

/* Note what S does to memory.  */
void memafter (const stmt_t *s);

/* Return the statement that sets the local L, or NULL.  */
const stmt_t *setof (uint32_t l);

/* Return the expression of the value L.  */
uint32_t localof (uint32_t l);

uint32_t exprof (opnd_t o);

void pushfact (uint8_t op, uint32_t a, uint32_t b);

/* Forget all facts from number N on.  */
void popfacts (uint32_t n);

/* Return the comparison that holds when the comparison X is TRUTH.  */
struct fact told (const struct shown *x, bool truth);

/* From here on, E is TRUTH.  */
void learn (uint32_t e, bool truth);

/* Set RANGE to what is known about E here.  */
void rangeof (uint32_t e, wide_t range[2], int depth);

/* Return whether A + K <= B, by at most DEPTH steps.  */
bool below (uint32_t a, uint32_t b, wide_t k, int depth);

/* Return whether `a op b` holds here.  */
bool holds (uint8_t op, uint32_t a, uint32_t b);

/* What decides a comparison: HOLDS, or BYZ3.  */
typedef bool decider_t (uint8_t op, uint32_t a, uint32_t b);

/* Return whether the condition E is TRUTH here, as DECIDE finds.  */
bool istrue (uint32_t e, bool truth, decider_t *decide);

/* Return whether the sum S is one of a loop that stays from LOW to HIGH.  */
bool istotal (const stmt_t *s, wide_t low, wide_t high);

/* Return whether Z3 proves `a op b`, now or in an earlier run.  */
bool byz3 (uint8_t op, uint32_t a, uint32_t b);

#endif /* LEM_PROVE_H */
