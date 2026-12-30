/* borrow.c - Checks what references borrow.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "check/own.h"
#include <stdlib.h>
#include <string.h>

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
void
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

        done (after);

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
    done (set);
}
