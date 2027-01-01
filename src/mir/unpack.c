/* unpack.c - Looks through references, and takes structs apart.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   What `self.len` or the `next` of a loop does is known here, as small
   functions are in their callers already.  But it goes through references to
   locals, and through structs and enums that nobody needs as a whole.  So this
   lets places behind a reference name what it refers to.  A local that is only
   used part by part then becomes one local for each part, and one for the
   number of its variant.  These are values for `ssa`, which are cheaper than
   memory.  It runs after the proofs, which `melo check` makes without it.  */

#include "melo.h"

/* More parts than this stay together.  A generator has what its parameters have
   and all that lives over a `yield`, and few of them change.  */
#define mostparts 12
#define mostsaved 64

/* Two locals, one of which goes into the other as a whole.  If ISTIED, both are
   in parts, or none.  */
struct pair
{
    uint32_t a, b;
    bool istied;
};

struct unpacker
{
    mir_t *m;
    uint32_t nold;   /* The locals from before.  */
    uint8_t *times;  /* How often each is set, but at most 2.  */
    stmt_t **set;    /* The last statement that sets it.  */
    uint32_t *first; /* The number of its first part, plus 1, or 0.  */

    /* How often each place is read, and written.  */
    uint32_t *reads, *writes;
    nums_t borrowed; /* Places whose address something takes.  */
    vec (struct pair) pairs;
};

/* References.  */

/* Return whether L is a scalar that is set once.  It has the same value
   wherever it is read, as own.c found that nothing reads it before.  */
static bool
isonce (const struct unpacker *x, uint32_t l)
{
    const local_t *y = x->m->locals.at + l;

    return l < x->nold && x->times[l] == 1 && !y->isborrowed && l
           && isscalar (y->type);
}

/* Return whether PLACE always leads to the same memory.  */
static bool
isfixed (const struct unpacker *x, uint32_t place)
{
    const place_t *p = x->m->places.at + place;
    const proj_t *step = x->m->projs.at + p->first;

    for (uint32_t i = 0; i < p->n; i++)
        if ((step[i].kind == p_deref && (i || !isonce (x, p->local)))
            || (step[i].kind == p_index && !isonce (x, step[i].a)))
            return false;

    return true;
}

/* Return the local that O reads as a whole, if it is set once, or 0.  */
static uint32_t
oncein (const struct unpacker *x, opnd_t o)
{
    if (!hasplace (o))
        return 0;

    const place_t *p = x->m->places.at + indexof (o);

    return !p->n && isonce (x, p->local) ? p->local : 0;
}

/* Let PLACE begin with what its reference refers to.  */
static void
lookthrough (struct unpacker *x, uint32_t place)
{
    mir_t *m = x->m;

    for (int depth = 0; depth < 16; depth++)
    {
        place_t p = m->places.at[place];

        if (!p.n || m->projs.at[p.first].kind != p_deref
            || !isonce (x, p.local))
            return;

        const stmt_t *s = x->set[p.local];
        uint32_t from;

        if (!s)
            return;

        if (s->kind == s_ref && isfixed (x, s->place))
        {
            place_t to = m->places.at[s->place];
            uint32_t first = m->projs.n;

            copysteps (m, to.first, to.n);
            copysteps (m, p.first + 1, p.n - 1);
            m->places.at[place]
                = (place_t){ to.local, p.type, first, to.n + p.n - 1 };
            continue;
        }

        bool ismoved = s->kind == s_use;

        /* The elements of a slice that was an array.  */
        if (s->kind == s_cast && p.n > 1 && !s->op)
        {
            const typeinfo_t *to = T (baseof (m->locals.at[p.local].type));
            const typeinfo_t *of = T (baseof (opndtype (m, s->a)));

            ismoved = to->kind == t_ref && of->kind == t_ref
                      && T (to->of)->kind == t_slice
                      && T (of->of)->kind == t_array;
        }

        if (!ismoved || !(from = oncein (x, s->a)))
            return;

        m->places.at[place].local = from;
    }
}

/* Parts.  */

/* Return whether a T has parts, and not only one value.  */
static bool
hasparts (type_t t)
{
    uint8_t kind = T (baseof (t))->kind;

    return kind == t_struct || kind == t_tuple || kind == t_enum
           || kind == t_closure || kind == t_gen;
}

