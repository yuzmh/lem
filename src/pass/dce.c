/* dce.c - Removes what nobody needs.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"
#include <stdlib.h>

/* What nobody needs.  */

/* Count the uses of the locals of PLACE.  */
static void
countplace (const mir_t *m, uint32_t place, uint32_t *uses, int by)
{
    const place_t *p = m->places.at + place;

    uses[p->local] += by;

    for (uint32_t i = 0; i < p->n; i++)
        if (m->projs.at[p->first + i].kind == p_index)
            uses[m->projs.at[p->first + i].a] += by;
}

struct counting
{
    uint32_t *uses;
    int by;
};

static void
countopnd (mir_t *m, opnd_t *o, void *data)
{
    struct counting *c = data;

    if (kindof (*o) == v_copy || kindof (*o) == v_move)
        countplace (m, indexof (*o), c->uses, c->by);
}

/* Count, or stop to count, what S uses.  */
static void
countstmt (mir_t *m, stmt_t *s, struct counting *c)
{
    eachopnd (m, s, countopnd, c);

    if (s->place)
        countplace (m, s->place, c->uses, c->by);

    /* To set a value is no use of it.  */
    if (s->dst
        && (m->places.at[s->dst].n
            || !m->locals.at[m->places.at[s->dst].local].isvalue))
        countplace (m, s->dst, c->uses, c->by);
}

/* Return whether statement K of B compares something for an assumption that
   follows it.  */
static bool
isassumed (const mir_t *m, const block_t *b, uint32_t k)
{
    const stmt_t *s = b->stmts.at + k;

    if (options.level < l_fast || s->kind != s_bin || s->op < o_eq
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
          const uint32_t *uses)
{
    if (kindof (o) == v_const)
        return true;

    if (!o)
        return false;

    const place_t *p = m->places.at + indexof (o);

    if (p->n || !m->locals.at[p->local].isvalue)
        return false;

    if (uses[p->local] > 1)
        return true;

    for (uint32_t i = k > 4 ? k - 4 : 0; i < k; i++)
    {
        const stmt_t *s = b->stmts.at + i;

        if (s->kind == s_bin && !m->places.at[s->dst].n
            && m->places.at[s->dst].local == p->local)
            return kindof (s->b) == v_const && isneeded (m, b, i, s->a, uses);
    }

    return false;
}

/* Keep the assumptions that cost no more than a comparison.  */
static void
assumptions (mir_t *m, struct counting *c)
{
    for (uint32_t i = 0; i < m->order.n; i++)
    {
        block_t *b = m->blocks.at + m->order.at[i];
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
                     && !c->uses[m->places.at[s->dst].local]
                     && isassumed (m, b, k))
            {
                if (isneeded (m, b, k, s->a, c->uses)
                    && isneeded (m, b, k, s->b, c->uses))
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
    struct counting c = { zeros (m->locals.n, sizeof *c.uses), 1 };

    for (uint32_t i = 0; i < m->order.n; i++)
    {
        block_t *b = m->blocks.at + m->order.at[i];

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            stmt_t *s = b->stmts.at + k;

            /* What a contract told or proved is news for LLVM, too.  */
            if (options.level >= l_fast && s->kind == s_check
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

                if (s->kind == s_none || s->kind == s_call
                    || s->kind == s_atomic || s->kind == s_asm || !s->dst
                    || s->check > x_never || m->places.at[s->dst].n)
                    continue;

                uint32_t l = m->places.at[s->dst].local;

                if (!m->locals.at[l].isvalue || c.uses[l])
                    continue;

                /* Whether an assumption needs it is only known at the end.  */
                if (isassumed (m, b, k))
                    continue;

                countstmt (m, s, &c);
                s->kind = s_none;
                isnew = true;
            }
        }
    }

    assumptions (m, &c);

    for (uint32_t i = 0; i < m->order.n; i++)
    {
        block_t *b = m->blocks.at + m->order.at[i];
        uint32_t n = 0;

        for (uint32_t k = 0; k < b->stmts.n; k++)
            if (b->stmts.at[k].kind != s_none)
                b->stmts.at[n++] = b->stmts.at[k];

        b->stmts.n = n;
    }

    done (c.uses);
}
