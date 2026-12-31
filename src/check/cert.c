/* cert.c - Writes down why moves and borrows are right.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   A small checker, whose rules are proven, reads this again: see proof/.  So a
   mistake in own.c or loan.c is found there.  Each statement becomes a few
   simple operations, and each block starts with what the checks claim: which
   loans each local has, who is read later, and what may have no value.

   References to what has references itself are not in the model.  A function
   with one is only named, with the reason.  */

#include "check/own.h"
#include <stdio.h>
#include <stdlib.h>

struct writer
{
    FILE *to;
    const struct owner *o;
    const struct borrower *b;
    mir_t *m;
    const char *why; /* The model does not have this function.  */
    uint32_t loan;   /* The next one.  */
    uint32_t used;   /* A bit for each local of our own that has something.  */
};

/* Locals of our own: what a statement makes, what a call gives back or not,
   and what is only read.  */
enum
{
    l_new,
    l_lent,
    l_rest, /* What nobody needs any more.  */
    nown
};

#define ours(w, i) ((w)->o->nlocals + (i))

static bool
isholder (const struct writer *w, uint32_t local)
{
    return local < w->o->nlocals && w->b->holder[local];
}

/* How one gets to a place.  */
struct way
{
    uint32_t local, at, end; /* The step through a reference, and the last.  */
    bool isref, ismut;
    bool isfar; /* It is behind a pointer, which is at END.  */
};

static struct way
wayto (struct writer *w, uint32_t place)
{
    const place_t *p = w->m->places.at + place;
    struct way a = { .local = p->local, .at = p->n, .end = p->n };

    eachstep (x, w->m, place)
    {
        if (x.step.kind != p_deref)
            continue;

        if (x.on->kind != t_ref)
        {
            a.isfar = true;
            a.end = x.i;
            a.at = a.isref ? a.at : x.i;
            break;
        }

        if (a.isref)
            w->why = "a reference behind another one";

        a.isref = true;
        a.ismut = x.on->ismut;
        a.at = x.i;
    }

    return a;
}

/* Write the steps of PLACE from FROM to END.  */
static void
steps (struct writer *w, uint32_t place, uint32_t from, uint32_t end)
{
    const place_t *p = w->m->places.at + place;

    for (uint32_t i = from; i < end; i++)
    {
        proj_t x = w->m->projs.at[p->first + i];

        if (x.kind == p_field)
            fprintf (w->to, ".%u", x.a);
        else
            fprintf (w->to, ".?");
    }
}

/* Write PLACE, or the pointer that it is behind.  */
static void
writeplace (struct writer *w, uint32_t place, const struct way *a)
{
    fprintf (w->to, " %u", a->local);
    steps (w, place, 0, a->at);

    if (a->isref)
    {
        fputc (a->ismut ? '!' : '*', w->to);
        steps (w, place, a->at + 1, a->end);
    }
}

/* Write an operation NAME for each part of P.  */
static void
parts (struct writer *w, const struct part *p, const char *name)
{
    for (uint32_t i = p->first; i < p->first + p->n; i++)
    {
        uint32_t place = w->o->places[i];

        fprintf (w->to, "%s %u", name, w->m->places.at[place].local);
        steps (w, place, 0, w->m->places.at[place].n);
        fputc ('\n', w->to);
    }
}

/* PLACE needs a value.  */
static void
wants (struct writer *w, uint32_t place)
{
    bool isall;
    const struct part *p = partof (w->o, place, &isall);

    if (!p)
        return;

    struct way a = wayto (w, place);

    fprintf (w->to, "need %u", a.local);
    steps (w, place, 0, a.at);
    fputc ('\n', w->to);
}

/* PLACE loses its value.  */
static void
loses (struct writer *w, uint32_t place)
{
    bool isall;
    const struct part *p = partof (w->o, place, &isall);

    if (p && isall)
        parts (w, p, "void");
}

static void
clear (struct writer *w, uint32_t local)
{
    fprintf (w->to, "clear %u\n", local);
}

