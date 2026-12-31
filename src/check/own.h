/* own.h - What the checks of moves and of borrows find.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_OWN_H
#define MELO_OWN_H

#include "melo.h"

struct loan
{
    uint32_t place, pos;
    uint32_t next; /* The one before it of the same local.  */
    bool ismut;
};

/* Number 0 is that of memory behind pointers, and then come those of the
   parameters.  */
struct borrower
{
    mir_t *m;
    uint32_t *holder; /* Of each local with references, plus 1.  */
    uint32_t *memory; /* The same for the memory behind each parameter.  */
    uint32_t nholders, hwidth;
    vec (struct loan) loans;
    uint32_t *lent;  /* The last loan of each local, or 0.  */
    uint32_t *first; /* The first loan of each block.  */
    uint32_t nparams, lwidth;
    bool isstoring; /* A parameter leads to memory that keeps references.  */
    uint64_t *held; /* For each block, the loans of each holder.  */
    uint64_t *live; /* For each block, who is read after its start.  */
};

#define whole(i) (i) /* Parameter I with all that it holds.  */
#define inner(o, i) ((o)->nparams + (i)) /* What is behind it.  */
#define firstloan(o) (2 * (o)->nparams + 1)

#define heldby(set, o, h) ((set) + (size_t)(h) * (o)->lwidth)

/* What can lose its value on its own: a local, or a field that is moved out of
   one.  A struct with such a field has all its fields as parts.  */
struct part
{
    uint32_t place, inner; /* The part for the first field, or 0.  */
    uint32_t first, n;     /* The numbers of the parts in it without any.  */
};

struct owner
{
    mir_t *m;
    vec (struct part) parts;
    uint32_t *number; /* The part of each local that is watched, or 0.  */
    uint32_t nlocals, nwatch, width;
    uint64_t *sets;   /* For each block: which may have a value at its start,
                         and then which may have none.  */
    uint32_t *places; /* The place of each number.  */
    uint32_t *flags;  /* The local with the flag of each, or 0.  */
};

/* Check all loans of I, and find what its result borrows.  */
void borrows (struct borrower *o, inst_t i);

/* Forget what O found.  */
void borrowsend (struct borrower *o);

/* Return what F does with loans, or NULL if nobody knows it: then it may do all
   that its types allow.  */
const instinfo_t *summaryof (inst_t f);

/* Return the smallest part with PLACE in it, and whether it is all of it, or
   NULL if nobody watches it.  */
const struct part *partof (const struct owner *o, uint32_t place, bool *isall);

/* Write down why the moves and borrows of I are right, for proof/.  */
void certify (const struct owner *o, const struct borrower *b, inst_t i);

#endif /* MELO_OWN_H */
