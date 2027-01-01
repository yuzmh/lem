/* shown.c - The expressions that values stand for.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "check/prove.h"

/* Return the expression with these parts, whose value is from LOW to HIGH.  */
static uint32_t
addexpr (uint8_t shape, uint8_t op, uint32_t a, uint32_t b, wide_t low,
         wide_t high)
{
    struct shown new = {
        .low = low, .high = high, .a = a, .b = b, .shape = shape, .op = op
    };

    if (shape == h_value)
    {
        push (&v.all, new);

        return v.all.n - 1;
    }

    /* The range is a part of what it is: a sum of two u8 is known to be below
       256 only where it was checked to be a u8.  */
    uint64_t parts[] = { shape, op, a, b, low, low >> 64, high, high >> 64 };
    uint32_t *at = mapat (&v.known, hashof (parts, sizeof parts, 0) | 1);

    if (!*at)
    {
        push (&v.all, new);
        *at = v.all.n - 1;
    }

    return *at;
}

uint32_t
constof (wide_t n)
{
    return addexpr (h_const, 0, 0, 0, n, n);
}

/* Return a new value of the type T.  */
static uint32_t
anyof (type_t t)
{
    type_t whole = t;

    t = baseof (t);

    if (T (t)->kind == t_bool)
        return addexpr (h_value, 0, 0, 0, 0, 1);

    if (T (t)->kind != t_int)
        return addexpr (h_value, 0, 0, 0, nolow, nohigh);

    wide_t low, high;

    layout (whole);
    limitsof (whole, &low, &high);

    return addexpr (h_value, 0, 0, 0, low, high);
}

/* Set LOW and HIGH to the range of A op B, whose sides have these ranges.
   Return false if nothing is known.  */
bool
combine (op_t op, const wide_t a[2], const wide_t b[2], wide_t *low,
         wide_t *high)
{
    wide_t x[4];

    switch (op)
    {
    case o_add:
        return !__builtin_add_overflow (a[0], b[0], low)
               && !__builtin_add_overflow (a[1], b[1], high);

    case o_sub:
        return !__builtin_sub_overflow (a[0], b[1], low)
               && !__builtin_sub_overflow (a[1], b[0], high);

    case o_mul:
        for (int i = 0; i < 4; i++)
            if (__builtin_mul_overflow (a[i / 2], b[i % 2], x + i))
            {
                /* Without a sign, only the end is too large.  */
                if (a[0] < 0 || b[0] < 0 || i == 0)
                    return false;

                x[i] = nohigh;
            }

        *low = least (least (x[0], x[1]), least (x[2], x[3]));
        *high = most (most (x[0], x[1]), most (x[2], x[3]));

        return true;

    case o_div:
        if (a[0] < 0 || b[0] < 1 || b[1] < b[0])
            return false;

        *low = a[0] / b[1];
        *high = a[1] / b[0];

        return true;

    case o_rem:
        if (a[0] < 0 || b[0] < 1 || b[1] < b[0])
            return false;

        *low = 0;
        *high = least (a[1], b[1] - 1);

        return true;

    case o_and:
        if (a[0] < 0 && b[0] < 0)
            return false;

        *low = 0;
        *high = a[0] < 0 ? b[1] : b[0] < 0 ? a[1] : least (a[1], b[1]);

        return true;

    case o_shr:
        if (a[0] < 0 || b[0] < 0 || b[1] > 126)
            return false;

        *low = a[0] >> b[1];
        *high = a[1] >> b[0];

        return true;

    default:
        return false;
    }
}

