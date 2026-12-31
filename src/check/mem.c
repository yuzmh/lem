/* mem.c - What memory holds, as far as the prover knows.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Two reads of `self.len` give the same if nothing between them can write to
   it.  So while the prover walks a block, this keeps a short list of places and
   the expressions of what is in them.  A write takes those out that it could
   change, and a call nearly all.

   Which places can be the same follows from the rules of references: what a
   parameter with `&mut` points to is reached by nothing else, but by what was
   made of that parameter.  */

#include "check/prove.h"

/* The most places that are known at the same time.  */
#define mostheld 16

/* What the way to a place begins with.  */
enum root
{
    r_unknown,
    r_local, /* The memory of a local.  */
    r_param, /* What a parameter refers to.  */
    r_raw    /* A pointer that came from memory.  */
};

/* Return the statement that sets the value L if this is a reference to a place,
   or NULL.  */
static const stmt_t *
referring (uint32_t l)
{
    const stmt_t *s = v.m->locals.at[l].isvalue ? setof (l) : NULL;

    return s && s->kind == s_ref ? s : NULL;
}

/* Return whether the way to P always leads to the same memory, so that only
   what is there can change.  */
static bool
isfixed (const place_t *p)
{
    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t x = v.m->projs.at[p->first + i];

        if ((x.kind == p_deref && (i || !v.m->locals.at[p->local].isvalue))
            || (x.kind == p_index && !v.m->locals.at[x.a].isvalue))
            return false;
    }

    return true;
}

/* Return PLACE without the references that lead to it here.  */
static uint32_t
plainof (uint32_t place)
{
    for (int depth = 0; depth < 8; depth++)
    {
        place_t p = v.m->places.at[place];
        const stmt_t *s = p.n && v.m->projs.at[p.first].kind == p_deref
                              ? referring (p.local)
                              : NULL;

        if (!s || !isfixed (v.m->places.at + s->place))
            break;

        uint32_t to = s->place;

        for (uint32_t i = 1; i < p.n; i++)
        {
            proj_t x = v.m->projs.at[p.first + i];

            to = addstep (v.m, to, x.kind, x.a, p.type);
        }

        /* Only the last step has the type of the whole.  */
        place = to;
    }

    return place;
}

/* Return whether A and B are the same place.  */
static bool
issame (uint32_t a, uint32_t b)
{
    /* A search for the number of an element can add places.  */
    place_t x = v.m->places.at[a], y = v.m->places.at[b];

    if (x.local != y.local || x.n != y.n)
        return false;

    for (uint32_t i = 0; i < x.n; i++)
    {
        proj_t p = v.m->projs.at[x.first + i], q = v.m->projs.at[y.first + i];

        if (p.kind != q.kind
            || (p.a != q.a
                && (p.kind != p_index || localof (p.a) != localof (q.a))))
            return false;
    }

    return true;
}

/* Return whether there is a reference or a pointer behind the first I steps of
   P.  */
static bool
isleaving (const place_t *p, uint32_t i)
{
    for (; i < p->n; i++)
        if (v.m->projs.at[p->first + i].kind == p_deref)
            return true;

    return false;
}

/* Return whether A and B, which begin with the same local, can have memory in
   common.  Behind a pointer in one field there can be another field.  */
static bool
meets (const place_t *a, const place_t *b)
{
    for (uint32_t i = 0; i < a->n && i < b->n; i++)
    {
        proj_t p = v.m->projs.at[a->first + i], q = v.m->projs.at[b->first + i];

        if (p.kind == p_field && q.kind == p_field && p.a != q.a)
            return isleaving (a, i) || isleaving (b, i);

        if (p.kind != q.kind || p.a != q.a)
            return true;
    }

    return true;
}

/* Return how many references and pointers are on the way to P.  */
static uint32_t
derefs (const place_t *p)
{
    uint32_t n = 0;

    for (uint32_t i = 0; i < p->n; i++)
        n += v.m->projs.at[p->first + i].kind == p_deref;

    return n;
}

