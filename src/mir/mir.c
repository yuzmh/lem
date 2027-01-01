/* mir.c - Functions, their parts and the order of their blocks.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "mir/run.h"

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
        copysteps (m, p.first, p.n);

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

type_t
steptype (type_t t, proj_t x)
{
    const typeinfo_t *y = T (baseof (t));

    return x.kind == p_deref || x.kind == p_index ? y->of
           : y->kind == t_tuple ? itemof (y->args, x.a)
                                : itemof (layout (baseof (t))->fields, x.a);
}

uint32_t
behindplace (mir_t *m, uint32_t place, uint32_t more, uint32_t from)
{
    place_t a = m->places.at[place], b = m->places.at[more];

    if (b.n == from && a.type == b.type)
        return place;

    uint32_t first = m->projs.n;

    copysteps (m, a.first, a.n);
    copysteps (m, b.first + from, b.n - from);
    push (&m->places, (place_t){ a.local, b.type, first, a.n + b.n - from });

    return m->places.n - 1;
}

bool
sameplace (const mir_t *m, uint32_t a, uint32_t b)
{
    const place_t *x = m->places.at + a, *y = m->places.at + b;

    return x->local == y->local && x->n == y->n
           && (x->first == y->first
               || !memcmp (m->projs.at + x->first, m->projs.at + y->first,
                           x->n * sizeof *m->projs.at));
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
        uint64_t n = isfat (t) ? readword (from + target.word) : 0;

        l.to = addressat (from);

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
        push (addrs, (addr_t){ .at = base, .fn = readword (from) });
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
        uint32_t tag = readtag (t, from);

        each (n, x->numbers)
            if (n == tag)
            {
                uint32_t to = itemof (x->places, i_n);

                findaddrs (itemof (x->fields, i_n), from + to, base + to,
                           addrs);
            }
        return;
    }
    }

    each (f, x->fields)
        findaddrs (f, from + itemof (x->places, i_f),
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

    if (tables.at[i].end)
        push (list, tables.at[i].end);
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
    else if (c->kind == c_at || (c->kind == c_static && !D (c->a)->isextern))
        calleesin (T (c->type)->of,
                   blobs.at[c->kind == c_at ? c->a : valueof (c->a)].at, list);
}

void
callees (mir_t *m, nums_t *list)
{
    eachblock (n, m)
    {
        const block_t *b = m->blocks.at + n;

        eachstmt (s, b)
        {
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

    for (uint32_t i = waysof (x); i-- > 0;)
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

        for (uint32_t k = 0; k < waysof (x); k++)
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

/* Files of libraries.  */

/* Write or read the body M.  */
static void
walkbody (struct store *w, mir_t *m)
{
    walkone (w, m);
    walkvec (w, &m->locals);
    walkvec (w, &m->places);
    walkvec (w, &m->projs);
    walkvec (w, &m->constants);
    walkvec (w, &m->lists);
    walkvec (w, &m->order);
    walkvec (w, &m->blocks);

    for (uint32_t i = 0; i < m->blocks.n; i++)
    {
        walkvec (w, &m->blocks.at[i].stmts);
        walkvec (w, &m->blocks.at[i].from);
    }
}

/* The new numbers of what M has, or 0 for what nobody needs.  */
struct tidying
{
    uint32_t *locals, *places, *constants;
};

/* Note that the place P is needed, with its locals.  */
static void
needplace (const mir_t *m, const struct tidying *x, uint32_t p)
{
    if (!p || x->places[p])
        return;

    const place_t *q = m->places.at + p;

    x->places[p] = x->locals[q->local] = 1;

    for (uint32_t i = 0; i < q->n; i++)
        if (m->projs.at[q->first + i].kind == p_index)
            x->locals[m->projs.at[q->first + i].a] = 1;
}

/* Note that O is needed.  */
static void
needopnd (mir_t *m, opnd_t *o, void *data)
{
    const struct tidying *x = data;

    if (hasplace (*o))
        needplace (m, x, indexof (*o));
    else if (kindof (*o) == v_const)
        x->constants[indexof (*o)] = 1;
}

