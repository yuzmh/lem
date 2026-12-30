/* cfg.c - Makes one block of those that always follow one another.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"

/* Remove what the phis of B say of blocks that no longer lead to it.  */
static void
trim (mir_t *m, block_t *b)
{
    for (uint32_t k = 0; k < b->stmts.n && b->stmts.at[k].kind == s_phi; k++)
    {
        stmt_t *s = b->stmts.at + k;
        uint32_t *list = m->lists.at + s->list, n = 0;

        for (uint32_t i = 1; i < list[0]; i += 2)
            for (uint32_t j = 0; j < b->from.n; j++)
                if (b->from.at[j] == list[i])
                {
                    list[n + 1] = list[i];
                    list[n + 2] = list[i + 1];
                    n += 2;
                    break;
                }

        list[0] = n;

        /* With one way there is nothing to choose.  */
        if (n == 2)
        {
            s->kind = s_use;
            s->a = list[2];
            s->list = 0;
        }
    }

    /* All others have to stay in front.  */
    uint32_t n = 0;

    for (uint32_t k = 0; k < b->stmts.n; k++)
        if (b->stmts.at[k].kind == s_phi)
        {
            stmt_t s = b->stmts.at[k];

            for (uint32_t j = k; j > n; j--)
                b->stmts.at[j] = b->stmts.at[j - 1];

            b->stmts.at[n++] = s;
        }
        else if (b->stmts.at[k].kind != s_use)
            break;
}

void
join (mir_t *m, bool istrimmed)
{
    bool isnew = false;

    if (istrimmed)
        for (uint32_t i = 0; i < m->order.n; i++)
            trim (m, m->blocks.at + m->order.at[i]);

    for (uint32_t i = 0; i < m->order.n; i++)
    {
        uint32_t n = m->order.at[i];
        block_t *b = m->blocks.at + n;

        while (b->end == e_goto)
        {
            uint32_t to = b->to[0];
            block_t *x = m->blocks.at + to;

            if (x->from.n != 1 || to == 1 || to == n)
                break;

            for (uint32_t k = 0; k < x->stmts.n; k++)
                push (&b->stmts, x->stmts.at[k]);

            b->end = x->end;
            b->cond = x->cond;
            b->odds = x->odds;
            b->hints = x->hints;
            b->to[0] = x->to[0];
            b->to[1] = x->to[1];

            /* Its order says that it is gone.  */
            vecdrop (&x->stmts);
            x->end = e_none;
            isnew = true;

            for (int k = 0; k < (b->end == e_if ? 2 : b->end == e_goto); k++)
            {
                block_t *y = m->blocks.at + b->to[k];

                for (uint32_t j = 0; j < y->from.n; j++)
                    if (y->from.at[j] == to)
                        y->from.at[j] = n;

                for (uint32_t j = 0; j < y->stmts.n; j++)
                {
                    if (y->stmts.at[j].kind != s_phi)
                        break;

                    uint32_t *list = m->lists.at + y->stmts.at[j].list;

                    for (uint32_t z = 1; z < list[0]; z += 2)
                        if (list[z] == to)
                            list[z] = n;
                }
            }
        }
    }

    if (isnew)
        flow (m);
}
