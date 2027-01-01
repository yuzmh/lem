/* melo.h - What melo.c shares with the files beside this, which need LLVM.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_H
#define MELO_H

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

/* word.h - The names that mean something to the compiler.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   They are the first ones, so each has a number that C knows, and to compare
   two names compares two numbers.  */

#ifndef MELO_WORD_H
#define MELO_WORD_H

/* clang-format off */
#define words(x)                                                               \
    /* What native types can do, and trees in macros.  */                      \
    x (len) x (bytes) x (at) x (read) x (write) x (next)                       \
    x (add) x (sub) x (and) x (or) x (xor) x (min) x (max) x (name)            \
    x (isenum) x (count) x (field) x (type) x (text) x (has) x (istext)        \
    /* The kinds of trees.  */                                                 \
    x (Expr) x (Type) x (Item) x (Items)                                       \
    /* The attributes.  */                                                     \
    x (align) x (alloc) x (atomic) x (allow) x (args) x (bare) x (bench)       \
    x (cold) x (copy) x (default) x (deprecated) x (derive) x (drop) x (dyn) x (enable)    \
    x (expose) x (forbid) x (global) x (inline) x (late)                       \
    x (inv) x (likely) x (must_use) x (no_alloc) x (no_panic) x (op)           \
    x (open) x (packed) x (panic) x (post) x (pre) x (pure) x (rem) x (repr)   \
    x (section) x (target) x (test) x (thread) x (try) x (tuple) x (unlikely)  \
    x (unroll) x (unsafe) x (vectorize) x (weak)                               \
    /* The operators that a trait can be for.  */                              \
    x (mul) x (div) x (shl) x (shr) x (eq) x (cmp) x (not) x (neg) x (deref)   \
    x (deref_mut) x (add_assign) x (sub_assign) x (mul_assign)                 \
    x (div_assign) x (rem_assign) x (and_assign) x (or_assign)                 \
    x (xor_assign) x (shl_assign) x (shr_assign) x (index) x (index_mut)       \
    x (add_wrap) x (sub_wrap) x (mul_wrap) x (from)                            \
    /* The features.  */                                                       \
    x (f16) x (f80) x (f128) x (macro) x (float) x (generic) x (mem) x (ffi)   \
    x (asm)                                                                    \
    /* Others.  */                                                             \
    x (_) x (always) x (any) x (assert) x (C) x (c) x (clobber) x (each)       \
    x (end) x (error) x (given) x (ident) x (in) x (inout) x (int) x (list)    \
    x (main) x (memory) x (never) x (new) x (number) x (out) x (quote)         \
    x (result) x (scalar) x (gen) x (send) x (Self) x (self) x (start)         \
    x (unused) x (usize) x (value) x (when) x (range)                          \
    /* The keys of cask.melo, and what `when` can ask for.  */                 \
    x (cask) x (casks) x (work) x (build) x (feat) x (dep) x (profile)         \
    x (version) x (link) x (debug) x (lto) x (root) x (run) x (script) x (std) \
    x (core) x (none) x (os) x (arch) x (abi) x (word) x (cpu) x (unix)        \
    x (apple) x (libc) x (big) x (little) x (simd)
/* clang-format on */

enum word
{
    name_unset,
#define oneword(name) name_##name,
    words (oneword)
#undef oneword
};

#endif /* MELO_WORD_H */

/* base.h - Memory, maps, hashes, names, sources and errors.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_BASE_H
#define MELO_BASE_H

#include <inttypes.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C"
{
#endif

typedef __int128 wide_t;
typedef unsigned __int128 uwide_t;

typedef uint32_t sym_t;  /* A name, or the text of a string.  */
typedef uint32_t node_t; /* A tree.  */
typedef uint32_t list_t; /* Numbers in a row: their count comes first.  */
typedef uint32_t type_t;
typedef uint32_t decl_t;
typedef uint32_t inst_t; /* A function with known types.  */

/* How many items the array X has.  */
#define countin(x) (sizeof (x) / sizeof *(x))

/* Memory.  */

/* A table that grows in place, so that pointers into it stay valid.  */
#define table(t)                                                               \
    struct                                                                     \
    {                                                                          \
        t *at;                                                                 \
        uint32_t n;                                                            \
    }

/* Reserve addresses for table T.  Memory is only taken where it is used.  */
#define reserve(t) ((t)->at = pages (sizeof *(t)->at), (t)->n = 1)

/* A list that may move when it grows.  */
#define vec(t)                                                                 \
    struct                                                                     \
    {                                                                          \
        t *at;                                                                 \
        uint32_t n, cap;                                                       \
    }

#define push(v, ...)                                                           \
    do                                                                         \
    {                                                                          \
        __typeof__ (*(v)->at) item_ = (__VA_ARGS__);                           \
                                                                               \
        if ((v)->n == (v)->cap)                                                \
            (v)->at = grow ((v)->at, &(v)->cap, sizeof *(v)->at, 0);           \
                                                                               \
        (v)->at[(v)->n++] = item_;                                             \
    } while (0)

/* Add COUNT items from FROM, which can be in V: this looks at it after V has
   grown.  */
#define pushall(v, from, count)                                                \
    do                                                                         \
    {                                                                          \
        uint32_t more_ = (count);                                              \
                                                                               \
        if ((v)->cap - (v)->n < more_)                                         \
            (v)->at                                                            \
                = grow ((v)->at, &(v)->cap, sizeof *(v)->at, (v)->n + more_);  \
                                                                               \
        if (more_)                                                             \
            memcpy ((v)->at + (v)->n, from, more_ * sizeof *(v)->at);          \
                                                                               \
        (v)->n += more_;                                                       \
    } while (0)

/* Make V a list of N items that are all zeros.  */
#define vecfill(v, count)                                                      \
    do                                                                         \
    {                                                                          \
        if ((v)->cap < (count))                                                \
            (v)->at = grow ((v)->at, &(v)->cap, sizeof *(v)->at, count);       \
                                                                               \
        (v)->n = (count);                                                      \
        memset ((v)->at, 0, (v)->n * sizeof *(v)->at);                         \
    } while (0)

/* Give back the memory of the list V, which is empty then.  */
#define vecdrop(v)                                                             \
    (giveback ((v)->at, (v)->cap * sizeof *(v)->at), (v)->at = NULL,           \
     (v)->n = (v)->cap = 0)

typedef vec (uint32_t) nums_t;
typedef vec (char) chars_t;

/* Add SIZE bytes from FROM to B, and return where they are.  */
uint32_t addbytes (chars_t *b, const void *from, size_t size);

/* Add zeros until B has a multiple of PART bytes.  */
void addzeros (chars_t *b, uint32_t part);

/* Return addresses for the most items of SIZE bytes that a table can have.  */
void *pages (size_t size);

/* Return SIZE bytes of zeros, of which only those that are used take memory. */
void *room (size_t size);

/* Return SIZE bytes of zeros, which live as long as the process.  */
void *take (size_t size);

/* Return SIZE bytes of zeros, and take them back.  Another call can get them
   then.  */
void *lend (size_t size);
void giveback (void *at, size_t size);

/* Return N items of SIZE bytes, all zeros, and take them back.  */
void *zeros (size_t n, size_t size);
void done (void *at);

/* Return LIST with room for more items of SIZE bytes, at least WANT, and set
   CAP.  */
void *grow (void *list, uint32_t *cap, size_t size, uint32_t want);

/* A map from numbers other than 0 to numbers.  */
struct map
{
    struct slot
    {
        uint64_t key;
        uint32_t value;
    } *at;

    uint32_t n, cap;
};

typedef struct map map_t;

/* One key of two numbers.  */
#define paired(a, b) ((uint64_t)(a) << 32 | (b))

/* Return the place for the value of KEY, which is 0 if it is new.  */
uint32_t *mapat (map_t *m, uint64_t key);

/* Give back the memory of M, which is empty then.  */
void mapdrop (map_t *m);

/* Return the value of KEY, or 0.  */
uint32_t mapget (const map_t *m, uint64_t key);

/* The maps that belong to what was read, by what they find.  */
enum
{
    m_names,
    m_types,   /* By their hash.  */
    m_natives, /* Native types by name.  */
    m_methods, /* Functions of impls by type and name.  */
    m_impls,   /* Impls by trait and type.  */
    m_items,   /* By module and name.  */
    m_roots,   /* The first modules of casks.  */
    m_macros,  /* The name with a `!` of each name.  */
    m_tuples,  /* Which lengths have impls.  */
    m_insts,
    m_glues,
    m_guarded,
    m_pointed,  /* The types of functions that are values.  */
    m_through,  /* Calls through an object, */
    m_changing, /* and those that can change it.  */
    m_tables,
    m_consts,
    m_last
};

extern map_t maps[m_last];

/* A file with all that the compiler knows after it read the standard casks.
   Writing and reading go the same way through the same functions.  */
struct store
{
    bool isread;
    chars_t out, bodies;  /* What is written, and the bodies behind it.  */
    const char *at, *end; /* What still has to be read, */
    const char *first;    /* and the first body.  */

    /* Large tables begin with a page of the file, so the system can put them in
       their place without a copy.  */
    chars_t tables;    /* Those that are written.  */
    const char *pages; /* Those that are read, */
    int file;          /* the file, or -1 if it is only in memory, */
    size_t from;       /* and where they begin in it.  */

    const char *home; /* The folder that `walkpath` leaves out.  */
};

/* Write the SIZE bytes at AT, or read them.  */
void walkbytes (struct store *w, void *at, size_t size);

/* The same for a table of SIZE bytes at AT.  */
void walkpages (struct store *w, void *at, size_t size);

/* The same for a text, which can be NULL.  The one that is read stays in the
   file.  */
void walktext (struct store *w, const char **text);

/* The same for a path, which stays right if HOME has another place later.  */
void walkpath (struct store *w, const char **path);
void walkmap (struct store *w, map_t *m);

/* The same for the names.  */
void walknames (struct store *w);

#define walkone(w, x) walkbytes (w, x, sizeof *(x))
#define walktable(w, t)                                                        \
    (walkone (w, &(t)->n), walkpages (w, (t)->at, (t)->n * sizeof *(t)->at))
#define walkvec(w, v)                                                          \
    do                                                                         \
    {                                                                          \
        uint32_t n_ = (v)->n;                                                  \
                                                                               \
        walkone (w, &n_);                                                      \
                                                                               \
        if ((w)->isread)                                                       \
        {                                                                      \
            uint32_t cap_ = 0;                                                 \
                                                                               \
            (v)->at = n_ ? grow (NULL, &cap_, sizeof *(v)->at, n_) : NULL;     \
            (v)->n = n_;                                                       \
            (v)->cap = cap_;                                                   \
        }                                                                      \
                                                                               \
        walkbytes (w, (v)->at, n_ * sizeof *(v)->at);                          \
    } while (0)

/* Hashes.  */

struct key
{
    uint64_t a, b;
};

typedef struct key melokey_t; /* 128 bits, which name a file of the cache.  */

/* Return a hash of SIZE bytes that begins with SEED.  */
uint64_t hashof (const void *bytes, size_t size, uint64_t seed);

/* Add SIZE bytes, or the number N, to K.  */
void keyadd (melokey_t *k, const void *bytes, size_t size);
void keynum (melokey_t *k, uint64_t n);

/* Add TEXT, or that of the name S, to K.  */
void keytext (melokey_t *k, const char *text);
void keysym (melokey_t *k, sym_t s);

/* Names.  */

/* Give the names of word.h their numbers.  This comes before all others.  */
void namestart (void);

