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

#include "check/own.h"
#include <stdlib.h>
#include <string.h>

/* Return a name for the local L in an error.  */
const char *
nameof (const mir_t *m, uint32_t l)
{
    sym_t name = m->locals.at[l].name;

    return name ? print ("`%s`", textof (name)) : "this value";
}

/* Values.  */

struct step
{
    struct owner *o;
    uint64_t *may, *mayno;
    uint32_t pos;
    bool ischecked;
};

/* Fail if the local of PLACE may have no value.  */
static void
reads (struct step *s, uint32_t place)
{
    uint32_t l = s->o->m->places.at[place].local, i = s->o->number[l];

    if (!s->ischecked || !i || !has (s->mayno, i - 1))
        return;

    fail (s->pos, "%s %s", nameof (s->o->m, l),
          !has (s->may, i - 1)           ? "has no value here"
          : s->o->m->locals.at[l].islate ? "may have no value here"
                                         : "may have been moved before");
}

/* Follow what reading O does.  */
static void
takes (mir_t *m, opnd_t *o, void *data)
{
    struct step *s = data;

    if (kindof (*o) != v_copy && kindof (*o) != v_move)
        return;

    const place_t *p = m->places.at + indexof (*o);
    uint32_t i = s->o->number[p->local];

    reads (s, indexof (*o));

    if (kindof (*o) == v_move && !p->n && i)
    {
        cut (s->may, i - 1);
        put1 (s->mayno, i - 1);
    }
}

/* Follow the statement X.  */
static void
followvalue (struct step *s, stmt_t *x)
{
    mir_t *m = s->o->m;
    uint32_t local = x->place ? m->places.at[x->place].local : 0;
    uint32_t i = x->place ? s->o->number[local] : 0;
    bool iswhole = x->place && !m->places.at[x->place].n;

    s->pos = x->pos;
    eachopnd (m, x, takes, s);

    if (x->kind == s_dead || (x->kind == s_drop && iswhole))
    {
        if (i && iswhole)
        {
            cut (s->may, i - 1);
            put1 (s->mayno, i - 1);
        }
    }
    else if (x->place)
        reads (s, x->place);

    if (!x->dst)
        return;

    const place_t *p = m->places.at + x->dst;

    i = s->o->number[p->local];

    if (p->n)
        reads (s, x->dst);
    else if (i)
    {
        const local_t *l = m->locals.at + p->local;

        if (s->ischecked && l->islate && !l->ismut && has (s->may, i - 1))
            fail (x->pos, "`%s` may already have a value, and is not `mut`",
                  textof (l->name));

        put1 (s->may, i - 1);
        cut (s->mayno, i - 1);
    }
}

/* Make the statement that sets the flag of number I to VALUE.  */
static stmt_t
setflag (struct owner *o, uint32_t i, bool value, uint32_t pos)
{
    return (stmt_t){ .kind = s_use,
                     .pos = pos,
                     .dst = addplace (o->m, o->flags[i]),
                     .a = addbits (o->m, ty_bool, value) };
}

struct flagging
{
    struct owner *o;
    vec (stmt_t) stmts;
    uint32_t pos;
};

/* Clear the flag of what O moves.  */
static void
clearflag (mir_t *m, opnd_t *o, void *data)
{
    struct flagging *f = data;

    if (kindof (*o) != v_move || m->places.at[indexof (*o)].n)
        return;

    uint32_t i = f->o->number[m->places.at[indexof (*o)].local];

    if (i && f->o->flags[i - 1])
        push (&f->stmts, setflag (f->o, i - 1, false, f->pos));
}

/* Set the flags wherever their locals get or lose a value.  */
static void
addflags (struct owner *o)
{
    mir_t *m = o->m;

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        block_t *b = m->blocks.at + m->order.at[k];
        struct flagging f = { .o = o };

        if (!k)
            for (uint32_t l = 0; l < m->locals.n; l++)
                if (o->number[l] && o->flags[o->number[l] - 1])
                    push (&f.stmts, setflag (o, o->number[l] - 1,
                                             m->locals.at[l].isparam, 0));

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            stmt_t s = b->stmts.at[j];
            uint32_t dst = s.dst ? m->places.at[s.dst].local : 0;
            uint32_t i = dst && !m->places.at[s.dst].n ? o->number[dst] : 0;

            f.pos = s.pos;
            push (&f.stmts, s);
            eachopnd (m, &s, clearflag, &f);

            if (i && o->flags[i - 1])
                push (&f.stmts, setflag (o, i - 1, true, s.pos));

            if (s.kind != s_drop || m->places.at[s.place].n)
                continue;

            i = o->number[m->places.at[s.place].local];

            if (i && o->flags[i - 1])
                push (&f.stmts, setflag (o, i - 1, false, s.pos));
        }

        vecdrop (&b->stmts);
        b->stmts.at = f.stmts.at;
        b->stmts.n = f.stmts.n;
        b->stmts.cap = f.stmts.cap;
    }
}

