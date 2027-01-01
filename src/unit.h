/* unit.h - What the files of this folder share.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_UNIT_H
#define MELO_UNIT_H

#include "melo.h"

struct job
{
    unit_t u;
    melokey_t key;
    nums_t own, seen;
    char *path;
    bool isdone;
};

/* What is known of a program begins with this.  Then come its path, and those
   of all that it was linked from.  */
struct made
{
    melokey_t key;
    uint64_t sum; /* Of its bytes.  */
};

struct works
{
    vec (struct job) jobs;
    emit_t emit;
    write_t texts;
    link_t link;
    pack_t pack;
    has_t has;
    show_t show;
    uint32_t next;
};

extern struct works w;

/* Return the path of the file NAME that belongs to the compiler.  */
const char *ownfile (const char *name);

/* Add what a caller of I sees to K.  */
void keyhead (melokey_t *k, inst_t i);

/* Set the key of function I to a hash of all that LLVM sees of it.  */
void keyof_ (inst_t i);

/* Load the library that knows LLVM.  */
void startllvm (void);

/* Make object files until there are no more to make.  */
void *work (void *data);

/* Divide the functions in ALL into units.  */
void divide (nums_t *all, const inst_t *roots, uint32_t n);

/* Return whether the result is one file from LLVM, and nothing is linked.  */
bool iswhole (void);

/* Collect the texts of all checks in ALL.  */
texts_t textsof (const nums_t *all);

/* Make an object file with TEXTS, and return its path.  */
char *writetexts (const texts_t *texts);

/* Return whether a function in ALL needs help for its numbers, which no
   instruction of the processor can do.  */
bool needshelp (const nums_t *all);

/* Link all object files as PATH.  TEXTS is that of the texts, and with ISHELPED
   there are the functions for numbers.  */
bool linkall (const char *path, const nums_t *libraries, const char *texts,
              bool ishelped);

#endif /* MELO_UNIT_H */
