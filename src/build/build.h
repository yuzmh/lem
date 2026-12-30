/* build.h - Options, the cache, units and the linker.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_BUILD_H
#define LEM_BUILD_H

#include "mir/mir.h"

#ifdef __cplusplus
extern "C"
{
#endif

/* The program.  */

struct options
{
    bool isrelease, isquiet, istimed, isdumped, isllvm, ischecks;
    bool istest;
    unsigned jobs;
    const char *output;
};

extern struct options options;

/* Return the time in milliseconds.  */
double now (void);

/* Return the bytes of the file at PATH and their SIZE, or NULL.  */
char *readall (const char *path, size_t *size);

/* Write a file at once, so that nobody sees half of it.  */
bool writeall (const char *path, const void *bytes, size_t size);

/* The cache of the program: the folder, and one file in it.  */
extern const char *cachedir;
char *cacheload (lemkey_t key, const char *kind, size_t *size);
void cachesave (lemkey_t key, const char *kind, const void *bytes, size_t size);

/* The version of the compiler and the options, for all keys.  */
extern lemkey_t stamp;
void setstamp (void);

/* Build the functions in ROOTS as the program OUTPUT, with these LIBRARIES.  */
bool build (const inst_t *roots, uint32_t n, const char *output,
            const nums_t *libraries);

/* What emit.cc offers.  */

struct unit
{
    const inst_t *own, *seen; /* Functions of the unit, and small ones of others
                                 that may be copied into it.  */
    uint32_t nown, nseen;
    const inst_t *tests; /* The functions that `main` runs, or its only one.  */
    uint32_t ntests;
    bool hasmain, istest, isrelease, isprinted;
};

typedef struct unit unit_t;

/* Make an object file, whose bytes the caller frees.  */
typedef void (*emit_t) (const unit_t *u, char **bytes, size_t *size);

/* Run the linker with these arguments.  */
typedef bool (*link_t) (const char *const *args, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* LEM_BUILD_H */
