/* base.h - Memory, maps, hashes, names, sources and errors.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_BASE_H
#define MELO_BASE_H

#include "host/host.h"
#include "word.h"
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
