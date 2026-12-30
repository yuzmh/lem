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

/* Set each scalar without an address only once.  */
void ssa (mir_t *m);

/* Remove statements whose result nobody needs.  */
void sweep (mir_t *m);

#ifdef __cplusplus
}
#endif

#endif /* LEM_PASS_H */
