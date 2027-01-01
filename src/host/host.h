/* host.h - All that depends on the system that the compiler runs on.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   No other file includes a header of a system, or asks which one this is. Paths
   have `/` between their parts here, also on Windows.  CMake builds `windows.c`
   there, and elsewhere `unix.c` and the file for the rest of the system.  */

#ifndef MELO_HOST_H
#define MELO_HOST_H

#include <setjmp.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* The computer that this compiler runs on, as the name of a target.  */
#ifdef __aarch64__
#define MELO_ARCH "aarch64"
#else
#define MELO_ARCH "x86_64"
#endif

#if defined _WIN32
#define MELO_HOST "windows/" MELO_ARCH "-gnu"
#elif defined __APPLE__
#define MELO_HOST "macos/" MELO_ARCH
#elif defined __FreeBSD__
#define MELO_HOST "freebsd/" MELO_ARCH
#elif defined __NetBSD__
#define MELO_HOST "netbsd/" MELO_ARCH
#elif defined __DragonFly__
#define MELO_HOST "dragonfly/" MELO_ARCH
#elif defined __OpenBSD__
#define MELO_HOST "openbsd/" MELO_ARCH
#elif defined __GLIBC__
#define MELO_HOST "linux/" MELO_ARCH "-gnu"
#else
#define MELO_HOST "linux/" MELO_ARCH "-musl"
#endif

/* How a module that `openlibrary` loads ends, and how many programs `waitfor`
   can wait for.  `setpoint` marks where `longjump` goes back to, without the
   signals, which would cost a call of the system.  */
#ifdef _WIN32
#define modulesuffix ".dll"
#define mostchildren 64
/* Without a frame, `longjmp` does not look at the functions between.  */
#define setpoint(buffer) _setjmp (buffer, NULL)
#define longjump(buffer) longjmp (buffer, 1)
#else
#define modulesuffix ".so"
#define mostchildren 256
#define setpoint(buffer) _setjmp (buffer)
#define longjump(buffer) _longjmp (buffer, 1)
#endif

/* The widest float of the compiler that runs constants.  GCC has one of 128
   bits, clang only on some processors, and on those `long double` may be one.
 */
#if defined __GNUC__ && !defined __clang__
typedef _Float128 f128_t;
#define hasquad 1
#elif defined __SIZEOF_FLOAT128__
typedef __float128 f128_t;
#define hasquad 1
#else
typedef long double f128_t;
#define hasquad (__LDBL_MANT_DIG__ == 113)
#endif

/* Whether `long double` is the f80 of x86.  */
#define hasextended (__LDBL_MANT_DIG__ == 64)

/* Prepare the process.  NAME is what it was started as.  */
void hoststart (const char *name);

/* Send what was printed, and end with CODE.  Libraries do not learn of it, as
   LLVM would take long to end, and wait for ever on Windows.  */
__attribute__ ((noreturn)) void endnow (int code);

/* Memory.  */

/* Return SIZE bytes of zeros, or NULL.  With ISLAZY, only the pages that are
   used take memory.  */
void *mapmemory (size_t size, bool islazy);

/* Return the bytes of the file at PATH, and their number in SIZE, or NULL. Only
   those that are used are read.  They stay as long as the process, and so does
   the FILE, which is -1 if `mapover` cannot use it.  */
const void *mapfile (const char *path, size_t *size, int *file);

/* Put SIZE bytes of FILE, from the byte FROM on, in place of the memory at AT.
   Changes there do not reach the file.  All but SIZE begin with a page.  */
bool mapover (void *at, size_t size, int file, size_t from);

/* No processor has larger pages than this by default.  */
enum
{
    largestpage = 1 << 16
};

/* Say how the memory at AT is used: soon and all of it with ISUSED, and else
   only a part of it.  */
void advise (void *at, size_t size, bool isused);

/* Files and folders.  */

/* What a file or a folder is like.  */
struct info
{
    uint64_t size;
    uint64_t file, volume; /* What tells it apart from all others.  */
    int64_t time;          /* When it changed, in nanoseconds of `walltime`. */
    bool isfile, isfolder;
};

/* Set INFO to what PATH leads to, and return whether there is such a thing. */
bool lookat (const char *path, struct info *info);

