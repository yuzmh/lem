/* own.c - Checks moves, and finds what has to be dropped.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   Two questions are asked at each statement:

   - Which locals have a value?  One that lost it cannot be read, and is not
     dropped.  If this depends on the way that the program took, a flag tells.

   - Which loans does each reference hold?  Each `&` makes a loan of a place.  A
     loan lasts as long as something that holds it is read later, on any way.
     Until then, a place on loan cannot change, or, after `&mut`, not even be
     read.

   Nobody writes lifetimes.  What a function returns may hold loans of its
   parameters, and it may store some behind others.  Which these are follows
   from its body, and is all that a caller has to know.  */

#include "lem.h"
#include <string.h>

/* Return a name for the local L in an error.  */
const char *
nameof (const mir_t *m, uint32_t l)
{
    sym_t name = m->locals.at[l].name;

    return name ? print ("`%s`", textof (name)) : "this value";
}

/* Values.  */

/* What can lose its value on its own: a local, or a field that is moved out of
   one.  A struct with such a field has all its fields as parts.  */
struct part
{
    uint32_t place, inner; /* The part for the first field, or 0.  */
    uint32_t first, n;     /* The numbers of the parts in it without any.  */
};

struct owner
{
    mir_t *m;
    vec (struct part) parts;
    uint32_t *number; /* The part of each local that is watched, or 0.  */
    uint32_t nlocals, nwatch, width;
    uint64_t *sets;   /* For each block: which may have a value at its start,
                         and then which may have none.  */
    uint32_t *places; /* The place of each number.  */
    uint32_t *flags;  /* The local with the flag of each, or 0.  */
};

struct step
{
    struct owner *o;
    uint64_t *may, *mayno;
    uint32_t pos;
    bool ischecked;
};

/* Return the smallest part with PLACE in it, and whether it is all of it, or
   NULL if nobody watches it.  */
static const struct part *
partof (const struct owner *o, uint32_t place, bool *isall)
{
    const place_t *p = o->m->places.at + place;
    uint32_t k = p->local < o->nlocals ? o->number[p->local] : 0, i = 0;

    for (; k && i < p->n && o->parts.at[k].inner; i++)
        k = o->parts.at[k].inner + o->m->projs.at[p->first + i].a;

    *isall = i == p->n;

    return k ? o->parts.at + k : NULL;
}

/* From here on, P may have a value, or none.  */
static void
sets (struct step *s, const struct part *p, bool hasvalue)
{
    for (uint32_t i = p->first; i < p->first + p->n; i++)
    {
        put1 (hasvalue ? s->may : s->mayno, i);
        cut (hasvalue ? s->mayno : s->may, i);
    }
}

const char *
placename (const mir_t *m, uint32_t place)
{
    const place_t *p = m->places.at + place;
    const local_t *l = m->locals.at + p->local;
    const char *name = textof (l->name);
    type_t t = l->type;

    if (!l->name || !p->n)
        return nameof (m, p->local);

    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t x = m->projs.at[p->first + i];

        if (x.kind != p_field)
            break;

        name = print ("%s.%s", name, partname (baseof (t), -1, x.a));
        t = steptype (t, x);
    }

    return print ("`%s`", name);
}

/* Fail if a part of PLACE may have no value.  */
static void
reads (struct step *s, uint32_t place)
{
    const mir_t *m = s->o->m;
    bool isall;
    const struct part *p = s->ischecked ? partof (s->o, place, &isall) : NULL;

    for (uint32_t i = p ? p->first : 0; p && i < p->first + p->n; i++)
        if (has (s->mayno, i))
            fail (s->pos, "%s %s", placename (m, s->o->places[i]),
                  !has (s->may, i) ? "has no value here"
                  : m->locals.at[m->places.at[place].local].islate
                      ? "may have no value here"
                      : "may have been moved before");
}

/* Follow what reading O does.  */
static void
takes (mir_t *m, opnd_t *o, void *data)
{
    struct step *s = data;
    bool isall;

    (void)m;

    if (!hasplace (*o))
        return;

    reads (s, indexof (*o));

    const struct part *p = partof (s->o, indexof (*o), &isall);

    if (p && kindof (*o) == v_move && isall)
        sets (s, p, false);
}

