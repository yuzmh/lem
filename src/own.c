/* own.c - Checks moves and borrows, and finds what has to be dropped.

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
   parameters, and which these are follows from its body.  References never move
   behind another reference, so this is all that a caller has to know.  */

#include "lem.h"
#include <stdlib.h>
#include <string.h>

/* Sets of numbers.  */

#define has(set, i) ((set)[(i) / 64] >> ((i) % 64) & 1)
#define put1(set, i) ((set)[(i) / 64] |= UINT64_C (1) << ((i) % 64))
#define cut(set, i) ((set)[(i) / 64] &= ~(UINT64_C (1) << ((i) % 64)))

struct owner
{
    inst_t inst;
    mir_t *m;

    /* Values.  */
    uint32_t *number; /* Of each local that is watched, plus 1.  */
    uint32_t nwatch, width;
    uint64_t *may, *mayno; /* For each block: which may have a value, and which
                              may have none.  */
    uint32_t *flags;       /* The local with the flag of each, or 0.  */

    /* Loans.  Number 0 is that of memory behind pointers, and then come those
       of the parameters.  */
    uint32_t *holder; /* Of each local with references, plus 1.  */
    uint32_t nholders, hwidth;
    vec (stmt_t) loans;
    uint32_t nparams, lwidth;
    uint64_t *held; /* For each block, the loans of each holder.  */
    uint64_t *live; /* For each block, who is read after its start.  */
    map_t loanof;   /* By the position of the statement.  */
};

static void *
zeros (size_t n, size_t size)
{
    void *at = calloc (n + 1, size);

    if (!at)
        die ("there is no memory");

    return at;
}

/* Return a name for the local L in an error.  */
static const char *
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

        free (b->stmts.at);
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

    /* What may be so on any way to a block, may be so there.  */
    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t k = 0; k < m->order.n; k++)
        {
            uint32_t n = m->order.at[k];
            block_t *b = m->blocks.at + n;
            struct step s = { o, may, mayno, 0, false };

            memcpy (may, o->may + (size_t)n * w, bytes);
            memcpy (mayno, o->mayno + (size_t)n * w, bytes);

            for (uint32_t j = 0; j < b->stmts.n; j++)
                followvalue (&s, b->stmts.at + j);

            for (int e = 0; e < (b->end == e_if ? 2 : b->end == e_goto); e++)
                for (uint32_t i = 0; i < w; i++)
                {
                    uint64_t *x = o->may + (size_t)b->to[e] * w + i;
                    uint64_t *y = o->mayno + (size_t)b->to[e] * w + i;

                    isnew |= (may[i] & ~*x) || (mayno[i] & ~*y);
                    *x |= may[i];
                    *y |= mayno[i];
                }
        }
    }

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
        free (o->number);
        o->number = more;
        addflags (o);
    }
}

/* Loans.  */

#define heldby(set, o, h) ((set) + (size_t)(h) * (o)->lwidth)

/* Return the row of the local of PLACE in SET, or NULL.  */
static const uint64_t *
rowof (const struct owner *o, const uint64_t *set, uint32_t place)
{
    uint32_t h = o->holder[o->m->places.at[place].local];

    return h ? heldby (set, o, h - 1) : NULL;
}

/* Return whether PLACE is behind a pointer, and with ISREF whether it is behind
   a reference.  */
static bool
isbehind (const mir_t *m, uint32_t place, uint32_t from, bool isref)
{
    const place_t *p = m->places.at + place;
    type_t t = m->locals.at[p->local].type;

    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t x = m->projs.at[p->first + i];
        const typeinfo_t *y = T (baseof (t));

        if (x.kind == p_deref && i >= from
            && y->kind == (isref ? t_ref : t_ptr))
            return true;

        t = x.kind == p_deref || x.kind == p_index ? y->of
            : y->kind == t_tuple ? itemof (y->args, x.a)
                                 : itemof (layout (baseof (t))->fields, x.a);
    }

    return false;
}

struct gathering
{
    const struct owner *o;
    const uint64_t *set;
    uint64_t *to;
    uint64_t mask; /* Which operands count.  */
    uint32_t i;
};

