/* loan.c - Checks what references borrow.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "check/own.h"
#include <string.h>

/* Loans.

   Each local that can borrow holds a set of loans: those of what it points to,
   and those of all that is there.  Such a set begins with loan 0, that of
   memory behind pointers.  Then come two for each parameter: one for all that
   it holds, and one for what is behind it only.  The others are those of each
   `&`.

   A value that borrows can be stored behind a reference.  Then all that this
   reference borrows from holds the loans as well.  Memory of a parameter
   belongs to the caller, so for each there is one more holder, which lives
   until the end, and the caller learns what it got.  */

#define whole(i) (i) /* Parameter I with all that it holds.  */
#define inner(o, i) ((o)->nparams + (i)) /* What is behind it.  */
#define firstloan(o) (2 * (o)->nparams + 1)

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

        t = steptype (t, x);
    }

    return false;
}

/* Add what is behind the references that have the loans ROW to TO.  */
static void
behind (const struct owner *o, const uint64_t *set, const uint64_t *row,
        uint64_t *to)
{
    uint32_t w = o->lwidth;

    if (has (row, 0))
        put1 (to, 0);

    for (uint32_t i = 1; i <= o->nparams; i++)
        if (has (row, whole (i)) || has (row, inner (o, i)))
            put1 (to, inner (o, i));

    for (uint32_t k = 0; k < w; k++)
        for (uint64_t left = row[k]; left; left &= left - 1)
        {
            uint32_t i = k * 64 + __builtin_ctzll (left);

            if (i < firstloan (o))
                continue;

            const uint64_t *from = rowof (o, set, o->loans.at[i].place);

            for (uint32_t x = 0; from && x < w; x++)
                to[x] |= from[x];
        }
}

/* Add the loans of what is in PLACE to TO.  LESS references of its way count as
   a part of the value.  */
static void
loansof (const struct owner *o, const uint64_t *set, uint32_t place,
         uint32_t less, uint64_t *to)
{
    const mir_t *m = o->m;
    const place_t *p = m->places.at + place;
    const uint64_t *row = rowof (o, set, place);
    uint32_t w = o->lwidth, steps = 0;
    type_t t = m->locals.at[p->local].type;
    uint64_t now[w], next[w];

    for (uint32_t i = 0; i < p->n; i++)
    {
        proj_t x = m->projs.at[p->first + i];
        const typeinfo_t *y = T (baseof (t));

        steps += x.kind == p_deref && y->kind == t_ref;
        t = steptype (t, x);
    }

    if (isbehind (m, place, 0, false))
        put1 (to, 0);

    if (!row)
        return;

    memcpy (now, row, sizeof now);

    for (; steps > less; steps--)
    {
        memset (next, 0, sizeof next);
        behind (o, set, now, next);

        /* It ends at what is behind all.  */
        if (!memcmp (now, next, sizeof now))
            break;

        memcpy (now, next, sizeof now);
    }

    for (uint32_t i = 0; i < w; i++)
        to[i] |= now[i];
}

struct gathering
{
    const struct owner *o;
    const uint64_t *set;
    uint64_t *to;
};

/* Add the loans that O brings.  */
static void
gather (mir_t *m, opnd_t *o, void *data)
{
    struct gathering *x = data;

    if ((kindof (*o) == v_copy || kindof (*o) == v_move)
        && borrowing (m->places.at[indexof (*o)].type))
        loansof (x->o, x->set, indexof (*o), 0, x->to);
}

/* Return what F does with loans.  One that calls itself, or that nobody knows,
   may do all that its types allow.  */
static const instinfo_t *
summaryof (inst_t f)
{
    if (!f)
        return NULL;

    if (F (f)->state < st_owned)
        ensure (f, st_owned);

    return F (f)->state == st_work ? NULL : F (f);
}

/* Return whether a function can store a value that borrows behind a T.  */
static bool
isstore (type_t t)
{
    const typeinfo_t *x = T (baseof (t));

    if (x->kind == t_ref)
        return x->ismut ? borrowing (x->of) : isstore (x->of);

    /* Something inside may be such a reference.  */
    return x->kind != t_ptr && borrowing (t);
}