/* Return the number of the text of SIZE bytes, which may have zeros.  */
sym_t intern (const char *text, size_t size);
sym_t symof (const char *text);

/* Return the text of S, with a zero behind it, and its length.  */
const char *textof (sym_t s);
uint32_t lenof (sym_t s);

/* Return printed text, which lives as long as the process.  */
char *print (const char *format, ...) __attribute__ ((format (printf, 1, 2)));

/* Sources.  */

struct file
{
    const char *path;
    const char *text; /* With a zero behind it.  */
    uint32_t base;    /* The position of its first byte.  */
    uint32_t size;
    bool isextern; /* It is not of the cask that is built.  */
    nums_t lines;  /* Where each line starts in the text.  */
};

typedef struct file file_t;

extern table (file_t) files;

/* Return the number of the file at PATH, or 0 if it cannot be read.  */
uint32_t fileopen (const char *path);

/* Add the SIZE bytes of TEXT as a file that is called PATH.  */
uint32_t fileadd (const char *path, const char *text, size_t size);

/* Return what is behind the last slash of PATH.  */
const char *tailof (const char *path);

/* Return the file, the line and the column of POS.  */
const file_t *fileat (uint32_t pos, uint32_t *line, uint32_t *column);

/* Errors.  */

extern uint32_t errors, warnings;

/* Whether errors and warnings are not told.  */
extern bool istrial;

/* What is looked at, for errors that do not know their position.  */
extern uint32_t here;

/* Print an error at POS.  */
void report (uint32_t pos, const char *format, ...)
    __attribute__ ((format (printf, 2, 3)));

/* Print a warning at POS.  */
void warn (uint32_t pos, const char *format, ...)
    __attribute__ ((format (printf, 2, 3)));

/* Print more about the last error.  */
void note (uint32_t pos, const char *format, ...)
    __attribute__ ((format (printf, 2, 3)));

/* The same as report, and leave the declaration or the function.  There is at
   most one error in each, so none follows from another.  */
void fail (uint32_t pos, const char *format, ...)
    __attribute__ ((format (printf, 2, 3), noreturn));

/* Leave without a text, after an error elsewhere.  */
void leave (void) __attribute__ ((noreturn));

/* Print an error of the compiler or the system, and end.  */
void die (const char *format, ...)
    __attribute__ ((format (printf, 1, 2), noreturn));

/* Where errors leave to.  */
struct trap
{
    jmp_buf buffer;
    struct trap *before;
};

typedef struct trap trap_t;

extern __thread trap_t *traps;

/* An error that somebody tells later.  */
struct wrong
{
    uint32_t pos;
    const char *text;
};

/* Where `fail` puts an error of this thread, or NULL to print it.  */
extern __thread struct wrong *holder;

/* Return the symbol of the function NAME, or of what KIND says: a static `s`, a
   table of functions `t`, the places `p` of the checks in a function, or `x`
   for what the compiler makes.  */
char *mangled (char kind, const char *name);

/* Return what SYMBOL stands for, or NULL if it is none of Melo.  */
char *demangled (const char *symbol);

/* Run what follows, and then `untrap`.  This is false after an error.  The
   function of gcc for this is faster, but some versions make wrong code around
   it.  */
#define trapped(t) ((t)->before = traps, traps = (t), !setpoint ((t)->buffer))
#define untrap(t) (traps = (t)->before)

#ifdef __cplusplus
}
#endif

#endif /* MELO_BASE_H */

/* target.h - What programs are made for.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_TARGET_H
#define MELO_TARGET_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/* The numbers of the processors in files of ELF, which also tell them apart
   elsewhere.  */
enum
{
    em_sparc = 2,
    em_386 = 3,
    em_68k = 4,
    em_mips = 8,
    em_ppc = 20,
    em_ppc64 = 21,
    em_s390 = 22,
    em_arm = 40,
    em_sparcv9 = 43,
    em_x86_64 = 62,
    em_avr = 83,
    em_arc_compact = 93,
    em_xtensa = 94,
    em_msp430 = 105,
    em_qdsp6 = 164,
    em_aarch64 = 183,
    em_xcore = 203,
    em_riscv = 243,
    em_lanai = 244,
    em_bpf = 247,
    em_ve = 251,
    em_csky = 252,
    em_loongarch = 258
};

/* The kinds of object files.  */
enum format
{
    f_elf,
    f_coff,
    f_macho,
    f_wasm,
    f_xcoff,
    f_goff
};

/* One target, whose name is `os/arch` or `os/arch-abi`.  */
struct target
{
    const char *name, *triple; /* As Melo and as LLVM call it.  */
    const char *os, *arch, *abi;
    const char *part;           /* What of LLVM makes its code.  */
    const char *env;            /* What LLVM calls the ABI, or "".  */
    const char *cpu, *features; /* What each such processor has.  */
    const char *calls;          /* The name of its ABI for LLVM, or "".  */
    uint8_t format;
    uint8_t word;    /* The bytes of an address and of a `usize`.  */
    uint8_t atomic;  /* The most bytes of an atomic.  */
    uint8_t results; /* The registers for a result that is no float.  */
    uint16_t object; /* The number of the processor in ELF.  */
    bool isbig;      /* The first byte of a number is its largest.  */
    bool isx86, ishost;
    bool hasroot;       /* An instruction for square roots of f32 and f64.  */
    bool hassimd;       /* Registers of 16 bytes for several numbers.  */
    const char *system; /* The oldest version of it that programs run on.  */
    bool haslibc;       /* There is a library for C.  */
    bool hasthreads;    /* Threads are in a library of their own.  */
    bool ismusl, isandroid;
    bool isunix;
    bool iswindows, islinux, isfreebsd, iswasi;
    bool isbare; /* There is no system.  */
};

typedef struct target target_t;

/* The target of this build, which is this computer at first.  */
extern target_t target;

/* What else somebody can say of the machine and the program for it.  Each is
   NULL or a text.  */
struct machine
{
    const char *cpu, *tune, *with, *without;
    const char *abi, *floats, *code, *reloc, *system;
    const char *guard, *canary, *frame, *redzone, *unwind, *align, *vector;
    const char *fuse;
    const char *llvm, *triple;
    const char *stack, *script, *entry, *loader;
    const char *icf, *gc, *strip, *bind, *id, *soname, *rpath, *args;
};

extern struct machine machine;

/* The settings of `machine`.  CHOICES has all values with spaces between them,
   or is NULL if there are others.  */
struct setting
{
    const char *key, *choices, *what;
    uint16_t at; /* Where it is in `machine`.  */
};

extern const struct setting settings[];

/* Return the setting for KEY, whose end is also a NULL, or NULL.  */
const struct setting *settingfor (const char *key);

/* Return whether VALUE is good for S.  */
bool isgood (const struct setting *s, const char *value);

/* Return where the value of S in the machine M is.  */
#define valueat(m, s) ((const char **)((char *)(m) + (s)->at))

/* Return whether the setting VALUE is there, and is TEXT.  */
bool says (const char *value, const char *text);

/* Return the options for LLVM itself, with spaces between them.  */
const char *llvmoptions (void);

/* Return how many bytes a register for vectors has.  */
uint32_t vectorbytes (void);

/* Build for the target NAME, or end if there is none.  */
void settarget (const char *name);

/* Print the names of all targets.  */
void printtargets (void);

/* The most bytes that something in memory can have.  */
#define mostsize ((uint64_t)INT64_MAX >> (64 - 8 * target.word))

/* The same behind a reference.  No processor of 64 bits gives a program more
   than 56 bits of them.  */
#define mostmemory (target.word == 8 ? (uint64_t)1 << 56 : mostsize)

#ifdef __cplusplus
}
#endif

#endif /* MELO_TARGET_H */

/* tree.h - Tokens and trees.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_TREE_H
#define MELO_TREE_H

#ifdef __cplusplus
extern "C"
{
#endif

/* Tokens.  */

enum token
{
    k_end,
    k_name,
    k_int,
    k_float,
    k_text,
    k_bad,

    /* Words.  */
    k_as,
    k_break,
    k_const,
    k_continue,
    k_else,
    k_enum,
    k_extern,
    k_false,
    k_fn,
    k_for,
    k_if,
    k_impl,
    k_in,
    k_let,
    k_loop,
    k_macro,
    k_match,
    k_mod,
    k_mut,
    k_pub,
    k_return,
    k_static,
    k_struct,
    k_trait,
    k_true,
    k_type,
    k_use,
    k_where,
    k_while,
    k_yield,

    /* Signs.  */
    k_open,
    k_close,
    k_left,
    k_right,
    k_begin,
    k_finish,
    k_comma,
    k_semi,
    k_colon,
    k_path,
    k_dot,
    k_to,
    k_upto,
    k_more,
    k_arrow,
    k_then,
    k_hash,
    k_dollar,
    k_try,
    k_at,
    k_label, /* 'name, before a loop or behind `break`.  */
    k_set,

    /* Operators, in the order of enum op.  */
    k_add,
    k_sub,
    k_mul,
    k_div,
    k_rem,
    k_and,
    k_or,
    k_xor,
    k_shl,
    k_shr,
    k_eq,
    k_ne,
    k_lt,
    k_le,
    k_gt,
    k_ge,
    k_addw,
    k_subw,
    k_mulw,
    k_cmp,
    k_both,
    k_either,
    k_not,

    /* The same with "=" behind them, up to k_shr.  */
    k_setadd,
    k_setsub,
    k_setmul,
    k_setdiv,
    k_setrem,
    k_setand,
    k_setor,
    k_setxor,
    k_setshl,
    k_setshr,
    k_setaddw,
    k_setsubw,
    k_setmulw
};

struct tok
{
    uint8_t kind;
    uint32_t pos, end;
    uint32_t value;  /* The name, the text, or a place in `ints`.  */
    uint32_t suffix; /* The name of a type behind a number, or 0.  */
};

typedef struct tok tok_t;

/* The integers of the source.  */
extern table (uwide_t) ints;

/* Return the next token of the text at CURSOR, and move it.  BASE is the start
   of the text, and its position is POS.  */
tok_t lex (const char **cursor, const char *base, uint32_t pos);

/* Return where the block at TEXT ends, behind its `}`, or NULL if it does not
   end.  */
const char *skipblock (const char *text);

/* Trees.  */

enum op
{
    o_add,
    o_sub,
    o_mul,
    o_div,
    o_rem,
    o_and,
    o_or,
    o_xor,
    o_shl,
    o_shr,
    o_eq,
    o_ne,
    o_lt,
    o_le,
    o_gt,
    o_ge,
    o_addw, /* These three wrap.  */
    o_subw,
    o_mulw,
    o_cmp, /* Which of both is less, as an Ordering.  */
    o_both,
    o_either,
    o_not,
    o_neg
};

typedef enum op op_t;

/* How each operator is written.  */
extern const char *const signs[];

/* The kinds of trees, with what their fields are: a tree (n), a list of trees
   (l), a name (s), the expansion that a name comes from (m), or something else
   (_).  A tree has no memory for others.  */
