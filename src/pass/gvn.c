/* gvn.c - Finds values that are known, or were computed before.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   This is a value numbering over the tree of dominators: each computation is
   looked up among those that always ran before it.  It runs before prove.c,
   which then has fewer checks to look at and knows equal values as one.  */

#include "lem.h"

struct finder
{
    mir_t *m;
    opnd_t *same;    /* What each value is as well, or 0.  */
    uint32_t *chain; /* The next statement with the same hash.  */
    map_t first;     /* The first one, plus 1.  */
    vec (struct made) all;
    bool isnew; /* A branch is gone.  */
};

struct made
{
    uint32_t block;
    stmt_t s;
};

/* Return the local that O reads if this is a value, or 0.  */
static uint32_t
valuein (const mir_t *m, opnd_t o)
{
    if (kindof (o) != v_copy && kindof (o) != v_move)
        return 0;

    const place_t *p = m->places.at + indexof (o);

    return !p->n && m->locals.at[p->local].isvalue ? p->local : 0;
}

/* Return what O is in the end.  */
static opnd_t
follow (const struct finder *x, opnd_t o)
{
    for (uint32_t l; (l = valuein (x->m, o)) && x->same[l];)
        o = x->same[l];

    return o;
}

static void
followopnd (mir_t *m, opnd_t *o, void *data)
{
    (void)m;
    *o = follow (data, *o);
}

/* Follow the values among the indices of PLACE, and its first local.  */
static void
followplace (const struct finder *x, uint32_t place)
{
    mir_t *m = x->m;
    place_t *p = m->places.at + place;

    if (!p->n)
        return;

    for (uint32_t i = 0; i <= p->n; i++)
    {
        uint32_t *l = i < p->n ? &m->projs.at[p->first + i].a : &p->local;

        if (i < p->n && m->projs.at[p->first + i].kind != p_index)
            continue;

        if (!m->locals.at[*l].isvalue || !x->same[*l])
            continue;

        opnd_t o = x->same[*l];

        for (uint32_t k; (k = valuein (m, o));)
        {
            *l = k;
            o = x->same[k];
        }
    }
}

/* Return a number for O that is the same for the same value, or 0 if its value
   can change.  */
static uint64_t
hashvalue (const mir_t *m, opnd_t o)
{
    uint32_t l = valuein (m, o);

    if (l)
        return l;

    if (kindof (o) != v_const)
        return 0;

    const constant_t *c = m->constants.at + indexof (o);

    if (c->kind != c_bits)
        return 0;

    uint64_t parts[]
        = { (uint64_t)c->bits, (uint64_t)(c->bits >> 64), baseof (c->type) };

    return hashof (parts, sizeof parts, 3) | UINT64_C (1) << 63;
}

/* Return whether A and B are the same value.  */
static bool
issame (const mir_t *m, opnd_t a, opnd_t b)
{
    if (a == b)
        return true;

    uint32_t l = valuein (m, a);

    if (l || valuein (m, b))
        return l && l == valuein (m, b);

    if (kindof (a) != v_const || kindof (b) != v_const)
        return false;

    const constant_t *x = m->constants.at + indexof (a);
    const constant_t *y = m->constants.at + indexof (b);

    return x->kind == c_bits && y->kind == c_bits && x->bits == y->bits
           && baseof (x->type) == baseof (y->type);
}

/* Return the constant that O is, or NULL.  */
static const constant_t *
constantof (const mir_t *m, opnd_t o)
{
    const constant_t *c
        = kindof (o) == v_const ? m->constants.at + indexof (o) : NULL;

    return c && c->kind == c_bits ? c : NULL;
}

/* Return what S, a computation with integers, always gives, or 0.  */
static opnd_t
folded (mir_t *m, const stmt_t *s)
{
    const constant_t *a = constantof (m, s->a), *b = constantof (m, s->b);
    type_t of = baseof (opndtype (m, s->a));
    uwide_t v;

    if (s->kind != s_bin || (T (of)->kind != t_int && T (of)->kind != t_bool))
        return 0;

    if (a && b)
    {
        bool isfar = a->isfar || b->isfar;

        if (!fold (s, of, a->bits, b->bits, &v))
            return 0;

        opnd_t o = addbits (m, m->places.at[s->dst].type, v);

        m->constants.at[indexof (o)].isfar = isfar;

        return o;
    }

    if (!b || T (of)->kind != t_int)
        return 0;

    /* X and a number that changes nothing.  */
    switch ((op_t)s->op)
    {
    case o_add:
    case o_addw:
    case o_sub:
    case o_subw:
    case o_shl:
    case o_shr:
    case o_or:
    case o_xor:
        return !b->bits && valuein (m, s->a) ? s->a : 0;
    case o_mul:
    case o_mulw:
    case o_div:
        return b->bits == 1 && valuein (m, s->a) ? s->a : 0;
    default:
        return 0;
    }
}