/* Add the loans NEW to all that the loans ROW are for.  */
static void
spread (const struct owner *o, uint64_t *set, const uint64_t *row,
        const uint64_t *new)
{
    uint32_t w = o->lwidth;
    uint64_t to[w];
    bool isfound = false;

    memcpy (to, row, sizeof to);

    for (uint32_t k = 0; k < w; k++)
        for (uint64_t left = to[k]; left; left &= left - 1)
        {
            uint32_t i = k * 64 + __builtin_ctzll (left);
            uint32_t h = 0;

            if (i >= firstloan (o))
                h = o->holder[o->m->places.at[o->loans.at[i].place].local];
            else if (i)
                h = o->memory[i > o->nparams ? i - o->nparams : i];

            isfound |= h != 0;

            for (uint32_t x = 0; h && x < w; x++)
                heldby (set, o, h - 1)[x] |= new[x];
        }

    /* It is behind a pointer that may come from anywhere.  */
    for (uint32_t i = 1; !isfound && i <= o->nparams; i++)
        for (uint32_t x = 0; o->memory[i] && x < w; x++)
            heldby (set, o, o->memory[i] - 1)[x] |= new[x];
}

/* Return whether the set ROW has something.  */
static bool
isany (const struct owner *o, const uint64_t *row)
{
    for (uint32_t i = 0; i < o->lwidth; i++)
        if (row[i])
            return true;

    return false;
}

/* Add the loans of the parameters in FROM, whose values are in the list of S,
   to TO.  */
static void
passed (const struct owner *o, const uint64_t *set, const stmt_t *s,
        const uint64_t from[2], uint64_t *to)
{
    const uint32_t *list = o->m->lists.at + s->list;
    uint32_t w = o->lwidth;

    for (uint32_t i = 0; i < list[0]; i++)
    {
        opnd_t v = list[i + 1];
        bool isall = from[0] >> i & 1;

        if ((!isall && !(from[1] >> i & 1))
            || (kindof (v) != v_copy && kindof (v) != v_move)
            || !borrowing (o->m->places.at[indexof (v)].type))
            continue;

        uint64_t row[w];

        memset (row, 0, sizeof row);
        loansof (o, set, indexof (v), 0, row);

        if (isall)
            for (uint32_t x = 0; x < w; x++)
                to[x] |= row[x];
        else
            behind (o, set, row, to);
    }
}

/* Follow the loans through the call S, and add those of the result to NEW.  */
static void
followcall (const struct owner *o, uint64_t *set, const stmt_t *s,
            uint64_t *new)
{
    static const uint64_t all[2] = { ~UINT64_C (0), 0 };
    const instinfo_t *f = summaryof (s->fn);
    const uint32_t *list = o->m->lists.at + s->list;
    uint32_t w = o->lwidth, n = f ? countof (f->stores) / 5 : list[0];

    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t to = i;
        uint64_t from[2] = { all[0] & ~(UINT64_C (1) << i), 0 };

        if (f)
        {
            const uint32_t *x = &itemof (f->stores, 5 * i);

            to = x[0];
            from[0] = x[1] | (uint64_t)x[2] << 32;
            from[1] = x[3] | (uint64_t)x[4] << 32;
        }

        opnd_t v = list[to + 1];

        if ((kindof (v) != v_copy && kindof (v) != v_move)
            || (!f && !isstore (o->m->places.at[indexof (v)].type)))
            continue;

        uint64_t row[w], got[w];

        memset (row, 0, sizeof row);
        memset (got, 0, sizeof got);
        passed (o, set, s, from, got);
        loansof (o, set, indexof (v), 0, row);

        if (isany (o, got))
            spread (o, set, row, got);
    }

    passed (o, set, s, f ? f->lends : all, new);
}

