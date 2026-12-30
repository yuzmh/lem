/* mir.c - Functions, their parts and the order of their blocks.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"
#include <string.h>

uint32_t
addlocal (mir_t *m, type_t t, sym_t name, uint32_t pos)
{
    push (&m->locals, (local_t){ .type = t, .name = name, .pos = pos });

    return m->locals.n - 1;
}

uint32_t
addplace (mir_t *m, uint32_t local)
{
    push (&m->places, (place_t){ local, m->locals.at[local].type, 0, 0 });

    return m->places.n - 1;
}

uint32_t
addstep (mir_t *m, uint32_t place, uint32_t kind, uint32_t a, type_t t)
{
    place_t p = m->places.at[place];

    /* Steps that are not the last ones are shared, and must be copied.  */
    if (p.n && p.first + p.n != m->projs.n)
        for (uint32_t i = 0; i < p.n; i++)
        {
            proj_t x = m->projs.at[p.first + i];

            push (&m->projs, x);
        }

    p.first = m->projs.n - p.n;
    push (&m->projs, (proj_t){ kind, a });
    p.n++;
    p.type = t;
    push (&m->places, p);

    return m->places.n - 1;
}

opnd_t
addconst (mir_t *m, constant_t c)
{
    push (&m->constants, c);

    return opnd (v_const, m->constants.n - 1);
}

opnd_t
addbits (mir_t *m, type_t t, uwide_t bits)
{
    return addconst (m, (constant_t){ .type = t, .bits = bits });
}

uint32_t
addblock (mir_t *m)
{
    push (&m->blocks, (block_t){ 0 });

    return m->blocks.n - 1;
}

type_t
opndtype (const mir_t *m, opnd_t o)
{
    return kindof (o) == v_none    ? ty_unit
           : kindof (o) == v_const ? m->constants.at[indexof (o)].type
                                   : m->places.at[indexof (o)].type;
}

void
eachopnd (mir_t *m, stmt_t *s, void (*see) (mir_t *, opnd_t *, void *),
          void *data)
{
    see (m, &s->a, data);
    see (m, &s->b, data);

    if (!s->list)
        return;

    uint32_t n = m->lists.at[s->list], first = 1, by = 1;

    /* A quotation has names between its values, and a phi has blocks.  */
    if (s->kind == s_quote)
        first = 3, by = 2;
    else if (s->kind == s_phi)
        first = 2, by = 2;

    for (uint32_t i = first; i <= n; i += by)
    {
        /* SEE may add lists, which moves all of them.  */
        opnd_t o = m->lists.at[s->list + i];

        see (m, &o, data);
        m->lists.at[s->list + i] = o;
    }
}

type_t
steptype (type_t t, proj_t x)
{
    const typeinfo_t *y = T (baseof (t));

    return x.kind == p_deref || x.kind == p_index ? y->of
           : y->kind == t_tuple ? itemof (y->args, x.a)
                                : itemof (layout (baseof (t))->fields, x.a);
}

/* What constants lead to.  */

void
findaddrs (type_t t, const void *at, uint64_t base, addrs_t *addrs)
{
    const typeinfo_t *x = layout (t);
    const char *from = at;

    if (!x->haslink)
        return;

    switch (x->kind)
    {
    case t_ref:
    {
        const typeinfo_t *of = T (x->of);
        addr_t l = { .at = base, .type = x->of };
        uint64_t n = 0;

        memcpy (&l.to, from, 8);

        if (isfat (t))
            memcpy (&n, from + 8, 8);

        /* What is behind it has a size here.  */
        if (of->kind == t_slice)
            l.type = typearray (of->of, n);
        else if (of->kind == t_str)
            l.type = typearray (ty_u8, n);
        else if (of->kind == t_dyn)
        {
            l.type = tables.at[n].type;
            l.table = n;
        }

        layout (l.type);
        push (addrs, l);
        return;
    }

    case t_fn:
    {
        uint64_t i;

        memcpy (&i, from, sizeof i);
        push (addrs, (addr_t){ .at = base, .fn = i });
        return;
    }

    case t_array:
    {
        uint64_t size = layout (x->of)->size;

        for (uint64_t i = 0; i < x->value; i++)
            findaddrs (x->of, from + i * size, base + i * size, addrs);
        return;
    }

    case t_refine:
        findaddrs (x->of, from, base, addrs);
        return;

    case t_enum:
    {
        uint32_t tag = 0;

        memcpy (&tag, from, layout (tagof (t))->size);

        each (n, x->numbers) if (n == tag)
        {
            uint32_t to = itemof (x->places, i_n);

            findaddrs (itemof (x->fields, i_n), from + to, base + to, addrs);
        }
        return;
    }
    }

    each (f, x->fields) findaddrs (f, from + itemof (x->places, i_f),
                                   base + itemof (x->places, i_f), addrs);
}