/* Return how many values a T has, or more than MOSTSAVED.  */
static uint32_t
partsin (type_t t)
{
    if (!hasparts (t))
        return 1;

    const typeinfo_t *x = layout (baseof (t));
    uint32_t n = x->kind == t_enum;

    each (f, x->fields)
    {
        if (n > mostsaved)
            break;

        n += partsin (f);
    }

    return n;
}

/* Return whether a T has an enum in it that is taken apart, or a generator.  In
   memory, only some of their parts have values.  */
static bool
haschoice (type_t t)
{
    if (!hasparts (t))
        return false;

    const typeinfo_t *x = layout (baseof (t));

    if (x->kind == t_enum || x->kind == t_gen)
        return true;

    each (f, x->fields)
        if (haschoice (f))
            return true;

    return false;
}

/* Return the number of the part of its local that PLACE leads to, and set AFTER
   to the number of steps up to there, and T to its type.  */
static uint32_t
partat (const mir_t *m, uint32_t place, uint32_t *after, type_t *t)
{
    const place_t *p = m->places.at + place;
    uint32_t n = 0, i = 0;

    *t = m->locals.at[p->local].type;

    for (; i < p->n && hasparts (*t); i++)
    {
        const typeinfo_t *x = layout (baseof (*t));
        uint32_t to = m->projs.at[p->first + i].a;

        n += x->kind == t_enum;

        for (uint32_t k = 0; k < to; k++)
            n += partsin (itemof (x->fields, k));

        *t = itemof (x->fields, to);
    }

    *after = i;

    return n;
}

/* Return the local of PLACE if it may be taken apart and PLACE names several
   parts of it, or 0.  */
static uint32_t
wholeof (const struct unpacker *x, uint32_t place)
{
    uint32_t l = x->m->places.at[place].local, after;
    type_t t;

    if (!place || !x->first[l])
        return 0;

    partat (x->m, place, &after, &t);

    return hasparts (t) ? l : 0;
}

static uint32_t
wholein (const struct unpacker *x, opnd_t o)
{
    return hasplace (o) ? wholeof (x, indexof (o)) : 0;
}

static void
keepwhole (mir_t *m, opnd_t *o, void *data)
{
    struct unpacker *x = data;

    (void)m;
    x->first[wholein (x, *o)] = 0;
}

/* Look at O, a T with several parts, that goes into the local TO, or if this is
   0, into memory.  */
static void
passes (struct unpacker *x, uint32_t to, opnd_t o, type_t t)
{
    uint32_t from = wholein (x, o);
    bool istied = haschoice (t);

    if (to && from)
        push (&x->pairs, (struct pair){ to, from, istied });
    else if (to && (istied || !hasplace (o)))
        x->first[to] = 0;
    else if (istied)
        x->first[from] = 0;
}

/* Return whether S takes the address of its place.  */
static bool
isreferring (const stmt_t *s)
{
    return s->kind == s_ref || s->kind == s_addr || s->kind == s_drop
           || (s->kind == s_atomic && s->place);
}

/* Find out which locals S needs as a whole.  */
static void
look (struct unpacker *x, stmt_t *s)
{
    mir_t *m = x->m;
    uint32_t to = wholeof (x, s->dst);
    type_t t = s->dst ? m->places.at[s->dst].type : 0;

    if (isreferring (s))
        push (&x->borrowed, s->place);

    switch (s->kind)
    {
    case s_none:
    case s_dead:
    case s_tag:
        break;

    case s_use:
        if (hasparts (t))
            passes (x, to, s->a, t);
        break;

    case s_make:
        for (uint32_t i = 0; i < m->lists.at[s->list]; i++)
        {
            opnd_t o = m->lists.at[s->list + 1 + i];
            type_t of = opndtype (m, o);

            if (!hasparts (t))
                keepwhole (m, &o, x);
            else if (hasparts (of))
                passes (x, to, o, of);
        }
        break;

    default:
        eachopnd (m, s, keepwhole, x);
        x->first[to] = 0;
        x->first[wholeof (x, s->place)] = 0;
    }
}

