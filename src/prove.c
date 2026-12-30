/* prove.c - Removes the checks that cannot fail.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Overflow, bounds, refinements, contracts and assertions all are conditions at
   a place of the program.  This walks the blocks so that each comes after those
   that dominate it, and keeps the facts that hold there: conditions of branches
   that led here, and checks that did not fail.

   A condition is tried in three ways, the cheapest first:

   1. The ranges of both sides.
   2. A chain of facts, such as i < n and n <= len.
   3. Z3, if the program wrote the condition itself or needs it to hold.

   What none of them proves stays a check at run time, or is an error in a
   function with `#[no_panic]`.  Z3 counts steps and not time, so each computer
   gives the same answer.  */

#include "lem.h"
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
#include <z3.h>

struct proofs proofs;

/* Expressions.  Equal ones have the same number.  As nobody changes a value,
   an expression means the same wherever its parts are known.  */

enum shape
{
    h_value, /* Something that only its range tells about.  */
    h_const,
    h_bin,
    h_not,
    h_len
};

struct shown
{
    uint8_t shape, op;
    uint32_t a, b;
    wide_t low, high; /* What holds everywhere.  */
    uint32_t facts;   /* The last fact about it.  */
};

struct fact
{
    uint8_t op; /* o_lt, o_le, o_eq or o_ne.  */
    uint32_t a, b;
    uint32_t before[2]; /* The facts before it about A and B.  */
};

static struct
{
    inst_t inst;
    mir_t *m;
    vec (struct shown) all;
    vec (struct fact) facts;
    map_t known;          /* Expressions by hash.  */
    nums_t of;            /* The expression of each local, or 0.  */
    vec (stmt_t *) sets;  /* The statement that sets each value.  */
    vec (stmt_t *) makes; /* For a reference to a new struct, its parts.  */
    uint32_t dead;        /* The facts here contradict one another.  */
    uint32_t steps;       /* What is left of the time for one condition.  */
    bool isstrict;        /* No check may stay.  */
    bool isahead; /* What is looked at is from another turn of a loop, so the
                     facts here tell nothing about it.  */
} v;

/* The most facts about one expression that are looked at, and the most steps
   for one condition.  */
#define mostfacts 24
#define mosttries 2000

#define most(a, b) ((a) > (b) ? (a) : (b))
#define least(a, b) ((a) < (b) ? (a) : (b))

/* The numbers of 128 bits go to these ends, which mean that nothing is
   known.  */
#define nohigh ((wide_t)(~(uwide_t)0 >> 1))
#define nolow (-nohigh - 1)

static uint32_t exprof (opnd_t o);
static uint32_t localof (uint32_t l);
static void rangeof (uint32_t e, wide_t range[2], int depth);