/* Follow the statement X.  */
static void
followvalue (struct step *s, stmt_t *x)
{
    mir_t *m = s->o->m;
    bool isall;

    s->pos = x->pos;
    eachopnd (m, x, takes, s);

    if (x->place)
    {
        const struct part *p = partof (s->o, x->place, &isall);

        if (x->kind != s_dead && (x->kind != s_drop || !isall))
            reads (s, x->place);
        else if (p && isall)
            sets (s, p, false);
    }

    const struct part *p = x->dst ? partof (s->o, x->dst, &isall) : NULL;

    if (!p)
        return;

    if (!isall)
    {
        reads (s, x->dst);

        return;
    }

    const place_t *to = m->places.at + x->dst;
    const local_t *l = m->locals.at + to->local;

    if (s->ischecked && !to->n && l->islate && !l->ismut
        && has (s->may, p->first))
        fail (x->pos, "`%s` may already have a value, and is not `mut`",
              textof (l->name));

    sets (s, p, true);
}

struct flagging
{
    struct owner *o;
    stmts_t stmts;
    uint32_t pos;
};

/* Set the flags of what is in P to VALUE.  */
static void
setflags (struct flagging *f, const struct part *p, bool value)
{
    mir_t *m = f->o->m;

    for (uint32_t i = p->first; i < p->first + p->n; i++)
        if (f->o->flags[i])
            push (&f->stmts, (stmt_t){ .kind = s_use,
                                       .pos = f->pos,
                                       .dst = addplace (m, f->o->flags[i]),
                                       .a = addbits (m, ty_bool, value) });
}

/* The same for PLACE, if all of it is a part.  */
static void
setflagsof (struct flagging *f, uint32_t place, bool value)
{
    bool isall;
    const struct part *p = partof (f->o, place, &isall);

    if (p && isall)
        setflags (f, p, value);
}

/* Clear the flags of what O moves.  */
static void
clearflag (mir_t *m, opnd_t *o, void *data)
{
    (void)m;

    if (kindof (*o) == v_move)
        setflagsof (data, indexof (*o), false);
}

/* Set the flags wherever something gets or loses a value.  */
static void
addflags (struct owner *o)
{
    mir_t *m = o->m;

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        block_t *b = m->blocks.at + m->order.at[k];
        struct flagging f = { .o = o };

        for (uint32_t l = 0; !k && l < o->nlocals; l++)
            if (o->number[l])
                setflags (&f, o->parts.at + o->number[l],
                          m->locals.at[l].isparam);

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            stmt_t s = b->stmts.at[j];

            f.pos = s.pos;
            push (&f.stmts, s);
            eachopnd (m, &s, clearflag, &f);

            if (s.dst)
                setflagsof (&f, s.dst, true);

            if (s.kind == s_drop)
                setflagsof (&f, s.place, false);
        }

        vecdrop (&b->stmts);
        b->stmts = f.stmts;
    }
}

/* Follow all statements of the block N.  */
static void
through (void *data, uint32_t n, uint64_t *set)
{
    struct owner *o = data;
    struct step s = { o, set, set + o->width, 0, false };

    eachstmt (x, o->m->blocks.at + n)
        followvalue (&s, x);
}

/* Make parts of all that PLACE, which is moved, is in.  */
static void
split (struct owner *o, uint32_t place)
{
    mir_t *m = o->m;
    const place_t p = m->places.at[place];
    uint32_t k = o->number[p.local];

    for (uint32_t i = 0; k && i < p.n; i++)
    {
        if (!o->parts.at[k].inner)
        {
            uint32_t whole = o->parts.at[k].place;
            list_t fields = layout (baseof (m->places.at[whole].type))->fields;

            o->parts.at[k].inner = o->parts.n;

            each (f, fields)
                push (&o->parts,
                      (struct part){ .place
                                     = addstep (m, whole, p_field, i_f, f) });
        }

        k = o->parts.at[k].inner + m->projs.at[p.first + i].a;
    }
}

static void
splitopnd (mir_t *m, opnd_t *o, void *data)
{
    if (kindof (*o) == v_move && m->places.at[indexof (*o)].n)
        split (data, indexof (*o));
}

/* Give numbers to what is in the part K.  */
static void
number (struct owner *o, uint32_t k)
{
    struct part *p = o->parts.at + k;

    p->first = o->nwatch;

    if (p->inner)
        for (uint32_t i = 0;
             i < countof (
                 layout (baseof (o->m->places.at[p->place].type))->fields);
             i++)
            number (o, p->inner + i);
    else
        o->places[o->nwatch++] = p->place;

    p->n = o->nwatch - p->first;
}