/* Add the loans that O brings.  */
static void
gather (mir_t *m, opnd_t *o, void *data)
{
    struct gathering *x = data;
    bool counts = x->i > 63 || x->mask >> x->i & 1;

    x->i++;

    if (!counts || (kindof (*o) != v_copy && kindof (*o) != v_move))
        return;

    const uint64_t *row = rowof (x->o, x->set, indexof (*o));

    for (uint32_t i = 0; row && i < x->o->lwidth; i++)
        x->to[i] |= row[i];

    if (isbehind (m, indexof (*o), 0, false))
        put1 (x->to, 0);
}

/* Return the loans that a call of F gives to its result.  */
static uint64_t
lendsof (inst_t f)
{
    if (F (f)->state < st_owned)
        ensure (f, st_owned);

    return F (f)->state == st_work ? ~UINT64_C (0) : F (f)->lends;
}

/* Follow the statement S, whose loan is number LOAN if it makes one.  */
static void
followloans (const struct owner *o, uint64_t *set, stmt_t *s, uint32_t loan)
{
    mir_t *m = o->m;
    uint32_t w = o->lwidth;

    if (!s->dst || !layout (m->places.at[s->dst].type)->hasref)
        return;

    uint64_t new[w];
    struct gathering x = { o, set, new, ~UINT64_C (0), 0 };

    memset (new, 0, sizeof new);

    /* The operands A and B come before those of the list.  */
    if (s->kind == s_call)
        x.mask = lendsof (s->fn) << 2;

    eachopnd (m, s, gather, &x);

    if (s->kind == s_ref)
    {
        const uint64_t *row = rowof (o, set, s->place);

        for (uint32_t i = 0; row && i < w; i++)
            new[i] |= row[i];

        if (loan)
            put1 (new, loan);

        if (isbehind (m, s->place, 0, false))
            put1 (new, 0);
    }

    /* A slice made of a pointer.  */
    if (s->kind == s_make && T (m->places.at[s->dst].type)->kind == t_ref)
        put1 (new, 0);

    const place_t *p = m->places.at + s->dst;
    uint32_t h = o->holder[p->local];
    bool isany = false;

    for (uint32_t i = 0; i < w; i++)
        isany |= new[i] != 0;

    if (p->n
        && (isbehind (m, s->dst, 0, true) || isbehind (m, s->dst, 0, false)))
    {
        if (isany)
            fail (s->pos, "a value that borrows cannot be stored behind a "
                          "reference or a pointer");

        return;
    }

    uint64_t *row = h ? heldby (set, o, h - 1) : NULL;

    for (uint32_t i = 0; row && i < w; i++)
        row[i] = p->n ? row[i] | new[i] : new[i];
}

/* Liveness.  */

struct living
{
    const struct owner *o;
    uint64_t *live;
};

/* Mark the local of PLACE as read.  */
static void
livesplace (const struct living *l, uint32_t place)
{
    uint32_t h = l->o->holder[l->o->m->places.at[place].local];

    if (h)
        put1 (l->live, h - 1);
}

static void
lives (mir_t *m, opnd_t *o, void *data)
{
    (void)m;

    if (kindof (*o) == v_copy || kindof (*o) == v_move)
        livesplace (data, indexof (*o));
}

/* Go from after S to before it.  */
static void
backward (struct living *l, stmt_t *s)
{
    mir_t *m = l->o->m;

    if (s->dst)
    {
        uint32_t h = l->o->holder[m->places.at[s->dst].local];

        if (m->places.at[s->dst].n)
            livesplace (l, s->dst);
        else if (h)
            cut (l->live, h - 1);
    }

    eachopnd (m, s, lives, l);

    if (s->place && s->kind != s_dead)
        livesplace (l, s->place);
}

/* Set LIVE to who is read after the block B.  */
static void
liveafter (const struct owner *o, const block_t *b, uint64_t *live)
{
    memset (live, 0, o->hwidth * sizeof *live);

    for (int e = 0; e < (b->end == e_if ? 2 : b->end == e_goto); e++)
        for (uint32_t i = 0; i < o->hwidth; i++)
            live[i] |= o->live[(size_t)b->to[e] * o->hwidth + i];

    if (b->end == e_return && o->holder[0])
        put1 (live, o->holder[0] - 1);
}

