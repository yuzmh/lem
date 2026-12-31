/* sure.c - Tells LLVM what the proofs know of numbers.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   LLVM finds ranges as well, but it does not know what a contract, a refined
   type or a loop that was looked at as a whole says.  So each computation gets
   what is known of it where it runs.  */

#include "check/prove.h"

/* Return whether RANGE lies between LOW and HIGH.  */
static bool
isin (const wide_t range[2], wide_t low, wide_t high)
{
    return range[0] >= low && range[1] <= high;
}

/* Return the bits for a result in RANGE that has BITS bits.  */
static uint8_t
fitting (const wide_t range[2], uint32_t bits)
{
    wide_t half = (wide_t)1 << (bits - 1);

    return (isin (range, 0, 2 * half - 1) ? sure_nuw : 0)
           | (isin (range, -half, half - 1) ? sure_nsw : 0);
}

/* Return what is known of S, which computes with A and B, numbers of the type
   T.  */
static uint8_t
sureof (const stmt_t *s, type_t t, const wide_t a[2], const wide_t b[2])
{
    uint32_t bits = T (t)->bits;
    wide_t half = (wide_t)1 << (bits - 1), all[2];
    uint8_t op
        = s->op >= o_addw && s->op <= o_mulw ? s->op - o_addw + o_add : s->op;

    if (op >= o_eq && op <= o_ge)
        return (isin (a, 0, half - 1) && isin (b, 0, half - 1))
                       || (a[1] < 0 && b[1] < 0)
                       || (a[0] >= half && b[0] >= half)
                   ? sure_same
                   : 0;

    if (op == o_div || op == o_rem || op == o_shr)
        return isin (a, 0, half - 1) && isin (b, 0, half - 1) ? sure_plus : 0;

    /* A shift is a product.  */
    if (op == o_shl && isin (b, 0, bits - 1))
    {
        const wide_t by[2] = { (wide_t)1 << b[0], (wide_t)1 << b[1] };

        return combine (o_mul, a, by, all, all + 1)
                   ? fitting (all, bits) & fitting (a, bits)
                   : 0;
    }

    if (op > o_mul || !combine ((op_t)op, a, b, all, all + 1))
        return 0;

    /* It was proven to fit by other means.  */
    if (s->op == op && s->check != x_checked)
    {
        all[0] = most (all[0], typemin (t));
        all[1] = least (all[1], typemax (t));
    }

    /* Both sides have to be the same number when they are read so.  */
    return fitting (all, bits) & fitting (a, bits) & fitting (b, bits);
}

void
besure (stmt_t *s)
{
    if (s->kind != s_bin && s->kind != s_cast && s->kind != s_math)
        return;

    type_t t = baseof (opndtype (v.m, s->a));
    wide_t a[2], b[2] = { 0, 0 };

    if (T (t)->kind != t_int || T (t)->bits > 64 || v.dead)
        return;

    v.steps = mosttries;
    rangeof (exprof (s->a), a, 2);

    if (s->b)
        rangeof (exprof (s->b), b, 2);

    /* Nobody gets here.  */
    if (a[0] > a[1] || b[0] > b[1])
        return;

    if (s->kind == s_bin)
    {
        s->sure = sureof (s, t, a, b);

        return;
    }

    s->sure
        = (isin (a, 0, ((wide_t)1 << (T (t)->bits - 1)) - 1) ? sure_plus : 0)
          | (a[0] > 0 || a[1] < 0 ? sure_some : 0);

    /* Only the least number has no other one with a plus.  */
    if (s->kind == s_math && a[0] > typemin (t))
        s->sure |= sure_nsw;

    type_t to = baseof (v.m->places.at[s->dst].type);

    if (s->kind == s_cast && T (to)->kind == t_int && T (to)->bits <= 64)
        s->sure |= fitting (a, T (to)->bits);
}