/* Add a local for each value in a T, which is a part of L.  */
static void
addparts (mir_t *m, type_t t, uint32_t l)
{
    local_t new = m->locals.at[l];

    new.type = t;
    new.isborrowed = false;

    if (!hasparts (t))
    {
        push (&m->locals, new);

        return;
    }

    const typeinfo_t *x = layout (baseof (t));

    if (x->kind == t_enum)
    {
        new.type = tagof (baseof (t));
        push (&m->locals, new);
    }

    each (f, x->fields)
        addparts (m, f, l);
}

/* One side of a copy: the first local of its parts, or if this is 0, a place in
   memory.  */
struct side
{
    uint32_t local, place;
    uint32_t kind; /* Of the operand.  */
};

/* Return where PLACE is now.  */
static struct side
sideof (const struct unpacker *x, uint32_t place, uint32_t kind)
{
    uint32_t l = x->m->places.at[place].local, after;
    type_t t;

    /* A reference in a part leads to memory.  */
    if (!x->first[l] || isoutside (x->m, place, 0))
        return (struct side){ 0, place, kind };

    return (struct side){ x->first[l] - 1 + partat (x->m, place, &after, &t), 0,
                          kind };
}

/* Return field I of S, a T, whose parts before it are N.  */
static struct side
fieldof (mir_t *m, struct side s, uint32_t n, uint32_t i, type_t t)
{
    if (s.local)
        s.local += n;
    else
        s.place = addstep (m, s.place, p_field, i, t);

    return s;
}

/* Add statements to LIST that copy FROM, a T, to TO, at the position of S.
   Without a FROM, TO has no value then.  */
static void
spread (mir_t *m, stmts_t *list, const stmt_t *s, type_t t, struct side to,
        const struct side *from)
{
    if (from && to.local && to.local == from->local)
        return;

    const typeinfo_t *x = layout (baseof (t));
    uint32_t n = 0;

    if (!hasparts (t) || x->kind == t_enum)
    {
        uint32_t source = !from         ? 0
                          : from->local ? addplace (m, from->local)
                                        : from->place;

        push (list,
              (stmt_t){ .kind = s_use,
                        .pos = s->pos,
                        .dst = to.local ? addplace (m, to.local) : to.place,
                        .a = from ? opnd (from->kind, source) : 0 });
        n = 1;
    }

    if (!hasparts (t))
        return;

    /* The variants of an enum lie behind its number, and only in locals.  */
    each (f, x->fields)
    {
        struct side next = from ? fieldof (m, *from, n, i_f, f) : to;

        spread (m, list, s, f, fieldof (m, to, n, i_f, f), from ? &next : NULL);
        n += partsin (f);
    }
}

/* Add to LIST what S, which makes a T of its parts, is now.  Each part that is
   not set has no value.  */
static void
spreadmake (struct unpacker *x, stmts_t *list, const stmt_t *s)
{
    mir_t *m = x->m;
    struct side to = sideof (x, s->dst, 0);
    const typeinfo_t *of = layout (baseof (m->places.at[s->dst].type));
    bool isenum = of->kind == t_enum;
    uint32_t n = 0, count = m->lists.at[s->list];

    if (isenum && to.local)
    {
        push (list, (stmt_t){ .kind = s_use,
                              .pos = s->pos,
                              .dst = addplace (m, to.local),
                              .a = addbits (
                                  m, tagof (baseof (m->places.at[s->dst].type)),
                                  itemof (of->numbers, s->op)) });
        n = 1;

        each (f, of->fields)
        {
            if (i_f != s->op)
                spread (m, list, s, f, fieldof (m, to, n, i_f, f), NULL);

            n += partsin (f);
        }

        n = 1;

        for (uint32_t i = 0; i < s->op; i++)
            n += partsin (itemof (of->fields, i));

        to.local += n;
        n = 0;
    }
    else if (isenum)
        to.place = addstep (m, to.place, p_variant, s->op,
                            itemof (of->fields, s->op));

    if (isenum)
        of = layout (itemof (of->fields, s->op));

    for (uint32_t i = 0; i < count; i++)
    {
        opnd_t o = m->lists.at[s->list + 1 + i];
        type_t f = itemof (of->fields, i);
        struct side part = fieldof (m, to, n, i, f);

        n += partsin (f);

        if (hasparts (f) && (to.local || wholein (x, o)))
        {
            struct side from = sideof (x, indexof (o), kindof (o));

            spread (m, list, s, f, part, &from);

            if (!to.local)
                m->lists.at[s->list + 1 + i] = opnd (v_move, part.place);
        }
        else if (to.local)
        {
            /* It may be there already.  */
            if (!hasplace (o) || sideof (x, indexof (o), 0).local != part.local)
                push (list, (stmt_t){ .kind = s_use,
                                      .pos = s->pos,
                                      .dst = addplace (m, part.local),
                                      .a = o });
        }
    }

    if (!to.local)
        push (list, *s);
}

