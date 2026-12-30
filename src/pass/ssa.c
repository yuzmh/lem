/* ssa.c - Sets each value only once.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A function begins with locals that may change.  After `ssa`, each number and
   pointer that has no address is set in one place only, so prove.c can reason
   about them, and LLVM needs no pass to find them again.  */

#include "lem.h"
#include <stdlib.h>

/* SSA.  */

struct phi
{
    uint32_t block, local, list;
};

struct version
{
    mir_t *m;
    uint32_t nold;   /* The locals from before.  */
    map_t last;      /* The value of a local at the end of a block.  */
    map_t first;     /* The same at its start, plus 1.  */
    uint32_t *now;   /* The value in this block, */
    uint32_t *since; /* if this is its number.  */
    uint32_t block;
    vec (struct phi) phis;
    nums_t same; /* What each value is a copy of, or 0.  */
    nums_t old;  /* The local that it was before.  */
};

#define pair(b, l) ((uint64_t)(b) << 32 | (l))

/* Return whether the local L gets values.  */
static bool
isvalue (const struct version *v, uint32_t l)
{
    return l < v->nold && v->m->locals.at[l].isvalue;
}

/* Return a new value for the local L.  */
static uint32_t
newvalue (struct version *v, uint32_t l)
{
    local_t x = v->m->locals.at[l];

    x.isparam = false;
    push (&v->m->locals, x);
    push (&v->same, 0);
    push (&v->old, l);

    return v->m->locals.n - 1;
}

/* Return the value of L where block B starts, or 0 if it has none.  */
static uint32_t
atstart (struct version *v, uint32_t b, uint32_t l)
{
    mir_t *m = v->m;
    uint32_t *known = mapat (&v->first, pair (b, l));

    if (*known)
        return *known - 1;

    if (b == 1)
    {
        uint32_t x = m->locals.at[l].isparam ? l : 0;

        *known = x + 1;

        /* Nothing leads to the first block, as generate makes it.  */
        return x;
    }

    const nums_t *from = &m->blocks.at[b].from;
    uint32_t x;

    if (from->n == 1)
    {
        uint32_t *last = mapat (&v->last, pair (from->at[0], l));

        x = *last ? *last : atstart (v, from->at[0], l);
        *mapat (&v->first, pair (b, l)) = x + 1;

        return x;
    }

    x = newvalue (v, l);
    *known = x + 1;

    uint32_t list = m->lists.n, n = from->n;

    push (&m->lists, 2 * n);

    for (uint32_t i = 0; i < 2 * n; i++)
        push (&m->lists, 0);

    push (&v->phis, (struct phi){ b, x, list });

    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t p = m->blocks.at[b].from.at[i];
        uint32_t *last = mapat (&v->last, pair (p, l));
        uint32_t y = *last ? *last : atstart (v, p, l);

        m->lists.at[list + 1 + 2 * i] = p;
        m->lists.at[list + 2 + 2 * i] = y ? opnd (v_copy, addplace (m, y)) : 0;
    }

    return x;
}

/* Return the value of L here.  */
static uint32_t
nowof (struct version *v, uint32_t l)
{
    if (v->since[l] != v->block)
    {
        v->since[l] = v->block;
        v->now[l] = atstart (v, v->block, l);
    }

    return v->now[l];
}

/* Return PLACE, which is read here, with values for its locals.  */
static uint32_t
renameplace (struct version *v, uint32_t place)
{
    mir_t *m = v->m;
    place_t p = m->places.at[place];
    bool isnew = isvalue (v, p.local);

    if (isnew)
        p.local = nowof (v, p.local);

    for (uint32_t i = 0; i < p.n; i++)
    {
        proj_t x = m->projs.at[p.first + i];

        if (x.kind != p_index || !isvalue (v, x.a))
            continue;

        uint32_t first = m->projs.n;

        for (uint32_t k = 0; k < p.n; k++)
        {
            proj_t y = m->projs.at[p.first + k];

            push (&m->projs, y);
        }

        m->projs.at[first + i].a = nowof (v, x.a);
        p.first = first;
        isnew = true;
    }

    if (!isnew)
        return place;

    push (&m->places, p);

    return m->places.n - 1;
}

/* Rename the operand O.  */
static void
renameopnd (mir_t *m, opnd_t *o, void *data)
{
    if (kindof (*o) == v_copy || kindof (*o) == v_move)
    {
        uint32_t p = renameplace (data, indexof (*o));

        /* Without a value, nothing uses the result.  */
        *o = m->places.at[p].local ? opnd (kindof (*o), p) : 0;
    }
}

/* Return what V is in the end.  */
static opnd_t
sameas (struct version *v, uint32_t l)
{
    opnd_t o = v->same.at[l];

    while (o && kindof (o) != v_const)
    {
        uint32_t next = v->m->places.at[indexof (o)].local;

        if (!v->same.at[next])
            break;

        o = v->same.at[next];
    }

    return o;
}

/* Replace copies in the operand O.  */
static void
resolvecopy (mir_t *m, opnd_t *o, void *data)
{
    struct version *v = data;

    if (kindof (*o) != v_copy && kindof (*o) != v_move)
        return;

    place_t p = m->places.at[indexof (*o)];

    if (!p.n && v->same.at[p.local])
        *o = sameas (v, p.local);
}