/* Return what the way to P begins with.  */
static enum root
rootof_ (const place_t *p)
{
    uint32_t n = derefs (p), l = p->local;

    if (!n)
        return r_local;

    if (n > 1 || v.m->projs.at[p->first].kind != p_deref
        || !v.m->locals.at[l].isvalue)
        return r_unknown;

    if (v.m->locals.at[l].isparam
        && T (baseof (v.m->locals.at[l].type))->kind == t_ref)
        return r_param;

    /* A pointer can be moved on, and be of another type.  */
    for (int depth = 0; depth < 8; depth++)
    {
        const stmt_t *s = setof (l);

        if (!s
            || (s->kind != s_use && s->kind != s_cast
                && (s->kind != s_offset || s->list))
            || kindof (s->a) == v_const)
            return r_unknown;

        const place_t *from = v.m->places.at + indexof (s->a);

        if (T (baseof (from->type))->kind != t_ptr)
            return r_unknown;

        if (from->n)
            return derefs (from) ? r_raw : r_unknown;

        if (!v.m->locals.at[from->local].isvalue)
            return r_unknown;

        l = from->local;
    }

    return r_unknown;
}

/* Return whether a write to W can change what is in E.  */
static bool
changes (uint32_t w, uint32_t e)
{
    const place_t *a = v.m->places.at + w, *b = v.m->places.at + e;

    if (a->local == b->local)
        return meets (a, b);

    enum root x = rootof_ (a), y = rootof_ (b);

    if (y == r_local)
        return x != r_local && x != r_param
               && v.m->locals.at[b->local].isborrowed;

    if (y == r_param)
        return x != r_local && x != r_param && (x != r_raw || v.hasraw);

    return true;
}

void
memstart (uint32_t b)
{
    const nums_t *from = &v.m->blocks.at[b].from;
    struct span old
        = from->n == 1 && b != 1 ? v.ends[from->at[0]] : (struct span){ 0, 0 };

    v.held = (struct span){ v.memory.n, old.n };

    for (uint32_t i = 0; i < old.n; i++)
    {
        struct held x = v.memory.at[old.at + i];

        push (&v.memory, x);
    }
}

uint32_t *
memof (uint32_t place)
{
    uint32_t at = plainof (place);

    if (!isfixed (v.m->places.at + at))
        return NULL;

    for (uint32_t i = v.held.n; i-- > 0;)
    {
        struct held *x = v.memory.at + v.held.at + i;

        if (issame (x->place, at))
            return &x->is;
    }

    if (v.held.n == mostheld)
        return NULL;

    push (&v.memory, (struct held){ at, 0 });
    v.held.n++;

    return &v.memory.at[v.memory.n - 1].is;
}

/* Take those out that WRITTEN can change, or if it is 0, a call.  */
static void
forget (uint32_t written)
{
    uint32_t n = 0;

    for (uint32_t i = 0; i < v.held.n; i++)
    {
        struct held x = v.memory.at[v.held.at + i];
        const place_t *p = v.m->places.at + x.place;
        bool isgone = written
                          ? changes (written, x.place)
                          : derefs (p) || v.m->locals.at[p->local].isborrowed;

        if (!isgone)
            v.memory.at[v.held.at + n++] = x;
    }

    v.held.n = n;
    v.memory.n = v.held.at + n;
}

void
memafter (const stmt_t *s)
{
    uint32_t is = 0;

    switch (s->kind)
    {
    case s_call:
    case s_drop:
    case s_atomic:
    case s_asm:
    case s_copy:
        forget (0);
        break;

    case s_use:
        if (s->dst && isscalar (v.m->places.at[s->dst].type))
            is = exprof (s->a);
        break;
    }

    if (!s->dst)
        return;

    const place_t *p = v.m->places.at + s->dst;

    if (!p->n && v.m->locals.at[p->local].isvalue)
        return;

    uint32_t to = plainof (s->dst);

    forget (to);

    uint32_t *at = is ? memof (to) : NULL;

    if (at)
        *at = is;
}
