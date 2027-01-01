/* check.h - Moves, borrows, proofs and effects.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_CHECK_H
#define MELO_CHECK_H

#include "mir/mir.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* Check moves and borrows, and make drops explicit.  */
void own (inst_t i);

/* Return a name for the local L in an error.  */
const char *nameof (const mir_t *m, uint32_t l);

/* Return a name for PLACE in an error, as far as it is a field.  */
const char *placename (const mir_t *m, uint32_t place);

/* What to say when each kind of check fails.  */
/* Return the text for the failed check S of M: what the program says of it, or
   what is wrong.  */
const char *reasonof (const mir_t *m, const stmt_t *s);

/* Mark the checks that cannot fail.  */
void prove (inst_t i);
void proveclose (void);

/* The counts of all checks: how many, and by whom they were proven.  */
struct proofs
{
    uint32_t all, byrange, byz3, fromcache, left;
};

extern struct proofs proofs;

/* Count one more NAME, in any thread.  */
#define tally(name) __atomic_fetch_add (&proofs.name, 1, __ATOMIC_RELAXED)

/* Note what function I does itself, and which others it calls.  */
void owneffects (inst_t i);

/* Give the calls that this found on this thread to `effects`.  */
void tellcalls (void);

/* Find the effects of all functions, and check what attributes promise.  */
void effects (void);

#ifdef __cplusplus
}
#endif

#endif /* MELO_CHECK_H */
