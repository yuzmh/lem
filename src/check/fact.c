/* fact.c - Ranges, and chains of facts.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "check/prove.h"

/* Facts.  */

void
pushfact (uint8_t op, uint32_t a, uint32_t b)
{
    struct fact f = { op, a, b, { v.all.at[a].facts, v.all.at[b].facts } };

    push (&v.facts, f);
    v.all.at[a].facts = v.all.at[b].facts = v.facts.n - 1;
}

/* Forget all facts from number N on.  */
void
popfacts (uint32_t n)
{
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

/* Set RANGE to what is known about E here.  */
void
rangeof (uint32_t e, wide_t range[2], int depth)
{
    struct shown x = v.all.at[e];

    range[0] = x.low;
    range[1] = x.high;

    if (x.shape == h_const || !depth || !v.steps)
        return;

    v.steps--;

    if (x.shape == h_bin && x.op <= o_and)
    {
        wide_t a[2], b[2], low, high;

        rangeof (x.a, a, depth - 1);
        rangeof (x.b, b, depth - 1);

        if (a[0] <= a[1] && b[0] <= b[1]
            && combine ((op_t)x.op, a, b, &low, &high))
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

            range[0] = most (range[0], low);
        }

        if (f.op == o_eq || f.a == e)
        {
            wide_t high = y[1];

            if (f.op == o_lt && high > nolow)
                high--;

            range[1] = least (range[1], high);
        }
    }
}

/* Numbers that are added to a side stay below this.  */
#define mostadd ((wide_t)1 << 100)

/* Return whether A + K <= B, by at most DEPTH steps.  */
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
            && below (f.b, b, k - (f.op == o_lt), depth - 1))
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
        else if (p.op == o_div && x[0] >= 0 && below (p.a, b, k, depth - 1))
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
        else if (r[1] < mostadd && below (a, q.a, k + r[1], depth - 1))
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
