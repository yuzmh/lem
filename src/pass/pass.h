/* pass.h - What works on MIR.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_PASS_H
#define LEM_PASS_H

#include "mir/mir.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* Put small functions in place of their calls in I, and keep a copy of I if it
   is small itself.  */
void inlines (inst_t i);

/* Build large values where they are needed, and not elsewhere first.  */
void places (mir_t *m);

/* Set each scalar without an address only once.  */
void ssa (mir_t *m);

/* Find constants and values that were computed before.  This is for MIR that
   has been through `ssa`.  */
void findvalues (mir_t *m);

/* Join blocks that always follow one another.  With ISTRIMMED, some branches
   are gone, and phis have to forget them.  */
void join (mir_t *m, bool istrimmed);

/* What a walk does with the block N.  SET holds at its start, or with a walk
   backwards what its successors need, and gets what holds at the other end.  */
typedef void through_t (void *data, uint32_t n, uint64_t *set);

/* Walk the blocks of M, forwards or with ISBACK backwards, until nothing
   changes.  SETS has W words for what holds at the start of each block.  */
void solve (mir_t *m, uint64_t *sets, size_t w, bool isback, through_t *through,
            void *data);

/* Add copies of the N steps from number FIRST on behind all others of M.  */
void copysteps (mir_t *m, uint32_t first, uint32_t n);

/* Remove the statements of B that are gone.  */
void prune (block_t *b);

/* Remove statements whose result nobody needs.  */
void sweep (mir_t *m);

#ifdef __cplusplus
}
#endif

#endif /* LEM_PASS_H */
