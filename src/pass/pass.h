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

/* Remove statements whose result nobody needs.  */
void sweep (mir_t *m);

#ifdef __cplusplus
}
#endif

#endif /* LEM_PASS_H */