/* Give O its new number.  */
static void
changeopnd (mir_t *m, opnd_t *o, void *data)
{
    const struct tidying *x = data;

    (void)m;

    if (kindof (*o) != v_none)
        *o = opnd (kindof (*o), (kindof (*o) == v_const
                                     ? x->constants
                                     : x->places)[indexof (*o)]);
}

/* Move the items of LIST that have a number in NEW to its front, and let those
   numbers be their places there.  The first KEPT stay.  */
#define keepneeded(list, new, kept)                                            \
    do                                                                         \
    {                                                                          \
        uint32_t n_ = 0;                                                       \
                                                                               \
        for (uint32_t i_ = 0; i_ < (list)->n; i_++)                            \
            if (i_ < (kept) || (new)[i_])                                      \
            {                                                                  \
                (new)[i_] = n_;                                                \
                (list)->at[n_++] = (list)->at[i_];                             \
            }                                                                  \
                                                                               \
        (list)->n = n_;                                                        \
    } while (0)

/* Move the items of the list V to a block that is as large as they need.  */
#define fit(v)                                                                 \
    do                                                                         \
    {                                                                          \
        __typeof__ (*(v)) old_ = *(v);                                         \
                                                                               \
        (v)->at = NULL;                                                        \
        (v)->n = (v)->cap = 0;                                                 \
                                                                               \
        if (old_.n)                                                            \
            pushall (v, old_.at, old_.n);                                      \
                                                                               \
        vecdrop (&old_);                                                       \
    } while (0)

void
tidy (mir_t *m)
{
    struct tidying x = { zeros (m->locals.n, sizeof *x.locals),
                         zeros (m->places.n, sizeof *x.places),
                         zeros (m->constants.n, sizeof *x.constants) };
    uint32_t *blocks = zeros (m->blocks.n, sizeof *blocks);

    eachblock (b, m)
    {
        block_t *y = m->blocks.at + b;

        blocks[b] = 1;
        needopnd (m, &y->cond, &x);

        eachstmt (s, y)
        {
            needplace (m, &x, s->dst);
            needplace (m, &x, s->place);
            eachopnd (m, s, needopnd, &x);
        }
    }

    /* Debuggers show variables that the program does not read any more.  */
    for (uint32_t i = 1; i < m->locals.n; i++)
        x.locals[i] |= m->locals.at[i].isparam
                       || (options.isdebug && m->locals.at[i].name);

    for (uint32_t b = 1; b < m->blocks.n; b++)
        if (!blocks[b])
        {
            vecdrop (&m->blocks.at[b].stmts);
            vecdrop (&m->blocks.at[b].from);
        }

    keepneeded (&m->locals, x.locals, 1);
    keepneeded (&m->places, x.places, 1);
    keepneeded (&m->constants, x.constants, 1);
    keepneeded (&m->blocks, blocks, 1);

    nums_t lists = { 0 };
    vec (proj_t) projs = { 0 };

    push (&lists, 0);

    for (uint32_t i = 1; i < m->places.n; i++)
    {
        place_t *p = m->places.at + i;
        uint32_t first = projs.n;

        for (uint32_t k = 0; k < p->n; k++)
        {
            proj_t y = m->projs.at[p->first + k];

            y.a = y.kind == p_index ? x.locals[y.a] : y.a;
            push (&projs, y);
        }

        p->local = x.locals[p->local];
        p->first = first;
    }

    for (uint32_t b = 1; b < m->blocks.n; b++)
    {
        block_t *y = m->blocks.at + b;

        changeopnd (m, &y->cond, &x);
        y->idom = blocks[y->idom];

        for (uint32_t i = 0; i < 2; i++)
            y->to[i] = i < waysof (y) ? blocks[y->to[i]] : 0;

        for (uint32_t i = 0; i < y->from.n; i++)
            y->from.at[i] = blocks[y->from.at[i]];

        eachstmt (s, y)
        {
            s->dst = x.places[s->dst];
            s->place = x.places[s->place];

            if (s->list)
            {
                uint32_t old = s->list, n = m->lists.at[old];

                s->list = lists.n;
                pushall (&lists, m->lists.at + old, n + 1);

                for (uint32_t i = 1; s->kind == s_phi && i <= n; i += 2)
                    lists.at[s->list + i] = blocks[lists.at[s->list + i]];
            }
        }

        fit (&y->stmts);
        fit (&y->from);
    }

    vecdrop (&m->lists);
    vecdrop (&m->projs);
    m->lists = lists;
    memcpy (&m->projs, &projs, sizeof projs);

    for (uint32_t b = 1; b < m->blocks.n; b++)
        eachstmt (s, m->blocks.at + b)
            eachopnd (m, s, changeopnd, &x);

    for (uint32_t i = 0; i < m->order.n; i++)
        m->order.at[i] = blocks[m->order.at[i]];

    fit (&m->locals);
    fit (&m->places);
    fit (&m->constants);
    fit (&m->blocks);
    done (x.locals);
    done (x.places);
    done (x.constants);
    done (blocks);
}