/* Return the expression with these parts, whose value is from LOW to HIGH.  */
static uint32_t
addexpr (uint8_t shape, uint8_t op, uint32_t a, uint32_t b, wide_t low,
         wide_t high)
{
    struct shown new = { shape, op, a, b, low, high, 0 };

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

static uint32_t
constof (wide_t n)
{
    return addexpr (h_const, 0, 0, 0, n, n);
}

/* Return a new value of the type T.  */
static uint32_t
anyof (type_t t)
{
    t = baseof (t);

    if (T (t)->kind == t_bool)
        return addexpr (h_value, 0, 0, 0, 0, 1);

    if (T (t)->kind != t_int)
        return addexpr (h_value, 0, 0, 0, nolow, nohigh);

    return addexpr (h_value, 0, 0, 0, typemin (t), typemax (t));
}

/* Set LOW and HIGH to the range of A op B, whose sides have these ranges.
   Return false if nothing is known.  */
static bool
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
                return false;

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
static uint32_t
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
static const stmt_t *
setof (uint32_t l)
{
    return l < v.sets.n ? v.sets.at[l] : NULL;
}

/* Return the length behind the reference O.  */
static uint32_t
lenof_ (opnd_t o)
{
    const place_t *p = v.m->places.at + indexof (o);
    type_t t = baseof (opndtype (v.m, o));
    uint64_t size
        = T (T (t)->of)->kind == t_slice ? layout (T (T (t)->of)->of)->size : 1;
    wide_t high = size ? INT64_MAX / size : UINT64_MAX;

    if (kindof (o) == v_const)
    {
        const constant_t *c = v.m->constants.at + indexof (o);

        return c->kind == c_text ? constof (lenof (c->a)) : anyof (ty_usize);
    }

    const stmt_t *s = p->n ? NULL : setof (p->local);

    if (s && s->kind == s_ref)
    {
        /* The same slice again.  */
        const place_t *q = v.m->places.at + s->place;

        if (q->n == 1 && v.m->locals.at[q->local].isvalue)
            return lenof_ (opnd (v_copy, addplace (v.m, q->local)));
    }

    if (s && s->kind == s_cast)
    {
        const typeinfo_t *from = T (baseof (opndtype (v.m, s->a)));

        if (from->kind == t_ref && T (from->of)->kind == t_array)
            return constof (T (from->of)->value);
    }

    if (s && s->kind == s_offset && s->list)
        return binof (o_sub, exprof (v.m->lists.at[s->list + 1]), exprof (s->b),
                      ty_usize, true);

    if (s && s->kind == s_make)
        return exprof (v.m->lists.at[s->list + 2]);

    return addexpr (h_len, 0, exprof (o), 0, 0, high);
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

    case s_cast:
    {
        type_t from = baseof (opndtype (v.m, s->a)), to = baseof (t);

        if (T (from)->kind != t_int || T (to)->kind != t_int)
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
        return lenof_ (s->a);

    case s_ref:
    {
        /* A shared reference to what another one points to is the same.  */
        const place_t *p = v.m->places.at + s->place;
        const typeinfo_t *of = T (baseof (v.m->locals.at[p->local].type));

        if (!s->op && p->n == 1 && v.m->projs.at[p->first].kind == p_deref
            && of->kind == t_ref && !of->ismut
            && v.m->locals.at[p->local].isvalue)
            return localof (p->local);

        return anyof (t);
    }

    case s_phi:
        return phiof (s, l);
    }

    return anyof (t);
}

/* Return the expression of the value L.  */
static uint32_t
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

/* Return the expression of what is in PLACE.  Nobody changes what is behind a
   shared reference, so equal places there have equal values.  */
static uint32_t
loaded (uint32_t place)
{
    place_t p = v.m->places.at[place];
    type_t t = v.m->locals.at[p.local].type;

    if (!v.m->locals.at[p.local].isvalue)
        return anyof (p.type);

    /* A field of a struct that was just made.  */
    const stmt_t *made = v.makes.at[p.local];

    if (made && p.n == 2 && v.m->projs.at[p.first + 1].kind == p_field)
        return exprof (
            v.m->lists.at[made->list + 1 + v.m->projs.at[p.first + 1].a]);

    uint64_t hash = localof (p.local);

    for (uint32_t i = 0; i < p.n; i++)
    {
        proj_t x = v.m->projs.at[p.first + i];
        const typeinfo_t *y = T (baseof (t));
        uint32_t parts[2] = { x.kind, x.a };

        if (x.kind == p_deref && (y->kind != t_ref || y->ismut))
            return anyof (p.type);

        if (x.kind == p_index)
        {
            if (!v.m->locals.at[x.a].isvalue)
                return anyof (p.type);

            parts[1] = localof (x.a);
        }

        hash = hashof (parts, sizeof parts, hash);
        t = x.kind == p_deref || x.kind == p_index ? y->of
            : y->kind == t_tuple ? itemof (y->args, x.a)
                                 : itemof (layout (baseof (t))->fields, x.a);
    }

    uint32_t *at = mapat (&v.known, hash | 1);

    if (!*at)
        *at = anyof (p.type);

    return *at;
}

static uint32_t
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

    const place_t *p = v.m->places.at + indexof (o);

    return p->n || !v.m->locals.at[p->local].isvalue ? loaded (indexof (o))
                                                     : localof (p->local);
}

/* Facts.  */

