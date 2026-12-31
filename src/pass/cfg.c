/* cfg.c - Makes one block of those that always follow one another.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"
#include <string.h>

void
solve (mir_t *m, uint64_t *sets, size_t w, bool isback, through_t *through,
       void *data)
{
    uint64_t *now = zeros (w, sizeof *now);
    bool *isknown = zeros (m->blocks.n, sizeof *isknown);

    /* A block is only looked at again when a loop brings it something new.  */
    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (uint32_t i = 0; i < m->order.n; i++)
        {
            uint32_t n = m->order.at[isback ? m->order.n - 1 - i : i];
            const block_t *b = m->blocks.at + n;

            if (isknown[n])
                continue;

            isknown[n] = true;

            if (isback)
            {
                memset (now, 0, w * sizeof *now);

                for (uint32_t e = 0; e < waysof (b); e++)
                    unite (now, sets + b->to[e] * w, w);
            }
            else
                memcpy (now, sets + n * w, w * sizeof *now);

            through (data, n, now);

            /* Those that have their turn further on in this round need no
               other one.  */
            if (!isback)
                for (uint32_t e = 0; e < waysof (b); e++)
                {
                    uint32_t to = b->to[e];

                    if (unite (sets + to * w, now, w) && isknown[to])
                    {
                        isknown[to] = false;
                        isnew = true;
                    }
                }
            else if (unite (sets + n * w, now, w))
                for (uint32_t k = 0; k < b->from.n; k++)
                    if (isknown[b->from.at[k]])
                    {
                        isknown[b->from.at[k]] = false;
                        isnew = true;
                    }
        }
    }

    done (now);
    done (isknown);
}

void
copysteps (mir_t *m, uint32_t first, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
    {
        proj_t x = m->projs.at[first + i];

        push (&m->projs, x);
    }
}

void
prune (block_t *b)
{
    uint32_t n = 0;

    for (uint32_t k = 0; k < b->stmts.n; k++)
        if (b->stmts.at[k].kind != s_none)
            b->stmts.at[n++] = b->stmts.at[k];

    b->stmts.n = n;
}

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

    eachblock (n, m)
    {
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

            for (uint32_t k = 0; k < waysof (b); k++)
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
