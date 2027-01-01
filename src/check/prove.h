/* prove.h - What the parts of the prover share.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_PROVE_H
#define MELO_PROVE_H

#include "melo.h"

/* Expressions.  Equal ones have the same number.  As nobody changes a value,
   an expression means the same wherever its parts are known.  */

enum shape
{
    h_value, /* Something that only its range tells about.  */
    h_const,
    h_bin,
    h_not
};

struct shown
{
    wide_t low, high; /* What holds everywhere.  */
    wide_t range[2];  /* What `rangeof` has found with DEPTH, */
    uint32_t when;    /* when the facts were those of this number.  */
    uint32_t facts;   /* The last fact about it.  */
    uint32_t a, b;
    uint8_t shape, op, depth;
};

struct fact
{
    uint8_t op; /* o_lt, o_le, o_eq or o_ne.  */
    uint32_t a, b;
    int64_t more;       /* What is added to A, if OP is o_le.  */
    uint32_t before[2]; /* The facts before it about A and B.  */
};

struct prover
{
    mir_t *m;
    vec (struct shown) all;
    vec (struct fact) facts;
    map_t known;         /* Expressions by hash.  */
    nums_t of;           /* The expression of each local, or 0.  */
    vec (stmt_t *) sets; /* The statement that sets each value.  */
    uint32_t pos;        /* Of the check that is tried.  */
    uint32_t dead;       /* The facts here contradict one another.  */
    uint32_t when;       /* Another number each time that the facts change.  */
    uint32_t steps;      /* What is left of the time for one condition.  */
    bool isstrict;       /* No check may stay.  */
    bool istold;         /* Its checks are shown.  */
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

/* Return whether (Y + 1) * W + K <= B, as Y is below the height of a table with
   rows of W elements.  */
bool isrow (uint32_t y, uint32_t w, uint32_t b, wide_t k, int depth);

/* Return whether the sum P and K are at most B, where P is an index such as
   y * w + x of a table with w * h elements.  */
bool intable (struct shown p, uint32_t b, wide_t k, int depth);

/* Return whether `a op b` holds here.  */
bool holds (uint8_t op, uint32_t a, uint32_t b);

/* What decides a comparison: HOLDS, or BYZ3.  */
typedef bool decider_t (uint8_t op, uint32_t a, uint32_t b);

/* Return whether the condition E is TRUTH here, as DECIDE finds.  */
bool istrue (uint32_t e, bool truth, decider_t *decide);

/* Return whether the sum S is one of a loop that stays from LOW to HIGH.  */
bool istotal (const stmt_t *s, wide_t low, wide_t high);

/* What to ask before a loop, so that a sum in it needs no check: whether END is
   at most TURNS, and FIRST at most MOST.  Both can be 0.  */
struct doubt
{
    uint32_t block, number; /* Where the sum is.  */
    uint32_t gate;          /* The block before the loop.  */
    opnd_t end, first;
    wide_t turns, most;
    stmt_t read; /* What reads END, if this is a length read in the loop.  */
};

/* Return whether there is such a question for the sum S in block B, and set Q
   to it.  */
bool doubtful (const stmt_t *s, uint32_t b, struct doubt *q);

/* Add Q to the program.  If its answer is true, S always fits.  */
void askbefore (const struct doubt *q, stmt_t *s);

/* Learn how the numbers that change in the loop of block B, if it begins one,
   stay to their first values, to the end of the loop, and to one another.  */
void relate (uint32_t b);

/* Note in S what is known here of the numbers that it computes with.  */
void besure (stmt_t *s);

/* Return whether Z3 proves `a op b`, now or in an earlier run.  */
bool byz3 (uint8_t op, uint32_t a, uint32_t b);

#endif /* MELO_PROVE_H */
