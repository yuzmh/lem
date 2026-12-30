/* eval.h - Runs MIR in the compiler.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_EVAL_H
#define LEM_EVAL_H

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

/* Return the tree that a macro makes of ARGS.  */
node_t expand (inst_t i, list_t args, uint32_t pos);

/* The calls of macros so far.  A name in a tree has the number of its call.  */
struct expansion
{
    decl_t macro;
    uint32_t pos;
    uint32_t before;
};

extern table (struct expansion) expansions;

#ifdef __cplusplus
}
#endif

#endif /* LEM_EVAL_H */