#define treekinds(x)                                                             \
    x (int, "__")       /* a place in `ints`, the type behind it */            \
    x (float, "__")     /* the text, the type */                               \
    x (text, "_")       /* the text */                                         \
    x (bool, "_")       /* 0 or 1 */                                           \
    x (name, "slnm")    /* the name, arguments <>, the path before it, mark */ \
    x (un, "n")         /* op */                                               \
    x (bin, "nn")       /* op */                                               \
    x (set, "nn")       /* op 0, or an operator plus 1 */                      \
    x (ref, "n")        /* op is 1 for &mut; as a type, too */                 \
    x (deref, "n")                                                             \
    x (cast, "nn")                                                             \
    x (call, "nl")                                                             \
    x (method, "nsll")  /* object, name, arguments, arguments <> */            \
    x (field, "ns")     /* object, name */                                     \
    x (index, "nn")                                                            \
    x (try, "n")                                                               \
    x (range, "nn")     /* op is 1 with the end */                             \
    x (new, "nl")       /* path, list of init; the last one has no name for    \
                           `..x` */                                            \
    x (init, "sn")      /* name, value or pattern */                           \
    x (tuple, "l")      /* also a type and a pattern */                        \
    x (array, "l")      /* also a pattern */                                   \
    x (repeat, "nn")    /* also the type [T; N] */                             \
    x (block, "lnl_")   /* statements, last value, attributes, its end;        \
                           op is 1 with items among the statements */          \
    x (if, "nnn")                                                              \
    x (is, "nn")        /* let pattern = value, as a condition */              \
    x (while, "nns")    /* the last one is a label */                          \
    x (loop, "ns")      /* op is 1 for a block that `break` can leave */       \
    x (for, "nnns")     /* pattern, values, body, label */                     \
    x (match, "nl")                                                            \
    x (arm, "nnn")      /* pattern, condition, value */                        \
    x (break, "ns")     /* value, label */                                     \
    x (continue, "s")                                                          \
    x (return, "n")                                                            \
    x (yield, "n")      /* a value; op is 1 for all of another one */       \
    x (closure, "lnn")  /* list of let, type or 0, body */                     \
    x (macro, "nl")     /* name!(arguments) */                                 \
    x (reg, "nn")       /* in("eax") x, only in asm! */                        \
    x (quote, "n")                                                             \
    x (splice, "_")     /* the expression behind $ */                          \
    x (items, "l")      /* what is not one tree, in a macro */                 \
    x (with, "ln")      /* attributes, tree */                                 \
    x (let, "nnnn")     /* pattern, type, value, block for all others */       \
    x (any, "")         /* the pattern _; op is 1 for .. in a list */          \
    x (bind, "sn_m")    /* a pattern: name @ another one, or only the name;    \
                           op is 1 for mut */                                  \
    x (part, "nl")      /* a pattern: variant (patterns) */                    \
    x (fields, "nl")    /* a pattern: path { list of init }; op is 1 for .. */ \
    x (alt, "l")        /* a pattern: a | b */                                 \
    x (ptr, "n")        /* the type *const T, or *mut T if op is 1 */          \
    x (slice, "n")      /* the type [T] */                                     \
    x (sign, "l")       /* the type fn(A) -> B, with B at the end */           \
    x (dyn, "n")        /* the type dyn Trait, or dyn fn(A) -> B; op is 1 for  \
                           dyn mut fn(A) -> B */                               \
    x (some, "l")       /* the type of a result with these bounds: impl A */   \
    x (attr, "sl")      /* name, arguments */                                  \
    x (param, "sn_m")   /* name, type; op is 1 for mut */                      \
    x (generic, "slnn") /* name, bounds, type of a value, or in the head of an \
                           impl what always stands there */                    \
    x (member, "snl")   /* name, type, attributes; op is 1 for pub */          \
    x (where, "nl")     /* type, bounds */                                     \
    x (variant, "slnl") /* name, members, number, attributes; op is 1 with     \
                           names */                                            \
    x (late, "____")    /* the body of a function that nobody has read; it     \
                           has room for the block */                           \
                                                                               \
    /* Items, whose last field has their attributes.  */                       \
    x (fn, "sllll")     /* name, <>, parameters, [result, body, list of where];\
                           op is 1 with `...` */                               \
    x (struct, "sll_l") /* name, <>, members */                                \
    x (enum, "sll_l")   /* name, <>, variants */                               \
    x (impl, "nnlll")   /* type, trait, items, list of where */                \
    x (trait, "sllll")  /* name, <>, items, the traits that it needs */        \
    x (type, "slnnl")   /* name, <>, type, condition; in a trait, op is 1 and  \
                           the bounds are in place of <> */                    \
    x (const, "snn_l")  /* name, type, value */                                \
    x (static, "snn_l") /* op is 1 for mut */                                  \
    x (use, "ns__l")    /* path, new name */                                   \
    x (mod, "sl__l")    /* name, items */                                      \
    x (extern, "l___l")

enum tree
{
    n_none,
#define x(name, fields) n_##name,
    treekinds (x)
#undef x
};

/* A tree.  It takes 8 bytes, and 4 for each field that its kind has, and stands
   behind its parts: so a walk mostly reads what is in the cache already.  */
struct node
{
    uint8_t kind, op;
    bool ispub : 1, ismacro : 1, isconst : 1;
    uint32_t pos;
    uint32_t a, b, c;

    union
    {
        uint32_t d;
        uint32_t mark; /* Of a name: the expansion that it comes from.  */
    };

    uint32_t attrs; /* Of an item.  */
};

typedef struct node tree_t;

/* Trees are numbers of words in this table.  */
extern table (uint32_t) nodes;

#define N(n) ((tree_t *)(void *)(nodes.at + (n)))

extern table (uint32_t) lists;

#define countof(list) (lists.at[list])
#define itemof(list, i) (lists.at[(list) + 1 + (i)])

/* Run what follows for each X in LIST.  */
#define each(x, list)                                                          \
    for (uint32_t i_##x = 0, x;                                                \
         i_##x < countof (list) && (x = itemof (list, i_##x), (void)x, true);  \
         i_##x++)

/* Return a list of N numbers.  */
list_t listof (const uint32_t *at, uint32_t n);

/* Add a tree and return its number.  */
node_t addnode (uint8_t kind, uint8_t op, uint32_t pos, uint32_t a, uint32_t b,
                uint32_t c, uint32_t d);

/* Return the items of file number F.  ATTRS gets its inner attributes.  */
list_t parse (uint32_t f, list_t *attrs, bool islate);

/* Read the block N, the body of a function, if nobody has done so.  A program
   needs few functions of its casks, so `parse` skips all bodies with ISLATE. */
void readlate (node_t n);

/* A name in a quotation that is `$x`: the tree of the expression x.  */
#define isspliced(s) ((s) >> 31)
#define splicedname(n) ((n) | 1u << 31)

/* Return the name that N is, which can have <> but no path, or 0.  */
sym_t identof (node_t n);

/* Return whether IS holds for a tree right below N, where DATA is for it.  */
bool anypart (node_t n, bool (*is) (node_t, void *), void *data);

/* Return a copy of N for expansion MARK.  Each $x becomes a copy of the tree
   that SPLICE returns for the expression x.  */
node_t copytree (node_t n, uint32_t mark, node_t (*splice) (node_t, void *),
                 void *data);

/* Return the trees that N is made of, if it is not one, or only N.  */
list_t partsoftree (node_t n);

/* Return whether N is a name alone, without <> and a path before it.  */
bool isident (node_t n);

/* Return a list with the parts of A, and then those of B.  */
list_t concat (list_t a, list_t b);

/* Return whether N is `_`.  */
bool iswild (node_t n);

#ifdef __cplusplus
}
#endif

#endif /* MELO_TREE_H */

/* type.h - Types and their layout.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_TYPE_H
#define MELO_TYPE_H

#ifdef __cplusplus
extern "C"
{
#endif

/* Features and capabilities, which are bits of one set.  */

#define featurelist(x)                                                         \
    x (f16) x (f80) x (f128) x (macro) x (float) x (generic) x (mem) x (ffi)   \
        x (asm)

enum feature
{
#define x(name) i_##name,
    featurelist (x)
#undef x
        numfeatures
};

#define bit(i) (1u << (i))
#define f_unsafe (bit (i_mem) | bit (i_ffi) | bit (i_asm))
#define f_all (bit (numfeatures) - 1)
#define f_default (f_all & ~(bit (i_f16) | bit (i_f80) | bit (i_f128)))

/* What a scope may use, and what no scope inside it can turn on again.  */
struct feats
{
    uint16_t on, locked;
    bool isquiet; /* No warnings about what nobody uses.  */
};

typedef struct feats feats_t;

/* Types.  */

enum kind
{
    t_none,
    t_never,
    t_bool,
    t_int,
    t_float,
    t_tree, /* Expr, which only exists while the compiler runs.  */
    t_ref,
    t_ptr,
    t_fn, /* A function: ARGS has its parameters and its result.  */
    t_array,
    t_slice,
    t_str,
    t_dyn, /* Any type with the trait DECL<ARGS>, or like the function OF.  */
    t_tuple,
    t_gen,     /* What function VALUE makes, which gives an OF.  */
    t_closure, /* ARGS has its parts, VALUE its number and OF its name.  */
    t_struct,
    t_enum,
    t_refine,
    t_value, /* A number as an argument in <>.  */
    t_later  /* One that a later use tells.  */
};

/* Values of these have no known size, so they are behind a reference.  */
#define isunsized(kind) ((kind) >= t_slice && (kind) <= t_dyn)

/* A type takes one line of the cache.  */
struct type
{
    uint8_t kind;
    uint8_t state; /* Of the layout: 0 unknown, 1 in work, 2 known, 3 for
                      a closure whose parts are not known yet.  */
    uint8_t bits;
    uint8_t borrows; /* Of `borrowing`: 0 unknown, 1 no, 2 yes.  */
    uint8_t keeps;   /* The same of `keepsown`.  */
    uint8_t depth;   /* How many types are around the innermost one in it.  */

    bool ismut : 1;     /* For references and pointers.  */
    bool isopen : 1;    /* It stands for the integer type OF.  */
    bool issigned : 1;  /* For integers, and for values.  */
    bool iscopy : 1;    /* From here on, the layout.  */
    bool isdrop : 1;    /* Something happens at its end.  */
    bool hasref : 1;    /* It has a reference somewhere in it.  */
    bool hasatomic : 1; /* It has an atomic somewhere in it.  */
    bool haslink : 1;   /* It has a reference or a function in it.  */
    bool ispacked : 1;  /* Its fields have no gaps, and any address.  */
    bool isown : 1;     /* It has a function `drop` of its own.  */

    uint16_t feats; /* The features that it needs.  */
    uint16_t align;
    type_t of; /* The element, or what a reference points to.  */
    uint64_t size;
    uint64_t hash; /* The same in all runs.  */

    union
    {
        /* The length of an array, or a value.  For a refinement, the number of
           its limits, or 0.  */
        uint64_t value;

        /* Of an enum.  */
        struct
        {
            list_t numbers; /* Of the variants, as `tag` tells them.  */
            uint32_t tagat; /* Where the number of a variant is.  */
        };
    };

    uint32_t niche; /* Of an enum: its place in `niches`, or 0.  */
    decl_t decl;
    list_t args;   /* Arguments in <>, or the parts of a tuple.  */
    list_t fields; /* Types: of the fields, or of the parts of variants.  */
    list_t places; /* Their offsets.  */
};

typedef struct type typeinfo_t;

extern table (typeinfo_t) types;

#define T(t) (types.at + (t))

/* Types with fixed numbers.  */
enum
{
    ty_never = 1,
    ty_unit,
    ty_bool,
    ty_tree,
    ty_str,
    ty_u8,
    ty_u16,
    ty_u32,
    ty_u64,
    ty_u128,
    ty_usize,
    ty_i8,
    ty_i16,
    ty_i32,
    ty_i64,
    ty_i128,
    ty_isize,
    ty_f16,
    ty_f32,
    ty_f64,
    ty_f80,
    ty_f128,
    ty_last = ty_f128
};

/* Make all tables, and the native types.  This comes before all else.  */
void startall (void);