/* Return whether block A dominates B.  */
static bool
dominates (const mir_t *m, uint32_t a, uint32_t b)
{
    while (m->blocks.at[b].order > m->blocks.at[a].order)
        b = m->blocks.at[b].idom;

    return a == b;
}

/* Return the statement before S in block B that computes or checks the same, or
   remember S and return NULL.  */
static const stmt_t *
before (struct finder *x, const stmt_t *s, uint32_t b)
{
    const mir_t *m = x->m;
    uint64_t u = hashvalue (m, s->a), w = s->b ? hashvalue (m, s->b) : 1;

    if (!u || !w)
        return NULL;

    uint32_t type = s->dst ? baseof (m->places.at[s->dst].type) : 0;
    uint64_t parts[] = { u, w, (uint64_t)type << 32 | s->kind << 8 | s->op };
    uint32_t *at = mapat (&x->first, hashof (parts, sizeof parts, 5) | 1);

    for (uint32_t i = *at; i; i = x->chain[i - 1])
    {
        const struct made *y = x->all.at + i - 1;

        if (y->s.kind == s->kind && y->s.op == s->op && issame (m, y->s.a, s->a)
            && issame (m, y->s.b, s->b)
            && (!s->dst || baseof (m->places.at[y->s.dst].type) == type)
            && dominates (m, y->block, b))
            return &y->s;
    }

    x->chain[x->all.n] = *at;
    push (&x->all, (struct made){ b, *s });
    *at = x->all.n;

    return NULL;
}

/* Look at S in block B.  */
static void
look (struct finder *x, stmt_t *s, uint32_t b)
{
    mir_t *m = x->m;
    const constant_t *c;
    uint32_t to = s->dst && !m->places.at[s->dst].n
                          && m->locals.at[m->places.at[s->dst].local].isvalue
                      ? m->places.at[s->dst].local
                      : 0;

    switch (s->kind)
    {
    case s_check:
        c = constantof (m, s->a);

        if ((c && c->bits) || before (x, s, b))
            s->kind = s_none;
        break;

    case s_bound:
        if (before (x, s, b))
            s->kind = s_none;
        break;

    case s_bin:
    case s_un:
    case s_cast:
    case s_len:
        if (!to)
            break;

        opnd_t o = folded (m, s);

        if (!o)
        {
            const stmt_t *old = before (x, s, b);

            if (old)
                o = opnd (v_copy, old->dst);
        }

        if (o)
        {
            x->same[to] = o;

            /* An index still needs a local for a constant.  */
            if (kindof (o) == v_const)
            {
                s->kind = s_use;
                s->a = o;
                s->b = 0;
                s->check = x_never;
            }
            else
                s->kind = s_none;
        }
        break;
    }
}

void
findvalues (mir_t *m)
{
    uint32_t count = 0;

    for (uint32_t i = 0; i < m->order.n; i++)
        count += m->blocks.at[m->order.at[i]].stmts.n;

    struct finder x = { .m = m,
                        .same = zeros (m->locals.n, sizeof *x.same),
                        .chain = zeros (count, sizeof *x.chain) };

    for (uint32_t i = 0; i < m->order.n; i++)
    {
        uint32_t n = m->order.at[i];
        block_t *b = m->blocks.at + n;

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            stmt_t *s = b->stmts.at + k;

            eachopnd (m, s, followopnd, &x);
            look (&x, s, n);
        }

        b->cond = follow (&x, b->cond);

        const constant_t *c = b->end == e_if ? constantof (m, b->cond) : NULL;

        if (c)
        {
            b->end = e_goto;
            b->to[0] = b->to[!c->bits];
            b->cond = 0;
            x.isnew = true;
        }
    }

    /* A phi may read what is only found behind it.  */
    for (uint32_t i = 0; i < m->order.n; i++)
    {
        block_t *b = m->blocks.at + m->order.at[i];
        uint32_t n = 0;

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            stmt_t *s = b->stmts.at + k;

            if (s->kind == s_none)
                continue;

            if (s->kind == s_phi)
                eachopnd (m, s, followopnd, &x);

            b->stmts.at[n++] = *s;
        }

        b->stmts.n = n;
    }

    for (uint32_t i = 0; i < m->places.n; i++)
        followplace (&x, i);

    done (x.same);
    done (x.chain);
    mapdrop (&x.first);
    vecdrop (&x.all);

    if (x.isnew)
        flow (m);

    join (m, x.isnew);
}
