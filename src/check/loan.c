/* loan.c - Checks what references borrow.

   Part of the Melo project, under the MIT License.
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

/* Return the row of the local of PLACE in SET, or NULL.  */
static const uint64_t *
rowof (const struct borrower *o, const uint64_t *set, uint32_t place)
{
    uint32_t h = o->holder[o->m->places.at[place].local];

    return h ? heldby (set, o, h - 1) : NULL;
}

/* Return whether PLACE is behind a pointer, and with ISREF whether it is behind
   a reference.  */
static bool
isbehind (const mir_t *m, uint32_t place, uint32_t from, bool isref)
{
    eachstep (x, m, place)
        if (x.step.kind == p_deref && x.i >= from
            && x.on->kind == (isref ? t_ref : t_ptr))
            return true;

    return false;
}

/* Add what is behind the references that have the loans ROW to TO.  */
static void
behind (const struct borrower *o, const uint64_t *set, const uint64_t *row,
        uint64_t *to)
{
    uint32_t w = o->lwidth;

    if (has (row, 0))
        put1 (to, 0);

    for (uint32_t i = 1; i <= o->nparams; i++)
        if (has (row, whole (i)) || has (row, inner (o, i)))
        {
            put1 (to, inner (o, i));

            /* And what this function has stored there.  */
            if (o->memory[i])
                unite (to, heldby (set, o, o->memory[i] - 1), w);
        }

    for (uint32_t k = 0; k < w; k++)
        for (uint64_t left = row[k]; left; left &= left - 1)
        {
            uint32_t i = k * 64 + __builtin_ctzll (left);

            /* A reference that goes through another one also has the loans of
               that.  */
            if (i < firstloan (o)
                || isbehind (o->m, o->loans.at[i].place, 0, true))
                continue;

            const uint64_t *from = rowof (o, set, o->loans.at[i].place);

            if (from)
                unite (to, from, w);
        }
}

/* Add the loans of what is in PLACE to TO, or with ISREF those of a new
   reference to it.  */
static void
loansof (const struct borrower *o, const uint64_t *set, uint32_t place,
         bool isref, uint64_t *to)
{
    const mir_t *m = o->m;
    const uint64_t *row = rowof (o, set, place);
    uint32_t w = o->lwidth, steps = 0, first = 0;
    uint64_t now[w], next[w];

    eachstep (x, m, place)
        if (x.step.kind == p_deref && x.on->kind == t_ptr)
            put1 (to, 0);
        else if (x.step.kind == p_deref)
        {
            /* A new reference also borrows from each &mut on the way, but
               behind a shared one, only this counts.  */
            if (!x.on->ismut)
                first = steps;

            steps++;
        }

    if (!row)
        return;

    memcpy (now, row, sizeof now);

    for (uint32_t i = 0; i + isref < steps; i++)
    {
        if (isref && i >= first)
            unite (to, now, w);

        memset (next, 0, sizeof next);
        behind (o, set, now, next);

        /* It ends at what is behind all.  */
        if (!memcmp (now, next, sizeof now))
            break;

        memcpy (now, next, sizeof now);
    }

    unite (to, now, w);
}

struct gathering
{
    const struct borrower *o;
    const uint64_t *set;
    uint64_t *to;
};

/* Add the loans that O brings.  */
static void
gather (mir_t *m, opnd_t *o, void *data)
{
    struct gathering *x = data;

    if (hasplace (*o) && borrowing (m->places.at[indexof (*o)].type))
        loansof (x->o, x->set, indexof (*o), false, x->to);
}

static void settle (inst_t i);

const instinfo_t *
summaryof (inst_t f)
{
    if (!f)
        return NULL;

    if (F (f)->state < st_owned && F (f)->summary != su_known)
        ensure (f, st_owned);

    /* It waits for the one that asks.  */
    if (F (f)->state == st_work && F (f)->summary == su_open)
        settle (f);

    return F (f)->state >= st_owned || F (f)->summary == su_known ? F (f)
                                                                  : NULL;
}

/* Add the loans NEW to all that the loans ROW are for.  */
static void
spread (const struct borrower *o, uint64_t *set, const uint64_t *row,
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

            if (h)
                unite (heldby (set, o, h - 1), new, w);
        }

    /* It is behind a pointer that may come from anywhere.  */
    for (uint32_t i = 1; !isfound && i <= o->nparams; i++)
        if (o->memory[i])
            unite (heldby (set, o, o->memory[i] - 1), new, w);
}

