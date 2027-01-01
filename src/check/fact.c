/* fact.c - Ranges, and chains of facts.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "check/prove.h"
#include <string.h>

/* Facts.  */

/* Learn that A and MORE `op` B.  */
static void
pushmore (uint8_t op, uint32_t a, uint32_t b, int64_t more)
{
    struct fact f
        = { op, a, b, more, { v.all.at[a].facts, v.all.at[b].facts } };

    push (&v.facts, f);
    v.all.at[a].facts = v.all.at[b].facts = v.facts.n - 1;
    v.when++;
}

void
pushfact (uint8_t op, uint32_t a, uint32_t b)
{
    struct shown x = v.all.at[a];

    pushmore (op, a, b, 0);

    /* With i + 4 <= n, something is known of i as well.  */
    if ((op != o_lt && op != o_le) || x.shape != h_bin || x.op != o_add)
        return;

    for (int i = 0; i < 2; i++)
    {
        struct shown y = v.all.at[i ? x.a : x.b];

        if (y.shape == h_const && y.low > 0 && y.low < INT32_MAX)
            pushmore (o_le, i ? x.b : x.a, b, y.low + (op == o_lt));
    }
}

/* Forget all facts from number N on.  */
void
popfacts (uint32_t n)
{
    v.when += v.facts.n > n;

    while (v.facts.n > n)
    {
        const struct fact *f = v.facts.at + --v.facts.n;

        v.all.at[f->b].facts = f->before[1];
        v.all.at[f->a].facts = f->before[0];
    }
}

struct fact
told (const struct shown *x, bool truth)
{
    if (truth)
        return (struct fact){ .op = x->op, .a = x->a, .b = x->b };

    /* What is not below is at least as large, and equal and not are the
       other one.  */
    uint8_t op = x->op == o_lt   ? o_le
                 : x->op == o_le ? o_lt
                 : x->op == o_eq ? o_ne
                                 : o_eq;
    bool isturned = x->op == o_lt || x->op == o_le;

    return (struct fact){ .op = op,
                          .a = isturned ? x->b : x->a,
                          .b = isturned ? x->a : x->b };
}

/* From here on, E is TRUTH.  */
void
learn (uint32_t e, bool truth)
{
    struct shown x = v.all.at[e];

    if (x.shape == h_const)
        v.dead += x.low != truth;
    else if (x.shape == h_not)
        learn (x.a, !truth);
    else if (x.shape == h_bin && x.op == o_and && truth)
    {
        learn (x.a, true);
        learn (x.b, true);
    }
    else if (x.shape == h_bin && x.op == o_or && !truth)
    {
        learn (x.a, false);
        learn (x.b, false);
    }
    else if (x.shape == h_bin && x.op >= o_eq && x.op <= o_le)
    {
        struct fact f = told (&x, truth);

        pushfact (f.op, f.a, f.b);
    }
    else if (x.shape == h_value)
        pushfact (o_eq, e, constof (truth));
}

/* Set RANGE to what is known about E here.  The same is asked many times, so
   the answer stays until the facts change.  */
void
rangeof (uint32_t e, wide_t range[2], int depth)
{
    const struct shown *x = v.all.at + e;

    range[0] = x->low;
    range[1] = x->high;

    if (x->shape == h_const || !depth || !v.steps)
        return;

    if (x->when == v.when && x->depth == depth)
    {
        memcpy (range, x->range, sizeof x->range);

        return;
    }

    v.steps--;

    if (x->shape == h_bin && x->op <= o_and)
    {
        wide_t a[2], b[2], low, high;

        rangeof (x->a, a, depth - 1);
        rangeof (x->b, b, depth - 1);

        if (a[0] <= a[1] && b[0] <= b[1]
            && combine ((op_t)x->op, a, b, &low, &high))
        {
            range[0] = most (range[0], low);
            range[1] = least (range[1], high);
        }
    }

    eachfact (e)
    {
        struct fact f = v.facts.at[i_];
        uint32_t other = f.a == e ? f.b : f.a;
        wide_t y[2];

        if (other == e)
            continue;

        rangeof (other, y, v.all.at[other].shape == h_const ? 0 : depth - 1);

        if (f.op == o_ne)
        {
            if (y[0] == y[1] && y[0] == range[0])
                range[0]++;
            else if (y[0] == y[1] && y[0] == range[1])
                range[1]--;

            continue;
        }

        if (f.op == o_eq || f.b == e)
        {
            wide_t low = y[0];

            if (f.op == o_lt && low < nohigh)
                low++;

            if (low != nolow && low < nohigh - f.more)
                low += f.more;

            range[0] = most (range[0], low);
        }

        if (f.op == o_eq || f.a == e)
        {
            wide_t high = y[1];

            if (f.op == o_lt && high > nolow)
                high--;

            if (high != nohigh && high > nolow + f.more)
                high -= f.more;

            range[1] = least (range[1], high);
        }
    }

    /* With no steps left, more could have been found.  */
    if (v.steps)
    {
        struct shown *to = v.all.at + e;

        memcpy (to->range, range, sizeof to->range);
        to->when = v.when;
        to->depth = depth;
    }
}