/* Return the expression A op B of the type T.  */
uint32_t
binof (op_t op, uint32_t a, uint32_t b, type_t t, bool isexact)
{
    const struct shown *x = v.all.at + a, *y = v.all.at + b;
    wide_t left[2] = { x->low, x->high }, right[2] = { y->low, y->high };
    wide_t low, high;

    /* A division only is here if the check before it held.  */
    if ((op == o_div || op == o_rem) && !v.isahead)
    {
        v.steps = mosttries;
        rangeof (a, left, 2);
        rangeof (b, right, 2);
    }

    t = baseof (t);

    if (op >= o_eq && op <= o_ge)
    {
        /* Only < and <= are needed.  */
        if (op == o_gt || op == o_ge)
        {
            uint32_t c = a;

            a = b;
            b = c;
            op = op == o_gt ? o_lt : o_le;
        }

        if (left[0] == left[1] && right[0] == right[1])
        {
            wide_t from = v.all.at[a].low, to = v.all.at[b].low;

            return constof (op == o_eq   ? from == to
                            : op == o_ne ? from != to
                            : op == o_lt ? from < to
                                         : from <= to);
        }

        return addexpr (h_bin, op, a, b, 0, 1);
    }

    if (T (t)->kind == t_bool && (op == o_and || op == o_or))
        return addexpr (h_bin, op, a, b, 0, 1);

    if (T (t)->kind != t_int || T (t)->bits > 64)
        return anyof (t);

    wide_t min = typemin (t), max = typemax (t);

    /* An operator that wraps is exact if it does not have to.  */
    if (op >= o_addw && op <= o_mulw)
    {
        op = (op_t)(op - o_addw + o_add);
        isexact = false;
    }

    /* What is added and taken away again leaves the other side, such as the
       length of `a[at..at + 8]`.  */
    if ((op == o_add || op == o_sub) && a && b)
    {
        struct shown p = v.all.at[a], q = v.all.at[b];
        op_t other = op == o_add ? o_sub : o_add;
        uint32_t rest = 0;

        if (op == o_sub && a == b)
            return constof (0);

        if (p.shape == h_bin && p.op == other && (p.b == b || p.a == b))
            rest = p.b == b ? p.a : op == o_sub ? p.b : 0;
        else if (op == o_add && q.shape == h_bin && q.op == o_sub && q.b == a)
            rest = q.a;

        if (rest && v.all.at[rest].low >= min && v.all.at[rest].high <= max)
            return rest;
    }

    bool isknown = combine (op, left, right, &low, &high);

    if (!isknown || (!isexact && (low < min || high > max)))
        return anyof (t);

    if (op == o_shr)
    {
        if (right[0] != right[1])
            return addexpr (h_value, 0, 0, 0, most (low, min),
                            least (high, max));

        op = o_div;
        b = constof ((wide_t)1 << right[0]);
    }

    if ((op == o_add || op == o_mul) && a > b)
    {
        uint32_t c = a;

        a = b;
        b = c;
    }

    if (low == high)
        return constof (low);

    return addexpr (h_bin, op, a, b, most (low, min), least (high, max));
}

/* Return the statement that sets the local L, or NULL.  */
const stmt_t *
setof (uint32_t l)
{
    return l < v.sets.n ? v.sets.at[l] : NULL;
}

/* Return the length that the statement S reads from a reference.  */
static uint32_t
lenof_ (const stmt_t *s)
{
    const typeinfo_t *of = T (T (baseof (opndtype (v.m, s->a)))->of);
    uint64_t size = of->kind == t_slice ? layout (of->of)->size : 1;
    uint32_t l = valuein (v.m, s->a);
    const stmt_t *from = l ? setof (l) : NULL;

    /* Those from B on, of so many.  */
    if (from && from->kind == s_offset && from->list)
        return binof (o_sub, exprof (v.m->lists.at[from->list + 1]),
                      exprof (from->b), ty_usize, true);

    return addexpr (h_value, 0, 0, 0, 0, size ? mostmemory / size : mostsize);
}

/* Return the range that the values of the phi S have wherever they are, if
   they only grow or only shrink from the first one.  */