/* Remove the loan I from ROW, and those of all that has this loan itself.  */
static void
cutown (const struct borrower *o, const uint64_t *set, uint64_t *row,
        uint32_t i)
{
    cut (row, i);

    for (uint32_t j = firstloan (o); j < o->loans.n; j++)
    {
        const uint64_t *from
            = has (row, j) ? rowof (o, set, o->loans.at[j].place) : NULL;

        if (from && has (from, i))
            cut (row, j);
    }
}

/* A function got a value with the loans ALL, and may have stored one part of it
   through another one.  With ISOWN these can be references to what they are
   stored in.  */
static void
within (const struct borrower *o, uint64_t *set, const uint64_t *all,
        bool isown)
{
    const mir_t *m = o->m;
    uint32_t w = o->lwidth;

    for (uint32_t k = 0; k < w; k++)
        for (uint64_t left = all[k]; left; left &= left - 1)
        {
            uint32_t i = k * 64 + __builtin_ctzll (left), h = 0;
            uint64_t rest[w];
            type_t of = 0; /* What the loan is of, if this is known.  */

            if (i >= firstloan (o))
            {
                const place_t *p = m->places.at + o->loans.at[i].place;

                h = o->loans.at[i].ismut ? o->holder[p->local] : 0;
                of = p->type;
            }
            else if (i)
            {
                i = i > o->nparams ? i - o->nparams : i;
                h = o->memory[i];

                if (T (m->locals.at[i].type)->kind == t_ref)
                    of = T (m->locals.at[i].type)->of;
            }

            if (!h)
                continue;

            memcpy (rest, all, sizeof rest);

            if (of && !(isown && keepsown (of)))
                cutown (o, set, rest, i);

            unite (heldby (set, o, h - 1), rest, w);
        }
}

/* Return whether the set ROW has something.  */
static bool
isany (const struct borrower *o, const uint64_t *row)
{
    for (uint32_t i = 0; i < o->lwidth; i++)
        if (row[i])
            return true;

    return false;
}

/* Add the loans of the parameters in FROM, whose values are in the list of S,
   to TO.  */
static void
passed (const struct borrower *o, const uint64_t *set, const stmt_t *s,
        const uint64_t from[2], uint64_t *to)
{
    const uint32_t *list = o->m->lists.at + s->list;
    uint32_t w = o->lwidth;

    for (uint32_t i = 0; i < list[0]; i++)
    {
        opnd_t v = list[i + 1];
        bool isall = from[0] >> i & 1;

        if ((!isall && !(from[1] >> i & 1)) || !hasplace (v)
            || !borrowing (o->m->places.at[indexof (v)].type))
            continue;

        uint64_t row[w];

        memset (row, 0, sizeof row);
        loansof (o, set, indexof (v), false, row);

        if (isall)
            unite (to, row, w);
        else
            behind (o, set, row, to);
    }
}

/* Follow the loans through the call S, and add those of the result to NEW.  */
static void
followcall (const struct borrower *o, uint64_t *set, const stmt_t *s,
            uint64_t *new)
{
    static const uint64_t all[2] = { ~UINT64_C (0), 0 };
    const instinfo_t *f = summaryof (s->fn);
    const uint32_t *list = o->m->lists.at + s->list;
    uint32_t w = o->lwidth, n = f ? countof (f->stores) / 5 : list[0];

    for (uint32_t i = 0; i < n; i++)
    {
        uint32_t to = i;
        uint64_t from[2] = { all[0], ~UINT64_C (0) };

        if (f)
        {
            const uint32_t *x = &itemof (f->stores, 5 * i);

            to = x[0];
            from[0] = x[1] | (uint64_t)x[2] << 32;
            from[1] = x[3] | (uint64_t)x[4] << 32;
        }

        opnd_t v = list[to + 1];

        if (!hasplace (v)
            || (!f && !canstore (o->m->places.at[indexof (v)].type)))
            continue;

        uint64_t row[w], got[w], self = UINT64_C (1) << to;

        memset (row, 0, sizeof row);
        memset (got, 0, sizeof got);
        loansof (o, set, indexof (v), false, row);

        passed (o, set, s,
                (uint64_t[]){ from[0] & ~self, f ? from[1] & ~self : 0 }, got);

        if (isany (o, got))
            spread (o, set, row, got);

        /* `keepsitself` has looked at references.  */
        memset (got, 0, sizeof got);

        if (from[0] & self
            && T (o->m->places.at[indexof (v)].type)->kind != t_ref)
            unite (got, row, w);

        if (from[1] & self)
            behind (o, set, row, got);

        within (o, set, got, from[0] & self);
    }

    passed (o, set, s, f ? f->lends : all, new);
}

