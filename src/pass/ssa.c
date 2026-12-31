/* ssa.c - Sets each value only once.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A function begins with locals that may change.  After `ssa`, each number and
   pointer that has no address is set in one place only, so prove.c can reason
   about them, and LLVM needs no pass to find them again.  */

#include "lem.h"

/* SSA.  */

struct phi
{
    uint32_t block, local, list;
    uint32_t next; /* The next one of this block, plus 1.  */
};

struct version
{
    mir_t *m;
    uint32_t nold;   /* The locals from before.  */
    bool *ismany;    /* They are set in several places.  */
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

/* Return whether the local L gets new values.  One that is only set once, or a
   parameter that never is, has the same value wherever it has one, as own.c
   found that nothing reads it before.  Most locals are like that.  */
static bool
isvalue (const struct version *v, uint32_t l)
{
    return l < v->nold && v->ismany[l];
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

    push (&v->phis, (struct phi){ b, x, list, 0 });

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
        uint32_t old = m->places.at[indexof (*o)].local;
        uint32_t p = renameplace (data, indexof (*o));

        /* Without a value, nothing uses the result.  */
        *o = !old || m->places.at[p].local ? opnd (kindof (*o), p) : 0;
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

/* Return the last local that L is a copy of.  */
static uint32_t
lastof (const struct version *v, uint32_t l)
{
    for (opnd_t o; (o = v->same.at[l]) && kindof (o) != v_const;)
        l = v->m->places.at[indexof (o)].local;

    return l;
}

/* Replace copies among the locals of PLACE.  */
static void
resolveplace (struct version *v, uint32_t place)
{
    mir_t *m = v->m;
    place_t *p = m->places.at + place;

    if (!p->n)
        return;

    p->local = lastof (v, p->local);

    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t *x = m->projs.at + p->first + i;

        if (x->kind == p_index)
            x->a = lastof (v, x->a);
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

/* Let blocks return a value that they name, if the result is one, so that it is
   renamed as all others.  */
static void
nameresult (mir_t *m)
{
    type_t t = m->locals.at[0].type;

    if (!t || !isscalar (t) || !layout (t)->size)
        return;

    local_t l = m->locals.at[0];
    uint32_t at = m->locals.n;

    push (&m->locals, l);

    for (uint32_t i = 1; i < m->places.n; i++)
        if (!m->places.at[i].local)
            m->places.at[i].local = at;

    eachblock (number, m)
    {
        block_t *b = m->blocks.at + number;

        if (b->end == e_return)
            b->cond = opnd (v_copy, addplace (m, at));
    }
}

void
ssa (mir_t *m)
{
    nameresult (m);

    struct version v = { .m = m, .nold = m->locals.n };

    v.ismany = zeros (v.nold, sizeof *v.ismany);
    v.now = zeros (v.nold, sizeof *v.now);
    v.since = zeros (v.nold, sizeof *v.since);

    for (uint32_t i = 0; i < v.nold; i++)
    {
        local_t *l = m->locals.at + i;

        l->isvalue = i && !l->isborrowed && isscalar (l->type);
        push (&v.same, 0);
        push (&v.old, i);

        /* SINCE counts how often each is set, at first.  */
        v.since[i] = l->isparam;
    }

    eachblock (number, m)
    {
        const block_t *b = m->blocks.at + number;

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            const place_t *p = m->places.at + b->stmts.at[k].dst;

            if (b->stmts.at[k].dst && !p->n)
                v.since[p->local]++;
        }
    }

    for (uint32_t i = 0; i < v.nold; i++)
    {
        v.ismany[i] = m->locals.at[i].isvalue && v.since[i] != 1;
        v.since[i] = 0;
    }

    /* First each statement sets a new value, and then all find the values that
       they read.  */
    eachblock (number, m)
    {
        block_t *b = m->blocks.at + number;

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            uint32_t dst = b->stmts.at[k].dst;
            uint32_t l = dst ? m->places.at[dst].local : 0;

            if (!l || m->places.at[dst].n || !isvalue (&v, l))
                continue;

            uint32_t x = newvalue (&v, l);

            b->stmts.at[k].dst = addplace (m, x);
            *mapat (&v.last, pair (number, l)) = x;
        }
    }

    eachblock (number, m)
    {
        block_t *b = m->blocks.at + number;

        v.block = number;

        eachstmt (s, b)
        {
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
    eachblock (number, m)
    {
        block_t *b = m->blocks.at + number;

        eachstmt (s, b)
        {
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
    uint32_t *first = zeros (m->blocks.n, sizeof *first);

    for (uint32_t k = v.phis.n; k-- > 0;)
        if (!v.same.at[v.phis.at[k].local])
        {
            v.phis.at[k].next = first[v.phis.at[k].block];
            first[v.phis.at[k].block] = k + 1;
        }

    eachblock (number, m)
    {
        block_t *b = m->blocks.at + number;
        uint32_t n = 0;

        if (first[number])
        {
            block_t new = *b;

            new.stmts.at = NULL;
            new.stmts.n = new.stmts.cap = 0;

            for (uint32_t k = first[number]; k; k = v.phis.at[k - 1].next)
                push (&new.stmts,
                      (stmt_t){ .kind = s_phi,
                                .dst = addplace (m, v.phis.at[k - 1].local),
                                .list = v.phis.at[k - 1].list });

            for (uint32_t k = 0; k < b->stmts.n; k++)
                push (&new.stmts, b->stmts.at[k]);

            vecdrop (&b->stmts);
            *b = new;
        }

        for (uint32_t k = 0; k < b->stmts.n; k++)
            if (b->stmts.at[k].kind != s_none)
            {
                stmt_t *s = b->stmts.at + n++;

                *s = b->stmts.at[k];
                eachopnd (m, s, resolvecopy, &v);
            }

        b->stmts.n = n;

        resolvecopy (m, &b->cond, &v);
    }

    for (uint32_t i = 0; i < m->places.n; i++)
        resolveplace (&v, i);

    done (first);
    done (v.ismany);
    done (v.now);
    done (v.since);
    vecdrop (&v.phis);
    vecdrop (&v.same);
    vecdrop (&v.old);
    mapdrop (&v.last);
    mapdrop (&v.first);
}