/* Give `usize` and `isize` the size of an address of the target.  */
void sizewords (void);

/* Return a list of the types of the parts of T, a struct or an enum, whose
   declaration has them.  For an enum these are tuples.  */
list_t partsof (type_t t);

/* Return the numbers of the variants of the enum T.  */
list_t numbersof (type_t t);

/* Return the type that carries the number of the variants of T.  */
type_t tagof (type_t t);

/* An enum without a tag: its variant BIG has a field that never is one of COUNT
   values from FIRST on, and these stand for the other variants.  The field is
   an AS at the place `tagat` of the enum.  */
struct niche
{
    type_t as;
    uint32_t big;
    uint64_t first, count;
};

typedef struct niche niche_t;

extern table (niche_t) niches;

/* Return the number of the variant that the T at FROM has.  */
uint32_t readtag (type_t t, const char *from);

/* Return the size of what tells the variant of a T.  */
uint32_t tagsize (type_t t);

/* Set IS to the tag of variant V of the enum T.  Return false if it has none,
   as its own field says it.  */
bool tagfor (type_t t, uint32_t v, uint64_t *is);

/* Return whether the eight bytes at AT in a T are a pointer.  */
bool haspointerat (type_t t, uint64_t at);

/* Turn the bytes of each number in the T at AT around, for a target where the
   largest comes first.  Addresses stay as they are.  */
void turn (type_t t, char *at);

/* Return the type with these parts.  */
type_t typeref (type_t to, bool ismut);
type_t typeptr (type_t to, bool ismut);
type_t typearray (type_t of, uint64_t n);

/* Return how many numbers a T has, an array of them or of such arrays, and set
   OF to their type.  Return 0 if it is none, or too long for `s_lanes`.  */
#define mostlanes 128
uint32_t lanesof (type_t t, type_t *of);
type_t typeslice (type_t of);
type_t typetuple (list_t parts);
type_t typevalue (uint64_t value, type_t of);

/* Return `gen<OF>`, that of generator number I, or 0 if any is meant.  NAME
   says all of it.  */
type_t typegen (type_t of, uint32_t i, const char *name);
type_t typefn (list_t sign);
type_t typedyn (decl_t trait, list_t args);

/* Return the type of all that can be called like the type SIGN, a fn(...).
   With ISMUT, a call can change it.  */
type_t typecall (type_t sign, bool ismut);
type_t typenamed (uint8_t kind, decl_t d, list_t args);

/* Return a type for closure number I with PARTS in it.  It is OLD if this is
   not 0 and has the same parts.  */
type_t typefun (sym_t name, uint32_t i, list_t parts, type_t old);

/* Return the native type called NAME, or 0.  */
type_t typeby (sym_t name);

/* Return T with its layout, which `newlayout` finds the first time.  */
typeinfo_t *newlayout (type_t t);

static inline typeinfo_t *
layout (type_t t)
{
    return __atomic_load_n (&T (t)->state, __ATOMIC_ACQUIRE) == 2
               ? T (t)
               : newlayout (t);
}

/* Set LOW and HIGH to the numbers that a T, an integer type, can have, as far
   as its conditions compare it with numbers.  */
void limitsof (type_t t, wide_t *low, wide_t *high);
void walklimits (struct store *w);

/* Return whether a T can have references in it, or behind pointers in it.  */
bool borrowing (type_t t);

/* Return whether whoever has a T can store a value that borrows behind it.  */
bool canstore (type_t t);

/* Return whether something that a T refers to can have references in it.  */
bool borrowsdeep (type_t t);

/* Return whether a reference in a T can be one to a part of this T.  */
bool keepsown (type_t t);

/* Return the type below refinements, which `newbase` looks for.  */
type_t newbase (type_t t);

static inline type_t
baseof (type_t t)
{
    return T (t)->isopen || T (t)->kind == t_refine ? newbase (t) : t;
}

/* Return the type of a number that nobody gave one.  It stands for an integer
   type that its first use tells: SETTYPE sets it, REAL returns it, or T itself
   if it is not known, and FIXED makes it an i32 in this case.  */
type_t typeopen (void);

/* Return a new type that a later use tells.  */
type_t typelater (void);
void settype (type_t t, type_t to);
type_t real (type_t t);
type_t fixed (type_t t);

/* The same, but in a trial, a number without a type waits for more uses.  */
type_t kept (type_t t);

/* Return the text of T for errors and names.  */
const char *typetext (type_t t);

/* Return whether values of T are kept in registers, and whether they are a
   pointer with a length.  */
bool isscalar (type_t t);
bool isfat (type_t t);

/* Return the smallest and the largest value of an integer type.  U128 has a
   largest value that does not fit, so this returns that of i128 for it.  */
wide_t typemin (type_t t);
wide_t typemax (type_t t);

/* Return V as a value of the integer type T, without the bits above it.  */
uwide_t wrap (type_t t, uwide_t v);

#ifdef __cplusplus
}
#endif

#endif /* MELO_TYPE_H */

/* item.h - Modules, declarations, features and attributes.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_ITEM_H
#define MELO_ITEM_H

/* native.h - The functions that every program has: `__size`, `__clz`.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   They do what no function can, or what a processor does in one instruction.
   Each has a number, its attributes, and how it is written in Melo; `nativeadd`
   reads these texts as any other file.  gen/native.c makes MIR of them.  */

#ifndef MELO_NATIVE_H
#define MELO_NATIVE_H

/* What stands before those that only unsafe code can call.  */
#define q_mem "#[unsafe(mem)] "