static void
pushfact (uint8_t op, uint32_t a, uint32_t b)
{
    struct fact f = { op, a, b, { v.all.at[a].facts, v.all.at[b].facts } };

    push (&v.facts, f);
    v.all.at[a].facts = v.all.at[b].facts = v.facts.n - 1;
}

/* Forget all facts from number N on.  */
static void
popfacts (uint32_t n)
{
    while (v.facts.n > n)
    {
        const struct fact *f = v.facts.at + --v.facts.n;

        v.all.at[f->b].facts = f->before[1];
        v.all.at[f->a].facts = f->before[0];
    }
}

/* From here on, E is TRUTH.  */
static void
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
        if (truth)
            pushfact (x.op, x.a, x.b);
        else if (x.op == o_lt || x.op == o_le)
            pushfact (x.op == o_lt ? o_le : o_lt, x.b, x.a);
        else
            pushfact (x.op == o_eq ? o_ne : o_eq, x.a, x.b);
    }

    else if (x.shape == h_value)
        pushfact (o_eq, e, constof (truth));
}

/* Run what follows for each fact F about E, whose other side is X.  */
#define eachfact(e)                                                            \
    for (uint32_t i_ = v.all.at[e].facts, left_ = mostfacts; i_ && left_--;    \
         i_ = v.facts.at[i_].before[v.facts.at[i_].a != (e)])

/* Set RANGE to what is known about E here.  */
static void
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
static bool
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
static bool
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

/* Return whether the condition E holds here.  */
static bool
istrue (uint32_t e, bool truth)
{
    struct shown x = v.all.at[e];

    if (v.dead)
        return true;

    if (x.shape == h_const)
        return x.low == truth;

    if (x.shape == h_not)
        return istrue (x.a, !truth);

    if (x.shape == h_bin && (x.op == o_and || x.op == o_or))
        return (x.op == o_and) == truth
                   ? istrue (x.a, truth) && istrue (x.b, truth)
                   : istrue (x.a, truth) || istrue (x.b, truth);

    if (x.shape == h_bin && x.op >= o_eq && x.op <= o_le)
        return truth          ? holds (x.op, x.a, x.b)
               : x.op == o_lt ? holds (o_le, x.b, x.a)
               : x.op == o_le ? holds (o_lt, x.b, x.a)
               : x.op == o_eq ? holds (o_ne, x.a, x.b)
                              : holds (o_eq, x.a, x.b);

    wide_t r[2];

    rangeof (e, r, 2);

    return r[0] == truth && r[1] == truth;
}

/* Z3.  */

#define functions(x)                                                           \
    x (mk_config) x (mk_context) x (mk_simple_solver) x (solver_inc_ref)       \
        x (solver_push) x (solver_pop) x (solver_assert) x (solver_check)      \
            x (mk_int_sort) x (mk_int_symbol) x (mk_const) x (mk_numeral)      \
                x (mk_add) x (mk_sub) x (mk_mul) x (mk_div) x (mk_mod)         \
                    x (mk_le) x (mk_lt) x (mk_eq) x (mk_not)                   \
                        x (global_param_set) x (set_error_handler)

static struct
{
    void *library;
    Z3_context c;
    Z3_solver s;
    Z3_sort sort;

#define x(name) __typeof__ (Z3_##name) *name;
    functions (x)
#undef x
} z;

/* What Z3 may do for one condition, in its own steps.  */
#define moststeps "200000"

/* The answers from before, plus 1: 1 for no, and 2 for yes.  */
static map_t answers;
static bool isloaded, ischanged;