/* LOCAL gets something.  One of our own has nothing before that.  */
static void
assigns (struct writer *w, uint32_t local)
{
    uint32_t bit = local < ours (w, 0) ? 0 : 1u << (local - ours (w, 0));

    if (bit & ~w->used)
        clear (w, local);

    w->used |= bit;
}

/* Copy or move what the local FROM has at PLACE, or all if that is 0, to TO. */
static void
carry (struct writer *w, const char *how, uint32_t from, uint32_t place,
       uint32_t end, uint32_t to)
{
    assigns (w, to);
    fprintf (w->to, "%s %u", how, from);

    if (place)
        steps (w, place, 0, end);

    fprintf (w->to, " %u\n", to);
}

/* An access to PLACE.  */
static void
looks (struct writer *w, uint32_t place, bool iswrite)
{
    struct way a = wayto (w, place);

    /* The pointer is only read, and nobody follows what is behind it.  */
    if (a.isfar && !a.isref && isholder (w, a.local))
        return carry (w, "copy", a.local, place, a.end, ours (w, l_new));

    fprintf (w->to, "look %c", iswrite && !a.isfar ? 'w' : 'r');
    writeplace (w, place, &a);
    fputc ('\n', w->to);
}

/* References that nobody follows come to LOCAL.  */
static void
others (struct writer *w, uint32_t local)
{
    assigns (w, local);
    fprintf (w->to, "outer %u 0\n", local);
}

/* The value V is read, and its references go to TO.  */
static void
reading (struct writer *w, const stmt_t *s, opnd_t v, uint32_t to)
{
    if (!hasplace (v))
        return;

    uint32_t place = indexof (v);
    type_t t = w->m->places.at[place].type;
    bool ismove = kindof (v) == v_move;
    struct way a = wayto (w, place);

    wants (w, place);

    if (a.isfar || a.isref || !isholder (w, a.local) || !borrowing (t))
    {
        looks (w, place, ismove);

        if (a.isref && !a.isfar && borrowing (t))
            w->why = "a reference behind another one";

        /* What is behind a pointer may borrow whatever that has.  */
        if (a.isfar && borrowing (t))
            others (w, to);
    }
    else
    {
        if (!ismove && !layout (t)->iscopy && s->dst
            && borrowing (w->m->places.at[s->dst].type))
            w->why = "a copy of a &mut";

        carry (w, ismove ? "move" : "copy", a.local, place, a.end, to);
    }

    if (ismove)
        loses (w, place);
}

struct reader
{
    struct writer *w;
    const stmt_t *s;
};

static void
readopnd (mir_t *m, opnd_t *o, void *data)
{
    const struct reader *x = data;

    (void)m;
    reading (x->w, x->s, *o, ours (x->w, l_new));
}

/* The call S gives what it got to a function, and takes what this lends.  */
static void
calling (struct writer *w, const stmt_t *s)
{
    const instinfo_t *f = summaryof (s->fn);
    const uint32_t *list = w->m->lists.at + s->list;
    uint32_t lent = ours (w, l_lent), rest = ours (w, l_rest);
    bool isneeded = s->dst && borrowing (w->m->places.at[s->dst].type);

    if (f && (countof (f->stores) || f->lends[1]))
        w->why = "a call that stores references";

    reading (w, s, s->a, isneeded && !f ? lent : rest);
    reading (w, s, s->b, rest);

    for (uint32_t i = 0; i < list[0]; i++)
        reading (w, s, w->m->lists.at[s->list + i + 1],
                 isneeded && (!f || f->lends[0] >> i & 1) ? lent : rest);

    if (isneeded)
    {
        assigns (w, lent);
        assigns (w, ours (w, l_new));
        fprintf (w->to, "hand %u\ngive %u\n", lent, ours (w, l_new));
    }
}

