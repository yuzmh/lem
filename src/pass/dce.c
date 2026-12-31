/* dce.c - Removes what nobody needs.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"

/* Count, or stop to count, what leads to PLACE.  With ISREAD, its local is
   read itself.  */
static void
countplace (const mir_t *m, uint32_t place, struct uses *c, bool isread)
{
    const place_t *p = m->places.at + place;
    const proj_t *step = m->projs.at + p->first;

    for (uint32_t i = 0; i < p->n; i++)
    {
        isread |= step[i].kind == p_deref;

        if (step[i].kind == p_index)
            c->of[step[i].a] += c->by;
    }

    if (isread)
        c->of[p->local] += c->by;
}

void
countopnd (mir_t *m, opnd_t *o, void *data)
{
    if (hasplace (*o))
        countplace (m, indexof (*o), data, true);
}

void
countstmt (mir_t *m, stmt_t *s, struct uses *c)
{
    eachopnd (m, s, countopnd, c);

    if (s->place)
        countplace (m, s->place, c, true);

    /* To set a local is no use of it.  */
    if (s->dst)
        countplace (m, s->dst, c, false);
}

bool
isuseless (const mir_t *m, const stmt_t *s, const struct uses *c)
{
    if (!s->dst || s->check > x_never || s->kind == s_none || s->kind == s_call
        || s->kind == s_atomic || s->kind == s_asm || s->kind == s_does)
        return false;

    uint32_t l = m->places.at[s->dst].local;
    const local_t *x = m->locals.at + l;

    /* A reference to it would be a use.  A debugger wants to see it.  */
    return l && !c->of[l] && !isoutside (m, s->dst, 0)
           && (x->isvalue || !x->name || !options.isdebug);
}

/* Return whether statement K of B compares something for an assumption that
   follows it.  */
static bool
isassumed (const mir_t *m, const block_t *b, uint32_t k)
{
    const stmt_t *s = b->stmts.at + k;

    if (options.level < l_max || s->kind != s_bin || s->op < o_eq
        || s->op > o_ge)
        return false;

    for (uint32_t i = k + 1; i < b->stmts.n && i < k + 4; i++)
    {
        const stmt_t *x = b->stmts.at + i;

        if (x->kind == s_assume && x->a && kindof (x->a) != v_const
            && m->places.at[indexof (x->a)].local == m->places.at[s->dst].local)
            return true;
    }

    return false;
}

/* Return whether something else than statement K of B uses O, or it is a number
   or a simple computation with one.  */
static bool
isneeded (const mir_t *m, const block_t *b, uint32_t k, opnd_t o,
          const struct uses *c)
{
    if (kindof (o) == v_const)
        return true;

    if (!o)
        return false;

    const place_t *p = m->places.at + indexof (o);

    if (p->n || !m->locals.at[p->local].isvalue)
        return false;

    if (c->of[p->local] > 1)
        return true;

    for (uint32_t i = k > 4 ? k - 4 : 0; i < k; i++)
    {
        const stmt_t *s = b->stmts.at + i;

        if (s->kind == s_bin && !m->places.at[s->dst].n
            && m->places.at[s->dst].local == p->local)
            return kindof (s->b) == v_const && isneeded (m, b, i, s->a, c);
    }

    return false;
}

/* Keep the assumptions that cost no more than a comparison.  */
static void
assumptions (mir_t *m, const struct uses *c)
{
    eachblock (number, m)
    {
        block_t *b = m->blocks.at + number;
        uint32_t made = 0; /* The last comparison that is kept, plus 1.  */

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            stmt_t *s = b->stmts.at + k;

            if (s->kind == s_assume)
            {
                bool isgood
                    = made && s->a && kindof (s->a) != v_const
                      && m->places.at[indexof (s->a)].local
                             == m->places.at[b->stmts.at[made - 1].dst].local;

                if (!isgood)
                    s->kind = s_none;
            }
            else if (s->dst && !m->places.at[s->dst].n
                     && !c->of[m->places.at[s->dst].local]
                     && isassumed (m, b, k))
            {
                if (isneeded (m, b, k, s->a, c) && isneeded (m, b, k, s->b, c))
                    made = k + 1;
                else
                    s->kind = s_none;
            }
        }
    }
}

void
sweep (mir_t *m)
{
    struct uses c = { zeros (m->locals.n, sizeof *c.of), 1 };

    eachblock (n, m)
    {
        block_t *b = m->blocks.at + n;

        eachstmt (s, b)
        {
            /* What a contract told or proved is news for LLVM, too.  */
            if (options.level >= l_max && s->kind == s_check
                && s->check == x_never && s->why >= y_refine
                && s->why <= y_assert)
                s->kind = s_assume;

            /* These only told something to the passes before.  */
            if (s->kind == s_dead
                || ((s->kind == s_check || s->kind == s_bound)
                    && s->check == x_never))
                s->kind = s_none;
            else if (s->kind == s_assume)
                ;
            else
                countstmt (m, s, &c);
        }

        countopnd (m, &b->cond, &c);
    }

    c.by = -1;

    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t i = m->order.n; i-- > 0;)
        {
            block_t *b = m->blocks.at + m->order.at[i];

            for (uint32_t k = b->stmts.n; k-- > 0;)
            {
                stmt_t *s = b->stmts.at + k;

                /* Whether an assumption needs it is only known at the end.  */
                if (!isuseless (m, s, &c) || isassumed (m, b, k))
                    continue;

                bool isphi = s->kind == s_phi;

                countstmt (m, s, &c);
                s->kind = s_none;

                /* All else is set before it is used, so this walk still gets
                   there.  */
                isnew |= isphi;
            }
        }
    }

    assumptions (m, &c);

    eachblock (number, m)
        prune (m->blocks.at + number);

    done (c.of);
}