/* clang-format off */
#define natives(x)                                                             \
    /* Types and memory.  */                                                   \
    x (size, "", "__size<T>() -> usize")                                       \
    x (align, "", "__align<T>() -> usize")                                     \
    x (size_val, "", "__size_val<T>(x: &T) -> usize")                          \
    x (align_val, "", "__align_val<T>(x: &T) -> usize")                        \
    x (plain, "", "__plain<T>() -> u32")                                       \
    x (needs_drop, "", "__needs_drop<T>() -> bool")                            \
    x (type_name, "", "__type_name<T>() -> &str")                              \
    x (type_id, "", "__type_id<T>() -> u64")                                   \
    x (tag, "", "__tag<T>(x: &T) -> u32")                                      \
    x (bits, "", "__bits<U, T>(x: T) -> U")                                    \
    x (unset, q_mem, "__unset<T>() -> T")                                      \
    x (slice, q_mem, "__slice<T>(at: *const T, n: usize) -> &[T]")             \
    x (slice_mut, q_mem, "__slice_mut<T>(at: *mut T, n: usize) -> &mut [T]")   \
    x (text, q_mem, "__text(bytes: &[u8]) -> &str")                            \
    x (drop, q_mem, "__drop<T>(at: *mut T)")                                   \
    x (copy, q_mem, "__copy<T>(from: *const T, to: *mut T, n: usize)")         \
    x (fill, q_mem, "__fill(at: *mut u8, byte: u8, n: usize)")                 \
    x (compare, q_mem,                                                         \
       "__compare(a: *const u8, b: *const u8, n: usize) -> i32")               \
    x (peek, q_mem, "__peek<T>(at: *const T) -> T")                            \
    x (poke, q_mem, "__poke<T>(at: *mut T, x: T)")                             \
    /* What the program and the processor do.  */                              \
    x (assume, q_mem, "__assume(c: bool)")                                     \
    x (unreachable, q_mem, "__unreachable() -> never")                         \
    x (trap, "", "__trap() -> never")                                          \
    x (prefetch, "", "__prefetch<T>(at: *const T)")                            \
    x (pause, "", "__pause()")                                                 \
    x (cycles, "", "__cycles() -> u64")                                        \
    x (break, "", "__break()")                                                 \
    x (caller, "", "__caller() -> usize")                                      \
    x (frame, "", "__frame() -> usize")                                        \
    /* Where this is in the source.  */                                        \
    x (file, "", "__file() -> &str")                                           \
    x (line, "", "__line() -> u32")                                            \
    x (column, "", "__column() -> u32")                                        \
    /* Memory that several threads change.  HOW is the order, from 0 for       \
       relaxed to 4 for one order of all, as `Sync` in core has them.  */      \
    x (load, q_mem, "__load<T>(at: &T, how: u32) -> T")                        \
    x (store, q_mem, "__store<T>(at: &T, x: T, how: u32)")                     \
    x (swap, q_mem, "__swap<T>(at: &T, x: T, how: u32) -> T")                  \
    x (add_at, q_mem, "__add_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (sub_at, q_mem, "__sub_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (and_at, q_mem, "__and_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (or_at, q_mem, "__or_at<T>(at: &T, x: T, how: u32) -> T")                \
    x (xor_at, q_mem, "__xor_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (min_at, q_mem, "__min_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (max_at, q_mem, "__max_at<T>(at: &T, x: T, how: u32) -> T")              \
    x (cas, q_mem, "__cas<T>(at: &T, old: T, new: T, how: u32) -> T")          \
    x (fence, "", "__fence(how: u32)")                                         \
    /* The bits of integers.  */                                               \
    x (clz, "", "__clz<T>(x: T) -> u32")                                       \
    x (ctz, "", "__ctz<T>(x: T) -> u32")                                       \
    x (popcnt, "", "__popcnt<T>(x: T) -> u32")                                 \
    x (bswap, "", "__bswap<T>(x: T) -> T")                                     \
    x (bitrev, "", "__bitrev<T>(x: T) -> T")                                   \
    x (rotl, "", "__rotl<T>(x: T, n: T) -> T")                                 \
    x (rotr, "", "__rotr<T>(x: T, n: T) -> T")                                 \
    x (pext, "", "__pext<T>(x: T, mask: T) -> T")                              \
    x (pdep, "", "__pdep<T>(x: T, mask: T) -> T")                              \
    x (clmul, "", "__clmul<T>(a: T, b: T) -> T")                               \
    x (mul_high, "", "__mul_high<T>(a: T, b: T) -> T")                         \
    /* Integers.  The first three say if it does not fit.  */                  \
    x (add_over, "", "__add_over<T>(a: T, b: T) -> (T, bool)")                 \
    x (sub_over, "", "__sub_over<T>(a: T, b: T) -> (T, bool)")                 \
    x (mul_over, "", "__mul_over<T>(a: T, b: T) -> (T, bool)")                 \
    x (add_sat, "", "__add_sat<T>(a: T, b: T) -> T")                           \
    x (sub_sat, "", "__sub_sat<T>(a: T, b: T) -> T")                           \
    x (mul_sat, "", "__mul_sat<T>(a: T, b: T) -> T")                           \
    x (shl_sat, "", "__shl_sat<T>(x: T, n: T) -> T")                           \
    x (min, "", "__min<T>(a: T, b: T) -> T")                                   \
    x (max, "", "__max<T>(a: T, b: T) -> T")                                   \
    /* Floats, and `abs` for integers with a sign, too.  */                    \
    x (abs, "", "__abs<T>(x: T) -> T")                                         \
    x (sign, "", "__sign<T>(x: T, sign: T) -> T")                              \
    x (sqrt, "", "__sqrt<T>(x: T) -> T")                                       \
    x (floor, "", "__floor<T>(x: T) -> T")                                     \
    x (ceil, "", "__ceil<T>(x: T) -> T")                                       \
    x (trunc, "", "__trunc<T>(x: T) -> T")                                     \
    x (round, "", "__round<T>(x: T) -> T")                                     \
    x (even, "", "__even<T>(x: T) -> T")                                       \
    /* Which way an `if` goes nearly always.  */                               \
    x (likely, "", "__likely(c: bool) -> bool")                                \
    x (unlikely, "", "__unlikely(c: bool) -> bool")                            \
    /* Arrays of up to 128 numbers, which LLVM computes with at once.  Many    \
       of the functions above take them, too.  The first 16 are in the order   \
       of the operators.  */                                                   \
    x (add, "", "__add<T>(a: T, b: T) -> T")                                   \
    x (sub, "", "__sub<T>(a: T, b: T) -> T")                                   \
    x (mul, "", "__mul<T>(a: T, b: T) -> T")                                   \
    x (div, "", "__div<T>(a: T, b: T) -> T")                                   \
    x (rem, "", "__rem<T>(a: T, b: T) -> T")                                   \
    x (and, "", "__and<T>(a: T, b: T) -> T")                                   \
    x (or, "", "__or<T>(a: T, b: T) -> T")                                     \
    x (xor, "", "__xor<T>(a: T, b: T) -> T")                                   \
    x (shl, "", "__shl<T>(a: T, n: u32) -> T")                                 \
    x (shr, "", "__shr<T>(a: T, n: u32) -> T")                                 \
    x (eq, "", "__eq<M, T>(a: T, b: T) -> M")                                  \
    x (ne, "", "__ne<M, T>(a: T, b: T) -> M")                                  \
    x (lt, "", "__lt<M, T>(a: T, b: T) -> M")                                  \
    x (le, "", "__le<M, T>(a: T, b: T) -> M")                                  \
    x (gt, "", "__gt<M, T>(a: T, b: T) -> M")                                  \
    x (ge, "", "__ge<M, T>(a: T, b: T) -> M")                                  \
    x (add_wrap, "", "__add_wrap<T>(a: T, b: T) -> T")                         \
    x (sub_wrap, "", "__sub_wrap<T>(a: T, b: T) -> T")                         \
    x (mul_wrap, "", "__mul_wrap<T>(a: T, b: T) -> T")                         \
    x (neg, "", "__neg<T>(x: T) -> T")                                         \
    x (not, "", "__not<T>(x: T) -> T")                                         \
    x (cast, "", "__cast<U, T>(x: T) -> U")                                    \
    x (pick, "", "__pick<M, T>(m: M, a: T, b: T) -> T")                        \
    x (shuffle, "", "__shuffle<U, T, I>(x: T, at: I) -> U")                    \
    /* One number of all.  Floats are added in pairs.  */                      \
    x (sum, "", "__sum<U, T>(x: T) -> U")                                      \
    x (product, "", "__product<U, T>(x: T) -> U")                              \
    x (least, "", "__least<U, T>(x: T) -> U")                                  \
    x (most, "", "__most<U, T>(x: T) -> U")                                    \
    x (mask, "", "__mask<U, T>(x: T) -> U")                                    \
    /* How many T a register of the processor holds.  */                       \
    x (lanes, "", "__lanes<T>() -> usize")
/* clang-format on */

/* Their numbers.  Those from `clz` on are computations of a number.  */
enum native
{
    q_none,
#define onenative(name, attrs, text) q_##name,
    natives (onenative)
#undef onenative
};

#endif /* MELO_NATIVE_H */

#ifdef __cplusplus
extern "C"
{
#endif

/* Declarations.  */

struct decl
{
    /* What only one kind of declarations has.  */
    union
    {
        decl_t target;      /* What a use stands for.  */
        const char *folder; /* Of a module: where the modules in it are.  */
        map_t numbers;      /* The members of a struct or enum, plus 1.  */

        /* Of a constant or a static.  */
        struct
        {
            type_t type;
            uint32_t blob; /* Its value.  */
        };
    };

    uint8_t kind;   /* That of the tree.  */
    uint8_t state;  /* Of a constant: 0 unknown, 1 in work, 2 known.  */
    uint8_t native; /* The function of the compiler that it is, or 0.  */

    bool ispub : 1;
    bool isextern : 1;
    bool isnamed : 1;  /* Something uses it.  */
    bool ismany : 1;   /* Of a function: its impl is for many types.  */
    bool ischoice : 1; /* The same: for one choice of what is in <>.  */
    bool isblock : 1; /* Of a module: a block, which sees what is around it.  */
    bool isfolder : 1; /* Of a module: it has a folder with more of them.  */
    bool iscopy : 1;   /* Of a type: it is copied, and not moved.  */

    /* How many of the GENERICS belong to the impl: the names of its type, and
       then those of its trait if the body is there.  */
    uint16_t nimpl;
    uint16_t nhead; /* How many are the names of the type.  */
    feats_t feats;
    sym_t name;
    node_t node;
    decl_t mod;  /* The module, or 0 for a root.  */
    node_t impl; /* The impl around a function, or 0, and its module.  A
                    function that comes from the trait has another MOD.  */
    decl_t home;
    list_t attrs;
    list_t generics; /* Trees of what is in <>, first that of the impl.  */
    decl_t of;       /* The declaration of the impl.  */
    decl_t next;     /* The same in an impl of this trait with other <>, or for
                        another choice of the type.  `nextfor` tells which one
                        is for a type.  */
    list_t choice;   /* Of an impl: its types in <>, with 0 for new names.  */
    decl_t trait;    /* Of a function: the trait that its impl is for.  */
    uint32_t from;   /* The call of a macro that made it, or 0.  */
    uint64_t hash;   /* Of its path, or 0.  */
};

typedef struct decl declinfo_t;

extern table (declinfo_t) decls;

#define D(d) (decls.at + (d))

/* Read the program whose first file is PATH.  Folders of dependencies are
   added with `rootadd` before, with the names of files that are only read when
   something names them, or NULL.  Return the first module, whose paths begin
   with NAME if this is not NULL.  With ISALL, all files beside it belong to it.
 */
decl_t load (const char *path, const char *name, feats_t feats, bool isall);
void rootadd (sym_t name, const char *folder, feats_t feats,
              const nums_t *late);

/* The first module of `core`, or 0 without one.  Its names need no `use`.  */
extern decl_t coremod, stdmod;
void coreadd (const char *folder, feats_t feats, const nums_t *late);

/* The same for `std`, whose names all but `core` see.  */
void stdadd (const char *folder, feats_t feats, const nums_t *late);

/* Read the functions of the compiler.  This is the first file.  */
void nativeadd (feats_t feats);

/* Return what NAME is in MOD without a `use`, or 0.  */
decl_t ambient (sym_t name, decl_t mod);

/* Add the standard cask NAME with `rootadd` when a path names it, and return
   whether there is one.  */
extern bool (*addstd) (sym_t name);

/* Let the program itself be the cask NAME, `core` or `std`, as it is when
   somebody works on that.  */
void basehere (sym_t name);

/* Return whether the static D can change at any time, and is used through a
   pointer: with `mut`, or as one of another language.  */
bool isvariable (decl_t d);

/* Return whether D is in `core`.  */
bool iscore (decl_t d);

/* What the compiler uses for something.  The operators have the numbers of
   `enum op`: `!=` uses `==`, and those for an order use `<=>`.  */
enum role
{
    r_assign = o_neg + 1,           /* `a += b`, and then up to `a >>= b`.  */
    r_index = r_assign + o_shr + 1, /* a[i], and one that changes.  */
    r_change,
    r_deref, /* *x, and one that changes.  */
    r_deref_mut,
    r_next, /* The values of a loop.  */
    r_from, /* What `?` makes of an error of another type.  */
    r_drop,
    r_copy,
    r_send,  /* What another thread can have.  */
    r_range, /* What `a..b` is as a value.  */
    r_tuple, /* A macro that makes the impls for tuples.  */
    r_panic, /* The function that ends the program.  */
    r_alloc, /* What an allocator can do, and the one of the program.  */
    r_global,
    r_rem,  /* The function for `%` of two floats.  */
    r_args, /* The static that gets the arguments of the program.  */
    r_count
};

/* Let the compiler use D for what its attributes say.  */
void addroles (decl_t d);

/* Return the declaration for R, or 0.  NEEDROLE fails if there is none.  */
decl_t roleof (uint8_t r);
decl_t needrole (uint8_t r, uint32_t pos);

/* Return the name of the function in the trait for R, or 0.  */
sym_t rolename (uint8_t r);

/* Return the function that the trait for R gives a T, or 0.  */
decl_t methodfor (type_t t, uint8_t r);

/* Return the type of `a <=> b`.  */
type_t ordering (uint32_t pos);

/* Return the enum with a variant NAME that MOD can use without a path, or 0.
 */
decl_t bareof (sym_t name, decl_t mod);

/* Write or read what the files of modules and roles keep.  */
void walkmods (struct store *w);

/* Read the files of the cask D that wait until something names them.  */
void loadlate (decl_t d);

void walkroles (struct store *w);

/* Let paths begin with NAME for the first module D.  */
void rootname (const char *name, decl_t d);

/* Return whether D belongs to the program, and not to a cask that it needs.  */
bool isours (decl_t d);

/* The files that were read or looked for, to know when to build again.  */
extern vec (const char *) probes;

/* What names mean in a declaration: its module, the type Self, and the
   arguments for the names in <>.  Those not known yet are 0.  */
struct env
{
    decl_t mod;
    type_t self;
    list_t names, args; /* The trees of the names, and their types.  */
    feats_t feats;
    decl_t of; /* The impl that this is in, or 0.  */
};

typedef struct env env_t;

/* Return the environment of D for these arguments, and that of the items of
   TRAIT<ARGS> for the type SELF.  */
env_t envof (decl_t d, type_t self, list_t args);
env_t traitenv (decl_t trait, type_t self, list_t args);

/* Return the type that the tree N describes.  */
type_t resolve (node_t n, const env_t *e);

/* Return what the path N names, or 0.  REST gets a name that is left, as that
   of a variant or of an associated function, and OWNER the path before it.  */
decl_t pathof (node_t n, const env_t *e, sym_t *rest, node_t *owner);

/* Return the item of the kind KIND that all of the path N names, or 0.
   NEEDTRAIT fails if it is no trait.  */
decl_t itemat (node_t n, const env_t *e, uint8_t kind);
decl_t needtrait (node_t n, const env_t *e);

/* Return which kind of trees the type N names: 1 for Expr, 2 for Type, 3 for
   Item, 4 for Items, or 0.  */
int treekind (node_t n);

/* Return the macro that the path N names in the module MOD, or 0.  */
decl_t macroof (node_t n, decl_t mod);

/* Return the arguments ARGS for the macro D, as the trees that it wants.  The
   first is of the kind FIRST if this is not 0, and the result of the kind
   RESULT: these numbers are those of `treekind`.  */
list_t checkmacro (decl_t d, list_t args, uint32_t pos, int first, int result);

/* Return the value of N, which has the integer type T.  */
uint64_t numberof (node_t n, type_t t, const env_t *e);

/* Return the position of D, or 0.  */
uint32_t posof (decl_t d);

/* Return the name of part I of T: a field, or a variant.  With V, it is a value
   of variant V.  */
const char *partname (type_t t, int v, uint32_t i);

/* Return the last part of the path NAME, which can have arguments in <>.  */
const char *lastname (const char *name);

/* Return the name of D with its modules.  */
const char *declpath (decl_t d);

/* Return a hash of it, which each declaration only makes once.  */
uint64_t pathhash (decl_t d);

/* Check the declaration D, apart from the bodies of functions.  */
void checkdecl (decl_t d);

/* Return the declaration called NAME in MOD, or 0.  */
decl_t lookup (decl_t mod, sym_t name);

/* Return the module for the items in the block N, which is in the function
   called NAME of the module MOD.  The call FROM of a macro made it, or 0.  */
decl_t blockof (node_t n, decl_t mod, sym_t name, feats_t feats, uint32_t from);

/* Return the declaration for one more name behind D, seen from module FROM.  */
decl_t member (decl_t d, sym_t name, decl_t from, uint32_t pos);

/* Return the function NAME for objects of type T, or 0.  */
decl_t methodof (type_t t, sym_t name);

/* The same for a function, a type or a constant.  */
decl_t memberin (type_t t, sym_t name);

/* Return the function NAME that T has from TRAIT with the arguments ARGS, or
   0.  */
decl_t methodin (type_t t, decl_t trait, list_t args, sym_t name);

/* Return the arguments in <> that the type T tells for what D, a declaration in
   an impl, has from this.  */
list_t implargs (decl_t d, type_t t);

/* Return the arguments that the impl of D has for its trait.  */
list_t traitargs (decl_t d, type_t t);

/* Return the one behind D in its list that is for a T, or 0.  */
decl_t nextfor (decl_t d, type_t t);

/* Return the types in <> of the type that the impl of D is for, with 0 for
   those that are names.  */
list_t choiceof (decl_t d);

/* Return the type that the impl of D is for, or 0 if it is for several.  */
type_t selfof (decl_t d);

/* Fail if another impl for the same types has what D is.  */
void checkalone (decl_t d);

/* Return the argument N for the parameter G in <>.  */
type_t argfor (node_t n, node_t g, const env_t *e);

/* Return D, a type or a constant that T has.  If several impls of its trait
   have one, it is that of the impl E is in, or that a bound in E tells for the
   tree N of T.  */
decl_t meantby (decl_t d, type_t t, const env_t *e, uint32_t pos);

/* Return the type that D, a type in an impl, is for the type T.  */
type_t membertype (decl_t d, type_t t);

/* Return the number of the last one of NAMES, which are parameters in <>, that
   is called NAME, or -1.  */
int nameat (list_t names, sym_t name);

/* Return whether N, a tree or 0, has the type Self somewhere.  DATA is not
   used.  */
bool hasself (node_t n, void *data);

/* Return the one of D, functions of the same trait for the T, that a bound of a
   parameter says, as with `T: Into<u32>`, or 0.  */
decl_t implgiven (decl_t d, type_t t, const env_t *e);

/* Return the types of the arguments that the bound B gives its trait, as E
   knows them.  */
list_t boundargs (node_t b, decl_t trait, const env_t *e);

/* Return why a T does not fit the bound B, whose names are those of E, or
   NULL.  */
const char *misfit (type_t t, node_t b, const env_t *e);

/* Fail at POS if it does not fit.  */
void needsfit (type_t t, node_t b, const env_t *e, uint32_t pos);

/* Return the function NAME that the reference T has as all types that are
   copied, or 0.  What it refers to comes before that.  */
decl_t copymethod (type_t t, sym_t name);

/* Return the function `drop` that an impl of Drop gives T, or 0.  */
decl_t dropof (type_t t);

/* Return the number of the member or variant NAME of D, or -1.  */
int memberof (decl_t d, sym_t name);

/* Return whether code in FROM sees the private parts of module MOD.  */
bool sees (decl_t from, decl_t mod);

/* Fail at POS unless ARGS fit the names in <> of D.  */
void checkargs (decl_t d, list_t args, uint32_t pos);

/* Return whether T is a function that can stand for AS, a type fn(...).  */
bool iscallable (type_t t, type_t as);

/* Return the first type in T that no other thread can have, or 0.  A type is
   fine if all that is in it is, or if an impl promises that it is with all
   types in its <>.  Pointers and objects are not, but atomics are.  */
type_t unsent (type_t t);

/* Return why no other thread can have a T, or NULL if one can.  */
const char *notsent (type_t t);

/* Return whether T has an impl of TRAIT with the arguments ARGS, or with any if
   this is 0.  */
bool implements (type_t t, decl_t trait, list_t args);

/* Check the impl D: all that its trait needs of the type is there.  */
void checkneeds (decl_t d);

/* Return what a loop over a T gives, or 0 if there is none.  */
type_t givenby (type_t t);

/* Return whether the bound B is that of what a loop can go through:
   `Iter<T>`.  */
bool isloopbound (node_t b, const env_t *e);

/* Fail if there is an attribute in ATTRS that has no meaning for the tree N, or
   for a file if this is 0.  */
void checkattrs (list_t attrs, node_t n);

/* Return the text or the name that is argument I of the attribute A, or NULL.
   ATTRTEXT is for the first one of the attribute NAME.  */
const char *attrarg (node_t a, uint32_t i);
const char *attrtext (list_t attrs, sym_t name);

/* Return the number that the attribute A has, a power of two up to MOST, or 0
   if it has none.  */
uint32_t attrnumber (node_t a, uint32_t most);

/* Remember that the code at POS uses D, and warn if it should not.  */
void mention (decl_t d, uint32_t pos);

/* Tell that nobody uses the WHAT called NAME.  */
void unused (feats_t f, uint32_t pos, const char *what, const char *name);

/* Return whether a generic function asks any type for what it has as NAME, as
   gen/once.c found out.  */
bool iswanted (sym_t name);

/* Tell which macro made D, after an error in it.  */
void tellmacro (decl_t d);

/* Return the attribute NAME of a list, or 0.  */
node_t attrof (list_t attrs, sym_t name);

/* Return what `inline` in ATTRS says.  */
uint8_t inliningof (list_t attrs);

/* Return F after the attributes enable, disable and forbid in ATTRS.  */
feats_t scoped (feats_t f, list_t attrs);

/* Return the set of features or capabilities that the arguments of A name.  */
uint32_t featset (node_t a);

/* Fail at POS unless F allows all of WANT.  */
void needs (feats_t f, uint32_t want, uint32_t pos);

/* The names of features.  */
extern const char *const featnames[numfeatures];

#ifdef __cplusplus
}
#endif

/* What only the files that find items use.  */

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

#endif /* MELO_ITEM_H */

/* mir.h - Functions as blocks of statements, and functions with known types.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_MIR_H
#define MELO_MIR_H

#ifdef __cplusplus
extern "C"
{
#endif

/* MIR.  */

/* An operand: nothing, a place that is read, a place that is given away, or a
   constant.  The kind is in the two upper bits.  */
typedef uint32_t opnd_t;

enum
{
    v_none,
    v_copy,
    v_move,
    v_const
};

#define opnd(kind, i) ((uint32_t)(kind) << 30 | (i))
#define kindof(o) ((o) >> 30)
#define indexof(o) ((o) & 0x3fffffff)

enum projkind
{
    p_deref,
    p_field,  /* Field number A.  */
    p_index,  /* The element whose number is in local A.  */
    p_variant /* The parts of variant A.  */
};

struct proj
{
    uint32_t kind, a;
};

typedef struct proj proj_t;

/* A place in memory: a local, and steps from there.  */
struct place
{
    uint32_t local;
    type_t type;
    uint32_t first, n; /* Its steps.  */
};

typedef struct place place_t;

/* A constant: a number, a text, or bytes.  */
struct constant
{
    uwide_t bits;
    type_t type;
    uint32_t a; /* The text or the bytes.  */
    uint8_t kind;
    bool isfar; /* It came from another function.  */
};

typedef struct constant constant_t;

enum
{
    c_bits,
    c_text, /* A &str.  */
    c_blob,
    c_static, /* The address of a static.  */
    c_fn,     /* The function A.  */
    c_table,  /* The address of the table A.  */
    c_at,     /* The address of the bytes A.  */
    c_asm     /* The instructions A.  */
};

struct local
{
    type_t type;
    sym_t name;
    uint32_t pos;
    node_t list; /* Of an index in a pattern: this, whose indices differ.  */
    bool ismut, isparam;
    bool isread;     /* The program names it somewhere.  */
    bool isborrowed; /* Something has its address.  */
    bool isapart;    /* It is moved in parts, so nobody drops it.  */
    bool islate;     /* It gets its first value after its declaration.  */
    bool isalias;    /* Its name stands for what it refers to.  */
    bool isvalue;    /* After `ssa`: it is set once and has no address.  */
};

typedef struct local local_t;

enum stmtkind
{
    s_none,
    s_use,     /* DST = A */
    s_bin,     /* DST = A op B */
    s_un,      /* DST = op A */
    s_cast,    /* DST = A as its type */
    s_ref,     /* DST = &PLACE, or &mut if OP is 1 */
    s_addr,    /* DST = the address of PLACE, as a pointer */
    s_len,     /* DST = the length behind the reference A */
    s_make,    /* DST = the parts in LIST; OP is the variant.  */
    s_fill,    /* DST = an array of A, or of anything if OP is 1 */
    s_tag,     /* DST = the number of the variant in PLACE */
    s_call,    /* DST = function INST (LIST).  Without INST it is the one in A,
                  or if OP is 1, number A in the table of the first value.  */
    s_offset,  /* DST = the pointer A plus B elements */
    s_check,   /* End the program unless A holds.  */
    s_bound,   /* End the program unless A < B.  */
    s_assume,  /* A is known to hold.  */
    s_drop,    /* Drop the value in PLACE, unless the flag A is 0.  */
    s_dead,    /* The end of the local in PLACE.  */
    s_tree,    /* DST = what OP makes of the trees or texts A and B.  */
    s_quote,   /* DST = a copy of the tree LIST[0] with these parts.  */
    s_atomic,  /* DST = what was in PLACE before OP with A and B.  LIST has the
                  order.  */
    s_asm,     /* DST = a tuple of what A makes of the values in LIST */
    s_compare, /* DST = less than 0, 0, or more, as the LIST bytes behind A are
                  less than those behind B, the same, or more.  */
    s_copy,    /* Move LIST values from behind A to behind B, or if OP is 1, set
                  LIST bytes behind B to A.  */
    s_math,    /* DST = the native function OP of the numbers A and B */
    s_does,    /* DST = what the native function OP does with A */
    s_lanes,   /* DST = the native function OP of all numbers in the arrays A, B
                  and LIST, or one number of them */
    s_phi      /* DST = one of LIST: pairs of a block and an operand.  */
};

enum atom
{
    at_load,
    at_store,
    at_swap,
    at_add,
    at_sub,
    at_and,
    at_or,
    at_xor,
    at_min,
    at_max,
    at_cas,
    at_fence,
    at_peek, /* These two are for the memory of a device, and not atomic.  */
    at_poke
};

enum order
{
    or_relaxed,
    or_acquire,
    or_release,
    or_acqrel,
    or_seqcst
};

enum why
{
    y_over,
    y_zero,
    y_shift,
    y_bound,
    y_refine,
    y_pre,
    y_post,
    y_inv,
    y_assert,
    y_panic
};

/* Whether a statement can end the program.  */
enum check
{
    x_never,
    x_open, /* Nobody has looked.  */
    x_far,  /* The same, but it came from another function.  */
    x_checked
};

/* What the proofs know of a statement that is no check, for LLVM.  */
enum sure
{
    sure_nuw = 1,  /* It fits if all are read as numbers without a sign, */
    sure_nsw = 2,  /* or with one.  */
    sure_same = 4, /* The highest bit of both sides is the same, */
    sure_plus = 8, /* or that of all that it reads is 0.  */
    sure_some = 16 /* What it reads is not zero.  */
};

struct stmt
{
    uint8_t kind, op;
    uint8_t why : 4, check : 4;
    uint8_t sure; /* Bits of the enum above.  */
    uint32_t pos;
    uint32_t dst;   /* A place, or 0.  */
    uint32_t place; /* A second place, or 0.  */
    inst_t fn;      /* The function of a call or a drop.  */
    opnd_t a, b;
    uint32_t list; /* In `lists` of the function: the count comes first.  A sum
                      has what says that it fits, if that is known before.  */
};

typedef struct stmt stmt_t;
typedef vec (stmt_t) stmts_t;

enum endkind
{
    e_none,
    e_goto,
    e_if,
    e_return,
    e_yield, /* Give a value, and go on with TO, or drop all with TO[1].  */
    e_stop   /* Never reached.  */
};

/* What a macro can do with trees.  */
enum
{
    tr_ident,
    tr_text,
    tr_number,
    tr_error,
    tr_add,
    tr_name,
    tr_isenum,
    tr_count,
    tr_field,
    tr_type,
    tr_istext,
    tr_has,
    tr_said /* The text that a tree is.  */
};

/* What a program asks of LLVM for a loop.  */
struct hints
{
    uint8_t unroll, vector; /* How often, or 0.  255 is any.  */
};

struct block
{
    stmts_t stmts;
    nums_t from; /* The blocks before it, after `flow`.  */
    uint32_t to[2];
    opnd_t cond; /* Of an `if`, or after `ssa` what is returned, or 0.  */
    uint32_t idom, order;
    uint8_t end;
    bool isfirst;   /* Of a `yield`: only that before the body.  */
    uint32_t state; /* The number of a `yield`.  */
    uint8_t odds;   /* Of an `if`: 1 if the first way is likely, 2 the other. */
    struct hints hints; /* On the way back of a loop.  */
};

typedef struct block block_t;

/* How many blocks can follow the block B.  */
#define waysof(b)                                                              \
    ((b)->end == e_if || (b)->end == e_yield ? 2u : (b)->end == e_goto)

struct mir
{
    vec (local_t) locals; /* 0 is the result, then the parameters.  */
    vec (place_t) places;
    vec (proj_t) projs;
    vec (constant_t) constants;
    vec (block_t) blocks; /* 0 is none, and 1 the first.  */
    nums_t lists;
    nums_t order; /* Reachable blocks, each after what dominates it.  */
    struct program *program; /* What eval.c runs.  */
    uint32_t given; /* Of a generator: a local with all that it gave.  */
    bool haslinks;  /* Constants may have functions in them.  */
    bool issplit;   /* Fields are moved out of locals.  */
};

typedef struct mir mir_t;

/* Run what follows for the number X of each block of M that is reached, where a
   block comes before those that it leads to, but for loops.  */
#define eachblock(x, m)                                                        \
    for (uint32_t i_##x = 0, x;                                                \
         i_##x < (m)->order.n && (x = (m)->order.at[i_##x], true); i_##x++)

/* Run what follows for each statement S of the block B, which gets no more of
   them meanwhile.  */
#define eachstmt(s, b)                                                         \
    for (stmt_t *s = (b)->stmts.at, *end_##s = s + (b)->stmts.n; s < end_##s;  \
         s++)

/* Whether O is the value of a place.  */
#define hasplace(o) (kindof (o) == v_copy || kindof (o) == v_move)

/* Return whether a reference or a pointer is on the way to PLACE, from its step
   FROM on.  */
static inline bool
isoutside (const mir_t *m, uint32_t place, uint32_t from)
{
    const place_t *p = m->places.at + place;

    for (uint32_t i = from; i < p->n; i++)
        if (m->projs.at[p->first + i].kind == p_deref)
            return true;

    return false;
}

/* Leave out what nobody needs of M, and give all else new numbers in the same
   order.  `flow` has to know M.  */
void tidy (mir_t *m);

/* Return PLACE with the steps of MORE, from number FROM on, behind its own.  */
uint32_t behindplace (mir_t *m, uint32_t place, uint32_t more, uint32_t from);

/* Return whether A and B are the same place.  */
bool sameplace (const mir_t *m, uint32_t a, uint32_t b);

/* Return whether A and B, two places of one local, can have memory in common.
   Behind a reference in one field there can be another field.  */
static inline bool
overlap (const mir_t *m, uint32_t a, uint32_t b)
{
    const place_t *x = m->places.at + a, *y = m->places.at + b;

    for (uint32_t i = 0; i < x->n && i < y->n; i++)
    {
        proj_t p = m->projs.at[x->first + i], q = m->projs.at[y->first + i];

        if (p.kind == p_field && q.kind == p_field && p.a != q.a)
            return isoutside (m, a, i) || isoutside (m, b, i);

        if (p.kind != q.kind || p.a != q.a)
            return true;
    }

    return true;
}

/* Call SEE for each place that S reads, and for its lists.  All passes do this
   for all statements, so each has a copy that knows its SEE.  */
static inline __attribute__ ((always_inline)) void
eachopnd (mir_t *m, stmt_t *s, void (*see) (mir_t *, opnd_t *, void *),
          void *data)
{
    see (m, &s->a, data);
    see (m, &s->b, data);

    if (!s->list)
        return;

    uint32_t n = m->lists.at[s->list], first = 1, by = 1;

    /* A quotation has names between its values, and a phi has blocks.  */
    if (s->kind == s_quote)
        first = 3, by = 2;
    else if (s->kind == s_phi)
        first = 2, by = 2;

    for (uint32_t i = first; i <= n; i += by)
    {
        /* SEE may add lists, which moves all of them.  */
        opnd_t o = m->lists.at[s->list + i];

        see (m, &o, data);
        m->lists.at[s->list + i] = o;
    }
}

/* Return the local that O reads if this is a value, or 0.  */
static inline uint32_t
valuein (const mir_t *m, opnd_t o)
{
    if (!hasplace (o))
        return 0;

    const place_t *p = m->places.at + indexof (o);

    return !p->n && m->locals.at[p->local].isvalue ? p->local : 0;
}

/* Return whether block A dominates B.  */
static inline bool
dominates (const mir_t *m, uint32_t a, uint32_t b)
{
    while (m->blocks.at[b].order > m->blocks.at[a].order)
        b = m->blocks.at[b].idom;

    return a == b;
}

/* Sets of numbers, as the bits of words.  */

static inline bool
has (const uint64_t *set, uint32_t i)
{
    return set[i / 64] >> i % 64 & 1;
}

static inline void
put1 (uint64_t *set, uint32_t i)
{
    set[i / 64] |= UINT64_C (1) << i % 64;
}

static inline void
cut (uint64_t *set, uint32_t i)
{
    set[i / 64] &= ~(UINT64_C (1) << i % 64);
}

/* Add the set FROM of W words to TO, and return whether something is new.  */
static inline bool
unite (uint64_t *to, const uint64_t *from, size_t w)
{
    uint64_t more = 0;

    for (size_t i = 0; i < w; i++)
    {
        more |= from[i] & ~to[i];
        to[i] |= from[i];
    }

    return more;
}

/* What a function may do.  */
enum effect
{
    ef_panic = 1,
    ef_alloc = 2,
    ef_write = 4, /* Change memory that is not its own.  */
    ef_other = 8, /* Anything else, in a function of another language.  */
    ef_read = 16, /* Read memory that is not its own.  */
    ef_all = 31
};

enum
{
    st_new,
    st_made, /* It has MIR, and nothing is checked.  */
    st_work,
    st_owned, /* Its moves and borrows are checked.  */
    st_done,
    st_bad
};

/* Whether callers of a function know what it does with loans.  */
enum
{
    su_none,
    su_open, /* It has MIR that tells.  */
    su_known
};

/* Whether callers get a copy of a function.  */
enum
{
    in_any, /* As it seems best.  */
    in_hint,
    in_always,
    in_never
};

/* What the body of a function is.  */
enum
{
    i_declared, /* That of DECL.  */
    i_glue,     /* The end of a GLUE.  */
    i_calls,    /* It only checks what the function CALLS asks for.  */
    i_object,   /* It calls the function in the OBJECT that its first parameter
                   points to.  */
    i_expr      /* The value EXPR in ENV.  */
};

struct inst
{
    const char *name;
    const char *symbol; /* For the linker, once it is in a unit.  */
    mir_t *mir;
    mir_t *small;        /* A copy for those that call it, if it is small.  */
    const char *kept[2]; /* Where both are in the file of a library.  */
    melokey_t key;
    /* What a caller has to know of loans, as sets of parameters.  Two sets
       belong together: the parameters themselves, and only what is behind them.
     */
    uint64_t lends[2]; /* What the result may borrow from.  */
    list_t stores; /* What gets stored: a parameter whose memory gets loans, and
                      the halves of the two sets where they come from.  */
    decl_t decl;
    env_t env;
    type_t self;
    list_t args;
    list_t params;
    type_t result;

    /* As FORM says.  */
    union
    {
        type_t glue;
        inst_t calls;
        type_t object;
        node_t expr;
    };

    uint32_t unit;
    uint32_t maker; /* Of a generator, or 0.  */
    uint32_t pos;   /* Where the first one that wants it is.  */
    uint8_t form;
    uint8_t state;
    uint8_t summary; /* Whether LENDS and STORES are known.  */
    uint8_t effects;
    uint8_t part; /* Which function of its generator this is.  */
    uint8_t inlining;

    bool isextern : 1;
    bool isnamed : 1;  /* Its name is for the linker, and as in C.  */
    bool isweak : 1;   /* Another one may replace it.  */
    bool isfun : 1;    /* It is that of a closure.  */
    bool istaken : 1;  /* Something has its address.  */
    bool isused : 1;   /* It runs in the program, and not only in melo.  */
    bool isshared : 1; /* Other units call it.  */
    bool istried : 1;  /* Only a trial wanted it so far.  */
    bool isbetter : 1; /* `improve` has run.  */
};

typedef struct inst instinfo_t;

extern table (instinfo_t) insts;

#define F(i) (insts.at + (i))

/* The functions of a generator.  */
enum
{
    g_make, /* Puts the parameters into a new one.  */
    g_body, /* What the program has, only for checks.  */
    g_next
};

/* A generator: what a function with `yield` makes.  */
struct maker
{
    inst_t make, body, next;
    type_t type, of;         /* The generator, and what it gives.  */
    uint32_t *fields;        /* The field for each local of the body, or 0.  */
    uint32_t nlocals, count; /* Of the locals, and of `yield`.  */
    bool isdrop;             /* Something in it has to be dropped.  */
};

extern table (struct maker) gens;

/* Find the FIELDS of generator number I.  */
void layoutgen (uint32_t i, list_t *fields);

/* Make the MIR of I, which goes on with generator NUMBER, or drops it.  */
void makestep (inst_t i, uint32_t number, bool isdrop);

/* Return the function that goes on with the generator T.  */
inst_t nextof (type_t t);

/* Return the body of I, or the copy for those that call it.  They are read now
   if they come from the file of a library.  */
mir_t *mirof (inst_t i);
mir_t *smallof (inst_t i);

/* Write or read where a body is, which can be NULL.  The body itself goes to
   the end of the file.  Reading notes its place in KEPT.  */
void walkmir (struct store *w, mir_t **body, const char **kept);

/* The file that KEPT is in.  */
extern const char *keptfile;

/* The standard casks are read for such a file, which builds use as well.  */
extern bool ismakinglib;

/* Write or read the bytes at AT, which are a T, and all that they refer to.  */
void walkbytesof (struct store *w, type_t t, void *at);

/* Write or read the closures.  */
void walkfuns (struct store *w);

/* Make the functions of libraries again, as their allocator is another one.  */
void forgetlib (void);

/* Bytes that the compiler computed.  */
struct blob
{
    const void *at;
    uint64_t size;
    uint32_t align;
    type_t type;
};

typedef struct blob blob_t;

extern table (blob_t) blobs;

/* Instructions of the processor, and their registers.  One called `any` is
   chosen by LLVM.  */
struct assembly
{
    sym_t text;
    nums_t in, out;
    nums_t ties;  /* For each of IN: the number of the same one in OUT + 1.  */
    nums_t order; /* What `{0}`, `{1}` and so on are: one of IN * 2, or one of
                     OUT * 2 + 1.  */
    list_t clobbers;
};

typedef struct assembly asm_t;

extern table (asm_t) asms;

/* The functions of a type for a trait, for objects.  */
struct table
{
    type_t type;
    type_t as;  /* The type dyn Trait.  */
    list_t all; /* Functions, or 0 for those that no object has.  */
    inst_t end; /* What drops a value of the type, or 0.  */
};

/* What a table has before its functions: that for the end, the size and the
   alignment.  */
#define tablehead 3

typedef struct table table_t;

extern table (table_t) tables;

/* An address in the bytes of a T, that of a value or of a function.  */
struct addr
{
    uint64_t at;
    type_t type; /* Of what is there, or 0 for a function.  */
    const void *to;
    uint32_t table; /* Of an object.  */
    inst_t fn;
};

typedef struct addr addr_t;
typedef vec (addr_t) addrs_t;

/* Add all addresses in the T at AT, which begins at BASE, to LINKS.  */
void findaddrs (type_t t, const void *at, uint64_t base, addrs_t *addrs);

/* Add all functions that M calls or takes to LIST.  */
void callees (mir_t *m, nums_t *list);

/* Return the type that the step X from a T leads to.  */
type_t steptype (type_t t, proj_t x);

/* The step I of a place, from something of the type T, which without conditions
   is an ON.  */
struct pace
{
    uint32_t i;
    proj_t step;
    type_t t;
    const typeinfo_t *on;
};

/* Go to the step X->i of PLACE, and return whether there is one.  */
static inline bool
stepat (const mir_t *m, uint32_t place, struct pace *x)
{
    const place_t *p = m->places.at + place;

    x->t = x->i ? steptype (x->t, x->step) : m->locals.at[p->local].type;
    x->on = T (baseof (x->t));

    if (x->i == p->n)
        return false;

    x->step = m->projs.at[p->first + x->i];

    return true;
}

/* Run what follows for each step X of PLACE in M.  */
#define eachstep(x, m, place)                                                  \
    for (struct pace x = { 0 }; stepat (m, place, &x); x.i++)

/* Return the function D for these types, with known parameters.  */
inst_t instof (decl_t d, type_t self, list_t args);

/* Return whether references in the result of I are only in values whose type is
   in its <>, as the T in `Option<T>`.  Then they are none to its own memory. */
bool onlygiven (inst_t i);

/* Return the function that drops T.  It gets a pointer.  */
inst_t glueof (type_t t);

/* Return whether I is a function of C that takes more than it names.  */
bool isvarying (inst_t i);

/* Run the last passes on I, whose borrows are checked, or on all of these with
   all threads.  */
void complete (inst_t i);

/* Make M better with what does not matter for the proofs.  */
void improve (mir_t *m);
void completeall (void);

/* Do all work up to STATE for function I, or leave if it has an error.  */
void ensure (inst_t i, uint8_t state);

/* Return a function that calls `main`, the instance I, and returns 1 if that
   fails, or 0 if it cannot.  */
inst_t triedmain (inst_t i);

/* Make the MIR of I.  */
void generate (inst_t i);

/* Copy all lists of FROM to TO, a new function.  */
void copymir (mir_t *to, const mir_t *from);

/* Return a blob with the value of N, a T in the environment E.  */
uint32_t blobof (node_t n, type_t t, const env_t *e);

/* Return the value of the constant or static D in a blob.  */
uint32_t valueof (decl_t d);

/* Print MIR to standard output.  */
void dump (inst_t i);

/* Add parts of M.  */
uint32_t addlocal (mir_t *m, type_t t, sym_t name, uint32_t pos);
uint32_t addplace (mir_t *m, uint32_t local);
uint32_t addstep (mir_t *m, uint32_t place, uint32_t kind, uint32_t a,
                  type_t t);
opnd_t addconst (mir_t *m, constant_t c);
opnd_t addbits (mir_t *m, type_t t, uwide_t bits);
uint32_t addblock (mir_t *m);

/* Return the type of O.  */
type_t opndtype (const mir_t *m, opnd_t o);

/* Find the order of the blocks, and which dominates which.  */
void flow (mir_t *m);

#ifdef __cplusplus
}
#endif

#endif /* MELO_MIR_H */

/* eval.h - Runs MIR in the compiler.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_EVAL_H
#define MELO_EVAL_H

#ifdef __cplusplus
extern "C"
{
#endif

/* Copy the parameters from ARGS, run I, and write its result to RESULT.  */
void evaluate (inst_t i, void *const *args, void *result, uint32_t pos);

/* Set V to A op B, two integers of the type T, for the statement S.  Return
   false if the program would end there.  */
bool fold (const stmt_t *s, type_t t, uwide_t a, uwide_t b, uwide_t *v);

/* Return what the native function Q makes of A and B, which are T.  */
uwide_t foldmath (enum native q, type_t t, uwide_t a, uwide_t b);

/* Return the tree that a macro makes of ARGS.  It is called at POS, where names
   come from expansion MARK, and makes items if ISITEM.  */
node_t expand (inst_t i, list_t args, uint32_t pos, uint32_t mark, bool isitem);

/* The calls of macros so far.  A name in a tree has the number of its call.  */
struct expansion
{
    decl_t macro;
    uint32_t pos;
    uint32_t mark;  /* Where the names of its call are from.  */
    uint32_t outer; /* The one that made the call of this one.  */
    bool isitem;
};

extern table (struct expansion) expansions;

#ifdef __cplusplus
}
#endif

#endif /* MELO_EVAL_H */

/* pass.h - What works on MIR.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_PASS_H
#define MELO_PASS_H

#ifdef __cplusplus
extern "C"
{
#endif

/* Put small functions in place of their calls in I, and keep a copy of I if it
   is small itself.  */
void inlines (inst_t i);

/* Let places name what references lead to, and take locals apart that nobody
   needs as a whole.  Return whether there are new locals, which need `ssa`.  */
bool unpack (mir_t *m);

/* Build large values where they are needed, and not elsewhere first.  Return
   whether something changed, which needs `ssa`.  */
bool places (mir_t *m);

/* Set each scalar without an address only once.  */
void ssa (mir_t *m);

/* Find constants and values that were computed before.  This is for MIR that
   has been through `ssa`.  */
void findvalues (mir_t *m);

/* Put what the generators of M have into locals.  Its loops then look as if
   nobody had used one.  This comes before `ssa`.  */
void straighten (mir_t *m);

/* Leave a block out that chooses between two ways, if all that lead to it know
   the answer.  This comes before `ssa`.  */
void shortcut (mir_t *m);

/* Join blocks that always follow one another.  With ISTRIMMED, some branches
   are gone, and phis have to forget them.  */
void join (mir_t *m, bool istrimmed);

/* What a walk does with the block N.  SET holds at its start, or with a walk
   backwards what its successors need, and gets what holds at the other end.  */
typedef void through_t (void *data, uint32_t n, uint64_t *set);

/* Walk the blocks of M, forwards or with ISBACK backwards, until nothing
   changes.  SETS has W words for what holds at the start of each block.  */
void solve (mir_t *m, uint64_t *sets, size_t w, bool isback, through_t *through,
            void *data);

/* Add copies of the N steps from number FIRST on behind all others of M.  */
void copysteps (mir_t *m, uint32_t first, uint32_t n);

/* Remove the statements of B that are gone.  */
void prune (block_t *b);

/* How often each local is read.  BY is what one more statement adds.  */
struct uses
{
    uint32_t *of;
    int by;
};

/* Count, or stop to count, what leads to PLACE.  With ISREAD, its local is
   read itself.  */
void countplace (const mir_t *m, uint32_t place, struct uses *c, bool isread);

/* The same for what O and S read.  */
void countopnd (mir_t *m, opnd_t *o, void *uses);
void countstmt (mir_t *m, stmt_t *s, struct uses *c);

/* Return whether S only sets a local that nobody reads.  */
bool isuseless (const mir_t *m, const stmt_t *s, const struct uses *c);

/* Remove statements whose result nobody needs.  */
void sweep (mir_t *m);

#ifdef __cplusplus
}
#endif

#endif /* MELO_PASS_H */

/* check.h - Moves, borrows, proofs and effects.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_CHECK_H
#define MELO_CHECK_H

#ifdef __cplusplus
extern "C"
{
#endif

/* Check moves and borrows, and make drops explicit.  */
void own (inst_t i);

/* Return a name for the local L in an error.  */
const char *nameof (const mir_t *m, uint32_t l);

/* Return a name for PLACE in an error, as far as it is a field.  */
const char *placename (const mir_t *m, uint32_t place);

/* What to say when each kind of check fails.  */
/* Return the text for the failed check S of M: what the program says of it, or
   what is wrong.  */
const char *reasonof (const mir_t *m, const stmt_t *s);

/* Mark the checks that cannot fail.  */
void prove (inst_t i);
void proveclose (void);

/* The counts of all checks: how many, and by whom they were proven.  */
struct proofs
{
    uint32_t all, byrange, byz3, fromcache, left;
};

extern struct proofs proofs;

/* Count one more NAME, in any thread.  */
#define tally(name) __atomic_fetch_add (&proofs.name, 1, __ATOMIC_RELAXED)

/* Note what function I does itself, and which others it calls.  */
void owneffects (inst_t i);

/* Give the calls that this found on this thread to `effects`.  */
void tellcalls (void);

/* Find the effects of all functions, and check what attributes promise.  */
void effects (void);

#ifdef __cplusplus
}
#endif

