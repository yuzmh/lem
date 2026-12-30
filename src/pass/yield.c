/* yield.c - Makes state machines of generators.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   The body of a generator is checked as any function.  Each `yield` ends a
   block with two ways on: one for the next value, and one that drops all that
   is there.  Then this makes two functions of it: `next` takes the first way,
   and the function that drops a generator the second one.

   What lives over a `yield` moves into the generator, whose first field tells
   where to go on.  All else stays a local, so LLVM keeps it in registers.  */

#include "lem.h"
#include <string.h>

__typeof__ (gens) gens;

#define has(set, i) ((set)[(i) / 64] >> ((i) % 64) & 1)
#define put1(set, i) ((set)[(i) / 64] |= UINT64_C (1) << ((i) % 64))
#define cut(set, i) ((set)[(i) / 64] &= ~(UINT64_C (1) << ((i) % 64)))

/* Which locals are read later.  */

struct reading
{
    uint64_t *live;
};

/* Mark all that PLACE reads: its local, and those of its indices.  */
static void
readplace (const mir_t *m, uint32_t place, uint64_t *live, bool iswritten)
{
    const place_t *p = m->places.at + place;

    if (!iswritten || p->n)
        put1 (live, p->local);

    for (uint32_t i = 0; i < p->n; i++)
        if (m->projs.at[p->first + i].kind == p_index)
            put1 (live, m->projs.at[p->first + i].a);
}

static void
readopnd (mir_t *m, opnd_t *o, void *data)
{
    if (kindof (*o) == v_copy || kindof (*o) == v_move)
        readplace (m, indexof (*o), ((struct reading *)data)->live, false);
}

/* Go from after S to before it.  */
static void
before (mir_t *m, stmt_t *s, uint64_t *live)
{
    struct reading r = { live };

    if (s->dst && !m->places.at[s->dst].n)
        cut (live, m->places.at[s->dst].local);

    if (s->dst)
        readplace (m, s->dst, live, true);

    if (s->place && s->kind != s_dead)
        readplace (m, s->place, live, false);

    eachopnd (m, s, readopnd, &r);
}

/* Return the set of locals that live over a `yield` of M, or come from the
   caller.  */
static uint64_t *
saved (mir_t *m)
{
    uint32_t w = m->locals.n / 64 + 1;
    uint64_t *in = zeros ((size_t)m->blocks.n * w, sizeof *in);
    uint64_t *all = zeros (w, sizeof *all), live[w];

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t k = m->order.n; k-- > 0;)
        {
            uint32_t n = m->order.at[k];
            block_t *b = m->blocks.at + n;
            struct reading r = { live };

            memset (live, 0, sizeof live);

            for (uint32_t e = 0; e < waysof (b); e++)
                for (uint32_t i = 0; i < w; i++)
                    live[i] |= in[(size_t)b->to[e] * w + i];

            if (b->end == e_if)
                readopnd (m, &b->cond, &r);

            for (uint32_t j = b->stmts.n; j-- > 0;)
                before (m, b->stmts.at + j, live);

            for (uint32_t i = 0; i < w; i++)
            {
                uint64_t *x = in + (size_t)n * w + i;

                isnew |= *x != live[i];
                *x = live[i];
            }
        }
    }

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        const block_t *b = m->blocks.at + m->order.at[k];

        if (b->end == e_yield && !b->isfirst)
            for (int e = 0; e < 2; e++)
                for (uint32_t i = 0; i < w; i++)
                    all[i] |= in[(size_t)b->to[e] * w + i];
    }

    /* The caller gives the parameters.  */
    for (uint32_t l = 1; l < m->locals.n; l++)
        if (m->locals.at[l].isparam && has (in + w, l))
            put1 (all, l);

    cut (all, 0);
    done (in);

    return all;
}