/* The place of S gets a new value.  */
static void
storing (struct writer *w, const stmt_t *s)
{
    uint32_t new = ours (w, l_new);
    const place_t *p = w->m->places.at + s->dst;
    struct way a = wayto (w, s->dst);
    bool isall;
    const struct part *part = partof (w->o, s->dst, &isall);

    if (part && !isall)
        wants (w, s->dst);

    if (!isholder (w, a.local))
        looks (w, s->dst, true);
    else if (!p->n)
        clear (w, a.local);
    else if (a.isref || a.isfar)
        looks (w, s->dst, true);

    if (borrowing (p->type) && w->used >> l_new & 1)
    {
        if (a.isref && !a.isfar)
            w->why = "a reference behind another one";
        else if (!a.isfar)
            carry (w, "move", new, 0, 0, a.local);
    }

    if (part && isall)
        parts (w, part, "fill");
}

/* Write what the statement S does.  */
static void
statement (struct writer *w, stmt_t *s)
{
    struct reader x = { w, s };
    struct way a = { 0 };

    if (s->kind == s_none)
        return;

    w->used = 0;

    if (s->place)
        a = wayto (w, s->place);

    if (s->kind == s_dead)
    {
        if (isholder (w, a.local))
            clear (w, a.local);
        else
            looks (w, s->place, true);

        loses (w, s->place);
        return;
    }

    if (s->kind == s_call)
        calling (w, s);
    else
        eachopnd (w->m, s, readopnd, &x);

    if (s->kind == s_drop)
    {
        /* With a flag, there may be nothing to drop.  */
        if (!s->a)
            wants (w, s->place);

        if (isholder (w, a.local) && !a.isref && !a.isfar)
            carry (w, "copy", a.local, s->place, a.end, ours (w, l_new));
        else
            looks (w, s->place, true);

        loses (w, s->place);
    }
    else if (s->kind == s_ref)
    {
        wants (w, s->place);

        if (a.isfar)
        {
            looks (w, s->place, false);
            others (w, ours (w, l_new));
        }
        else if (isholder (w, a.local) && !a.isref)
            w->why = "a reference to a reference";
        else
        {
            assigns (w, ours (w, l_new));
            fprintf (w->to, "borrow %c", s->op == 1 ? 'w' : 'r');
            writeplace (w, s->place, &a);
            fprintf (w->to, " %u %u\n", w->loan++, ours (w, l_new));
        }
    }
    else if (s->place)
    {
        wants (w, s->place);
        looks (w, s->place, false);
    }

    /* A slice made of a pointer.  */
    if (s->kind == s_make && T (w->m->places.at[s->dst].type)->kind == t_ref)
        others (w, ours (w, l_new));

    if (s->dst)
        storing (w, s);
}

/* Write what the checks claim for the start of the block N, or for that of the
   function if N is 0.  */
static void
claims (struct writer *w, uint32_t n)
{
    const struct borrower *b = w->b;
    const struct owner *o = w->o;
    uint32_t at = n ? n : 1;

    fprintf (w->to, "live");

    for (uint32_t l = 0; l < o->nlocals; l++)
        if (isholder (w, l)
            && (!b->live
                || has (b->live + (size_t)at * b->hwidth, b->holder[l] - 1)))
            fprintf (w->to, " %u", l);

    fputc ('\n', w->to);

    for (uint32_t l = 0; n && l < o->nlocals; l++)
    {
        if (!isholder (w, l))
            continue;

        const uint64_t *row
            = b->held ? heldby (b->held + (size_t)n * b->lwidth * b->nholders,
                                b, b->holder[l] - 1)
                      : NULL;

        fprintf (w->to, "row %u", l);

        for (uint32_t i = 0; i < b->loans.n; i++)
            if (!row || has (row, i))
                fprintf (w->to, " %u", i);

        fputc ('\n', w->to);
    }

    for (uint32_t i = 0; n && i < o->nwatch; i++)
        if (has (o->sets + (size_t)n * 2 * o->width + o->width, i))
            parts (w, &(struct part){ .first = i, .n = 1 }, "empty");
}

