/* unit.h - What the files of this folder share.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_UNIT_H
#define LEM_UNIT_H

#include "lem.h"

struct job
{
    unit_t u;
    lemkey_t key;
    nums_t own, seen;
    char *path;
    bool isdone;
};

struct works
{
    vec (struct job) jobs;
    emit_t emit;
    link_t link;
    uint32_t next;
};

extern struct works w;

/* Return the path of the file for KEY.  */
char *pathof_ (lemkey_t key, const char *kind);

/* Return the path of the file NAME that belongs to the compiler.  */
const char *ownfile (const char *name);

/* Add what a caller of I sees to K.  */
void keyhead (lemkey_t *k, inst_t i);

/* Set the key of function I to a hash of all that LLVM sees of it.  */
void keyof_ (inst_t i);

/* Load the library that knows LLVM.  */
void startllvm (void);

/* Make object files until there are no more to make.  */
void *work (void *data);

/* Divide the functions in ALL into units.  */
void divide (const nums_t *all);

/* Find the small functions of other units that J calls.  */
void lookaround (struct job *j);

/* Link all object files as OUTPUT.  */
bool linkall (const char *output, const nums_t *libraries);

#endif /* LEM_UNIT_H */
