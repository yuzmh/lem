/* cfg.c - Follows facts through blocks, and joins them.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "melo.h"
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
    pushall (&m->projs, m->projs.at + first, n);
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

/* Shortcuts.  */

/* What a block has at most to be copied, of this only so much that computes,
   and how many statements and blocks one number is looked for in.  */
#define mostcopied 64
#define mostcomputed 4
#define mostsearched 200

/* A place between two statements: before number K of block B.  If B has several
   blocks before it, the program came from FROM, or from any with 0.  */
struct spot
{
    uint32_t b, k, from;
};

/* Return whether O always is the same number at X, and set IS to it.  LEFT is
   how much may still be looked at.  */
static bool
isknown (mir_t *m, struct spot x, opnd_t o, int *left, uwide_t *is)
{
    while ((*left)-- > 0)
    {
        if (!o)
            return false;

        if (kindof (o) == v_const)
        {
            const constant_t *c = m->constants.at + indexof (o);

            *is = c->bits;

            return c->kind == c_bits;
        }

        const place_t *p = m->places.at + indexof (o);
        const block_t *b = m->blocks.at + x.b;
        const stmt_t *s = NULL;

        if (p->n || m->locals.at[p->local].isborrowed)
            return false;

        while (x.k && !s && (*left)-- > 0)
        {
            s = b->stmts.at + --x.k;

            if (s->kind == s_none || !s->dst || m->places.at[s->dst].n
                || m->places.at[s->dst].local != p->local)
                s = NULL;
        }

        if (s && s->kind == s_bin && s->check == x_never)
        {
            type_t t = baseof (opndtype (m, s->a));
            uwide_t one, other;

            return (T (t)->kind == t_int || T (t)->kind == t_bool)
                   && isknown (m, x, s->a, left, &one)
                   && isknown (m, x, s->b, left, &other)
                   && fold (s, t, one, other, is);
        }

        if (s && s->kind != s_use)
            return false;

        if (s)
            o = s->a;
        else if (x.from || b->from.n == 1)
        {
            x.b = x.from ? x.from : b->from.at[0];
            x.k = m->blocks.at[x.b].stmts.n;
            x.from = 0;
        }
        else
        {
            /* All ways have to agree.  */
            uwide_t first = 0;

            for (uint32_t i = 0; i < b->from.n; i++)
            {
                uint32_t from = b->from.at[i];
                struct spot y = { from, m->blocks.at[from].stmts.n, 0 };

                if (!isknown (m, y, o, left, is) || (i && *is != first))
                    return false;

                first = *is;
            }

            return b->from.n;
        }
    }

    return false;
}

/* Return whether block N does so little before it chooses between two ways that
   those before it can do the same.  */
static bool
ischoice (const mir_t *m, uint32_t n)
{
    const block_t *b = m->blocks.at + n;
    uint32_t computed = 0;

    if (b->end != e_if || !b->from.n
        || b->from.n * (b->stmts.n + 1) > mostcopied)
        return false;

    eachstmt (s, b)
    {
        if (s->check != x_never || (s->kind > s_cast && s->kind != s_dead))
            return false;

        computed += s->kind != s_none && s->kind != s_use && s->kind != s_dead;
    }

    return computed <= mostcomputed;
}

/* Note that FROM no longer leads to block N, which may be gone then.  */
static void
cutway (mir_t *m, uint32_t from, uint32_t n)
{
    block_t *b = m->blocks.at + n;

    for (uint32_t i = 0; i < b->from.n; i++)
        if (b->from.at[i] == from)
        {
            b->from.at[i] = b->from.at[--b->from.n];
            break;
        }

    if (b->from.n || n == 1 || b->end == e_none)
        return;

    uint32_t ways = waysof (b);

    b->end = e_none;

    for (uint32_t e = 0; e < ways; e++)
        cutway (m, n, m->blocks.at[n].to[e]);
}

/* If all ways to block N know how it chooses, let them go on at once.  */
static bool
passby (mir_t *m, uint32_t n)
{
    const block_t *b = m->blocks.at + n;
    uint32_t count = b->from.n;
    bool first[mostcopied];

    if (!ischoice (m, n))
        return false;

    for (uint32_t i = 0; i < count; i++)
    {
        const block_t *from = m->blocks.at + b->from.at[i];
        int left = mostsearched;
        uwide_t is;

        if (b->from.at[i] == n || (from->end != e_goto && from->end != e_if)
            || (from->end == e_if && from->to[0] == from->to[1])
            || !isknown (m, (struct spot){ n, b->stmts.n, b->from.at[i] },
                         b->cond, &left, &is))
            return false;

        first[i] = is & 1;
    }

    for (uint32_t i = 0; i < count; i++)
    {
        uint32_t from = m->blocks.at[n].from.at[i], at = from;
        uint32_t to = m->blocks.at[n].to[!first[i]];

        /* A block with two ways needs a new one between.  */
        if (m->blocks.at[from].end == e_if)
        {
            at = addblock (m);
            m->blocks.at[at].end = e_goto;
            push (&m->blocks.at[at].from, from);
            m->blocks.at[from].to[m->blocks.at[from].to[1] == n] = at;
        }

        block_t *x = m->blocks.at + at;

        pushall (&x->stmts, m->blocks.at[n].stmts.at, m->blocks.at[n].stmts.n);
        x->to[0] = to;
        push (&m->blocks.at[to].from, at);
    }

    block_t *old = m->blocks.at + n;

    old->end = e_none;
    old->from.n = 0;

    for (uint32_t e = 0; e < 2; e++)
        cutway (m, n, m->blocks.at[n].to[e]);

    return true;
}

/* Joined blocks.  */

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

            pushall (&b->stmts, x->stmts.at, x->stmts.n);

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

void
shortcut (mir_t *m)
{
    for (bool isnew = true; isnew;)
    {
        isnew = false;
        join (m, false);

        eachblock (n, m)
            isnew |= passby (m, n);

        if (isnew)
            flow (m);
    }
}