/* Find which locals have a value where, and what to drop.  */
static void
values (struct owner *o)
{
    mir_t *m = o->m;
    uint32_t nlocals = m->locals.n;

    o->number = zeros (nlocals, sizeof *o->number);

    for (uint32_t l = 0; l < nlocals; l++)
    {
        const local_t *x = m->locals.at + l;

        if (x->islate || (!x->isapart && l && !layout (x->type)->iscopy))
            o->number[l] = ++o->nwatch;
    }

    if (!o->nwatch)
        return;

    uint32_t w = o->width = o->nwatch / 64 + 1;
    size_t bytes = w * sizeof (uint64_t);

    o->may = zeros ((size_t)m->blocks.n * w, sizeof *o->may);
    o->mayno = zeros ((size_t)m->blocks.n * w, sizeof *o->mayno);
    o->flags = zeros (o->nwatch, sizeof *o->flags);

    uint64_t may[w], mayno[w];

    for (uint32_t l = 0; l < nlocals; l++)
        if (o->number[l])
            put1 (m->locals.at[l].isparam ? o->may + w : o->mayno + w,
                  o->number[l] - 1);

    /* What may be so on any way to a block, may be so there.  A block is only
       looked at again when a loop brings it something new.  */
    bool *isknown = zeros (m->blocks.n, sizeof *isknown);

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t k = 0; k < m->order.n; k++)
        {
            uint32_t n = m->order.at[k];
            block_t *b = m->blocks.at + n;
            struct step s = { o, may, mayno, 0, false };

            if (isknown[n])
                continue;

            isknown[n] = true;
            memcpy (may, o->may + (size_t)n * w, bytes);
            memcpy (mayno, o->mayno + (size_t)n * w, bytes);

            for (uint32_t j = 0; j < b->stmts.n; j++)
                followvalue (&s, b->stmts.at + j);

            for (uint32_t e = 0; e < waysof (b); e++)
            {
                uint32_t to = b->to[e];
                uint64_t more = 0;

                for (uint32_t i = 0; i < w; i++)
                {
                    uint64_t *x = o->may + (size_t)to * w + i;
                    uint64_t *y = o->mayno + (size_t)to * w + i;

                    more |= (may[i] & ~*x) | (mayno[i] & ~*y);
                    *x |= may[i];
                    *y |= mayno[i];
                }

                /* Blocks further on have their turn in this round.  */
                if (more && isknown[to])
                {
                    isknown[to] = false;
                    isnew = true;
                }
            }
        }
    }

    done (isknown);

    bool hasflags = false;

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        uint32_t n = m->order.at[k];
        block_t *b = m->blocks.at + n;
        struct step s = { o, may, mayno, 0, true };

        memcpy (may, o->may + (size_t)n * w, bytes);
        memcpy (mayno, o->mayno + (size_t)n * w, bytes);

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            stmt_t *x = b->stmts.at + j;

            if (x->kind == s_drop && !m->places.at[x->place].n)
            {
                uint32_t i = o->number[m->places.at[x->place].local];

                if (i && !has (may, i - 1))
                {
                    x->kind = s_none;
                    continue;
                }

                if (i && has (mayno, i - 1))
                {
                    if (!o->flags[i - 1])
                        o->flags[i - 1] = addlocal (m, ty_bool, 0, x->pos);

                    hasflags = true;
                    followvalue (&s, x);
                    x->a = opnd (v_copy, addplace (m, o->flags[i - 1]));
                    continue;
                }
            }

            followvalue (&s, x);
        }
    }

    if (hasflags)
    {
        /* The locals of the flags are not watched.  */
        uint32_t *more = zeros (m->locals.n, sizeof *more);

        memcpy (more, o->number, nlocals * sizeof *more);
        done (o->number);
        o->number = more;
        addflags (o);
    }
}

void
own (inst_t i)
{
    struct owner o
        = { .inst = i, .m = F (i)->mir, .nparams = countof (F (i)->params) };
    mir_t *m = o.m;

    borrows (&o);
    values (&o);

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        block_t *b = m->blocks.at + m->order.at[k];

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            stmt_t *s = b->stmts.at + j;

            if (s->kind != s_drop)
                continue;

            m->locals.at[m->places.at[s->place].local].isborrowed = true;
            s->fn = glueof (m->places.at[s->place].type);
        }
    }

    done (o.number);
    done (o.may);
    done (o.mayno);
    done (o.flags);
    done (o.holder);
    done (o.memory);
    vecdrop (&o.loans);
    done (o.held);
    done (o.live);
    mapdrop (&o.loanof);
}