void
layoutgen (uint32_t i, list_t *fields)
{
    struct maker *x = gens.at + i;

    ensure (x->body, st_owned);

    if (F (x->body)->state != st_owned)
        fail (N (D (F (x->body)->decl)->node)->pos,
              "a generator cannot contain itself");

    mir_t *m = F (x->body)->mir;
    uint64_t *all = saved (m);
    nums_t types_ = { 0 };
    uint32_t count = 0;

    x->nlocals = m->locals.n;
    x->fields = zeros (m->locals.n, sizeof *x->fields);

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        block_t *b = m->blocks.at + m->order.at[k];

        if (b->end == e_yield && !b->isfirst)
            b->state = ++count;

        for (uint32_t j = 0; j < b->stmts.n; j++)
            x->isdrop |= b->stmts.at[j].kind == s_drop;
    }

    x->count = count;
    push (&types_, count < 255 ? ty_u8 : ty_u32);

    for (uint32_t l = 1; l < m->locals.n; l++)
        if (has (all, l) && layout (m->locals.at[l].type)->size)
        {
            x->fields[l] = types_.n;
            push (&types_, m->locals.at[l].type);
        }

    *fields = listof (types_.at, types_.n);
    vecdrop (&types_);
    done (all);
}

/* The new function.  */

struct making
{
    mir_t *m;
    const struct maker *g;
    type_t type;
    uint32_t *twins; /* The local that has an index of the generator.  */
};

/* Return a place for the field I of the generator.  */
static uint32_t
field (struct making *x, uint32_t i)
{
    uint32_t p = addstep (x->m, addplace (x->m, 1), p_deref, 0, x->type);

    return addstep (x->m, p, p_field, i, itemof (layout (x->type)->fields, i));
}

/* Add to LIST the copies of all indices that PLACE needs.  */
static void
fetch (struct making *x, uint32_t place, stmts_t *list, uint32_t pos)
{
    const place_t p = x->m->places.at[place];

    for (uint32_t i = 0; i < p.n; i++)
    {
        proj_t *y = x->m->projs.at + p.first + i;

        if (y->kind != p_index)
            continue;

        for (uint32_t l = 1; x->twins && l < x->g->nlocals; l++)
            if (x->twins[l] == y->a)
            {
                uint32_t from = field (x, x->g->fields[l]);
                uint32_t to = addplace (x->m, x->twins[l]);

                push (list, (stmt_t){ .kind = s_use,
                                      .pos = pos,
                                      .dst = to,
                                      .a = opnd (v_copy, from) });
                break;
            }
    }
}

struct fetching
{
    struct making *x;
    stmts_t *list;
    uint32_t pos;
};

static void
fetchopnd (mir_t *m, opnd_t *o, void *data)
{
    struct fetching *f = data;

    (void)m;

    if (kindof (*o) == v_copy || kindof (*o) == v_move)
        fetch (f->x, indexof (*o), f->list, f->pos);
}

/* Move the locals up by one, as the first is the generator, and let the places
   of those that it has lead into it.  */
static void
renumber (struct making *x)
{
    mir_t *m = x->m;
    uint32_t nplaces = m->places.n, n = x->g->nlocals;
    type_t self = m->locals.at[0].type;

    push (&m->locals, (local_t){ 0 });

    for (uint32_t l = m->locals.n - 1; l > 1; l--)
    {
        m->locals.at[l] = m->locals.at[l - 1];
        m->locals.at[l].isparam = false;
    }

    m->locals.at[1] = (local_t){ .isparam = true };
    m->locals.at[0].type = self;
    x->twins = zeros (n, sizeof *x->twins);

    for (uint32_t i = 1; i < nplaces; i++)
    {
        place_t p = m->places.at[i];
        uint32_t f = x->g->fields[p.local], first = m->projs.n;

        if (f)
        {
            push (&m->projs, (proj_t){ .kind = p_deref });
            push (&m->projs, (proj_t){ .kind = p_field, .a = f });
        }

        for (uint32_t k = 0; k < p.n; k++)
        {
            proj_t y = m->projs.at[p.first + k];

            if (y.kind == p_index)
            {
                uint32_t l = y.a;

                if (x->g->fields[l] && !x->twins[l])
                    x->twins[l] = addlocal (m, m->locals.at[l + 1].type, 0, 0);

                y.a = x->g->fields[l] ? x->twins[l] : l + 1;
            }

            push (&m->projs, y);
        }

        p.local = f ? 1 : p.local ? p.local + 1 : 0;
        p.n += f ? 2 : 0;
        p.first = first;
        m->places.at[i] = p;
    }
}

/* Set the state of the generator to I at the end of B.  */
static void
setstate (struct making *x, uint32_t b, uint32_t i)
{
    type_t t = itemof (layout (x->type)->fields, 0);
    uint32_t to = field (x, 0);

    push (&x->m->blocks.at[b].stmts,
          (stmt_t){ .kind = s_use, .dst = to, .a = addbits (x->m, t, i) });
}

