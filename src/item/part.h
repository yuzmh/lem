/* part.h - What the files of this folder share.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_PART_H
#define MELO_PART_H

#include "melo.h"

/* Functions of impls by type and name, and impls by trait and type.  */
extern map_t methods, impls;

#define both(a, b) ((uint64_t)(a) << 32 | (b))

/* Return a new declaration in MOD for the tree N.  */
decl_t adddecl (decl_t mod, node_t n, sym_t name);

/* Return the first module of the program or the dependency around MOD.  */
decl_t rootof (decl_t mod);

/* Return what NAME means at the beginning of a path in MOD: a cask, or
   something in the first module around MOD.  */
decl_t beginof (sym_t name, decl_t mod, uint32_t pos);

/* Return D, or the static of the program in place of one with `global`.  */
decl_t currentof (decl_t d);

/* Return whether NAME is an attribute of Melo.  */
bool isattr (sym_t name);

/* Add the functions of the impl N in MOD.  */
void addimpl (decl_t mod, node_t n);

/* Call the macro D with ARGS, and add its items to the module that it is in. */
void makeitems (decl_t d, list_t args);

/* The same as `lookup`, but without what is around the block MOD.  */
decl_t lookupin (decl_t mod, sym_t name);

/* Return whether N, an item of a trait or an impl, only says what others have
   to give.  */
bool isbare (node_t n);

#endif /* MELO_PART_H */
