/* run.h - What the files share that run MIR.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_RUN_H
#define MELO_RUN_H

#include "melo.h"
#include <string.h>

/* What runs now.  */
extern struct running
{
    char *stack;
    size_t used;
    uint32_t steps;
    uint32_t pos;  /* The statement that runs.  */
    uint32_t mark; /* The expansion that quotations are for.  */
} running;

/* A function that runs, in code.h.  */
struct frame;

/* Return the address or length at AT, and write one there.  They have the size
   that they have in the program.  With fewer than 64 bits, the numbers of
   addresses are there, which begin behind the largest length.  */
uint64_t readword (const void *at);
void writeword (void *to, uint64_t n);

#define addressat(at) ((char *)(uintptr_t)readword (at))
#define writeaddress(to, at) writeword (to, (uintptr_t)(at))

/* Run what follows for the type T of a float called REAL.  */
#define onefloat(id, type, ...)                                                \
    case id:                                                                   \
    {                                                                          \
        typedef type real;                                                     \
        __VA_ARGS__;                                                           \
        break;                                                                 \
    }

/* Return T, or fail if this computer has no float that is a T.  */
static inline type_t
computable (type_t t)
{
    if ((t == ty_f80 && !hasextended) || (t == ty_f128 && !hasquad))
        fail (running.pos, "this computer cannot compute with `%s`",
              typetext (t));

    return t;
}

#define eachfloat(t, ...)                                                      \
    switch (computable (t))                                                    \
    {                                                                          \
        onefloat (ty_f16, _Float16, __VA_ARGS__);                              \
        onefloat (ty_f32, float, __VA_ARGS__);                                 \
        onefloat (ty_f64, double, __VA_ARGS__);                                \
        onefloat (ty_f80, long double, __VA_ARGS__);                           \
        onefloat (ty_f128, f128_t, __VA_ARGS__);                               \
    }

/* Write the value of O to TO.  */
void load_ (const struct frame *f, opnd_t o, void *to);

/* Write the value of S, an operation with arrays of numbers, to TO.  */
void runlanes (const struct frame *f, const stmt_t *s, void *to);

/* Return the integer or the bool O.  */
uwide_t integer (const struct frame *f, opnd_t o);

/* Return word I of O, an address or a length.  */
uint64_t word (const struct frame *f, opnd_t o, int i);

/* Fail as the program would.  */
void stopped (const mir_t *m, const stmt_t *s);

/* Return the integer or the bool at AT, a T.  */
uwide_t numberat (type_t t, const void *at);

/* Write the number at AT, a FROM, as a T to TO.  */
void castnumber (type_t from, type_t t, const void *at, void *to);

/* Write A op B, two floats of the type T, to TO.  */
void computefloat (op_t op, type_t t, const void *a, const void *b, void *to);

/* Write the native function S of A and B, which are T, to TO.  */
void computemath (const stmt_t *s, type_t t, const void *a, const void *b,
                  void *to);

/* Run S, which asks for a part of a tree, or makes a new one.  */
void treeof (const struct frame *f, const stmt_t *s, void *to);

/* Write the tree that the quotation S makes to TO.  */
void quoteof (const struct frame *f, const stmt_t *s, void *to);

#endif /* MELO_RUN_H */
