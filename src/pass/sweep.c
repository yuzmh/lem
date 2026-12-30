/* sweep.c - Removes what nobody needs.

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

void
sweep (mir_t *m)
{
    struct counting c = { calloc (m->locals.n, sizeof *c.uses), 1 };

    if (!c.uses)
        die ("there is no memory");

    for (uint32_t i = 0; i < m->order.n; i++)
    {
        block_t *b = m->blocks.at + m->order.at[i];

        for (uint32_t k = 0; k < b->stmts.n; k++)
        {
            stmt_t *s = b->stmts.at + k;

            /* These only told something to the passes before.  */
            if (s->kind == s_assume || s->kind == s_dead
                || ((s->kind == s_check || s->kind == s_bound)
                    && s->check == x_never))
                s->kind = s_none;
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

                if (s->kind == s_none || s->kind == s_call || !s->dst
                    || s->check > x_never || m->places.at[s->dst].n)
                    continue;

                uint32_t l = m->places.at[s->dst].local;

                if (!m->locals.at[l].isvalue || c.uses[l])
                    continue;

                countstmt (m, s, &c);
                s->kind = s_none;
                isnew = true;
            }
        }
    }

    for (uint32_t i = 0; i < m->order.n; i++)
    {
        block_t *b = m->blocks.at + m->order.at[i];
        uint32_t n = 0;

        for (uint32_t k = 0; k < b->stmts.n; k++)
            if (b->stmts.at[k].kind != s_none)
                b->stmts.at[n++] = b->stmts.at[k];

        b->stmts.n = n;
    }

    free (c.uses);
}
