/* part.h - What the files of this folder share.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_PART_H
#define LEM_PART_H

#include "lem.h"

/* Declarations by module and name, functions of impls by type and name, impls
   by trait and type, and the first modules of dependencies by name.  */
extern map_t symbols, methods, impls, roots;

#define both(a, b) ((uint64_t)(a) << 32 | (b))

/* Return a new declaration in MOD for the tree N.  */
decl_t adddecl (decl_t mod, node_t n, sym_t name);

/* Return the first module of the program or the dependency around MOD.  */
decl_t rootof (decl_t mod);

/* Return whether NAME is an attribute of LEM.  */
bool isattr (sym_t name);

/* The names of macros end with this, so that a trait can have the same.  */
sym_t macroname (sym_t name);

/* Add the functions of the impl N in MOD.  */
void addimpl (decl_t mod, node_t n);

/* Call the macro D with ARGS, and add its items to the module that it is in. */
void makeitems (decl_t d, list_t args);

#endif /* LEM_PART_H */