/* Return whether S makes something of a local that is in parts.  */
static bool
isgiven (const struct unpacker *x, const stmt_t *s)
{
    const uint32_t *list = x->m->lists.at + s->list;

    for (uint32_t i = 1; i <= list[0]; i++)
        if (wholein (x, list[i]))
            return true;

    return false;
}

/* Give the block B statements for the parts.  */
static void
rewrite (struct unpacker *x, block_t *b)
{
    mir_t *m = x->m;
    stmts_t list = { 0 };

    for (uint32_t k = 0; k < b->stmts.n; k++)
    {
        const stmt_t *s = b->stmts.at + k;
        uint32_t to = wholeof (x, s->dst);
        type_t t = s->dst ? m->places.at[s->dst].type : 0;

        if (s->kind == s_none
            || (s->kind == s_dead && x->first[m->places.at[s->place].local]))
            continue;

        if (s->kind == s_tag && wholeof (x, s->place))
        {
            struct side from = sideof (x, s->place, v_copy);

            push (&list,
                  (stmt_t){ .kind = s_use,
                            .pos = s->pos,
                            .dst = s->dst,
                            .a = opnd (v_copy, addplace (m, from.local)) });
        }
        else if (s->kind == s_use && hasparts (t) && (to || wholein (x, s->a)))
        {
            struct side from = sideof (x, indexof (s->a), kindof (s->a));

            spread (m, &list, s, t, sideof (x, s->dst, 0), &from);
        }
        else if (s->kind == s_make && hasparts (t) && (to || isgiven (x, s)))
            spreadmake (x, &list, s);
        else
            push (&list, *s);
    }

    vecdrop (&b->stmts);
    b->stmts = list;
}

/* Give each part of the locals that can be apart a local.  */
static void
takeapart (struct unpacker *x)
{
    mir_t *m = x->m;
    bool isany = false;

    for (uint32_t l = 1; l < x->nold; l++)
    {
        const local_t *y = m->locals.at + l;

        /* A debugger wants to see each variable.  */
        isany |= x->first[l]
            = !y->isparam && hasparts (y->type) && !(options.isdebug && y->name)
              && layout (y->type)->size
              && partsin (y->type) <= (T (baseof (y->type))->kind == t_gen
                                           ? mostsaved
                                           : mostparts);
    }

    eachblock (n, m)
        eachstmt (s, m->blocks.at + n)
            look (x, s);

    if (!isany)
        return;

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t i = 0; i < x->pairs.n; i++)
        {
            struct pair p = x->pairs.at[i];

            if (!p.istied || !x->first[p.a] == !x->first[p.b])
                continue;

            x->first[p.a] = x->first[p.b] = 0;
            isnew = true;
        }
    }

    for (uint32_t l = 1; l < x->nold; l++)
        if (x->first[l])
        {
            x->first[l] = m->locals.n + 1;
            addparts (m, m->locals.at[l].type, l);
        }

    /* Most functions need all of them as a whole.  */
    if (m->locals.n == x->nold)
        return;

    eachblock (n, m)
        rewrite (x, m->blocks.at + n);

    for (uint32_t i = 1; i < m->places.n; i++)
    {
        place_t *p = m->places.at + i;
        uint32_t after;
        type_t t;

        if (p->local >= x->nold || !x->first[p->local])
            continue;

        uint32_t k = partat (m, i, &after, &t);

        p->local = x->first[p->local] - 1 + k;
        p->first += after;
        p->n -= after;
    }
}

/* All together.  */

static void
readopnd (mir_t *m, opnd_t *o, void *data)
{
    struct unpacker *x = data;

    (void)m;

    if (hasplace (*o))
        x->reads[indexof (*o)]++;
}

