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

/* Fail if there is an attribute in ATTRS that nobody would read.  */
void checkattrs (list_t attrs);

/* Return a new declaration in MOD for the tree N.  */
decl_t adddecl (decl_t mod, node_t n, sym_t name);

/* Return the first module of the program or the dependency around MOD.  */
decl_t rootof (decl_t mod);

/* Add the functions of the impl N in MOD.  */
void addimpl (decl_t mod, node_t n);

#endif /* LEM_PART_H */