/* Load Z3.  Return false if it is not there.  */
static bool
startz3 (void)
{
    if (z.library)
        return z.c;

    z.library = dlopen ("libz3.so", RTLD_NOW | RTLD_LOCAL);

    if (!z.library)
    {
        z.library = &z;
        return false;
    }

#define x(name)                                                                \
    z.name = (__typeof__ (z.name))dlsym (z.library, "Z3_" #name);              \
    if (!z.name)                                                               \
        return false;
    functions (x)
#undef x

        z.global_param_set ("rlimit", moststeps);
    z.c = z.mk_context (z.mk_config ());
    z.set_error_handler (z.c, NULL);
    z.s = z.mk_simple_solver (z.c);
    z.solver_inc_ref (z.c, z.s);
    z.sort = z.mk_int_sort (z.c);

    return true;
}

/* A question: the expressions that matter, each with a number.  */
struct question
{
    nums_t exprs, facts;
    map_t number;
    lemkey_t key;
};

/* Return the number of E in Q, plus 1.  */
static uint32_t
include (struct question *q, uint32_t e)
{
    uint32_t *at = mapat (&q->number, e);

    if (!*at)
    {
        push (&q->exprs, e);
        *at = q->exprs.n;
    }

    return *at;
}

/* The most expressions of a question.  */
#define mostexprs 48

/* Find all that can matter for A and B.  */
static void
gather (struct question *q, uint32_t a, uint32_t b)
{
    map_t seen = { 0 };

    include (q, a);
    include (q, b);

    for (uint32_t i = 0; i < q->exprs.n && q->exprs.n < mostexprs; i++)
    {
        uint32_t e = q->exprs.at[i];
        struct shown x = v.all.at[e];

        if (x.shape == h_bin && x.op <= o_rem)
        {
            include (q, x.a);
            include (q, x.b);
        }

        /* Everybody knows the constants, so they connect nothing.  */
        if (x.shape == h_const)
            continue;

        eachfact (e)
        {
            uint32_t *at = mapat (&seen, i_);

            if (*at)
                continue;

            *at = 1;
            push (&q->facts, i_);
            include (q, v.facts.at[i_].a);
            include (q, v.facts.at[i_].b);
        }
    }

    free (seen.keys);
    free (seen.values);
}

/* Return the number N for Z3.  */
static Z3_ast
numeral (wide_t n)
{
    char text[48], *at = text + sizeof text - 1;
    uwide_t left = n < 0 ? -(uwide_t)n : (uwide_t)n;

    *at = 0;

    do
        *--at = '0' + (int)(left % 10);
    while (left /= 10);

    if (n < 0)
        *--at = '-';

    return z.mk_numeral (z.c, at, z.sort);
}

/* Return `a op b` for Z3.  */
static Z3_ast
relation (uint8_t op, Z3_ast a, Z3_ast b)
{
    return op == o_lt   ? z.mk_lt (z.c, a, b)
           : op == o_le ? z.mk_le (z.c, a, b)
           : op == o_eq ? z.mk_eq (z.c, a, b)
                        : z.mk_not (z.c, z.mk_eq (z.c, a, b));
}

/* Ask Z3 the question Q, whether `a op b`.  */
static bool
ask (const struct question *q, uint8_t op, uint32_t a, uint32_t b)
{
    if (!startz3 ())
        return false;

    Z3_ast at[q->exprs.n];

    z.solver_push (z.c, z.s);

    for (uint32_t i = 0; i < q->exprs.n; i++)
    {
        const struct shown *x = v.all.at + q->exprs.at[i];

        if (x->shape == h_const)
        {
            at[i] = numeral (x->low);
            continue;
        }

        at[i] = z.mk_const (z.c, z.mk_int_symbol (z.c, i), z.sort);

        if (x->low != nolow)
            z.solver_assert (z.c, z.s, z.mk_le (z.c, numeral (x->low), at[i]));

        if (x->high != nohigh)
            z.solver_assert (z.c, z.s, z.mk_le (z.c, at[i], numeral (x->high)));
    }

    for (uint32_t i = 0; i < q->exprs.n; i++)
    {
        const struct shown *x = v.all.at + q->exprs.at[i];
        uint32_t left = mapget (&q->number, x->a);
        uint32_t right = mapget (&q->number, x->b);

        if (x->shape != h_bin || x->op > o_rem || !left || !right)
            continue;

        Z3_ast sides[] = { at[left - 1], at[right - 1] };
        Z3_ast value = x->op == o_add   ? z.mk_add (z.c, 2, sides)
                       : x->op == o_sub ? z.mk_sub (z.c, 2, sides)
                       : x->op == o_mul ? z.mk_mul (z.c, 2, sides)
                       : x->op == o_div ? z.mk_div (z.c, sides[0], sides[1])
                                        : z.mk_mod (z.c, sides[0], sides[1]);

        z.solver_assert (z.c, z.s, z.mk_eq (z.c, at[i], value));
    }

    for (uint32_t i = 0; i < q->facts.n; i++)
    {
        const struct fact *f = v.facts.at + q->facts.at[i];
        uint32_t left = mapget (&q->number, f->a);
        uint32_t right = mapget (&q->number, f->b);

        if (left && right)
            z.solver_assert (z.c, z.s,
                             relation (f->op, at[left - 1], at[right - 1]));
    }

    z.solver_assert (
        z.c, z.s,
        z.mk_not (z.c, relation (op, at[mapget (&q->number, a) - 1],
                                 at[mapget (&q->number, b) - 1])));

    bool good = z.solver_check (z.c, z.s) == Z3_L_FALSE;

    z.solver_pop (z.c, z.s, 1);

    return good;
}

/* Read the answers of earlier runs.  */
static void
loadanswers (void)
{
    size_t size;
    char *text = cacheload ((lemkey_t){ 0, 0 }, "proofs", &size);

    isloaded = true;

    if (!text)
        return;

    for (size_t i = 0; i + 16 <= size; i += 16)
    {
        uint64_t entry[2];

        memcpy (entry, text + i, 16);

        if (entry[0])
            *mapat (&answers, entry[0]) = entry[1] == 2 ? 2 : 1;
    }

    free (text);
}

void
proveclose (void)
{
    if (!ischanged)
        return;

    uint64_t *all = malloc ((size_t)answers.n * 16 + 16);
    uint32_t n = 0;

    if (!all)
        return;

    for (uint32_t i = 0; i < answers.cap; i++)
        if (answers.keys[i])
        {
            all[n++] = answers.keys[i];
            all[n++] = answers.values[i];
        }

    cachesave ((lemkey_t){ 0, 0 }, "proofs", all, (size_t)n * 8);
    free (all);
}

/* Return whether Z3 proves `a op b`, now or in an earlier run.  */
static bool
byz3 (uint8_t op, uint32_t a, uint32_t b)
{
    struct question q = { 0 };

    if (!isloaded)
        loadanswers ();

    gather (&q, a, b);
    keyadd (&q.key, moststeps, sizeof moststeps);
    keynum (&q.key, op);

    /* The question only depends on numbers of its own.  */
    for (uint32_t i = 0; i < q.exprs.n; i++)
    {
        const struct shown *x = v.all.at + q.exprs.at[i];
        wide_t range[] = { x->low, x->high };

        keyadd (&q.key, range, sizeof range);
        keynum (&q.key, x->shape * 64 + x->op);

        if (x->shape == h_bin && x->op <= o_rem)
        {
            keynum (&q.key, mapget (&q.number, x->a));
            keynum (&q.key, mapget (&q.number, x->b));
        }
    }

    for (uint32_t i = 0; i < q.facts.n; i++)
    {
        const struct fact *f = v.facts.at + q.facts.at[i];

        keynum (&q.key, f->op);
        keynum (&q.key, mapget (&q.number, f->a));
        keynum (&q.key, mapget (&q.number, f->b));
    }

    uint32_t *at = mapat (&answers, q.key.a | 1);

    if (*at)
        proofs.fromcache++;
    else
    {
        *at = ask (&q, op, a, b) ? 2 : 1;
        ischanged = true;
    }

    free (q.exprs.at);
    free (q.facts.at);
    free (q.number.keys);
    free (q.number.values);

    return *at == 2;
}

/* Return whether Z3 proves that E is TRUTH.  */
static bool
asked (uint32_t e, bool truth)
{
    struct shown x = v.all.at[e];

    if (x.shape == h_not)
        return asked (x.a, !truth);

    if (x.shape == h_bin && (x.op == o_and || x.op == o_or))
        return (x.op == o_and) == truth
                   ? asked (x.a, truth) && asked (x.b, truth)
                   : asked (x.a, truth) || asked (x.b, truth);

    if (x.shape != h_bin || x.op < o_eq || x.op > o_le)
        return false;

    return truth          ? byz3 (x.op, x.a, x.b)
           : x.op == o_lt ? byz3 (o_le, x.b, x.a)
           : x.op == o_le ? byz3 (o_lt, x.b, x.a)
           : x.op == o_eq ? byz3 (o_ne, x.a, x.b)
                          : byz3 (o_eq, x.a, x.b);
}

/* Checks.  */

const char *const reasons[]
    = { "this overflows",
        "this divides by zero",
        "this shifts by too many bits",
        "this index is out of bounds",
        "this value does not fit its type",
        "this call breaks a condition of the function",
        "this result breaks a condition of the function",
        "this breaks the invariant of the struct",
        "this assertion fails",
        "this ends the program" };

/* Return whether the result of S always fits its type.  */
static bool
fits (const stmt_t *s, bool isasking)
{
    type_t t = baseof (v.m->places.at[s->dst].type);

    if (T (t)->bits > 64)
        return v.dead;

    wide_t min = typemin (t), max = typemax (t), a[2], b[2], low, high;
    uint32_t x = s->kind == s_un ? constof (0) : exprof (s->a);
    uint32_t y = s->kind == s_un ? exprof (s->a) : exprof (s->b);
    op_t op = s->kind == s_un ? o_sub : (op_t)s->op;

    if (v.dead)
        return true;

    rangeof (x, a, 3);
    rangeof (y, b, 3);

    if (op == o_div || op == o_rem)
        return a[0] > min || b[0] > -1 || b[1] < -1;

    if (combine (op, a, b, &low, &high) && low >= min && high <= max)
        return true;

    if (combine (op, a, b, &low, &high) && low <= high
        && (low > max || high < min))
        fail (s->pos, "%s", reasons[s->why]);

    if (T (t)->issigned || op == o_mul)
        return false;

    /* a + b <= max if a <= max - b, and a - b >= 0 if b <= a.  */
    if (op == o_sub)
        return below (y, x, 0, 5) || (isasking && byz3 (o_le, y, x));

    return below (x, constof (max), b[1], 4)
           || below (y, constof (max), a[1], 4);
}

/* Try the check of S, which nobody has proven yet.  */
static void
trycheck (stmt_t *s)
{
    bool isown = s->why >= y_refine && s->why <= y_assert;
    bool isasking = v.isstrict || isown, good, isbad = false;
    uint32_t e = 0;

    proofs.all++;
    v.steps = mosttries;

    if (s->kind == s_check)
    {
        e = exprof (s->a);
        good = istrue (e, true);
        v.steps = mosttries;
        isbad = !good && s->why != y_assert && s->why != y_panic
                && istrue (e, false);
    }
    else if (s->kind == s_bound)
    {
        uint32_t a = exprof (s->a), b = exprof (s->b);

        good = holds (o_lt, a, b);
        v.steps = mosttries;
        isbad = !good && holds (o_le, b, a);
        e = binof (o_lt, a, b, ty_bool, true);
    }
    else
    {
        good = fits (s, false);

        if (!good && isasking && fits (s, true))
        {
            proofs.byz3++;
            s->check = x_never;
            return;
        }
    }

    if (good)
        proofs.byrange++;
    else if (isbad)
        fail (s->pos, "%s", reasons[s->why]);
    else if (isasking && e && asked (e, true))
    {
        proofs.byz3++;
        good = true;
    }
    else if (v.isstrict)
        fail (s->pos,
              "nothing proves that %s never happens here, which "
              "`#[no_panic]` needs",
              s->why == y_over    ? "an overflow"
              : s->why == y_zero  ? "a division by zero"
              : s->why == y_shift ? "a shift by too many bits"
              : s->why == y_bound ? "an index out of bounds"
              : s->why == y_panic ? "this"
                                  : "a broken condition");
    else
    {
        proofs.left++;

        if (options.ischecks && s->pos)
            note (s->pos, "%s, unless this is checked at run time",
                  reasons[s->why]);
    }

    s->check = good ? x_never : x_checked;
}

/* Return the statement that has just made the struct to which statement I of X
   refers, or NULL.  */
static stmt_t *
makerof (const block_t *x, uint32_t i)
{
    const stmt_t *s = x->stmts.at + i;
    const place_t *p = v.m->places.at + s->place;

    if (s->kind != s_ref || s->op || p->n
        || T (baseof (p->type))->kind != t_struct || !i)
        return NULL;

    /* Between the two there are only references to it.  */
    while (i-- > 0)
    {
        stmt_t *y = x->stmts.at + i;

        if (y->kind == s_make && !v.m->places.at[y->dst].n
            && v.m->places.at[y->dst].local == p->local)
            return y;

        if (y->kind != s_ref || y->op)
            return NULL;
    }

    return NULL;
}

/* Walk the block B, and then all that it dominates.  */
static void
walk (uint32_t b, const uint32_t *child, const uint32_t *next)
{
    block_t *x = v.m->blocks.at + b;
    uint32_t nfacts = v.facts.n, dead = v.dead;

    if (x->from.n == 1)
    {
        const block_t *from = v.m->blocks.at + x->from.at[0];

        if (from->end == e_if && from->to[0] != from->to[1] && from->cond)
            learn (exprof (from->cond), from->to[0] == b);
    }

    for (uint32_t i = 0; i < x->stmts.n; i++)
    {
        stmt_t *s = x->stmts.at + i;

        if (s->check == x_open)
            trycheck (s);

        /* What is known of a division is kept, so it may only depend on what
           holds here, and not on what holds where it is used first.  */
        if (s->kind == s_bin && s->dst && (s->op == o_div || s->op == o_rem)
            && setof (v.m->places.at[s->dst].local) == s)
            localof (v.m->places.at[s->dst].local);

        /* Whoever gets behind a check knows that it held.  */
        if (s->kind == s_check || s->kind == s_assume)
            learn (exprof (s->a), true);
        else if (s->kind == s_bound)
            pushfact (o_lt, exprof (s->a), exprof (s->b));
    }

    for (uint32_t c = child[b]; c; c = next[c])
        walk (c, child, next);

    popfacts (nfacts);
    v.dead = dead;
}

void
prove (inst_t i)
{
    mir_t *m = F (i)->mir;
    decl_t d = F (i)->decl;
    bool isneeded = false;
    uint32_t *child = calloc (m->blocks.n, sizeof *child);
    uint32_t *next = calloc (m->blocks.n, sizeof *next);

    if (!child || !next)
        die ("there is no memory");

    v.m = m;
    v.inst = i;
    v.dead = 0;
    v.isahead = false;
    v.isstrict = d && attrof (D (d)->attrs, "no_panic");
    v.all.n = v.facts.n = v.of.n = v.sets.n = v.makes.n = 0;
    push (&v.all, (struct shown){ 0 });
    push (&v.facts, (struct fact){ 0 });
    v.known.n = 0;

    if (v.known.cap)
        memset (v.known.keys, 0, v.known.cap * sizeof *v.known.keys),
            memset (v.known.values, 0, v.known.cap * sizeof *v.known.values);

    for (uint32_t k = 0; k < m->locals.n; k++)
    {
        push (&v.sets, NULL);
        push (&v.makes, NULL);
    }

    for (uint32_t k = m->order.n; k-- > 0;)
    {
        uint32_t b = m->order.at[k];
        block_t *x = m->blocks.at + b;

        if (k)
        {
            next[b] = child[x->idom];
            child[x->idom] = b;
        }

        for (uint32_t j = 0; j < x->stmts.n; j++)
        {
            stmt_t *s = x->stmts.at + j;

            isneeded |= s->check == x_open;

            if (s->dst && !m->places.at[s->dst].n)
            {
                v.sets.at[m->places.at[s->dst].local] = s;
                v.makes.at[m->places.at[s->dst].local] = makerof (x, j);
            }
        }
    }

    if (isneeded)
        walk (1, child, next);

    free (child);
    free (next);
}