/* Add the functions in the table number I to LIST.  */
static void
tablecallees (uint32_t i, nums_t *list)
{
    each (f, tables.at[i].all)
    {
        if (f)
            push (list, f);
    }
}

/* Add the functions in the T at AT to LIST.  */
static void
calleesin (type_t t, const void *at, nums_t *list)
{
    addrs_t addrs = { 0 };

    findaddrs (t, at, 0, &addrs);

    for (uint32_t i = 0; i < addrs.n; i++)
    {
        const addr_t *l = addrs.at + i;

        if (l->fn)
            push (list, l->fn);
        else
            calleesin (l->type, l->to, list);

        if (l->table)
            tablecallees (l->table, list);
    }

    vecdrop (&addrs);
}

static void
calleesof (mir_t *m, opnd_t *o, void *data)
{
    nums_t *list = data;

    if (kindof (*o) != v_const)
        return;

    const constant_t *c = m->constants.at + indexof (*o);

    if (c->kind == c_fn)
        push (list, c->a);
    else if (c->kind == c_table)
        tablecallees (c->a, list);
    else if (c->kind == c_blob)
        calleesin (c->type, blobs.at[c->a].at, list);
    else if (c->kind == c_static || c->kind == c_at)
        calleesin (T (c->type)->of,
                   blobs.at[c->kind == c_at ? c->a : valueof (c->a)].at, list);
}

void
callees (mir_t *m, nums_t *list)
{
    for (uint32_t k = 0; k < m->order.n; k++)
    {
        const block_t *b = m->blocks.at + m->order.at[k];

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            stmt_t *s = b->stmts.at + j;

            if (s->fn)
                push (list, s->fn);

            if (m->haslinks)
                eachopnd (m, s, calleesof, list);
        }
    }
}

/* The order of the blocks.  */

/* Add B behind all that it leads to.  */
static void
visit (mir_t *m, uint32_t b)
{
    block_t *x = m->blocks.at + b;

    x->order = 1;

    for (int i = x->end == e_if ? 1 : x->end == e_goto ? 0 : -1; i >= 0; i--)
        if (!m->blocks.at[x->to[i]].order)
            visit (m, x->to[i]);

    push (&m->order, b);
}

/* Return the last block that dominates both A and B.  */
static uint32_t
common (const mir_t *m, uint32_t a, uint32_t b)
{
    while (a != b)
        if (m->blocks.at[a].order > m->blocks.at[b].order)
            a = m->blocks.at[a].idom;
        else
            b = m->blocks.at[b].idom;

    return a;
}

void
flow (mir_t *m)
{
    m->order.n = 0;

    for (uint32_t i = 0; i < m->blocks.n; i++)
    {
        m->blocks.at[i].order = 0;
        m->blocks.at[i].from.n = 0;
        m->blocks.at[i].idom = 0;
    }

    visit (m, 1);

    for (uint32_t i = 0, k = m->order.n; i + 1 < k; i++)
    {
        uint32_t b = m->order.at[i];

        m->order.at[i] = m->order.at[--k];
        m->order.at[k] = b;
    }

    for (uint32_t i = 0; i < m->order.n; i++)
    {
        block_t *x = m->blocks.at + m->order.at[i];

        x->order = i + 1;

        for (int k = 0; k < (x->end == e_if ? 2 : x->end == e_goto); k++)
        {
            nums_t *from = &m->blocks.at[x->to[k]].from;

            /* Both ways may lead to the same block, which counts once.  */
            if (!from->n || from->at[from->n - 1] != m->order.at[i])
                push (from, m->order.at[i]);
        }
    }

    m->blocks.at[1].idom = 1;

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t i = 1; i < m->order.n; i++)
        {
            block_t *x = m->blocks.at + m->order.at[i];
            uint32_t idom = 0;

            for (uint32_t k = 0; k < x->from.n; k++)
                if (m->blocks.at[x->from.at[k]].idom)
                    idom = idom ? common (m, idom, x->from.at[k])
                                : x->from.at[k];

            isnew |= idom != x->idom;
            x->idom = idom;
        }
    }
}