/* Conflicts.  */

enum access
{
    w_read,
    w_write,
    w_move,
    w_end
};

struct checking
{
    const struct owner *o;
    const uint64_t *set;
    uint64_t *live;     /* Who is read after the statement.  */
    uint32_t pos, skip; /* The holder that gets a new value.  */
};

/* Return whether an access to PLACE touches what the loan L is for.  */
static bool
touches (const mir_t *m, uint32_t place, const stmt_t *l)
{
    const place_t *a = m->places.at + place, *b = m->places.at + l->place;

    if (a->local != b->local)
        return false;

    for (uint32_t i = 0; i < a->n && i < b->n; i++)
    {
        proj_t x = m->projs.at[a->first + i], y = m->projs.at[b->first + i];

        if (x.kind == p_field && y.kind == p_field && x.a != y.a)
            return false;

        /* Different steps only are at a variant, whose parts may overlap.  */
        if (x.kind != y.kind)
            return true;
    }

    /* What a reference points to does not change with it.  */
    return a->n >= b->n || !isbehind (m, l->place, a->n, true);
}

/* Fail if a loan that is still held forbids this access to PLACE.  */
static void
accesses (const struct checking *c, uint32_t place, enum access how)
{
    static const char *const words[]
        = { "be read", "change", "be moved", "end here" };
    const struct owner *o = c->o;
    const mir_t *m = o->m;

    for (uint32_t i = o->nparams + 1; i < o->loans.n; i++)
    {
        const stmt_t *l = o->loans.at + i;

        if ((how == w_read && !l->op) || !touches (m, place, l))
            continue;

        for (uint32_t h = 0; h < o->nholders; h++)
        {
            if (h + 1 == c->skip || !has (c->live, h)
                || !has (heldby (c->set, o, h), i))
                continue;

            report (c->pos, "%s cannot %s, because it is borrowed%s",
                    nameof (m, m->places.at[place].local), words[how],
                    l->op ? " with &mut" : "");
            note (l->pos, "it is borrowed here, and the reference is still "
                          "used later");
            leave ();
        }
    }
}

static void
accessopnd (mir_t *m, opnd_t *o, void *data)
{
    (void)m;

    if (kindof (*o) == v_copy)
        accesses (data, indexof (*o), w_read);
    else if (kindof (*o) == v_move)
        accesses (data, indexof (*o), w_move);
}

/* Check all that S does.  */
static void
checkloans (struct checking *c, stmt_t *s)
{
    const mir_t *m = c->o->m;

    c->pos = s->pos;
    c->skip = s->dst && !m->places.at[s->dst].n
                  ? c->o->holder[m->places.at[s->dst].local]
                  : 0;

    /* What one operand borrows cannot be moved by another one.  */
    uint64_t live[c->o->hwidth], *after = c->live;
    struct living l = { c->o, live };

    memcpy (live, after, sizeof live);
    eachopnd (c->o->m, s, lives, &l);

    if (s->kind == s_drop)
        livesplace (&l, s->place);

    c->live = live;
    eachopnd (c->o->m, s, accessopnd, c);

    if (s->kind != s_drop)
        c->live = after;

    if (s->place)
        accesses (c, s->place,
                  s->kind == s_dead                ? w_end
                  : s->kind == s_drop              ? w_write
                  : s->kind == s_ref && s->op == 1 ? w_write
                                                   : w_read);

    c->live = after;

    if (s->dst)
        accesses (c, s->dst, w_write);
}

/* Return the number of the loan that S makes, or 0.  */
static uint32_t
loanat (const struct owner *o, uint32_t block, uint32_t i)
{
    return mapget (&o->loanof, (uint64_t)block << 32 | i);
}

