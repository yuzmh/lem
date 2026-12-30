/* run.h - What the files share that run MIR.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_RUN_H
#define LEM_RUN_H

#include "lem.h"
#include <string.h>

/* What runs now.  */
extern struct running
{
    char *stack;
    size_t used;
    uint32_t steps, calls;
    uint32_t pos;  /* The statement that runs.  */
    uint32_t mark; /* The expansion that quotations are for.  */
} running;

/* A function that runs.  */
struct frame
{
    const mir_t *m;
    char *at;
    bool isglue;
};

/* Return the address or `usize` at AT, and write one there.  They have the size
   that they have in the program, so for one of 32 bits, all that a reference
   can lead to is below 4 GB: see `room`.  */
static inline uint64_t
readword (const void *at)
{
    uint64_t n = 0;

    if (target.word == 8)
        memcpy (&n, at, 8);
    else
        memcpy (&n, at, 4);

    return n;
}

static inline void
writeword (void *to, uint64_t n)
{
    if (target.word == 8)
        memcpy (to, &n, 8);
    else if (n >> 32)
        fail (running.pos, "this takes too much memory while the program is "
                           "compiled");
    else
        memcpy (to, &n, 4);
}

#define addressat(at) ((char *)(uintptr_t)readword (at))
#define writeaddress(to, at) writeword (to, (uintptr_t)(at))

/* Run what follows for the type N of a float called REAL.  */
#define eachfloat(t, ...)                                                      \
    switch (t)                                                                 \
    {                                                                          \
    case ty_f16:                                                               \
    {                                                                          \
        typedef _Float16 real;                                                 \
        __VA_ARGS__;                                                           \
        break;                                                                 \
    }                                                                          \
    case ty_f32:                                                               \
    {                                                                          \
        typedef float real;                                                    \
        __VA_ARGS__;                                                           \
        break;                                                                 \
    }                                                                          \
    case ty_f64:                                                               \
    {                                                                          \
        typedef double real;                                                   \
        __VA_ARGS__;                                                           \
        break;                                                                 \
    }                                                                          \
    case ty_f80:                                                               \
    {                                                                          \
        typedef long double real;                                              \
        __VA_ARGS__;                                                           \
        break;                                                                 \
    }                                                                          \
    case ty_f128:                                                              \
    {                                                                          \
        typedef _Float128 real;                                                \
        __VA_ARGS__;                                                           \
        break;                                                                 \
    }                                                                          \
    }

/* Return the integer or the bool O.  */
uwide_t integer (const struct frame *f, opnd_t o);

/* Return word I of O, an address or a length.  */
uint64_t word (const struct frame *f, opnd_t o, int i);

/* Write the value of O to TO.  */
void load_ (const struct frame *f, opnd_t o, void *to);

/* Return the address of PLACE without its last LESS steps.  */
char *address (const struct frame *f, uint32_t place, uint32_t less);

/* Fail as the program would.  */
void stopped (const stmt_t *s);

/* Write A op B, two integers or two floats of the type T, to TO.  */
void compute (const stmt_t *s, type_t t, uwide_t a, uwide_t b, void *to);
void computefloat (op_t op, type_t t, const void *a, const void *b, void *to);

/* Run S, which asks for a part of a tree, or makes a new one.  */
void treeof (const struct frame *f, const stmt_t *s, void *to);

/* Write the tree that the quotation S makes to TO.  */
void quoteof (const struct frame *f, const stmt_t *s, void *to);

#endif /* LEM_RUN_H */
