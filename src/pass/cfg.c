/* cfg.c - Makes blocks fewer, and the ways through them shorter.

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

/* Shortcuts.  */

/* What a block has at most to be copied, and how many statements and blocks a
   number is looked for in.  */
#define mostcopied 16
#define mostcomputed 3
#define mostsearched 64
#define mostpassed 8

/* A place between two statements: before number K of block B.  If B has several
   blocks before it, the program came from FROM.  */
struct spot
{
    uint32_t b, k, from;
};

/* Return whether O always is the same number at the end of X, and set IS to
   it.  DEPTH is how many operators may be on the way.  */
static bool
isknown (mir_t *m, struct spot x, opnd_t o, int depth, uwide_t *is)
{
    int left = mostsearched;

    for (int passed = 0; passed < mostpassed;)
    {
        if (kindof (o) == v_const)
        {
            const constant_t *c = m->constants.at + indexof (o);

            *is = c->bits;

            return c->kind == c_bits;
        }

        const place_t *p = m->places.at + indexof (o);

        if (!o || p->n || !p->local || m->locals.at[p->local].isborrowed)
            return false;

        const stmt_t *s = NULL;

        while (x.k && !s)
        {
            s = m->blocks.at[x.b].stmts.at + --x.k;

            if (!left--)
                return false;

            if (!s->dst || m->places.at[s->dst].n
                || m->places.at[s->dst].local != p->local || s->kind == s_none)
                s = NULL;
        }

        if (s && s->kind == s_use)
            o = s->a;
        else if (s)
        {
            type_t t = s->kind == s_bin ? baseof (opndtype (m, s->a)) : 0;
            uwide_t a, b;

            return depth && s->kind == s_bin && s->check == x_never
                   && (T (t)->kind == t_int || T (t)->kind == t_bool)
                   && isknown (m, x, s->a, depth - 1, &a)
                   && isknown (m, x, s->b, depth - 1, &b)
                   && fold (s, t, a, b, is);
        }
        else
        {
            const nums_t *from = &m->blocks.at[x.b].from;

            if (from->n != 1 && !x.from)
                return false;

            x.b = x.from ? x.from : from->at[0];
            x.k = m->blocks.at[x.b].stmts.n;
            x.from = 0;
            passed++;
        }
    }

    return false;
}

/* Note in DATA, which has a flag for each local, that a phi reads O.  */
static void
notejoined (mir_t *m, opnd_t *o, void *data)
{
    if (hasplace (*o))
        ((bool *)data)[m->places.at[indexof (*o)].local] = true;
}

/* Return whether block N chooses between two ways, and does so little that
   those before it can do the same.  The start of a loop stays.  No phi may
   depend on it, neither on what it sets, as ISJOINED says, nor on its way.  */
static bool
ischoice (const mir_t *m, uint32_t n, const bool *isjoined)
{
    const block_t *b = m->blocks.at + n;
    uint32_t computed = 0;

    if (b->end != e_if || b->from.n < 2 || b->stmts.n > mostcopied)
        return false;

    for (int i = 0; i < 2; i++)
    {
        const block_t *to = m->blocks.at + b->to[i];

        if (to->stmts.n && to->stmts.at[0].kind == s_phi)
            return false;
    }

    eachstmt (s, b)
    {
        if (s->dst && isjoined[m->places.at[s->dst].local])
            return false;

        if (s->check != x_never || s->kind == s_assume
            || (s->kind > s_cast && s->kind != s_dead))
            return false;

        computed += s->kind != s_none && s->kind != s_use && s->kind != s_dead;
    }

    for (uint32_t i = 0; i < b->from.n; i++)
        if (dominates (m, n, b->from.at[i]))
            return false;

    return computed <= mostcomputed;
}

void
shortcut (mir_t *m)
{
    bool isnew = false, *isjoined = zeros (m->locals.n, sizeof *isjoined);

    eachblock (n, m)
        eachstmt (s, m->blocks.at + n)
            if (s->kind == s_phi)
                eachopnd (m, s, notejoined, isjoined);

    eachblock (n, m)
    {
        for (int i = 0; i < mostpassed; i++)
        {
            block_t *b = m->blocks.at + n;
            uint32_t to = b->to[0];
            uwide_t is;

            if (b->end != e_goto || !ischoice (m, to, isjoined))
                break;

            const block_t *x = m->blocks.at + to;

            if (!isknown (m, (struct spot){ to, x->stmts.n, n }, x->cond, 2,
                          &is))
                break;

            for (uint32_t k = 0; k < x->stmts.n; k++)
                push (&b->stmts, x->stmts.at[k]);

            b->to[0] = x->to[!is];
            isnew = true;
        }
    }

    done (isjoined);

    if (isnew)
        flow (m);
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