/* Check all loans, and find what the result borrows.  */
static void
borrows (struct owner *o)
{
    mir_t *m = o->m;

    o->holder = zeros (m->locals.n, sizeof *o->holder);

    for (uint32_t l = 0; l < m->locals.n; l++)
        if (layout (m->locals.at[l].type)->hasref)
            o->holder[l] = ++o->nholders;

    if (!o->nholders)
        return;

    for (uint32_t i = 0; i <= o->nparams; i++)
        push (&o->loans, (stmt_t){ 0 });

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        uint32_t n = m->order.at[k];
        const block_t *b = m->blocks.at + n;

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            const stmt_t *s = b->stmts.at + j;

            /* Memory behind pointers is up to whoever uses them.  */
            if (s->kind != s_ref || isbehind (m, s->place, 0, false))
                continue;

            *mapat (&o->loanof, (uint64_t)n << 32 | j) = o->loans.n;
            push (&o->loans, *s);
        }
    }

    uint32_t w = o->lwidth = o->loans.n / 64 + 1;
    size_t row = (size_t)w * o->nholders;
    uint32_t hw = o->hwidth = o->nholders / 64 + 1;

    if (row * m->blocks.n > UINT64_C (1) << 28)
        fail (F (o->inst)->decl ? N (D (F (o->inst)->decl)->node)->pos : 0,
              "this function has too many references; split it");

    o->held = zeros (row * m->blocks.n, sizeof *o->held);
    o->live = zeros ((size_t)hw * m->blocks.n, sizeof *o->live);

    uint64_t *set = zeros (row, sizeof *set), live[hw];

    for (uint32_t i = 1; i <= o->nparams; i++)
        if (o->holder[i])
            put1 (heldby (o->held + row, o, o->holder[i] - 1), i);

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t k = 0; k < m->order.n; k++)
        {
            uint32_t n = m->order.at[k];
            block_t *b = m->blocks.at + n;

            memcpy (set, o->held + n * row, row * sizeof *set);

            for (uint32_t j = 0; j < b->stmts.n; j++)
                followloans (o, set, b->stmts.at + j, loanat (o, n, j));

            for (int e = 0; e < (b->end == e_if ? 2 : b->end == e_goto); e++)
                for (size_t i = 0; i < row; i++)
                {
                    uint64_t *x = o->held + b->to[e] * row + i;

                    isnew |= (set[i] & ~*x) != 0;
                    *x |= set[i];
                }
        }
    }

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t k = m->order.n; k-- > 0;)
        {
            uint32_t n = m->order.at[k];
            block_t *b = m->blocks.at + n;
            struct living l = { o, live };

            liveafter (o, b, live);

            for (uint32_t j = b->stmts.n; j-- > 0;)
                backward (&l, b->stmts.at + j);

            for (uint32_t i = 0; i < hw; i++)
            {
                uint64_t *x = o->live + (size_t)n * hw + i;

                isnew |= *x != live[i];
                *x = live[i];
            }
        }
    }

    uint64_t lends = 0;

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        uint32_t n = m->order.at[k];
        block_t *b = m->blocks.at + n;
        uint64_t *after = zeros ((size_t)b->stmts.n * hw, sizeof *after);
        struct living l = { o, live };

        liveafter (o, b, live);

        for (uint32_t j = b->stmts.n; j-- > 0;)
        {
            memcpy (after + (size_t)j * hw, live, hw * sizeof *live);
            backward (&l, b->stmts.at + j);
        }

        memcpy (set, o->held + n * row, row * sizeof *set);

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            struct checking c = { o, set, after + (size_t)j * hw, 0, 0 };

            checkloans (&c, b->stmts.at + j);
            followloans (o, set, b->stmts.at + j, loanat (o, n, j));
        }

        free (after);

        if (b->end != e_return || !o->holder[0])
            continue;

        const uint64_t *result = heldby (set, o, o->holder[0] - 1);

        for (uint32_t i = 1; i <= o->nparams; i++)
            if (has (result, i))
                lends |= UINT64_C (1) << (i - 1);

        /* Memory behind a pointer may belong to any parameter.  */
        if (has (result, 0))
            for (uint32_t i = 1; i <= o->nparams; i++)
                if (o->holder[i])
                    lends |= UINT64_C (1) << (i - 1);
    }

    F (o->inst)->lends = lends;
    free (set);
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

    free (o.number);
    free (o.may);
    free (o.mayno);
    free (o.flags);
    free (o.holder);
    free (o.loans.at);
    free (o.held);
    free (o.live);
    free (o.loanof.keys);
    free (o.loanof.values);
}
