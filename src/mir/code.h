/* code.h - The codes that eval.c runs, and code.c makes of MIR.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   A frame begins with the address of itself, so that what is in it is found as
   what is behind any other reference.  Numbers of up to 8 bytes whose address
   nobody has are in words of their own, in the same way for all types: with
   the sign of theirs, or zeros.  So most codes are the same for all types.  */

#ifndef MELO_CODE_H
#define MELO_CODE_H

#include "mir/run.h"

/* The most memory that one run may take.  */
#define mostbytes ((size_t)64 << 20)

/* One for each width: the logarithm of the bytes, and 4 for a sign.  */
#define widths(x, name)                                                        \
    x (name, 0, uint8_t) x (name, 1, uint16_t) x (name, 2, uint32_t)           \
        x (name, 3, uint64_t) x (name, 4, int8_t) x (name, 5, int16_t)         \
            x (name, 6, int32_t) x (name, 7, int64_t)

/* One for each float that is fast.  */
#define reals(x, name) x (name, 0, float) x (name, 1, double)

/* All codes.  A, B and TO are words of the frame, and N is a number.  */
#define eachcode(one, more, real)                                              \
    one (copy)       /* TO = A */                                              \
        one (lea)    /* TO = A + N */                                          \
        one (step)   /* TO = A + B * N */                                      \
        one (far)    /* TO = the address with the number A, and back: */       \
        one (near)   /* these are for programs with fewer bits.  */            \
        one (move)   /* Move the N bytes behind A to what is behind TO.  */    \
        one (zero)   /* Clear the N bytes behind TO.  */                       \
        more (load)  /* TO = what is N bytes behind A */                       \
        more (store) /* and back */                                            \
        more (wrap)  /* TO = A as this type */                                 \
        more (add) more (sub) more (mul) /* N says whether it has to fit.  */  \
        more (div) more (rem) more (shl) one (shru) one (shrs) /* N bits */    \
        one (and) one (or) one (xor) one (eq) one (ne) one (ltu) one (lts)     \
            one (leu) one (les) one (cmpu) one (cmps) real (fadd) real (fsub)  \
                real (fmul) real (fdiv) real (feq) real (fne) real (flt)       \
                    real (fle) one (check) one (bound) /* End, or go on.  */   \
        one (skip)    /* Leave out N codes if A is 0.  */                      \
        one (go)      /* Go on with code TO, after N steps, */                 \
        one (either)  /* or with B if A is 0.  */                              \
        one (call)    /* Run function N, whose arguments have B bytes.  */     \
        one (callby)  /* The same with the one that is in a value.  */         \
        one (result)  /* Return A, after N steps, */                           \
        one (results) /* or the B bytes behind A.  */                          \
        one (value)   /* TO = the constant N */                                \
        one (pointer) /* Nothing goes through one.  */                         \
        one (slow)    /* What `run` does.  */

enum
{
#define one(name) j_##name,
#define more(name) j_##name, j_##name##_last = j_##name + 7,
#define real(name) j_##name, j_##name##_last = j_##name + 1,
    eachcode (one, more, real)
#undef one
#undef more
#undef real
};

struct code
{
    uint32_t a, b, to, n;
    uint8_t op;
    bool isout; /* TO, or N of `lea`, is in the next frame.  */
};

struct program
{
    struct code *codes;
    const stmt_t **from; /* What each is for, or NULL.  */
    uint32_t *slots;     /* Where each local is, */
    uint32_t cleared;    /* of which those from here on begin with zeros.  */
    uint64_t *pool;      /* Constants, which lie behind the locals, */
    uint32_t poolat, npool;
    uint32_t frame; /* All bytes.  */
    bool isother;   /* Of another cask, so errors are where it is called.  */
};

/* A function that runs.  The next one begins where its frame ends.  */
struct frame
{
    uint64_t self;
    const mir_t *m;
    const struct code *back; /* Where the one before goes on, */
    struct frame *from;      /* or NULL.  */
};

/* Return the width of a T that is in one word, or -1.  */
int widthof (type_t t);

/* Return where the next value of the type T is behind the N bytes of those
   before it, and add it to them.  So are the parameters in a frame.  */
uint32_t nextslot (uint32_t *n, type_t t);

/* Make function I ready to run.  */
void prepare (inst_t i);

#endif /* MELO_CODE_H */