/* Before all: what the parameters bring, and what has no value yet.  */
static void
beginning (struct writer *w)
{
    fprintf (w->to, "block 1\n");
    claims (w, 0);

    for (uint32_t i = 1; i <= w->b->nparams; i++)
        if (isholder (w, i))
            fprintf (w->to, "outer %u %u\n", i, whole (i));

    for (uint32_t l = 0; l < w->o->nlocals; l++)
        if (w->o->number && w->o->number[l] && !w->m->locals.at[l].isparam)
            parts (w, w->o->parts.at + w->o->number[l], "void");
}

/* The function ends here, and so do its locals.  */
static void
leaving (struct writer *w, uint64_t lends)
{
    const struct borrower *b = w->b;

    for (uint32_t i = firstloan (b); i < b->loans.n; i++)
    {
        struct way a = wayto (w, b->loans.at[i].place);

        if (!a.isref)
            fprintf (w->to, "look w %u\n", a.local);
    }

    if (!isholder (w, 0))
        return;

    fprintf (w->to, "limit 0 0");

    for (uint32_t i = 1; i <= b->nparams; i++)
        if (lends >> (i - 1) & 1)
            fprintf (w->to, " %u", whole (i));

    fputc ('\n', w->to);
}

/* Write all blocks of I.  */
static void
function (struct writer *w, const instinfo_t *f)
{
    mir_t *m = w->m;
    const struct borrower *b = w->b;
    uint32_t at[m->blocks.n];

    if (m->given || f->maker)
        w->why = "a generator";

    if (countof (f->stores) || f->lends[1])
        w->why = "a function that stores references";

    for (uint32_t l = 0; l < w->o->nlocals && !w->why; l++)
        if (borrowsdeep (m->locals.at[l].type))
            w->why = "a reference to a reference";

    if (w->why)
        return;

    fprintf (w->to, "locals %u\n", ours (w, nown));

    for (uint32_t i = 0; i < b->loans.n; i++)
    {
        const struct loan *l = b->loans.at + i;

        if (i < firstloan (b))
        {
            fprintf (w->to, "lent\n");
            continue;
        }

        struct way a = wayto (w, l->place);

        fprintf (w->to, "loan %c", l->ismut ? 'w' : 'r');
        writeplace (w, l->place, &a);
        fputc ('\n', w->to);

        /* That two of a pattern differ is not in the model.  */
        eachstep (x, m, l->place)
            if (x.step.kind == p_index && m->locals.at[x.step.a].list)
                w->why = "a pattern for a list";
    }

    beginning (w);

    eachblock (n, m)
        at[n] = i_n + 1;

    eachblock (n, m)
    {
        const block_t *x = m->blocks.at + n;

        fprintf (w->to, "block");

        for (uint32_t e = 0; e < waysof (x); e++)
            fprintf (w->to, " %u", at[x->to[e]]);

        fputc ('\n', w->to);
        claims (w, n);
        w->loan = b->first ? b->first[n] : 0;

        eachstmt (s, x)
            statement (w, s);

        w->used = 0;

        if (x->end == e_if)
            reading (w, &(stmt_t){ 0 }, x->cond, ours (w, l_new));

        if (x->end == e_return)
            leaving (w, f->lends[0]);
    }
}

void
certify (const struct owner *o, const struct borrower *b, inst_t i)
{
    static FILE *file;
    struct writer w = { .o = o, .b = b, .m = o->m };

    if (!file && !(file = fopen (options.proof, "w")))
        fail (0, "cannot write `%s`", options.proof);

    /* Only the end says whether all of the text is right.  */
    if (!(w.to = scratch ()))
        die ("there is no temporary file");

    function (&w, F (i));

    if (w.why)
        fprintf (file, "skip %s: %s\n", F (i)->name, w.why);
    else
    {
        fprintf (file, "fn %s\n", F (i)->name);
        rewind (w.to);

        for (int c; (c = getc (w.to)) != EOF;)
            putc (c, file);

        fputs ("end\n", file);
    }

    fclose (w.to);
}