/* Return whether PATH is there.  */
bool exists (const char *path);

/* Return whether PATH is a folder, and not a link to one.  */
bool isrealfolder (const char *path);

/* Make the folder PATH.  Return whether it is there now.  */
bool newfolder (const char *path);

/* Write a file at once, so that nobody sees half of it.  */
bool writeall (const char *path, const void *bytes, size_t size);

/* Give the file FROM the name TO, which can be taken.  */
bool movefile (const char *from, const char *to);

/* Set the time of the file at PATH to now.  */
void touch (const char *path);

/* Return a new file that goes away when it is closed.  */
FILE *scratch (void);

/* The files of a folder, one after the other, without `.` and `..`.  */
typedef struct folder folder_t;

folder_t *openfolder (const char *path);
const char *nextfile (folder_t *folder);
void closefolder (folder_t *folder);

/* Call FOUND for each path that PATTERN with `*`, `?` and `[...]` fits, in the
   order of their names.  A pattern without these fits itself if it is
   there.  */
void matchfiles (const char *pattern,
                 void (*found) (void *data, const char *path), void *data);

/* Remove the file or the folder PATH with all that is in it, and add how many
   files and bytes that were.  */
bool removetree (const char *path, uint64_t *files, uint64_t *bytes);

/* Write this folder, or the full path of PATH, to the SIZE bytes at TO.  */
bool thisfolder (char *to, size_t size);
bool fullpath (const char *path, char *to, size_t size);

/* Go to the folder PATH.  */
bool gofolder (const char *path);

/* Return whether PATH is seen from the root of the system.  */
bool isabsolute (const char *path);

/* Change the separators of this system in PATH to `/`.  */
void slashes (char *path);

/* The system.  */

/* Return the path of the program that runs, or NULL.  */
const char *ownpath (void);

/* Return the home of who runs it, or NULL.  */
const char *homefolder (void);

/* Return where the files of this system are, which programs are linked with:
   "" for the root.  */
const char *systemroot (void);

/* Return how many processors this process can use.  */
unsigned processors (void);

/* Return the time in milliseconds, which never goes back.  */
double now (void);

/* Return the time of the clock in nanoseconds.  */
int64_t walltime (void);

/* Return the most memory that this process has had, in KB.  */
long peakmemory (void);

/* Return a number that no other process that runs has.  */
long processid (void);

/* Set the variable NAME of the environment to VALUE, or remove it.  */
void setvariable (const char *name, const char *value);

/* Libraries.  */

/* Load the library at PATH, or return NULL.  */
void *openlibrary (const char *path);

/* Load the library NAME, or its VERSION if it is not NULL, as this system calls
   its file.  */
void *openshared (const char *name, const char *version);

/* Return what LIBRARY calls NAME, or NULL.  */
void *symbolof (void *library, const char *name);

/* Return why the last library could not be loaded.  */
const char *libraryerror (void);

/* Threads.  */

/* Run RUN on N threads with stacks of STACK bytes, and wait for them.  Return
   false if one cannot start.  */
bool onthreads (unsigned n, size_t stack, void *(*run) (void *));

/* Run RUN on a thread that nobody waits for.  If it cannot start, nothing
   happens.  */
void inback (void *(*run) (void *));

/* What only one thread has at a time.  */
enum mutex
{
    l_layout,
    l_llvm,
    l_memory,
    l_effects,
    l_proof,
    numlocks
};

void takelock (enum mutex which);
void droplock (enum mutex which);

/* Programs.  */

/* A program that runs.  */
struct child
{
    intptr_t id;
};

/* How it ended.  */
struct outcome
{
    int status;   /* What it returned, or -1 if it did not.  */
    bool isabort; /* It called `abort`.  */
};

/* Start the program that the words ARGS name, up to a NULL.  What it prints
   goes to OUT, unless this is NULL.  Return NULL, or why it did not start.  */
const char *startchild (struct child *child, char *const *args, FILE *out);

/* Wait for one of the N programs at ALL, set END and return which one.  */
uint32_t waitfor (const struct child *all, uint32_t n, struct outcome *end);

/* Run the program that ARGS names in place of this one.  Return only why that
   did not work.  */
const char *runinstead (char *const *args);

#ifdef __cplusplus
}
#endif

#endif /* MELO_HOST_H */
