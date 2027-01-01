/* eff.c - What functions may do, and what their attributes promise.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"

/* Effects.  */

/* A call: the function it is in, the one it is of, and the next call of that.
 */
struct edge
{
    inst_t from, to;
    uint32_t next;
};

typedef vec (struct edge) edges_t;

/* All calls, and those that this thread has mine.  */
static edges_t calls;
static _Thread_local edges_t mine;

/* Note in DATA if O is behind a reference or a pointer.  */
static void
seeread (mir_t *m, opnd_t *o, void *data)
{
    if (hasplace (*o) && isoutside (m, indexof (*o), 0))
        *(bool *)data = true;
}

void
owneffects (inst_t i)
{
    mir_t *m = F (i)->mir;
    uint8_t all = 0;
    inst_t last = 0;
    bool isreading = false;

    eachblock (n, m)
    {
        block_t *b = m->blocks.at + n;

        seeread (m, &b->cond, &isreading);

        eachstmt (s, b)
        {
            if (s->check == x_checked)
                all |= ef_panic;

            if (s->dst && isoutside (m, s->dst, 0))
                all |= ef_write;

            if (!isreading)
                eachopnd (m, s, seeread, &isreading);

            isreading |= (s->place && isoutside (m, s->place, 0))
                         || s->kind == s_compare || s->kind == s_copy;

            if (s->kind == s_copy)
                all |= ef_write;

            if (s->fn && s->fn != last)
                push (&mine, (struct edge){ i, last = s->fn, 0 });
            else if (s->fn)
                continue;
            else if (s->kind == s_call || s->kind == s_asm)
                all |= ef_all;
            else if (s->kind == s_does && s->op == q_trap)
                all |= ef_panic;
            else if (s->kind == s_does && s->op >= q_cycles)
                all |= ef_other;
            else if (s->kind == s_atomic)
                all |= ef_write | ef_other;
        }
    }

    /* One that replaces it may do anything.  */
    F (i)->effects |= F (i)->isweak ? ef_all : isreading ? all | ef_read : all;
}

void
tellcalls (void)
{
    takelock (l_effects);

    if (mine.n)
        pushall (&calls, mine.at, mine.n);

    droplock (l_effects);
    vecdrop (&mine);
}

/* Fail if an attribute of I promises something else.  */
static void
promises (inst_t i)
{
    static const struct
    {
        uint16_t name;
        uint8_t set;
        const char *text;
    } all[] = {
        { name_pure, ef_write | ef_other, "change memory of others" },
        { name_no_alloc, ef_alloc, "allocate memory" },
        { name_no_panic, ef_panic, "end the program" },
    };

    decl_t d = F (i)->decl;

    for (int k = 0; d && k < 3; k++)
    {
        node_t a = attrof (D (d)->attrs, all[k].name), given = intrait (d);

        /* A trait promises it for all that have it.  */
        if ((!a && !(given && attrof (N (given)->attrs, all[k].name)))
            || !(F (i)->effects & all[k].set))
            continue;

        report (N (a ? a : D (d)->node)->pos, "`%s` may %s", F (i)->name,
                all[k].text);

        const mir_t *m = F (i)->mir;

        eachblock (n, m)
        {
            const block_t *x = m->blocks.at + n;

            eachstmt (s, x)
            {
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
    uint32_t *last = zeros (insts.n, sizeof *last);
    nums_t work = { 0 };

    tellcalls ();

    for (uint32_t k = 0; k < calls.n; k++)
    {
        calls.at[k].next = last[calls.at[k].to];
        last[calls.at[k].to] = k + 1;
    }

    for (inst_t i = 1; i < insts.n; i++)
        if (F (i)->effects && last[i])
            push (&work, i);

    /* What a function does, all that call it do.  */
    while (work.n)
    {
        inst_t to = work.at[--work.n];

        for (uint32_t k = last[to]; k; k = calls.at[k - 1].next)
        {
            inst_t from = calls.at[k - 1].from;
            uint8_t all = F (from)->effects | F (to)->effects;

            if (all != F (from)->effects)
                push (&work, from);

            F (from)->effects = all;
        }
    }

    vecdrop (&work);
    done (last);
    calls.n = 0;

    for (inst_t i = 1; i < insts.n; i++)
        if (F (i)->state == st_done && F (i)->mir)
            promises (i);
}
