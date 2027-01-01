/* total.c - Sums in loops that never get too large.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   A loop over a slice has no more turns than the slice has elements, and those
   are in memory.  So a total that gets little in each turn stays small, and
   needs no check.  Nothing here depends on the facts of one place, as those of
   another turn can be others.

   It also finds how the numbers of a loop stay to one another: one that only
   counts some of the turns is never above one that counts all.  */

#include "check/prove.h"

/* How many statements a value is followed through.  */
#define mostdepth 12

/* What is added to a value, from the least to the most.  */
struct growth
{
    wide_t low, high;
};

/* Return what O is wherever it is.  */
static struct growth
spanof (opnd_t o)
{
    bool before = v.isahead;

    v.isahead = true;

    /* This may move the list.  */
    uint32_t n = exprof (o);

    v.isahead = before;

    return (struct growth){ v.all.at[n].low, v.all.at[n].high };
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
        uint32_t x = valuein (v.m, list[i + 1]);
        bool isback = dominates (v.m, b, list[i]);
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

/* Set END and FROM so that the loop that begins with block B has at most END -
   FROM turns: it has a number that grows, and only goes on while this is below
   something.  */
static bool
limitof (uint32_t b, opnd_t *end, wide_t *from, int depth)
{
    const block_t *x = v.m->blocks.at + b;
    uint32_t c = x->end == e_if ? valuein (v.m, x->cond) : 0;
    const stmt_t *s = c ? setof (c) : NULL;

    if (!s || s->kind != s_bin || s->op != o_lt || x->to[0] == x->to[1]
        || v.m->blocks.at[x->to[0]].from.n != 1)
        return false;

    uint32_t i = valuein (v.m, s->a);
    const stmt_t *phi = i ? setof (i) : NULL;
    struct growth first, step;

    if (!phi || phi->kind != s_phi || blockwith (phi) != b
        || !circle (i, 0, &first, &step, depth) || step.low < 1)
        return false;

    /* All ways back come from where the condition holds.  */
    for (uint32_t k = 0; k < x->from.n; k++)
        if (dominates (v.m, b, x->from.at[k])
            && !dominates (v.m, x->to[0], x->from.at[k]))
            return false;

    *end = s->b;
    *from = first.low;

    return true;
}

/* Set TURNS to the most turns of the loop that begins with block B.  */
static bool
turnsof (uint32_t b, wide_t *turns, int depth)
{
    opnd_t o;
    wide_t from;

    if (!limitof (b, &o, &from, depth))
        return false;

    struct growth end = spanof (o);

    *turns = most (end.high - from, 0);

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
        return valuein (v.m, s->a)
               && gain (valuein (v.m, s->a), from, g, depth - 1);

    if (s->kind == s_bin && (s->op == o_add || s->op == o_sub))
    {
        uint32_t a = valuein (v.m, s->a), b = valuein (v.m, s->b);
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
        if (dominates (v.m, b, list[i]))
            return total (l, from, g, depth) && issmall (*g);

    for (uint32_t i = 1; i < list[0]; i += 2)
    {
        uint32_t x = valuein (v.m, list[i + 1]);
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
    uint32_t l = valuein (v.m, o);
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
        uint32_t x = valuein (v.m, list[i + 1]);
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

/* Facts of loops.  */

/* How many numbers of a loop are compared with one another.  */
#define mostphis 8

/* Return what the phi S is when the loop of block B begins, or 0 if there are
   several such values.  */
static opnd_t
firstof (const stmt_t *s, uint32_t b)
{
    const uint32_t *list = v.m->lists.at + s->list;
    opnd_t first = 0;

    for (uint32_t i = 1; i < list[0]; i += 2)
        if (!dominates (v.m, b, list[i]))
        {
            if (first || !list[i + 1])
                return 0;

            first = list[i + 1];
        }

    return first;
}

/* Return whether block B begins a loop.  */
static bool
isloop (uint32_t b)
{
    const block_t *x = v.m->blocks.at + b;

    for (uint32_t k = 0; k < x->from.n; k++)
        if (dominates (v.m, b, x->from.at[k]))
            return true;

    return false;
}

/* Return the condition of each turn of the loop of block B, which has to be
   TRUTH to get to the next one, or 0.  */
static opnd_t
conditionof (uint32_t b, bool *truth)
{
    const block_t *x = v.m->blocks.at + b;

    if (x->end != e_if || x->to[0] == x->to[1])
        return 0;

    for (int i = 0; i < 2; i++)
    {
        bool isall = v.m->blocks.at[x->to[i]].from.n == 1;

        for (uint32_t k = 0; isall && k < x->from.n; k++)
            isall = !dominates (v.m, b, x->from.at[k])
                    || dominates (v.m, x->to[i], x->from.at[k]);

        *truth = !i;

        if (isall)
            return x->cond;
    }

    return 0;
}

/* Return whether the value O stays the same in all turns of the loop of block
   B.  */
static bool
isfixed (opnd_t o, uint32_t b)
{
    if (kindof (o) == v_const)
        return true;

    uint32_t l = valuein (v.m, o);
    const stmt_t *s = l ? setof (l) : NULL;

    /* A length may be read in the loop itself.  */
    return l
           && (!s || !dominates (v.m, b, blockwith (s))
               || (s->kind == s_len && isfixed (s->a, b)));
}

/* Return the statement that joins two ways without a loop to the value O, or
   NULL.  */
static const stmt_t *
joinof (opnd_t o)
{
    uint32_t l = valuein (v.m, o);
    const stmt_t *s = l ? setof (l) : NULL;

    return s && s->kind == s_phi && !isloop (blockwith (s)) ? s : NULL;
}

/* Return whether X <= Y at the end of a turn.  Where ways join, this has to be
   so for each of them, and for both sides of the same way.  */
static bool
isunder (opnd_t x, opnd_t y, int depth)
{
    if (!x || !y)
        return false;

    if (holds (o_le, exprof (x), exprof (y)))
        return true;

    const stmt_t *s = joinof (x), *z = joinof (y);

    if (!depth || (!s && !z))
        return false;

    const uint32_t *a = v.m->lists.at + (s ? s : z)->list;
    const uint32_t *b = s && z ? v.m->lists.at + z->list : NULL;
    bool issame = b && blockwith (s) == blockwith (z);

    for (uint32_t i = 1; i < a[0]; i += 2)
    {
        if (issame && a[i] != b[i])
            return false;

        if (!isunder (s ? a[i + 1] : x,
                      !s       ? a[i + 1]
                      : issame ? b[i + 1]
                               : y,
                      depth - 1))
            return false;
    }

    return true;
}

/* A side of what may hold in all turns: a phi, or else a value that does not
   change.  */
struct side
{
    const stmt_t *phi;
    opnd_t first;
};

/* Learn that A <= B at the start of each turn of the loop of block B, if this
   is so: it is when the loop begins, and if it is in one turn, then also in the
   next one.  */
static void
induce (struct side x, struct side y, uint32_t b)
{
    uint32_t e = exprof (x.phi ? opnd (v_copy, x.phi->dst) : x.first);
    uint32_t f = exprof (y.phi ? opnd (v_copy, y.phi->dst) : y.first);
    uint32_t nfacts = v.facts.n, dead = v.dead;
    const uint32_t *list = v.m->lists.at + (x.phi ? x.phi : y.phi)->list;
    const uint32_t *other = y.phi ? v.m->lists.at + y.phi->list : list;
    bool truth, before = v.isahead, isgood = true;

    v.steps = mosttries;

    if (!holds (o_le, exprof (x.first), exprof (y.first)))
        return;

    opnd_t c = conditionof (b, &truth);

    v.isahead = true;
    pushfact (o_le, e, f);

    if (c)
        learn (exprof (c), truth);

    for (uint32_t i = 1; isgood && i < list[0]; i += 2)
        if (dominates (v.m, b, list[i]))
        {
            v.steps = mosttries;
            isgood = list[i] == other[i]
                     && isunder (x.phi ? list[i + 1] : x.first,
                                 y.phi ? other[i + 1] : y.first, 3);
        }

    v.isahead = before;
    popfacts (nfacts);
    v.dead = dead;

    if (isgood)
        pushfact (o_le, e, f);
}

/* Return what the phi S gets more in all turns of the loop of block B.  */
static struct growth
driftof (const stmt_t *s, uint32_t b)
{
    const uint32_t *list = v.m->lists.at + s->list;
    struct growth all = { 0, 0 }, g;

    for (uint32_t i = 1; i < list[0]; i += 2)
    {
        uint32_t x = valuein (v.m, list[i + 1]);

        if (!dominates (v.m, b, list[i]))
            continue;

        v.steps = mosttries;

        if (!x || !gain (x, v.m->places.at[s->dst].local, &g, mostdepth))
            return (struct growth){ -1, 1 };

        all.low = least (all.low, g.low);
        all.high = most (all.high, g.high);
    }

    return all;
}

void
relate (uint32_t b)
{
    const block_t *x = v.m->blocks.at + b;
    struct side all[mostphis + 2];
    uint32_t n = 0, count;
    bool truth;

    if (!isloop (b))
        return;

    eachstmt (s, x)
    {
        const typeinfo_t *t = s->kind == s_phi
                                  ? T (baseof (v.m->places.at[s->dst].type))
                                  : NULL;
        opnd_t first = t && t->kind == t_int && t->bits <= 64 && n < mostphis
                           ? firstof (s, b)
                           : 0;

        if (first)
            all[n++] = (struct side){ s, first };
    }

    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t e = exprof (opnd (v_copy, all[i].phi->dst));
        struct growth g = driftof (all[i].phi, b);

        if (g.low >= 0)
            pushfact (o_le, exprof (all[i].first), e);

        if (g.high <= 0)
            pushfact (o_le, e, exprof (all[i].first));
        else
            induce (all[i], (struct side){ .first = all[i].first }, b);
    }

    /* What the condition compares with is an end, if it stays the same.  */
    uint32_t c = valuein (v.m, conditionof (b, &truth));
    const stmt_t *s = c ? setof (c) : NULL;

    count = n;

    for (int i = 0; s && s->kind == s_bin && s->op >= o_lt && i < 2; i++)
    {
        opnd_t o = i ? s->b : s->a;

        if (isfixed (o, b))
            all[count++] = (struct side){ .first = o };
    }

    for (uint32_t i = 0; i < n; i++)
        for (uint32_t j = 0; j < count; j++)
            if (i != j)
                induce (all[i], all[j], b);
}

/* Sums that only fit if their loop has not too many turns.  */

/* With fewer turns than this, a loop is not worth a question.  */
#define leastturns 65536

/* Return the block that leads to the loop of block B, if it is the only one and
   goes nowhere else, or 0.  */
static uint32_t
gateof (uint32_t b)
{
    const block_t *x = v.m->blocks.at + b;
    uint32_t gate = 0;

    for (uint32_t k = 0; k < x->from.n; k++)
        if (!dominates (v.m, b, x->from.at[k]))
        {
            if (gate || v.m->blocks.at[x->from.at[k]].end != e_goto)
                return 0;

            gate = x->from.at[k];
        }

    return gate;
}

/* Fill Q if A, a part of the sum S, comes from a total of the loop of block B
   and the other part is BY.  */
static bool
limited (const stmt_t *s, opnd_t a, struct growth by, uint32_t b,
         struct doubt *q)
{
    type_t t = baseof (v.m->places.at[s->dst].type);
    const block_t *x = v.m->blocks.at + b;
    wide_t max = typemax (t), from;
    uint32_t l = valuein (v.m, a);

    *q = (struct doubt){ .gate = gateof (b) };

    if (!l || !q->gate || !issmall (by) || !limitof (b, &q->end, &from, 8)
        || !isfixed (q->end, b))
        return false;

    for (uint32_t k = 0; k < x->stmts.n && x->stmts.at[k].kind == s_phi; k++)
    {
        const stmt_t *phi = x->stmts.at + k;
        uint32_t p = v.m->places.at[phi->dst].local;
        struct growth first, step, here;

        if (baseof (v.m->places.at[phi->dst].type) != t
            || !gain (l, p, &here, mostdepth)
            || !circle (p, 0, &first, &step, mostdepth) || step.high <= 0
            || step.low < 0 || here.low + by.low < 0)
            continue;

        /* What the total begins with may be anything, and is asked for too.  */
        bool isopen = first.high > max / 2;

        if (isopen && T (t)->issigned)
            continue;

        q->most = isopen ? max / 2 : 0;
        q->first = isopen ? firstof (phi, b) : 0;

        wide_t room = max - (isopen ? q->most : first.high)
                      - most (here.high + by.high, 0);
        wide_t turns = room / step.high;

        if (turns < leastturns || first.low < typemin (t)
            || (isopen && !q->first))
            continue;

        /* No end of this type is too far.  */
        q->turns = turns + from;

        if (spanof (q->end).high <= q->turns)
            q->turns = 0;

        uint32_t e = valuein (v.m, q->end);
        const stmt_t *of = e ? setof (e) : NULL;

        if (q->turns && of && dominates (v.m, b, blockwith (of)))
            q->read = *of;

        return q->turns || q->first;
    }

    return false;
}

bool
doubtful (const stmt_t *s, uint32_t b, struct doubt *q)
{
    if (s->kind != s_bin || s->op != o_add)
        return false;

    v.steps = mosttries;

    for (uint32_t n = b; n; n = n == 1 ? 0 : v.m->blocks.at[n].idom)
        if (isloop (n))
            return limited (s, s->a, spanof (s->b), n, q)
                   || limited (s, s->b, spanof (s->a), n, q);

    return false;
}

/* Add S, whose result has the type T, to the end of the block N, and return
   this result.  */
static opnd_t
pushed (uint32_t n, stmt_t s, type_t t)
{
    uint32_t to = addlocal (v.m, t, 0, 0);

    v.m->locals.at[to].isvalue = true;
    s.dst = addplace (v.m, to);
    push (&v.m->blocks.at[n].stmts, s);

    return opnd (v_copy, s.dst);
}

/* Add to the block N the comparison O <= MOST, and return its result.  */
static opnd_t
compared (uint32_t n, opnd_t o, wide_t most, uint32_t pos)
{
    return pushed (
        n,
        (stmt_t){ .kind = s_bin,
                  .op = o_le,
                  .pos = pos,
                  .a = o,
                  .b = addbits (v.m, baseof (opndtype (v.m, o)), most) },
        ty_bool);
}

void
askbefore (const struct doubt *q, stmt_t *s)
{
    nums_t *lists = &v.m->lists;
    opnd_t end = q->end, is = 0, more = 0;

    if (q->read.kind)
        end = pushed (q->gate, q->read, opndtype (v.m, end));

    if (q->turns)
        is = compared (q->gate, end, q->turns, s->pos);

    if (q->first)
        more = compared (q->gate, q->first, q->most, s->pos);

    if (is && more)
        is = pushed (
            q->gate,
            (stmt_t){
                .kind = s_bin, .op = o_and, .pos = s->pos, .a = is, .b = more },
            ty_bool);

    s->list = lists->n;
    push (lists, 1);
    push (lists, is ? is : more);
}
