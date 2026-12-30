/* lem.h - All that the parts of the compiler share.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   One process compiles one program, so the state is global.  Each folder only
   knows those before it:

     base    memory, hashes, names, sources and errors
     front   tokens and trees
     type    types and their layout
     item    modules, declarations, features and attributes
     gen     checks the types of a function and makes its MIR, in one walk
     mir     blocks, dominators, and what prints MIR
     pass    what makes MIR better
     check   moves, borrows, drops, proofs and effects
     eval    runs MIR in the compiler, for constants and macros
     build   units, the cache and the linker
     tool    the commands

   The folder emit makes machine code with LLVM.  It is a library of its own,
   which is only loaded when something has to be compiled, and so is Z3.

   Trees, types and declarations are numbers: places in tables that never move,
   where 0 is none.  */

#ifndef LEM_H
#define LEM_H

#include "base/base.h"
#include "build/build.h"
#include "check/check.h"
#include "eval/eval.h"
#include "front/tree.h"
#include "item/item.h"
#include "mir/mir.h"
#include "pass/pass.h"
#include "type/type.h"

#endif /* LEM_H */
