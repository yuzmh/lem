/* own.h - What own.c and loan.c share.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_OWN_H
#define LEM_OWN_H

#include "lem.h"

/* Sets of numbers.  */

#define has(set, i) ((set)[(i) / 64] >> ((i) % 64) & 1)
#define put1(set, i) ((set)[(i) / 64] |= UINT64_C (1) << ((i) % 64))
#define cut(set, i) ((set)[(i) / 64] &= ~(UINT64_C (1) << ((i) % 64)))

struct owner
{
    inst_t inst;
    mir_t *m;

    /* Values.  */
    uint32_t *number; /* Of each local that is watched, plus 1.  */
    uint32_t nwatch, width;
    uint64_t *may, *mayno; /* For each block: which may have a value, and which
                              may have none.  */
    uint32_t *flags;       /* The local with the flag of each, or 0.  */

    /* Loans.  Number 0 is that of memory behind pointers, and then come those
       of the parameters.  */
    uint32_t *holder; /* Of each local with references, plus 1.  */
    uint32_t *memory; /* The same for the memory behind each parameter.  */
    uint32_t nholders, hwidth;
    vec (stmt_t) loans;
    uint32_t *lent; /* The last loan of each local, or 0, */
    nums_t next;    /* and for each loan the one before it.  */
    uint32_t nparams, lwidth;
    uint64_t *held; /* For each block, the loans of each holder.  */
    uint64_t *live; /* For each block, who is read after its start.  */
    map_t loanof;   /* By the position of the statement.  */
};

void *zeros (size_t n, size_t size);

/* Return a name for the local L in an error.  */
const char *nameof (const mir_t *m, uint32_t l);

/* Check all loans, and find what the result borrows.  */
void borrows (struct owner *o);

#endif /* LEM_OWN_H */