static uint32_t
phiof (const stmt_t *s, uint32_t l)
{
    const uint32_t *list = v.m->lists.at + s->list;
    type_t t = baseof (v.m->locals.at[l].type);
    uint32_t e = anyof (t), n = list[0];

    v.of.at[l] = e;

    if (T (t)->kind != t_int || T (t)->bits > 64)
        return e;

    bool isup = true, isdown = true, before = v.isahead;
    wide_t low = nohigh, high = nolow;

    for (uint32_t i = 2; i <= n; i += 2)
    {
        opnd_t o = v.m->lists.at[s->list + i];

        if (!o)
            return e;

        v.isahead = true;

        uint32_t x = exprof (o);
        const struct shown *y = v.all.at + x;

        v.isahead = before;

        if (x == e)
            continue;

        if (y->shape == h_bin && (y->op == o_add || y->op == o_sub)
            && (y->a == e || y->b == e))
        {
            const struct shown *by = v.all.at + (y->a == e ? y->b : y->a);
            bool isadd = y->op == o_add;

            if (y->a == y->b || (!isadd && y->b == e))
                return e;

            isup &= isadd ? by->low >= 0 : by->high <= 0;
            isdown &= isadd ? by->high <= 0 : by->low >= 0;
            continue;
        }

        low = least (low, y->low);
        high = most (high, y->high);
    }

    if (low <= high && isup)
        v.all.at[e].low = most (v.all.at[e].low, low);

    if (low <= high && isdown)
        v.all.at[e].high = least (v.all.at[e].high, high);

    v.when++;

    return e;
}

/* Return the expression that S computes for the local L.  */
static uint32_t
computed (const stmt_t *s, uint32_t l)
{
    type_t t = v.m->locals.at[l].type;

    switch (s->kind)
    {
    case s_use:
        return exprof (s->a);

    case s_bin:
    {
        type_t of = baseof (opndtype (v.m, s->a));

        if (T (of)->kind != t_int && T (of)->kind != t_bool
            && T (of)->kind != t_ptr)
            return anyof (t);

        return binof ((op_t)s->op, exprof (s->a), exprof (s->b), t, true);
    }

    case s_un:
        if (s->op == o_not && baseof (t) == ty_bool)
            return addexpr (h_not, 0, exprof (s->a), 0, 0, 1);

        if (s->op == o_neg && T (baseof (t))->kind == t_int)
            return binof (o_sub, constof (0), exprof (s->a), t, true);

        return anyof (t);

    case s_math:
    {
        uint32_t a = exprof (s->a), b = s->b ? exprof (s->b) : 0;
        const struct shown *x = v.all.at + a, *y = v.all.at + b;
        type_t of = baseof (opndtype (v.m, s->a));

        if (s->op >= q_likely)
            return a;

        if (s->op <= q_popcnt)
            return addexpr (h_value, 0, 0, 0, 0, T (of)->bits);

        if (s->op == q_min)
            return addexpr (h_value, 0, 0, 0, least (x->low, y->low),
                            least (x->high, y->high));

        if (s->op == q_max)
            return addexpr (h_value, 0, 0, 0, most (x->low, y->low),
                            most (x->high, y->high));

        return anyof (t);
    }

    case s_cast:
    {
        type_t from = baseof (opndtype (v.m, s->a)), to = baseof (t);

        if (s->op || T (to)->kind != t_int
            || (T (from)->kind != t_int && T (from)->kind != t_bool))
            return anyof (t);

        uint32_t e = exprof (s->a);
        const struct shown *x = v.all.at + e;
        bool isbig = T (from)->bits > 64 && !T (from)->issigned;

        /* The number stays the same if it fits.  */
        if (!isbig && x->low >= typemin (to) && x->high <= typemax (to))
            return e;

        return anyof (t);
    }

    case s_len:
        return lenof_ (s);

    case s_phi:
        return phiof (s, l);
    }

    return anyof (t);
}

/* Return the expression of the value L.  */
uint32_t
localof (uint32_t l)
{
    while (v.of.n <= l)
        push (&v.of, 0);

    if (!v.of.at[l])
    {
        const stmt_t *s = setof (l);
        uint32_t e = s ? computed (s, l) : anyof (v.m->locals.at[l].type);

        v.of.at[l] = e;
    }

    return v.of.at[l];
}

uint32_t
exprof (opnd_t o)
{
    if (!o)
        return anyof (ty_unit);

    if (kindof (o) == v_const)
    {
        const constant_t *c = v.m->constants.at + indexof (o);
        const typeinfo_t *t = T (baseof (c->type));
        bool isbig = !t->issigned && c->bits >> 127;

        if (c->kind != c_bits || isbig
            || (t->kind != t_int && t->kind != t_bool))
            return anyof (c->type);

        return constof ((wide_t)c->bits);
    }

    /* What a statement reads from memory is a new value.  */
    uint32_t l = valuein (v.m, o);

    return l ? localof (l) : anyof (opndtype (v.m, o));
}
