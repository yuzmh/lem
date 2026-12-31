/* melo.h - All that the parts of the compiler share.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   One process compiles one program, so the state is global.  Each folder only
   knows those before it:

     host    what depends on the system that the compiler runs on
     base    memory, hashes, names, sources, errors and targets
     front   tokens and trees
     type    types and their layout
     item    modules, declarations, attributes, and what `core` is for
     gen     checks the types of a function and makes its MIR, in one walk
     mir     blocks, dominators, and what prints or runs MIR
     pass    what makes MIR better
     check   moves, borrows, drops, proofs and effects
     build   units, the cache and the linker
     tool    the commands

   The folder emit makes machine code with LLVM.  It is a library of its own,
   which is only loaded when something has to be compiled, and so is Z3.

   Trees, types and declarations are numbers: places in tables that never move,
   where 0 is none.  */

#ifndef MELO_H
#define MELO_H

#include "base/base.h"
#include "base/target.h"
#include "build/build.h"
#include "check/check.h"
#include "front/tree.h"
#include "item/item.h"
#include "mir/eval.h"
#include "mir/mir.h"
#include "pass/pass.h"
#include "type/type.h"

#endif /* MELO_H */
