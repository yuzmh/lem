/* eval.h - Runs MIR in the compiler.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_EVAL_H
#define MELO_EVAL_H

#include "mir/mir.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* Copy the parameters from ARGS, run I, and write its result to RESULT.  */
void evaluate (inst_t i, void *const *args, void *result, uint32_t pos);

/* Set V to A op B, two integers of the type T, for the statement S.  Return
   false if the program would end there.  */
bool fold (const stmt_t *s, type_t t, uwide_t a, uwide_t b, uwide_t *v);

/* Return what the native function Q makes of A and B, which are T.  */
uwide_t foldmath (enum native q, type_t t, uwide_t a, uwide_t b);

/* Return the tree that a macro makes of ARGS.  It is called at POS, where names
   come from expansion MARK, and makes items if ISITEM.  */
node_t expand (inst_t i, list_t args, uint32_t pos, uint32_t mark, bool isitem);

/* The calls of macros so far.  A name in a tree has the number of its call.  */
struct expansion
{
    decl_t macro;
    uint32_t pos;
    uint32_t mark;  /* Where the names of its call are from.  */
    uint32_t outer; /* The one that made the call of this one.  */
    bool isitem;
};

extern table (struct expansion) expansions;

#ifdef __cplusplus
}
#endif

#endif /* MELO_EVAL_H */
