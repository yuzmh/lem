/* eff.c - What functions may do, and what their attributes promise.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"

/* Effects.  */

/* Return whether PLACE is behind a reference or a pointer.  */
static bool
isoutside (const mir_t *m, uint32_t place)
{
    const place_t *p = m->places.at + place;

    for (uint32_t i = 0; i < p->n; i++)
        if (m->projs.at[p->first + i].kind == p_deref)
            return true;

    return false;
}

/* Return what function I does itself, and add those it calls.  */
static uint8_t
owneffects (inst_t i)
{
    const mir_t *m = F (i)->mir;
    uint8_t all = 0;

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        const block_t *b = m->blocks.at + m->order.at[k];

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            const stmt_t *s = b->stmts.at + j;

            if (s->check == x_checked)
                all |= ef_panic;

            if (s->dst && isoutside (m, s->dst))
                all |= ef_write;

            if (s->fn)
                all |= F (s->fn)->effects;
            else if (s->kind == s_call || s->kind == s_asm)
                all |= ef_all;
            else if (s->kind == s_atomic)
                all |= ef_write | ef_other;
        }
    }

    /* One that replaces it may do anything.  */
    return F (i)->isweak ? all | ef_all : all;
}

/* Fail if an attribute of I promises something else.  */
static void
promises (inst_t i)
{
    static const struct
    {
        const char *name, *text;
        uint8_t set;
    } all[] = {
        { "pure", "change memory of others", ef_write | ef_other },
        { "no_alloc", "allocate memory", ef_alloc },
        { "no_panic", "end the program", ef_panic },
    };

    decl_t d = F (i)->decl;

    for (int k = 0; d && k < 3; k++)
    {
        node_t a = attrof (D (d)->attrs, all[k].name);

        if (!a || !(F (i)->effects & all[k].set))
            continue;

        report (N (a)->pos, "`%s` may %s", F (i)->name, all[k].text);

        const mir_t *m = F (i)->mir;

        for (uint32_t b = 0; b < m->order.n; b++)
        {
            const block_t *x = m->blocks.at + m->order.at[b];

            for (uint32_t j = 0; j < x->stmts.n; j++)
            {
                const stmt_t *s = x->stmts.at + j;

                if (!s->fn && s->kind == s_call)
                {
                    note (s->pos, "through this call, whose function is only "
                                  "known at run time");
                    return;
                }

                if (s->fn && F (s->fn)->effects & all[k].set)
                {
                    note (s->pos, "through this call of `%s`", F (s->fn)->name);
                    return;
                }
            }
        }

        return;
    }
}

void
effects (void)
{
    for (bool isnew = true; isnew;)
    {
        isnew = false;

        for (inst_t i = insts.n; i-- > 1;)
            if (F (i)->state == st_done && F (i)->mir)
            {
                uint8_t all = owneffects (i);

                isnew |= all != F (i)->effects;
                F (i)->effects = all;
            }
    }

    for (inst_t i = 1; i < insts.n; i++)
        if (F (i)->state == st_done && F (i)->mir)
            promises (i);
}
