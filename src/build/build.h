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

/* How much is done for a fast program.  */
enum level
{
    l_raw, /* Nothing at all.  */
    l_dev, /* The passes on MIR, but none of LLVM.  */
    l_min, /* All, for a small program.  */
    l_max  /* All, for a fast one.  */
};

/* Their names.  */
extern const char *const levels[l_max + 2]; /* With a NULL at the end.  */

/* What the linker optimizes over all units.  */
enum lto
{
    lto_none,
    lto_thin,
    lto_full
};

/* What a build makes.  */
enum output
{
    out_exe,
    out_dyn,
    out_lib,
    out_obj,
    out_asm,
    out_llvm,
    out_mir,
    out_none /* It is only checked.  */
};

/* What the program does with its functions.  */
enum run
{
    run_main,
    run_test,
    run_bench
};

struct options
{
    uint8_t level, lto, output, run;
    bool isdebug; /* With information for debuggers.  */
    bool isalone; /* Without `core`.  */
    bool istimed, ischecks, isquiet;
    bool istold;   /* Good tests show what they print.  */
    bool isstrict; /* Warnings are errors.  */
    unsigned jobs;
    const char *proof;  /* Where to write why borrows are right, or NULL.  */
    const char *root;   /* The folder with the system of the target.  */
    const char *runner; /* What runs programs of the target, or NULL.  */
    nums_t defines;     /* Pairs of a name and a value, for `when`.  */
};

extern struct options options;

/* Return the time in milliseconds.  */
double now (void);

/* Return the bytes of the file at PATH and their SIZE, or NULL.  */
char *readall (const char *path, size_t *size);

/* Write a file at once, so that nobody sees half of it.  */
bool writeall (const char *path, const void *bytes, size_t size);

/* Return the folder of the compiler.  */
const char *ownfolder (void);

/* Run RUN on N threads with stacks of STACK bytes, and wait for them.  */
void onthreads (unsigned n, size_t stack, void *(*run) (void *));

/* Make the folder PATH and all before it.  */
void makefolder (const char *path);

/* Remove the file or the folder PATH with all that is in it.  */
bool removeall (const char *path);

/* How many files that removed, and their bytes.  */
extern uint64_t nremoved, removed;

/* Remove what is in FOLDER and has no name in KEPT, by its hash.  */
void removeothers (const char *folder, const map_t *kept);

/* The cache: a folder for each KIND of file, named by its key and a hash of its
   bytes.  All of it can be made again.  CACHEOPEN sets the folder.  */
void cacheopen (const char *folder);

/* The folder for what lem knows of earlier builds.  */
extern const char *statedir;

/* Return the bytes for KEY and their SIZE, or NULL.  A damaged file is none. If
   PATH is not NULL, it gets the path.  */
char *cacheload (lemkey_t key, const char *kind, size_t *size, char **path);

/* Return the path for KEY, or NULL.  */
char *cachefind (lemkey_t key, const char *kind);

/* Write the file for KEY and return its path, or NULL if that fails.  */
char *cachesave (lemkey_t key, const char *kind, const void *bytes,
                 size_t size);

/* Return what says which compiler this is, with the libraries it uses.  */
lemkey_t toolkey (void);

/* Remove what nobody has needed for long, and the oldest if it is too much.  */
void cacheclean (void);

/* Remove all that no program needs that is still there.  */
void cacheprune (void);

/* Return the file that says what the program at PATH was made from, or with
   ISREAD, which sources were read for it.  */
char *statepath (const char *path, bool isread);

/* The version of the compiler and the options, for all keys.  */
extern lemkey_t stamp;

/* The folder of the standard casks, or NULL if the program needs none.  */
extern const char *stdplace;
void setstamp (void);

/* Return whether the first of the N functions in ROOTS starts a program.  */
bool isprogram (const inst_t *roots, uint32_t n);

/* Build the functions in ROOTS as the program PATH, with these LIBRARIES.  */
bool build (const inst_t *roots, uint32_t n, const char *path,
            const nums_t *libraries);

/* What `has_t` and `show_t` do, with the library that knows LLVM.  */
int cpuhas (const char *name);
void cpulist (bool iscpus);

/* What emit offers.  */

/* The texts of one function among those of all: SIZE bytes from AT on, of which
   the first are N places, each a number of 32 bits.  */
struct mark
{
    const char *name;
    uint32_t at, size, n;
};

typedef struct mark mark_t;

/* All texts of failed checks.  */
struct texts
{
    vec (mark_t) marks;
    chars_t data;
};

typedef struct texts texts_t;

struct unit
{
    const inst_t *own, *seen; /* Functions of the unit, and small ones of others
                                 that may be copied into it.  */
    uint32_t nown, nseen;
    const inst_t *roots; /* The functions that `main` runs, or its only one.  */
    uint32_t nroots;
    bool hasmain;
    const texts_t *texts; /* Those for this file, if it is the only one.  */
};

typedef struct unit unit_t;

/* Compile a unit, to bytes that the caller frees.  What they are depends on the
   options.  */
typedef void (*emit_t) (const unit_t *u, char **bytes, size_t *size);

/* Make an object file with only TEXTS, as `emit_t` does.  */
typedef void (*write_t) (const texts_t *texts, char **bytes, size_t *size);

/* Return whether the processor has the feature NAME, or -1 if there is none. */
typedef int (*has_t) (const char *name);

/* Print the processors of the target, or its features.  */
typedef void (*show_t) (bool iscpus);

/* Run the linker with these arguments.  */
typedef bool (*link_t) (const char *const *args, size_t n);

/* Write the object files at PATHS as the archive PATH.  */
typedef bool (*pack_t) (const char *path, const char *const *paths, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* LEM_BUILD_H */
