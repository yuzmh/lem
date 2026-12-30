/* total.c - Sums in loops that never get too large.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A loop over a slice has no more turns than the slice has elements, and those
   are in memory.  So a total that gets little in each turn stays small, and
   needs no check.  Nothing here depends on the facts of one place, as those of
   another turn can be others.  */

#include "check/prove.h"

/* How many statements a value is followed through.  */
#define mostdepth 12

/* What is added to a value, from the least to the most.  */
struct growth
{
    wide_t low, high;
};

/* Return the local that O reads if that is a value, or 0.  */
static uint32_t
valuein (opnd_t o)
{
    if (!o || kindof (o) == v_const)
        return 0;

    const place_t *p = v.m->places.at + indexof (o);

    return !p->n && v.m->locals.at[p->local].isvalue ? p->local : 0;
}

/* Return what O is wherever it is.  */
static struct growth
spanof (opnd_t o)
{
    const struct shown *x = v.all.at + exprof (o);

    return (struct growth){ x->low, x->high };
}

/* Return whether G is so small that sums of it have room.  */
static bool
issmall (struct growth g)
{
    return g.low > -((wide_t)1 << 66) && g.high < (wide_t)1 << 66;
}

/* Return the block with the phi S.  */
static uint32_t
blockwith (const stmt_t *s)
{
    eachblock (n, v.m)
    {
        const block_t *b = v.m->blocks.at + n;

        if (s >= b->stmts.at && s < b->stmts.at + b->stmts.n)
            return n;
    }

    return 0;
}

/* Return whether each way to B goes through A.  */
static bool
isbefore (uint32_t a, uint32_t b)
{
    while (b != a && b != 1)
        b = v.m->blocks.at[b].idom;

    return a == b;
}

static bool gain (uint32_t l, uint32_t from, struct growth *g, int depth);

/* Set FIRST to what the phi L is when its loop begins, and STEP to what it gets
   in each turn.  With FROM, FIRST is what it has more than FROM then.  Return
   false if that is not known, or if this is no loop.  */
static bool
circle (uint32_t l, uint32_t from, struct growth *first, struct growth *step,
        int depth)
{
    const stmt_t *s = setof (l);
    uint32_t b = blockwith (s);
    const uint32_t *list = v.m->lists.at + s->list;
    bool isloop = false, isfirst = true;

    for (uint32_t i = 1; i < list[0]; i += 2)
    {
        uint32_t x = valuein (list[i + 1]);
        bool isback = isbefore (b, list[i]);
        struct growth g, *to = isback ? step : first;

        if (!list[i + 1])
            return false;

        if (isback || from)
        {
            if (!x || !gain (x, isback ? l : from, &g, depth - 1))
                return false;
        }
        else
            g = spanof (list[i + 1]);

        bool isnew = isback ? !isloop : isfirst;

        to->low = isnew ? g.low : least (to->low, g.low);
        to->high = isnew ? g.high : most (to->high, g.high);
        isloop |= isback;
        isfirst &= isback;
    }

    return isloop && !isfirst && issmall (*first) && issmall (*step);
}

/* Set TURNS to the most turns of the loop that begins with block B: it has a
   number that grows, and only goes on while this is below something.  */
static bool
turnsof (uint32_t b, wide_t *turns, int depth)
{
    const block_t *x = v.m->blocks.at + b;
    uint32_t c = x->end == e_if ? valuein (x->cond) : 0;
    const stmt_t *s = c ? setof (c) : NULL;

    if (!s || s->kind != s_bin || s->op != o_lt || x->to[0] == x->to[1]
        || v.m->blocks.at[x->to[0]].from.n != 1)
        return false;

    uint32_t i = valuein (s->a);
    const stmt_t *phi = i ? setof (i) : NULL;
    struct growth first, step, end = spanof (s->b);

    if (!phi || phi->kind != s_phi || blockwith (phi) != b
        || !circle (i, 0, &first, &step, depth) || step.low < 1)
        return false;

    /* All ways back come from where the condition holds.  */
    for (uint32_t k = 0; k < x->from.n; k++)
        if (isbefore (b, x->from.at[k]) && !isbefore (x->to[0], x->from.at[k]))
            return false;

    *turns = most (end.high - first.low, 0);

    return issmall (end) && *turns < (wide_t)1 << 58;
}