/* Add S to TO.  What has parts is dropped part by part.  */
static void
adddrop (const struct owner *o, stmts_t *to, stmt_t s)
{
    bool isall;
    const struct part *p
        = s.kind == s_drop ? partof (o, s.place, &isall) : NULL;

    if (!p || !p->inner)
    {
        push (to, s);

        return;
    }

    for (uint32_t i = p->first; i < p->first + p->n; i++)
    {
        s.place = o->places[i];

        if (layout (o->m->places.at[s.place].type)->isdrop)
            push (to, s);
    }
}

/* Find all parts.  */
static void
findparts (struct owner *o)
{
    mir_t *m = o->m;

    o->nlocals = m->locals.n;
    o->number = zeros (o->nlocals, sizeof *o->number);
    push (&o->parts, (struct part){ 0 });

    for (uint32_t l = 0; l < o->nlocals; l++)
    {
        const local_t *x = m->locals.at + l;

        if (x->islate || (!x->isapart && l && !layout (x->type)->iscopy))
        {
            o->number[l] = o->parts.n;
            push (&o->parts, (struct part){ .place = addplace (m, l) });
        }
    }

    if (m->issplit)
        eachblock (n, m)
            eachstmt (s, m->blocks.at + n)
                eachopnd (m, s, splitopnd, o);

    o->places = zeros (o->parts.n, sizeof *o->places);

    for (uint32_t l = 0; l < o->nlocals; l++)
        if (o->number[l])
            number (o, o->number[l]);

    if (m->issplit)
        eachblock (n, m)
        {
            block_t *b = m->blocks.at + n;
            stmts_t all = { 0 };

            for (uint32_t j = 0; j < b->stmts.n; j++)
                adddrop (o, &all, b->stmts.at[j]);

            vecdrop (&b->stmts);
            b->stmts = all;
        }
}

/* Find what has a value where, and what to drop.  */
static void
values (struct owner *o)
{
    mir_t *m = o->m;
    bool hasflags = false, isall;

    findparts (o);

    if (!o->nwatch)
        return;

    uint32_t w = o->width = o->nwatch / 64 + 1;
    size_t both = 2 * (size_t)w;

    o->sets = zeros (m->blocks.n * both, sizeof *o->sets);
    o->flags = zeros (o->nwatch, sizeof *o->flags);

    struct step start = { o, o->sets + both, o->sets + both + w, 0, false };

    for (uint32_t l = 0; l < o->nlocals; l++)
        if (o->number[l])
            sets (&start, o->parts.at + o->number[l], m->locals.at[l].isparam);

    /* What may be so on any way to a block, may be so there.  */
    solve (m, o->sets, both, false, through, o);

    uint64_t set[both];

    eachblock (n, m)
    {
        struct step s = { o, set, set + w, 0, true };

        memcpy (set, o->sets + n * both, sizeof set);

        eachstmt (x, m->blocks.at + n)
        {
            const struct part *p
                = x->kind == s_drop ? partof (o, x->place, &isall) : NULL;

            if (!p || !isall || !has (s.mayno, p->first))
                followvalue (&s, x);
            else if (!has (s.may, p->first))
                x->kind = s_none;
            else
            {
                uint32_t *flag = o->flags + p->first;

                if (!*flag)
                    *flag = addlocal (m, ty_bool, 0, x->pos);

                hasflags = true;
                followvalue (&s, x);
                x->a = opnd (v_copy, addplace (m, *flag));
            }
        }
    }

    if (hasflags)
        addflags (o);
}

void
own (inst_t i)
{
    struct owner o = { .m = F (i)->mir };
    mir_t *m = o.m;

    borrows (i);
    values (&o);

    eachblock (n, m)
    {
        block_t *b = m->blocks.at + n;

        eachstmt (s, b)
        {
            if (s->kind != s_drop)
                continue;

            m->locals.at[m->places.at[s->place].local].isborrowed = true;
            s->fn = glueof (m->places.at[s->place].type);
        }
    }

    vecdrop (&o.parts);
    done (o.number);
    done (o.places);
    done (o.sets);
    done (o.flags);
}