void
makestep (inst_t i, uint32_t number, bool isdrop)
{
    const struct maker *g = gens.at + number;

    layout (g->type);

    const mir_t *from = F (g->body)->mir;
    mir_t *m = F (i)->mir = take (sizeof *m);
    struct making x = { m, g, g->type, NULL };

    copymir (m, from);
    renumber (&x);
    m->locals.at[1].type = itemof (F (i)->params, 0);

    if (isdrop)
        m->locals.at[0].type = ty_unit;

    /* The first block tells where to go on, so that of the body moves.  */
    uint32_t old = addblock (m), last = addblock (m);

    m->blocks.at[old] = m->blocks.at[1];
    m->blocks.at[1] = (block_t){ 0 };

    vec (uint32_t) states = { 0 };

    for (uint32_t k = 0; k <= g->count; k++)
        push (&states, 0);

    states.at[0] = old;

    for (uint32_t n = 2; n < last; n++)
    {
        block_t *b = m->blocks.at + n;
        stmts_t list = { 0 };

        for (int e = 0; e < 2; e++)
            if (b->to[e] == 1)
                b->to[e] = old;

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            stmt_t s = b->stmts.at[j];
            struct fetching f = { &x, &list, s.pos };
            bool isgone = s.dst && !m->places.at[s.dst].local && isdrop;

            /* What the generator has does not end here.  */
            isgone |= s.kind == s_dead && m->places.at[s.place].local == 1;
            isgone |= s.kind == s_none;

            /* It only was there for the check of loans.  */
            isgone |= s.dst && from->given
                      && m->places.at[s.dst].local == from->given + 1;

            if (isgone)
                continue;

            if (s.dst)
                fetch (&x, s.dst, &list, s.pos);

            if (s.place)
                fetch (&x, s.place, &list, s.pos);

            eachopnd (m, &s, fetchopnd, &f);
            push (&list, s);
        }

        struct fetching f = { &x, &list, 0 };

        b = m->blocks.at + n;

        if (b->end == e_if)
            fetchopnd (m, &b->cond, &f);

        vecdrop (&b->stmts);
        b->stmts.at = list.at;
        b->stmts.n = list.n;
        b->stmts.cap = list.cap;

        if (b->end == e_yield && b->isfirst)
        {
            b->end = e_goto;
            b->to[0] = b->to[isdrop];
        }
        else if (b->end == e_yield)
        {
            uint32_t to = b->to[isdrop], state = b->state;

            if (state)
                states.at[state] = to;

            if (!isdrop && state)
                setstate (&x, n, state);

            m->blocks.at[n].end = isdrop ? e_stop : e_return;
        }
        else if (b->end == e_return && !isdrop)
            setstate (&x, n, g->count + 1);
    }

    /* After the end there only is None.  */
    type_t tag = itemof (layout (g->type)->fields, 0);
    uint32_t state = addlocal (m, tag, 0, 0), to = addplace (m, state);
    uint32_t at = 1;

    push (&m->blocks.at[1].stmts,
          (stmt_t){
              .kind = s_use, .dst = to, .a = opnd (v_copy, field (&x, 0)) });

    for (uint32_t k = 0; k < states.n; k++)
    {
        if (!states.at[k])
            continue;

        uint32_t is = addplace (m, addlocal (m, ty_bool, 0, 0));
        uint32_t next = addblock (m);
        stmt_t s = { .kind = s_bin,
                     .op = o_eq,
                     .dst = is,
                     .a = opnd (v_copy, addplace (m, state)),
                     .b = addbits (m, tag, k) };
        block_t *b = m->blocks.at + at;

        push (&b->stmts, s);
        b->end = e_if;
        b->cond = opnd (v_copy, is);
        b->to[0] = states.at[k];
        b->to[1] = next;
        at = next;
    }

    if (!isdrop)
    {
        uint32_t list = m->lists.n, result = addplace (m, 0);

        push (&m->lists, 0);
        push (&m->blocks.at[at].stmts,
              (stmt_t){ .kind = s_make, .op = 1, .dst = result, .list = list });
    }

    m->blocks.at[at].end = e_return;
    vecdrop (&states);
    done (x.twins);
}