/* Follow the statement S, whose loan is number LOAN if it makes one.  */
static void
followloans (const struct owner *o, uint64_t *set, stmt_t *s, uint32_t loan)
{
    mir_t *m = o->m;
    uint32_t w = o->lwidth;
    bool isneeded = s->dst && borrowing (m->places.at[s->dst].type);

    if (!isneeded && s->kind != s_call)
        return;

    uint64_t new[w];
    struct gathering x = { o, set, new };

    memset (new, 0, sizeof new);

    if (s->kind == s_call)
        followcall (o, set, s, new);
    else
        eachopnd (m, s, gather, &x);

    if (!isneeded)
        return;

    if (s->kind == s_ref)
    {
        loansof (o, set, s->place, 1, new);

        if (loan)
            put1 (new, loan);
    }

    /* A slice made of a pointer.  */
    if (s->kind == s_make && T (m->places.at[s->dst].type)->kind == t_ref
        && T (T (m->places.at[s->dst].type)->of)->kind != t_dyn)
        put1 (new, 0);

    const place_t *p = m->places.at + s->dst;
    uint32_t h = o->holder[p->local];
    uint64_t *row = h ? heldby (set, o, h - 1) : NULL;

    if (p->n
        && (isbehind (m, s->dst, 0, true) || isbehind (m, s->dst, 0, false))
        && isany (o, new))
    {
        uint64_t none[w];

        memset (none, 0, sizeof none);
        spread (o, set, row ? row : none, new);
    }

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

    for (uint32_t e = 0; e < waysof (b); e++)
        for (uint32_t i = 0; i < o->hwidth; i++)
            live[i] |= o->live[(size_t)b->to[e] * o->hwidth + i];

    /* Whoever got something of a generator may still have it.  */
    if (o->m->given && (b->end == e_return || b->end == e_yield))
        put1 (live, o->holder[o->m->given] - 1);

    if (b->end != e_return && b->end != e_yield)
        return;

    if (o->holder[0])
        put1 (live, o->holder[0] - 1);

    /* The caller has what was stored in its memory.  */
    for (uint32_t i = 1; i <= o->nparams; i++)
        if (o->memory[i])
            put1 (live, o->memory[i] - 1);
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

    for (uint32_t i = o->lent[m->places.at[place].local]; i; i = o->next.at[i])
    {
        const stmt_t *l = o->loans.at + i;

        if ((how == w_read && !l->op) || !touches (m, place, l))
            continue;

        for (uint32_t k = 0; k < o->hwidth; k++)
            for (uint64_t left = c->live[k]; left; left &= left - 1)
            {
                uint32_t h = k * 64 + __builtin_ctzll (left);

                if (h + 1 == c->skip || !has (heldby (c->set, o, h), i))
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

/* Add the parameters that the loans ROW come from to TO.  */
static void
sources (const struct owner *o, const uint64_t *row, uint64_t to[2])
{
    for (uint32_t i = 1; i <= o->nparams; i++)
    {
        /* Memory behind a pointer may belong to any parameter.  */
        if (has (row, whole (i)) || (has (row, 0) && o->holder[i]))
            to[0] |= UINT64_C (1) << (i - 1);

        if (has (row, inner (o, i)))
            to[1] |= UINT64_C (1) << (i - 1);
    }
}

/* Add to LIST that the memory of parameter I gets loans of those in FROM.  */
static void
merge (nums_t *list, uint32_t i, const uint64_t from[2])
{
    uint32_t at = 0;

    while (at < list->n && list->at[at] != i)
        at += 5;

    if (at == list->n)
    {
        push (list, i);

        for (int k = 0; k < 4; k++)
            push (list, 0);
    }

    for (int k = 0; k < 4; k++)
        list->at[at + 1 + k] |= from[k / 2] >> (k % 2 * 32);
}

/* Fail if a reference to a local is needed after the block N, which ends with
   a `yield`: the generator can move until it goes on.  */
static void
staysput (const struct owner *o, const uint64_t *set, uint32_t n)
{
    uint64_t live[o->hwidth];

    liveafter (o, o->m->blocks.at + n, live);

    for (uint32_t i = firstloan (o); i < o->loans.n; i++)
    {
        const stmt_t *l = o->loans.at + i;

        if (isbehind (o->m, l->place, 0, true))
            continue;

        for (uint32_t h = 0; h < o->nholders; h++)
            if (has (live, h) && has (heldby (set, o, h), i))
                fail (l->pos,
                      "this borrows %s of the generator, which can move at a "
                      "`yield` before the reference is used",
                      nameof (o->m, o->m->places.at[l->place].local));
    }
}

/* Check all loans, and find what the result borrows.  */
void
borrows (struct owner *o)
{
    mir_t *m = o->m;

    o->holder = zeros (m->locals.n, sizeof *o->holder);

    for (uint32_t l = 0; l < m->locals.n; l++)
        if (borrowing (m->locals.at[l].type))
            o->holder[l] = ++o->nholders;

    if (!o->nholders)
        return;

    o->memory = zeros (o->nparams + 1, sizeof *o->memory);

    for (uint32_t i = 1; i <= o->nparams; i++)
        if (isstore (m->locals.at[i].type))
            o->memory[i] = ++o->nholders;

    for (uint32_t i = 0; i < firstloan (o); i++)
    {
        push (&o->loans, (stmt_t){ 0 });
        push (&o->next, 0);
    }

    o->lent = zeros (m->locals.n, sizeof *o->lent);

    eachblock (n, m)
    {
        const block_t *b = m->blocks.at + n;

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            const stmt_t *s = b->stmts.at + j;

            /* Memory behind pointers is up to whoever uses them.  */
            if (s->kind != s_ref || isbehind (m, s->place, 0, false))
                continue;

            *mapat (&o->loanof, (uint64_t)n << 32 | j) = o->loans.n;

            uint32_t *first = o->lent + m->places.at[s->place].local;

            push (&o->next, *first);
            *first = o->loans.n;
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
            put1 (heldby (o->held + row, o, o->holder[i] - 1), whole (i));

    /* As in `values`, a block is only looked at again for something new.  */
    bool *isknown = zeros (m->blocks.n, sizeof *isknown);

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        eachblock (n, m)
        {
            block_t *b = m->blocks.at + n;

            if (isknown[n])
                continue;

            isknown[n] = true;
            memcpy (set, o->held + n * row, row * sizeof *set);

            for (uint32_t j = 0; j < b->stmts.n; j++)
                followloans (o, set, b->stmts.at + j, loanat (o, n, j));

            for (uint32_t e = 0; e < waysof (b); e++)
            {
                uint64_t *x = o->held + b->to[e] * row, more = 0;

                for (size_t i = 0; i < row; i++)
                {
                    more |= set[i] & ~x[i];
                    x[i] |= set[i];
                }

                if (more && isknown[b->to[e]])
                {
                    isknown[b->to[e]] = false;
                    isnew = true;
                }
            }
        }
    }

    /* The same backwards, for what is read later.  */
    memset (isknown, 0, m->blocks.n * sizeof *isknown);

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t k = m->order.n; k-- > 0;)
        {
            uint32_t n = m->order.at[k];
            block_t *b = m->blocks.at + n;
            struct living l = { o, live };
            uint64_t more = 0;

            if (isknown[n])
                continue;

            isknown[n] = true;
            liveafter (o, b, live);

            for (uint32_t j = b->stmts.n; j-- > 0;)
                backward (&l, b->stmts.at + j);

            for (uint32_t i = 0; i < hw; i++)
            {
                uint64_t *x = o->live + (size_t)n * hw + i;

                more |= *x ^ live[i];
                *x = live[i];
            }

            for (uint32_t i = 0; more && i < b->from.n; i++)
                if (isknown[b->from.at[i]])
                {
                    isknown[b->from.at[i]] = false;
                    isnew = true;
                }
        }
    }

    done (isknown);

    uint64_t lends[2] = { 0, 0 };
    nums_t stores = { 0 };

    eachblock (n, m)
    {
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

        if (b->end == e_yield)
            staysput (o, set, n);

        if (b->end != e_return && b->end != e_yield)
            continue;

        if (o->holder[0])
            sources (o, heldby (set, o, o->holder[0] - 1), lends);

        for (uint32_t i = 1; i <= o->nparams; i++)
        {
            uint64_t from[2] = { 0, 0 };

            if (!o->memory[i])
                continue;

            sources (o, heldby (set, o, o->memory[i] - 1), from);

            /* What it had before is no news.  */
            from[0] &= ~(UINT64_C (1) << (i - 1));
            from[1] &= ~(UINT64_C (1) << (i - 1));

            if (from[0] || from[1])
                merge (&stores, i - 1, from);
        }
    }

    F (o->inst)->lends[0] = lends[0];
    F (o->inst)->lends[1] = lends[1];
    F (o->inst)->stores = listof (stores.at, stores.n);
    vecdrop (&stores);
    done (set);
}