/* What stands before a body: its size, and a hash of it.  */
struct bodyhead
{
    uint64_t size, sum;
};

void
walkmir (struct store *w, mir_t **body, const char **kept)
{
    uint64_t at = UINT64_MAX;

    if (!w->isread && *body)
    {
        struct store one = { 0 };
        struct bodyhead h;

        walkbody (&one, *body);
        h.size = one.out.n;
        h.sum = hashof (one.out.at, one.out.n, h.size);
        at = addbytes (&w->bodies, &h, sizeof h);
        addbytes (&w->bodies, one.out.at, one.out.n);
        vecdrop (&one.out);
    }

    walkone (w, &at);

    if (w->isread)
    {
        *body = NULL;
        *kept = at == UINT64_MAX ? NULL : w->first + at;
    }
}

const char *keptfile;
bool ismakinglib;

/* Return AT, or read it from KEPT.  Threads can do that at the same time, and
   the first one wins.  */
static mir_t *
awake (mir_t **at, const char *kept)
{
    mir_t *m = __atomic_load_n (at, __ATOMIC_ACQUIRE), *none = NULL;
    struct bodyhead h;

    if (m || !kept)
        return m;

    memcpy (&h, kept, sizeof h);

    struct store w = { .isread = true, .at = kept + sizeof h };

    w.end = w.at + h.size;

    /* A computer that stops can leave half of a file.  */
    if (hashof (w.at, h.size, h.size) != h.sum)
    {
        if (!remove (keptfile))
            die ("a file of the cache was broken, and is removed; run this "
                 "again");

        die ("%s is broken; remove it, or install melo again", keptfile);
    }

    m = take (sizeof *m);
    walkbody (&w, m);
    m->program = NULL;

    return __atomic_compare_exchange_n (at, &none, m, false, __ATOMIC_ACQ_REL,
                                        __ATOMIC_ACQUIRE)
               ? m
               : none;
}

mir_t *
mirof (inst_t i)
{
    return awake (&F (i)->mir, F (i)->kept[0]);
}

mir_t *
smallof (inst_t i)
{
    return awake (&F (i)->small, F (i)->kept[1]);
}

void
walkbytesof (struct store *w, type_t t, void *at)
{
    addrs_t all = { 0 };

    walkbytes (w, at, layout (t)->size);
    findaddrs (t, at, 0, &all);

    for (uint32_t i = 0; i < all.n; i++)
    {
        void *to = (void *)all.at[i].to;

        if (all.at[i].fn)
            continue;

        if (w->isread)
        {
            to = take (T (all.at[i].type)->size + 16);
            writeaddress ((char *)at + all.at[i].at, to);
        }

        walkbytesof (w, all.at[i].type, to);
    }

    vecdrop (&all);
}