/* Numbers that are added to a side stay below this.  */
#define mostadd ((wide_t)1 << 100)

/* Return whether the product P, such as i * 4, and K are at most B, because of
   something like i < n / 4.  */
static bool
scaled (struct shown p, uint32_t b, wide_t k, int depth)
{
    for (int i = 0; i < 2; i++)
    {
        uint32_t x = i ? p.b : p.a, by = i ? p.a : p.b;
        wide_t times = v.all.at[by].low;

        if (v.all.at[by].shape != h_const || times < 1 || times > mostsize)
            continue;

        eachfact (x)
        {
            struct fact f = v.facts.at[i_];
            struct shown q = v.all.at[f.b];

            if (f.a == x && (f.op == o_lt || f.op == o_le) && q.shape == h_bin
                && q.op == o_div && q.b == by
                && below (q.a, b, k - (f.op == o_lt) * times, depth - 1))
                return true;
        }
    }

    return false;
}

/* Return whether the sum P and K are at most B, where P lies between two
   numbers, such as x + (y - x) / 2.  */
static bool
between (struct shown p, uint32_t b, wide_t k, int depth)
{
    for (int i = 0; i < 2; i++)
    {
        uint32_t x = i ? p.b : p.a;
        struct shown q = v.all.at[i ? p.a : p.b], u = v.all.at[q.a];

        if (q.shape != h_bin || q.op != o_div || u.shape != h_bin
            || u.op != o_sub || u.b != x || u.low < 0 || v.all.at[q.b].low < 1)
            continue;

        /* With at least a half, it does not get to the end.  */
        bool isless = v.all.at[q.b].low > 1 && below (x, u.a, 1, depth - 1);

        if (below (u.a, b, k - isless, depth - 1))
            return true;
    }

    return false;
}

/* How many facts are searched for a product.  */
#define mostproducts 64

bool
isrow (uint32_t y, uint32_t w, uint32_t b, wide_t k, int depth)
{
    if (!depth || v.all.at[w].low < 0 || v.all.at[y].low < 0)
        return false;

    eachfact (y)
    {
        struct fact f = v.facts.at[i_];

        if (f.op != o_lt || f.a != y)
            continue;

        /* The size of the table is in a fact, such as n == w * h.  */
        for (uint32_t i = v.facts.n, left = mostproducts; i-- > 1 && left--;)
            for (int j = 0; j < 2; j++)
            {
                uint32_t t = j ? v.facts.at[i].b : v.facts.at[i].a;
                struct shown x = v.all.at[t];

                if (x.shape == h_bin && x.op == o_mul
                    && ((x.a == f.b && x.b == w) || (x.a == w && x.b == f.b))
                    && below (t, b, k, depth - 1))
                    return true;
            }
    }

    return false;
}

bool
intable (struct shown p, uint32_t b, wide_t k, int depth)
{
    for (int i = 0; i < 4; i++)
    {
        struct shown q = v.all.at[i & 1 ? p.a : p.b];
        uint32_t x = i & 1 ? p.b : p.a, w = i & 2 ? q.a : q.b;

        if (q.shape == h_bin && q.op == o_mul && below (x, w, 1, depth - 1)
            && isrow (i & 2 ? q.b : q.a, w, b, k - 1, depth - 1))
            return true;
    }

    return false;
}