/* Return whether S makes a loan.  Memory behind pointers is up to whoever uses
   them.  */
static bool
islending (const mir_t *m, const stmt_t *s)
{
    return s->kind == s_ref && !isbehind (m, s->place, 0, false);
}

/* Follow the statement S.  If it makes a loan, that is number *LOAN.  */
static void
followloans (const struct borrower *o, uint64_t *set, stmt_t *s, uint32_t *next)
{
    mir_t *m = o->m;
    uint32_t loan = islending (m, s) ? (*next)++ : 0;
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
        loansof (o, set, s->place, true, new);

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

    /* What was behind the old reference has no name here any more.  Whoever
       borrows it also has the loans that this reference had.  */
    for (uint32_t i = p->n ? 0 : o->lent[p->local]; i; i = o->loans.at[i].next)
        if (isbehind (m, o->loans.at[i].place, 0, true))
            for (uint32_t k = 0; k < o->nholders; k++)
                cut (heldby (set, o, k), i);
}

/* Liveness.  */

struct living
{
    const struct borrower *o;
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

    if (hasplace (*o))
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

/* Add those to LIVE who are read once the block B leaves the function.  */
static void
outlive (const struct borrower *o, const block_t *b, uint64_t *live)
{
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

/* Set LIVE to who is read after the block B.  */
static void
liveafter (const struct borrower *o, const block_t *b, uint64_t *live)
{
    memset (live, 0, o->hwidth * sizeof *live);

    for (uint32_t e = 0; e < waysof (b); e++)
        unite (live, o->live + (size_t)b->to[e] * o->hwidth, o->hwidth);

    outlive (o, b, live);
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
    const struct borrower *o;
    const uint64_t *set;
    uint64_t *live;     /* Who is read after the statement.  */
    uint32_t pos, skip; /* The holder that gets a new value.  */
    bool isdeep;        /* Its operands are used, and not only looked at.  */
};

/* Return whether the way to PLACE goes through a shared reference behind its
   first FROM steps.  */
static bool
isthrough (const mir_t *m, uint32_t place, uint32_t from)
{
    eachstep (x, m, place)
        if (x.step.kind == p_deref && x.i >= from && x.on->kind == t_ref
            && !x.on->ismut)
            return true;

    return false;
}

/* Return whether an access to PLACE touches LENT, what a loan is for.  With
   ISDEEP, whoever gets the value can use the references in it.  */
static bool
touches (const mir_t *m, uint32_t place, uint32_t lent, bool isdeep)
{
    const place_t *a = m->places.at + place, *b = m->places.at + lent;

    if (a->local != b->local)
        return false;

    for (uint32_t i = 0; i < a->n && i < b->n; i++)
    {
        proj_t x = m->projs.at[a->first + i], y = m->projs.at[b->first + i];

        if (x.kind == p_field && y.kind == p_field && x.a != y.a)
            return false;

        /* Two parts of the same list in a pattern.  */
        if (x.kind == p_index && y.kind == p_index && x.a != y.a
            && m->locals.at[x.a].list
            && m->locals.at[x.a].list == m->locals.at[y.a].list)
            return false;

        /* Different steps only are at a variant, whose parts may overlap.  */
        if (x.kind != y.kind)
            return true;
    }

    if (a->n >= b->n)
        return true;

    /* What a reference points to does not change with it.  But a &mut is the
       only way to what it points to, and goes along with its value.  */
    return isdeep ? !isthrough (m, lent, a->n)
                  : !isbehind (m, lent, a->n, true);
}

/* Fail if a loan that is still held forbids this access to PLACE.  */
static void
accesses (const struct checking *c, uint32_t place, enum access how,
          bool isdeep)
{
    static const char *const words[]
        = { "be read", "change", "be moved", "end here" };
    const struct borrower *o = c->o;
    const mir_t *m = o->m;

    for (uint32_t i = o->lent[m->places.at[place].local]; i;
         i = o->loans.at[i].next)
    {
        const struct loan *l = o->loans.at + i;

        if ((how == w_read && !l->ismut)
            || !touches (m, place, l->place, isdeep))
            continue;

        for (uint32_t k = 0; k < o->hwidth; k++)
            for (uint64_t left = c->live[k]; left; left &= left - 1)
            {
                uint32_t h = k * 64 + __builtin_ctzll (left);

                if (h + 1 == c->skip || !has (heldby (c->set, o, h), i))
                    continue;

                report (c->pos, "%s cannot %s, because it is borrowed%s",
                        placename (m, place), words[how],
                        l->ismut ? " with &mut" : "");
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
        accesses (data, indexof (*o), w_read,
                  ((const struct checking *)data)->isdeep);
    else if (kindof (*o) == v_move)
        accesses (data, indexof (*o), w_move, true);
}

/* Check all that S does.  */
static void
checkloans (struct checking *c, stmt_t *s)
{
    const mir_t *m = c->o->m;

    c->pos = s->pos;
    c->isdeep = s->kind != s_len;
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
                                                   : w_read,
                  s->kind == s_ref || s->kind == s_drop);

    c->live = after;

    if (s->dst)
        accesses (c, s->dst, w_write, false);
}

/* Add the parameters that the loans ROW come from to TO.  With ISGIVEN they are
   those of values that a parameter has, and no new ones of what has them.  */
static void
sources (const struct borrower *o, const uint64_t *row, bool isgiven,
         uint64_t to[2])
{
    for (uint32_t i = 1; i <= o->nparams; i++)
    {
        /* Memory behind a pointer may belong to any parameter.  */
        bool isany = has (row, 0) && o->holder[i];
        bool isinner = isgiven && T (o->m->locals.at[i].type)->kind == t_ref;

        if (has (row, whole (i)) || (isany && !isinner))
            to[0] |= UINT64_C (1) << (i - 1);

        if (has (row, inner (o, i)) || (isany && isinner))
            to[1] |= UINT64_C (1) << (i - 1);
    }
}

/* Add to LIST that the memory of parameter I gets loans of those in FROM.
   Return whether that is new.  */
static bool
merge (nums_t *list, uint32_t i, const uint64_t from[2])
{
    uint32_t at = 0;
    bool isnew = false;

    while (at < list->n && list->at[at] != i)
        at += 5;

    if (at == list->n)
    {
        push (list, i);

        for (int k = 0; k < 4; k++)
            push (list, 0);
    }

    for (int k = 0; k < 4; k++)
    {
        uint32_t *to = list->at + at + 1 + k, before = *to;

        *to |= from[k / 2] >> (k % 2 * 32);
        isnew |= *to != before;
    }

    return isnew;
}

/* Fail if a reference to a local is needed after the block N, which ends with
   a `yield`: the generator can move until it goes on.  */
static void
staysput (const struct borrower *o, const uint64_t *set, uint32_t n)
{
    uint64_t live[o->hwidth];

    liveafter (o, o->m->blocks.at + n, live);

    for (uint32_t i = firstloan (o); i < o->loans.n; i++)
    {
        const struct loan *l = o->loans.at + i;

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

/* Return whether a parameter has a reference to itself.  */
static uint32_t
keepsitself (const struct borrower *o, const uint64_t *set)
{
    for (uint32_t i = 1; i <= o->nparams; i++)
    {
        const typeinfo_t *t = T (o->m->locals.at[i].type);

        if (o->memory[i] && t->kind == t_ref && keepsown (t->of)
            && has (heldby (set, o, o->memory[i] - 1), whole (i)))
            return i;
    }

    return 0;
}

/* Return whether S writes through a pointer, which nobody follows.  */
static bool
istrusted (const mir_t *m, const stmt_t *s)
{
    const uint32_t *list = m->lists.at + s->list;

    for (uint32_t i = 0; s->kind == s_call && i < list[0]; i++)
        if (hasplace (list[i + 1])
            && T (m->places.at[indexof (list[i + 1])].type)->kind == t_ptr)
            return true;

    return s->dst && isbehind (m, s->dst, 0, false);
}

/* Follow the loans through the block N.  */
static void
loansthrough (void *data, uint32_t n, uint64_t *set)
{
    const struct borrower *o = data;
    uint32_t loan = o->first[n];

    eachstmt (s, o->m->blocks.at + n)
        followloans (o, set, s, &loan);
}

/* Find who is read at the start of the block N.  */
static void
livethrough (void *data, uint32_t n, uint64_t *live)
{
    const struct borrower *o = data;
    const block_t *b = o->m->blocks.at + n;
    struct living l = { o, live };

    outlive (o, b, live);

    for (uint32_t j = b->stmts.n; j-- > 0;)
        backward (&l, b->stmts.at + j);
}

/* Find who holds what at the start of each block of INST.  */
static void
follow (struct borrower *o, inst_t inst)
{
    mir_t *m = o->m;
    uint32_t w = o->lwidth = o->loans.n / 64 + 1;
    size_t row = (size_t)w * o->nholders;

    if (row * m->blocks.n > UINT64_C (1) << 28)
        fail (F (inst)->decl ? N (D (F (inst)->decl)->node)->pos : 0,
              "this function has too many references; split it");

    o->held = zeros (row * m->blocks.n, sizeof *o->held);

    for (uint32_t i = 1; i <= o->nparams; i++)
        if (o->holder[i])
            put1 (heldby (o->held + row, o, o->holder[i] - 1), whole (i));

    solve (m, o->held, row, false, loansthrough, o);
}

/* A caller goes on where the block B ends and SET holds: add what it gets then
   to what is known of INST.  */
static void
handout (const struct borrower *o, inst_t inst, const block_t *b,
         const uint64_t *set)
{
    instinfo_t *f = F (inst);
    nums_t stores = { 0 };
    bool isnew = false;

    if (b->end != e_return && b->end != e_yield)
        return;

    if (o->holder[0])
    {
        const uint64_t *got = heldby (set, o, o->holder[0] - 1);

        sources (o, got, has (got, 0) && onlygiven (inst), f->lends);
    }

    each (x, f->stores)
        push (&stores, x);

    for (uint32_t i = 1; i <= o->nparams; i++)
    {
        uint64_t from[2] = { 0, 0 };

        if (!o->memory[i])
            continue;

        sources (o, heldby (set, o, o->memory[i] - 1), false, from);

        if (from[0] || from[1])
            isnew |= merge (&stores, i - 1, from);
    }

    if (isnew)
        f->stores = listof (stores.at, stores.n);
    vecdrop (&stores);
}

/* Find who holds and reads what, check all accesses, and find what the result
   of INST borrows.  */
static void
check (struct borrower *o, inst_t inst)
{
    mir_t *m = o->m;

    follow (o, inst);

    size_t row = (size_t)o->lwidth * o->nholders;
    uint32_t hw = o->hwidth = o->nholders / 64 + 1;
    uint64_t *set = zeros (row, sizeof *set), live[hw];

    /* The same backwards, for what is read later.  */
    o->live = zeros ((size_t)hw * m->blocks.n, sizeof *o->live);
    solve (m, o->live, hw, true, livethrough, o);

    eachblock (n, m)
    {
        block_t *b = m->blocks.at + n;
        uint64_t *after = zeros ((size_t)b->stmts.n * hw, sizeof *after);
        struct living l = { o, live };
        uint32_t loan = o->first[n];

        liveafter (o, b, live);

        for (uint32_t j = b->stmts.n; j-- > 0;)
        {
            memcpy (after + (size_t)j * hw, live, hw * sizeof *live);
            backward (&l, b->stmts.at + j);
        }

        memcpy (set, o->held + n * row, row * sizeof *set);

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            struct checking c = { o, set, after + (size_t)j * hw, 0, 0, false };

            checkloans (&c, b->stmts.at + j);

            bool isbefore = keepsitself (o, set);

            followloans (o, set, b->stmts.at + j, &loan);

            uint32_t i = keepsitself (o, set);

            /* Who has it could not move or change it any more, and does not
               know.  */
            if (i && !isbefore && !istrusted (m, b->stmts.at + j))
                fail (b->stmts.at[j].pos,
                      "this stores a reference to %s in itself", nameof (m, i));
        }

        done (after);

        if (b->end == e_yield)
            staysput (o, set, n);

        handout (o, inst, b, set);
    }

    done (set);
}

/* Give all holders, parameters and loans their numbers.  */
static void
number (struct borrower *o)
{
    mir_t *m = o->m;

    o->memory = zeros (o->nparams + 1, sizeof *o->memory);

    for (uint32_t i = 1; i <= o->nparams; i++)
        if (canstore (m->locals.at[i].type))
        {
            o->memory[i] = ++o->nholders;
            o->isstoring = true;
        }

    for (uint32_t i = 0; i < firstloan (o); i++)
        push (&o->loans, (struct loan){ 0 });

    o->lent = zeros (m->locals.n, sizeof *o->lent);
    o->first = zeros (m->blocks.n, sizeof *o->first);

    eachblock (n, m)
    {
        const block_t *b = m->blocks.at + n;

        o->first[n] = o->loans.n;

        eachstmt (s, b)
        {
            if (!islending (m, s))
                continue;

            uint32_t *last = o->lent + m->places.at[s->place].local;

            push (&o->loans,
                  (struct loan){ s->place, s->pos, *last, s->op != 0 });
            *last = o->loans.n - 1;
        }
    }
}

/* Begin to look at INST.  Return false if it has nothing to do with loans.  */
static bool
begin (struct borrower *o, inst_t inst)
{
    mir_t *m = o->m = F (inst)->mir;

    o->nparams = countof (F (inst)->params);
    o->holder = zeros (m->locals.n, sizeof *o->holder);

    for (uint32_t l = 0; l < m->locals.n; l++)
        if (borrowing (m->locals.at[l].type))
            o->holder[l] = ++o->nholders;

    if (!o->nholders)
        return false;

    number (o);

    /* Without a loan or a way to hand one on, nothing can be wrong.  */
    return o->loans.n > firstloan (o) || o->holder[0] || o->isstoring;
}

void
borrows (struct borrower *o, inst_t inst)
{
    if (begin (o, inst))
        check (o, inst);

    F (inst)->summary = su_known;
}

void
borrowsend (struct borrower *o)
{
    done (o->holder);
    done (o->memory);
    done (o->lent);
    done (o->first);
    done (o->held);
    done (o->live);
    vecdrop (&o->loans);
}

/* Functions that call themselves.

   What such a function does with loans depends on itself.  So all functions
   that call one another begin with a summary that does nothing, and each is
   followed again until none of them does more than its summary says.  A call
   that comes back has gone through them a number of times, and by induction
   over this number, the summary holds for it.  The checks come later, once for
   each function, with what was found here.  */

struct circle
{
    map_t number; /* When each function was found, from 1 on.  */
    nums_t open;  /* Those whose circle is not complete, in this order.  */
    uint32_t count;
};

/* Follow the loans through I once.  Return whether its summary grew.  */
static bool
grows (inst_t i)
{
    instinfo_t *f = F (i);
    const mir_t *m = f->mir;
    const uint64_t lends[2] = { f->lends[0], f->lends[1] };
    list_t stores = f->stores;
    struct borrower o = { 0 };

    if (begin (&o, i))
    {
        follow (&o, i);

        size_t row = (size_t)o.lwidth * o.nholders;
        uint64_t *set = zeros (row, sizeof *set);

        eachblock (n, m)
        {
            memcpy (set, o.held + n * row, row * sizeof *set);
            loansthrough (&o, n, set);
            handout (&o, i, m->blocks.at + n, set);
        }

        done (set);
    }

    borrowsend (&o);

    return f->lends[0] != lends[0] || f->lends[1] != lends[1]
           || f->stores != stores;
}

/* Find all that I calls, and then the summaries of those that call I again.
   Return the number of the first function that one of them calls.  */
static uint32_t
visit (struct circle *c, inst_t i)
{
    const mir_t *m = F (i)->mir;
    uint32_t own = ++c->count, first = own, at = c->open.n;

    *mapat (&c->number, i) = own;
    push (&c->open, i);

    eachblock (n, m)
        eachstmt (s, m->blocks.at + n)
        {
            if (s->kind != s_call || !s->fn)
                continue;

            ensure (s->fn, st_made);

            if (F (s->fn)->summary != su_open)
                continue;

            uint32_t next = mapget (&c->number, s->fn);

            next = next ? next : visit (c, s->fn);
            first = next < first ? next : first;
        }

    if (first < own)
        return first;

    for (uint32_t k = at; k < c->open.n; k++)
        F (c->open.at[k])->summary = su_known;

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t k = at; k < c->open.n; k++)
            isnew |= grows (c->open.at[k]);
    }

    c->open.n = at;

    return own;
}

/* Find the summary of I and of all that it needs for that.  */
static void
settle (inst_t i)
{
    struct circle c = { 0 };

    visit (&c, i);
    mapdrop (&c.number);
    vecdrop (&c.open);
}
