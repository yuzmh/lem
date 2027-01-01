/* melo.h - All that the parts of the compiler share.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   One process compiles one program, so the state is global.  What all need is
   beside this file, and so are the commands:

     base, target    memory, hashes, names, sources, errors and targets
     type, item      types and their layout, modules, attributes and `impl`
     build, unit     the cache, units and the linker
     tool            the commands, casks and what a build remembers

   Each folder has one stage, or what stands apart:

     front    tokens and trees
     gen      checks the types of a function and makes its MIR, in one walk
     mir      the form that all others work on, what makes it better, and what
              runs it for constants
     check    moves, borrows, drops, proofs and effects
     llvm     makes machine code; a library of its own, which is only loaded
              when something has to be compiled, and so is Z3
     host     what depends on the system that the compiler runs on

   Trees, types and declarations are numbers: places in tables that never move,
   where 0 is none.  */

#ifndef MELO_H
#define MELO_H

#include "base.h"
#include "build.h"
#include "check/check.h"
#include "front/tree.h"
#include "item.h"
#include "mir/eval.h"
#include "mir/mir.h"
#include "mir/pass.h"
#include "target.h"
#include "type.h"

#endif /* MELO_H */