bool
below (uint32_t a, uint32_t b, wide_t k, int depth)
{
    if (a == b && k <= 0)
        return true;

    if (k > mostadd || k < -mostadd || !v.steps)
        return false;

    v.steps--;

    wide_t x[2], y[2], sum;
    struct shown p = v.all.at[a], q = v.all.at[b];

    rangeof (a, x, 2);
    rangeof (b, y, 2);

    if (!__builtin_add_overflow (x[1], k, &sum) && sum <= y[0])
        return true;

    if (!depth)
        return false;

    eachfact (a)
    {
        struct fact f = v.facts.at[i_];

        if (f.a == a && f.a != f.b && f.op != o_ne
            && below (f.b, b, k - (f.op == o_lt) - f.more, depth - 1))
            return true;

        if (f.b == a && f.a != f.b && f.op == o_eq
            && below (f.a, b, k, depth - 1))
            return true;
    }

    if (p.shape == h_bin)
    {
        wide_t r[2];

        rangeof (p.b, r, 2);

        if (p.op == o_add)
        {
            if (between (p, b, k, depth) || intable (p, b, k, depth))
                return true;

            if (r[1] < mostadd && below (p.a, b, k + r[1], depth - 1))
                return true;

            rangeof (p.a, r, 2);

            if (r[1] < mostadd && below (p.b, b, k + r[1], depth - 1))
                return true;
        }
        else if (p.op == o_sub)
        {
            if (r[0] > -mostadd && below (p.a, b, k - r[0], depth - 1))
                return true;
        }
        else if (p.op == o_div && x[0] >= 0 && r[0] > 0)
        {
            wide_t s[2];

            /* The larger a number is, the more a division takes away.  */
            rangeof (p.a, s, 2);

            if (s[0] >= 0
                && below (p.a, b, k - (s[0] - s[0] / r[0]), depth - 1))
                return true;
        }
        else if (p.op == o_mul && scaled (p, b, k, depth))
            return true;
        else if (p.op == o_rem
                 && (below (p.b, b, k - 1, depth - 1)
                     || below (p.a, b, k, depth - 1)))
            return true;
        else if (p.op == o_and)
        {
            wide_t s[2];

            rangeof (p.a, s, 2);

            if ((s[0] >= 0 && below (p.a, b, k, depth - 1))
                || (r[0] >= 0 && below (p.b, b, k, depth - 1)))
                return true;
        }
    }

    if (q.shape == h_bin && (q.op == o_add || q.op == o_sub))
    {
        wide_t r[2];

        rangeof (q.b, r, 2);

        if (q.op == o_add)
        {
            if (r[0] > -mostadd && below (a, q.a, k - r[0], depth - 1))
                return true;

            rangeof (q.a, r, 2);

            if (r[0] > -mostadd && below (a, q.b, k - r[0], depth - 1))
                return true;
        }
        else if ((r[1] < mostadd && below (a, q.a, k + r[1], depth - 1))
                 || (x[1] < mostadd && below (q.b, q.a, k + x[1], depth - 1)))
            return true;
    }

    return false;
}

/* Return whether `a op b` holds here.  */
bool
holds (uint8_t op, uint32_t a, uint32_t b)
{
    wide_t x[2], y[2];

    if (v.dead)
        return true;

    if (op == o_lt || op == o_le)
        return below (a, b, op == o_lt, 5);

    rangeof (a, x, 3);
    rangeof (b, y, 3);

    if (op == o_eq)
        return a == b || (x[0] == x[1] && y[0] == y[1] && x[0] == y[0])
               || (below (a, b, 0, 3) && below (b, a, 0, 3));

    if (x[1] < y[0] || y[1] < x[0])
        return true;

    eachfact (a)
    {
        struct fact f = v.facts.at[i_];

        if (f.op == o_ne && ((f.a == a && f.b == b) || (f.a == b && f.b == a)))
            return true;
    }

    return below (a, b, 1, 3) || below (b, a, 1, 3);
}

bool
istrue (uint32_t e, bool truth, decider_t *decide)
{
    struct shown x = v.all.at[e];

    if (v.dead)
        return true;

    if (x.shape == h_const)
        return x.low == truth;

    if (x.shape == h_not)
        return istrue (x.a, !truth, decide);

    if (x.shape == h_bin && (x.op == o_and || x.op == o_or))
    {
        bool isfirst = istrue (x.a, truth, decide);

        /* Either both have to be so, or one is enough.  */
        return isfirst == ((x.op == o_and) == truth)
                   ? istrue (x.b, truth, decide)
                   : isfirst;
    }

    if (x.shape == h_bin && x.op >= o_eq && x.op <= o_le)
    {
        struct fact f = told (&x, truth);

        return decide (f.op, f.a, f.b);
    }

    wide_t r[2];

    rangeof (e, r, 2);

    return r[0] == truth && r[1] == truth;
}