/* Set G to what a value has at most after a loop with the phi L.  */
static bool
total (uint32_t l, uint32_t from, struct growth *g, int depth)
{
    struct growth first, step;
    wide_t turns;

    if (!circle (l, from, &first, &step, depth)
        || !turnsof (blockwith (setof (l)), &turns, depth))
        return false;

    g->low = first.low + least (step.low, 0) * turns;
    g->high = first.high + most (step.high, 0) * turns;

    return true;
}

/* Set G to what the value L has more than the value FROM.  */
static bool
gain (uint32_t l, uint32_t from, struct growth *g, int depth)
{
    *g = (struct growth){ 0, 0 };

    if (l == from)
        return true;

    const stmt_t *s = setof (l);

    if (!s || !depth || !v.steps)
        return false;

    v.steps--;

    if (s->kind == s_use)
        return valuein (s->a) && gain (valuein (s->a), from, g, depth - 1);

    if (s->kind == s_bin && (s->op == o_add || s->op == o_sub))
    {
        uint32_t a = valuein (s->a), b = valuein (s->b);
        struct growth by;

        if (a && gain (a, from, g, depth - 1))
            by = spanof (s->b);
        else if (s->op == o_add && b && gain (b, from, g, depth - 1))
            by = spanof (s->a);
        else
            return false;

        if (!issmall (by) || !issmall (*g))
            return false;

        g->low += s->op == o_add ? by.low : -by.high;
        g->high += s->op == o_add ? by.high : -by.low;

        return true;
    }

    if (s->kind != s_phi)
        return false;

    const uint32_t *list = v.m->lists.at + s->list;
    uint32_t b = blockwith (s);

    for (uint32_t i = 1; i < list[0]; i += 2)
        if (isbefore (b, list[i]))
            return total (l, from, g, depth) && issmall (*g);

    for (uint32_t i = 1; i < list[0]; i += 2)
    {
        uint32_t x = valuein (list[i + 1]);
        struct growth one;

        if (!x || !gain (x, from, &one, depth - 1))
            return false;

        g->low = i == 1 ? one.low : least (g->low, one.low);
        g->high = i == 1 ? one.high : most (g->high, one.high);
    }

    return true;
}

/* Return whether the value O, which gets BY more, stays from LOW to HIGH as a
   total of loops.  */
static bool
stays (opnd_t o, struct growth by, wide_t low, wide_t high, int depth)
{
    uint32_t l = valuein (o);
    const stmt_t *s = l ? setof (l) : NULL;

    if (!s || !depth || !v.steps || !issmall (by))
        return false;

    if (s->kind == s_use)
        return stays (s->a, by, low, high, depth - 1);

    if (s->kind == s_bin && s->op == o_add)
    {
        struct growth a = spanof (s->a), b = spanof (s->b);

        return (issmall (b)
                && stays (s->a,
                          (struct growth){ by.low + b.low, by.high + b.high },
                          low, high, depth - 1))
               || (issmall (a)
                   && stays (
                       s->b,
                       (struct growth){ by.low + a.low, by.high + a.high }, low,
                       high, depth - 1));
    }

    struct growth all;

    if (s->kind != s_phi)
        return false;

    if (total (l, 0, &all, depth) && all.low + by.low >= low
        && all.high + by.high <= high)
        return true;

    /* It can be the total of a loop around this one.  */
    const uint32_t *list = v.m->lists.at + s->list;

    for (uint32_t i = 1; i < list[0]; i += 2)
    {
        uint32_t x = valuein (list[i + 1]);
        const stmt_t *y = x ? setof (x) : NULL;

        if (y && y->kind == s_phi && x != l && gain (l, x, &all, depth)
            && stays (list[i + 1],
                      (struct growth){ by.low + all.low, by.high + all.high },
                      low, high, depth - 1))
            return true;
    }

    return false;
}

bool
istotal (const stmt_t *s, wide_t low, wide_t high)
{
    if (s->kind != s_bin || s->op != o_add)
        return false;

    v.steps = mosttries;

    return stays (s->a, spanof (s->b), low, high, mostdepth)
           || stays (s->b, spanof (s->a), low, high, mostdepth);
}