/* Look at all statements once.  */
static void
survey (struct unpacker *x)
{
    mir_t *m = x->m;

    for (uint32_t l = 1; l < x->nold; l++)
        x->times[l] = m->locals.at[l].isparam;

    eachblock (n, m)
    {
        block_t *b = m->blocks.at + n;

        readopnd (m, &b->cond, x);

        eachstmt (s, b)
        {
            if (s->kind == s_dead)
                continue;

            eachopnd (m, s, readopnd, x);
            x->reads[s->place]++;
            x->writes[s->dst]++;

            if (!s->dst || m->places.at[s->dst].n)
                continue;

            uint32_t l = m->places.at[s->dst].local;

            x->times[l] += x->times[l] < 2;
            x->set[l] = s;
        }
    }
}

/* Remove what nobody reads any more, mostly references that are not on the way
   to a place now.  */
static void
forget (struct unpacker *x, uint32_t nplaces)
{
    mir_t *m = x->m;
    struct uses c = { zeros (m->locals.n, sizeof *c.of), 0 };
    nums_t work = { 0 };

    for (uint32_t i = 1; i < nplaces; i++)
    {
        if ((c.by = (int)x->reads[i]))
            countplace (m, i, &c, true);

        if ((c.by = (int)x->writes[i]))
            countplace (m, i, &c, false);
    }

    c.by = -1;

    for (uint32_t l = 1; l < x->nold; l++)
        if (!c.of[l] && x->set[l])
            push (&work, l);

    while (work.n)
    {
        uint32_t l = work.at[--work.n];
        stmt_t *s = x->set[l];

        if (c.of[l] || !s || x->times[l] > 1 || !isuseless (m, s, &c))
            continue;

        /* What it reads may be useless then, too.  */
        uint32_t all[] = { s->place, hasplace (s->a) ? indexof (s->a) : 0,
                           hasplace (s->b) ? indexof (s->b) : 0 };

        countstmt (m, s, &c);
        s->kind = s_none;

        for (size_t i = 0; i < countin (all); i++)
            push (&work, m->places.at[all[i]].local);
    }

    vecdrop (&work);
    done (c.of);
}

/* Return whether M has a local with parts, or a reference that it sets.  */
static bool
isworthy (const mir_t *m)
{
    for (uint32_t l = 1; l < m->locals.n; l++)
    {
        const local_t *x = m->locals.at + l;

        if (!x->isparam
            && (hasparts (x->type) || T (baseof (x->type))->kind == t_ref))
            return true;
    }

    return false;
}

bool
unpack (mir_t *m)
{
    if (!isworthy (m))
        return false;

    uint32_t nplaces = m->places.n;
    struct unpacker x = { .m = m, .nold = m->locals.n };

    x.times = zeros (x.nold, sizeof *x.times);
    x.set = zeros (x.nold, sizeof *x.set);
    x.first = zeros (x.nold, sizeof *x.first);
    x.reads = zeros (nplaces, sizeof *x.reads);
    x.writes = zeros (nplaces, sizeof *x.writes);
    survey (&x);

    for (uint32_t i = 1; i < nplaces; i++)
        if (x.reads[i] || x.writes[i])
            lookthrough (&x, i);

    forget (&x, nplaces);
    takeapart (&x);

    /* Fewer locals have an address now.  */
    for (uint32_t l = 0; l < x.nold; l++)
        m->locals.at[l].isborrowed = false;

    for (uint32_t i = 0; i < x.borrowed.n; i++)
        if (!isoutside (m, x.borrowed.at[i], 0))
            m->locals.at[m->places.at[x.borrowed.at[i]].local].isborrowed
                = true;

    done (x.times);
    done (x.set);
    done (x.first);
    done (x.reads);
    done (x.writes);
    vecdrop (&x.borrowed);
    vecdrop (&x.pairs);

    return m->locals.n > x.nold;
}

void
straighten (mir_t *m)
{
    bool isany = false;

    for (uint32_t l = 1; l < m->locals.n; l++)
        isany |= !m->locals.at[l].isparam
                 && T (baseof (m->locals.at[l].type))->kind == t_gen;

    if (isany && unpack (m))
        shortcut (m);
}
