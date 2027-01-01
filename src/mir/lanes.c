/* lanes.c - Computes with arrays of numbers in the compiler.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   The processor has the same results, so the order of the sums and what does
   not fit is the same as in llvm/lanes.cc.  */

#include "mir/code.h"

/* Write A op B, two floats, to TO, as `min` and `max` have it.  */
static void
leastfloat (bool isleast, type_t t, const char *a, const char *b, char *to)
{
    bool isfirst, isnone;

    computefloat (isleast ? o_lt : o_gt, t, a, b, &isfirst);
    computefloat (o_ne, t, b, b, &isnone);
    memmove (to, isfirst || isnone ? a : b, layout (t)->size);
}

/* Write what Q makes of the T at A and at B to TO.  Return false if it does not
   fit.  */
static bool
one (enum native q, type_t t, const char *a, const char *b, char *to)
{
    op_t op = q >= q_add_wrap && q <= q_mul_wrap
                  ? (op_t)(q - q_add_wrap + o_addw)
                  : (op_t)(q - q_add + o_add);

    if (T (t)->kind == t_float)
    {
        if (q >= q_add && q <= q_ge)
            computefloat (op, t, a, b, to);
        else if (q == q_min || q == q_max)
            leastfloat (q == q_min, t, a, b, to);
        else if (q == q_neg)
        {
            eachfloat (t, real x; memcpy (&x, a, sizeof x); x = -x;
                       memcpy (to, &x, T (t)->bits / 8));
        }
        else
            computemath (&(stmt_t){ .op = q }, t, a, b, to);

        return true;
    }

    bool isbool = T (t)->kind == t_bool, isgood = true;
    type_t as = isbool ? ty_u8 : t;
    uwide_t x = numberat (t, a), y = b ? numberat (t, b) : 0, v = 0;
    stmt_t s = { .op = op, .check = x_checked };

    if (q == q_not)
        v = isbool ? !x : ~x;
    else if (q == q_neg)
        isgood
            = fold (&(stmt_t){ .op = o_sub, .check = x_checked }, as, 0, x, &v);
    else if (q < q_add)
    {
        v = foldmath (q, as, x, y);
        isgood = q != q_abs || (wide_t)v >= 0;
    }
    else
    {
        s.check = q <= q_mul || q == q_div || q == q_rem ? x_checked : x_never;
        isgood = fold (&s, as, x, y, &v);
    }

    memcpy (to, &v, q >= q_eq && q <= q_ge ? 1 : layout (t)->size);

    return isgood;
}

/* Make one T of the N at ALL with Q, in pairs: each of the first half with one
   of the second.  Return false if one of them does not fit.  */
static bool
pairs (enum native q, type_t t, uint32_t n, char *all)
{
    size_t size = layout (t)->size;
    bool isgood = true;

    while (n > 1)
    {
        uint32_t half = n / 2;

        for (uint32_t i = 0; i < half; i++)
            isgood &= one (q, t, all + i * size, all + (i + half) * size,
                           all + i * size);

        if (n % 2)
            isgood &= one (q, t, all, all + (n - 1) * size, all);

        n = half;
    }

    return isgood;
}

/* Write all N numbers of the type T at ALL as one to TO.  */
static bool
together (enum native q, type_t t, uint32_t n, char *all, void *to)
{
    size_t size = layout (t)->size;
    bool isbool = T (t)->kind == t_bool, isgood = true;

    if (q == q_sum && T (t)->kind == t_int)
    {
        uwide_t v = 0;

        for (uint32_t i = 0; i < n; i++)
            v += numberat (t, all + i * size);

        memcpy (to, &v, size);

        return wrap (t, v) == v;
    }

    isgood = pairs (q == q_sum       ? q_add
                    : q == q_product ? q_mul
                    : isbool         ? (q == q_least ? q_and : q_or)
                    : q == q_least   ? q_min
                                     : q_max,
                    t, n, all);
    memcpy (to, all, size);

    return isgood;
}

void
runlanes (const struct frame *f, const stmt_t *s, void *to)
{
    const mir_t *m = f->m;
    type_t t = baseof (opndtype (m, s->a)), of, as;
    uint32_t n = lanesof (t, &of);
    uint32_t count = lanesof (baseof (m->places.at[s->dst].type), &as);
    enum native q = (enum native)s->op;
    size_t size = layout (of)->size, each_ = layout (as)->size;
    char a[mostlanes * 8], b[mostlanes * 8] = { 0 }, c[mostlanes * 8];
    char all[mostlanes * 8];
    bool isgood = true;

    load_ (f, s->a, a);

    if (s->b)
        load_ (f, s->b, b);

    /* A shift has one number for all.  */
    if (q == q_shl || q == q_shr)
    {
        uwide_t by = integer (f, s->b);

        for (uint32_t i = 0; i < n; i++)
            memcpy (b + i * size, &by, size);
    }

    if (q >= q_sum && q <= q_most)
    {
        isgood = together (q, of, n, a, all);
        count = 1;
    }
    else if (q == q_mask)
    {
        uwide_t v = 0;

        for (uint32_t i = 0; i < n; i++)
            v |= (uwide_t)(a[i] != 0) << i;

        memcpy (all, &v, each_);
        count = 1;
    }
    else if (q == q_pick)
    {
        load_ (f, m->lists.at[s->list + 1], c);

        for (uint32_t i = 0; i < n; i++)
            memcpy (all + i * each_, (a[i] ? b : c) + i * each_, each_);
    }
    else if (q == q_shuffle)
    {
        uint32_t word = layout (ty_usize)->size;

        for (uint32_t i = 0; i < count; i++)
        {
            uwide_t from = numberat (ty_usize, b + i * word);

            isgood &= from < n;
            memcpy (all + i * size, a + (from < n ? from : 0) * size, size);
        }
    }
    else
        for (uint32_t i = 0; i < n; i++)
            if (q == q_cast)
                castnumber (of, as, a + i * size, all + i * each_);
            else
                isgood
                    &= one (q, of, a + i * size, b + i * size, all + i * each_);

    if (!isgood && s->check == x_checked)
        stopped (m, s);

    memcpy (to, all, count * each_);
}