/* Replace copies among the locals of PLACE.  */
static void
resolveplace (struct version *v, uint32_t place)
{
    mir_t *m = v->m;
    place_t *p = m->places.at + place;

    if (!p->n)
        return;

    opnd_t o = sameas (v, p->local);

    if (o && kindof (o) != v_const)
        p->local = m->places.at[indexof (o)].local;

    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t *x = m->projs.at + p->first + i;

        if (x->kind != p_index)
            continue;

        o = sameas (v, x->a);

        if (o && kindof (o) != v_const)
            x->a = m->places.at[indexof (o)].local;
    }
}

/* Find phis that always give the same value.  */
static void
joinphis (struct version *v)
{
    mir_t *m = v->m;

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t i = 0; i < v->phis.n; i++)
        {
            struct phi *x = v->phis.at + i;
            const uint32_t *list = m->lists.at + x->list;
            opnd_t only = 0;
            bool good = true;

            if (v->same.at[x->local])
                continue;

            for (uint32_t k = 2; good && k <= list[0]; k += 2)
            {
                opnd_t o = list[k];

                resolvecopy (m, &o, v);

                if (!o)
                    good = false;
                else if (kindof (o) != v_const
                         && m->places.at[indexof (o)].local == x->local)
                    continue;
                else if (!only)
                    only = o;
                else if (o != only
                         && (kindof (o) == v_const || kindof (only) == v_const
                             || m->places.at[indexof (o)].local
                                    != m->places.at[indexof (only)].local))
                    good = false;
            }

            if (good && only)
            {
                v->same.at[x->local] = only;
                isnew = true;
            }
        }
    }
}

void
ssa (mir_t *m)
{
    struct version v = { .m = m, .nold = m->locals.n };

    v.now = calloc (v.nold, sizeof *v.now);
    v.since = calloc (v.nold, sizeof *v.since);

    if (!v.now || !v.since)
        die ("there is no memory");

    for (uint32_t i = 0; i < v.nold; i++)
    {
        local_t *l = m->locals.at + i;

        l->isvalue = i && !l->isborrowed && isscalar (l->type);
        push (&v.same, 0);
        push (&v.old, i);
    }

    /* First each statement sets a new value, and then all find the values that
       they read.  */
    for (uint32_t i = 0; i < m->order.n; i++)
    {
        block_t *b = m->blocks.at + m->order.at[i];

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            uint32_t dst = b->stmts.at[k].dst;
            uint32_t l = dst ? m->places.at[dst].local : 0;

            if (!l || m->places.at[dst].n || !isvalue (&v, l))
                continue;

            uint32_t x = newvalue (&v, l);

            b->stmts.at[k].dst = addplace (m, x);
            *mapat (&v.last, pair (m->order.at[i], l)) = x;
        }
    }

    for (uint32_t i = 0; i < m->order.n; i++)
    {
        uint32_t number = m->order.at[i];
        block_t *b = m->blocks.at + number;

        v.block = number;

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            stmt_t *s = b->stmts.at + k;

            eachopnd (m, s, renameopnd, &v);

            if (s->place)
                s->place = renameplace (&v, s->place);

            if (!s->dst)
                continue;

            uint32_t l = m->places.at[s->dst].local;

            if (!m->places.at[s->dst].n && l >= v.nold)
            {
                v.now[v.old.at[l]] = l;
                v.since[v.old.at[l]] = number;
            }
            else
                s->dst = renameplace (&v, s->dst);
        }

        renameopnd (m, &b->cond, &v);
    }

    joinphis (&v);

    /* Copies need no statement.  */
    for (uint32_t i = 0; i < m->order.n; i++)
    {
        block_t *b = m->blocks.at + m->order.at[i];

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            stmt_t *s = b->stmts.at + k;

            if (s->kind != s_use || m->places.at[s->dst].n)
                continue;

            uint32_t l = m->places.at[s->dst].local;
            const place_t *from = m->places.at + indexof (s->a);

            if (m->locals.at[l].isvalue
                && (kindof (s->a) == v_const
                    || (!from->n && m->locals.at[from->local].isvalue)))
            {
                v.same.at[l] = s->a;

                /* An index still needs a local for a constant.  */
                if (kindof (s->a) != v_const)
                    s->kind = s_none;
            }
        }
    }

    joinphis (&v);

    /* Write the phis before the statements of their blocks.  */
    for (uint32_t i = 0; i < m->order.n; i++)
    {
        uint32_t number = m->order.at[i];
        block_t *b = m->blocks.at + number, new = *b;

        new.stmts.at = NULL;
        new.stmts.n = new.stmts.cap = 0;

        if (b->from.n > 1)
            for (uint32_t k = 0; k < v.phis.n; k++)
                if (v.phis.at[k].block == number
                    && !v.same.at[v.phis.at[k].local])
                    push (&new.stmts,
                          (stmt_t){ .kind = s_phi,
                                    .dst = addplace (m, v.phis.at[k].local),
                                    .list = v.phis.at[k].list });

        for (uint32_t k = 0; k < b->stmts.n; k++)
            if (b->stmts.at[k].kind != s_none)
                push (&new.stmts, b->stmts.at[k]);

        free (b->stmts.at);
        *b = new;

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            stmt_t *s = b->stmts.at + k;

            eachopnd (m, s, resolvecopy, &v);

            if (s->place)
                resolveplace (&v, s->place);

            if (s->dst)
                resolveplace (&v, s->dst);
        }

        resolvecopy (m, &b->cond, &v);
    }

    for (uint32_t i = 0; i < m->places.n; i++)
        resolveplace (&v, i);

    free (v.now);
    free (v.since);
    free (v.phis.at);
    free (v.same.at);
    free (v.old.at);
    free (v.last.keys);
    free (v.last.values);
    free (v.first.keys);
    free (v.first.values);
}