#endif /* MELO_CHECK_H */

/* build.h - Options, the cache, units and the linker.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_BUILD_H
#define MELO_BUILD_H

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

/* Return the bytes of the file at PATH and their SIZE, or NULL.  */
char *readall (const char *path, size_t *size);

/* Return the folder of the compiler.  */
const char *ownfolder (void);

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

/* Load LLVM while something else is done, as it will be needed.  */
void expectllvm (void);

/* The folder for what melo knows of earlier builds.  */
extern const char *statedir;

/* Return the bytes for KEY and their SIZE, or NULL.  A damaged file is none. If
   PATH is not NULL, it gets the path.  */
char *cacheload (melokey_t key, const char *kind, size_t *size, char **path);

/* Return the path for KEY, or NULL.  */
char *cachefind (melokey_t key, const char *kind);

/* Write the file for KEY and return its path, or NULL if that fails.  */
char *cachesave (melokey_t key, const char *kind, const void *bytes,
                 size_t size);

/* Return what says which compiler this is, with the libraries it uses.  */
melokey_t toolkey (void);

/* Remove what nobody has needed for long, and the oldest if it is too much.  */
void cacheclean (void);

/* Remove all that no program needs that is still there.  */
void cacheprune (void);

/* Return the file that says what the program at PATH was made from, or with
   ISREAD, which sources were read for it.  */
char *statepath (const char *path, bool isread);

/* The version of the compiler and the options, for all keys.  */
extern melokey_t stamp;

/* The folder of the standard casks, or NULL if the program needs none.  */
extern const char *stdplace;

/* Set STAMP, and return the key of the standard casks: what of the options and
   the target changes how they are checked.  */
melokey_t setstamp (void);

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

#endif /* MELO_BUILD_H */

#endif /* MELO_H */
