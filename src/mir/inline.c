/* inline.c - Puts small functions into those that call them.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   This runs behind the checks of moves and borrows, and before `ssa`.  So the
   prover sees what `len` or `get` does, and LLVM gets less to work on.  A small
   function keeps a copy of its MIR for this, as its own goes on to later
   passes.  */

#include "melo.h"

/* What a function has at most to be small, if it has checks, whose proofs need
   what its callers know, and with #[inline].  */
#define smallsize 14
#define checkedsize 28
#define largesize 80
#define stepsize 300

/* What a function gets at most from others, and from those that always go into
   their callers.  */
#define mostgrowth 2000
#define mostalways 20000

/* How many calls deep functions are made complete for their callers.  */
#define mostdeep 100

/* Return whether a T is a generator.  */
static bool
isgen (type_t t)
{
    return T (baseof (t))->kind == t_gen;
}

/* Return whether function I is small enough for others.  */
static bool
issmall (inst_t i)
{
    const instinfo_t *f = F (i);
    const mir_t *m = f->mir;
    bool isalways = f->inlining == in_always,
         isstep = f->part == g_next || isgen (f->result);

    /* Who sees all that a generator does needs none of its states.  */
    each (t, f->params)
        isstep |= isgen (t);

    uint32_t most = isalways                 ? UINT32_MAX
                    : isstep                 ? stepsize
                    : f->inlining == in_hint ? largesize
                                             : smallsize;
    uint32_t count = 0;
    bool ischecked = false;

    if (f->isextern || f->isweak || f->form == i_glue
        || (!f->decl && !f->isfun && f->part != g_next)
        || m->order.n > (most > checkedsize ? most : checkedsize) / 3 + 1)
        return false;

    if (f->inlining == in_never
        || (attrof (D (f->decl)->attrs, name_cold) && !isalways)
        || attrof (D (f->decl)->attrs, name_target))
        return false;

    each (t, f->params)
        if (!isalways && !isscalar (t) && !isgen (t) && layout (t)->size > 16)
            return false;

    if (!isalways && !isscalar (f->result) && !isgen (f->result)
        && layout (f->result)->size > 32)
        return false;

    eachblock (number, m)
    {
        const block_t *b = m->blocks.at + number;

        count++;

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            uint8_t kind = b->stmts.at[j].kind;

            if (kind == s_quote)
                return false;

            ischecked |= b->stmts.at[j].check == x_open || kind == s_bound;
            count += kind == s_call
                         ? 3
                         : kind != s_none && kind != s_dead && kind != s_assume;
        }
    }

    if (ischecked && most < checkedsize)
        most = checkedsize;

    return count <= most;
}

/* Return the block B without its statements and what leads to it.  */
static block_t
bare (block_t b)
{
    b.stmts = (stmts_t){ 0 };
    b.from.at = NULL;
    b.from.n = b.from.cap = 0;

    return b;
}

void
copymir (mir_t *to, const mir_t *from)
{
#define all(list) pushall (&to->list, from->list.at, from->list.n)

    all (locals);
    all (places);
    all (projs);
    all (constants);
    all (lists);
    all (order);
    all (blocks);
    to->haslinks = from->haslinks;

    for (uint32_t k = 0; k < to->blocks.n; k++)
    {
        block_t *b = to->blocks.at + k;
        const block_t *old = from->blocks.at + k;

        *b = bare (*b);

        pushall (&b->stmts, old->stmts.at, old->stmts.n);
    }
#undef all
}

/* Where the parts of a function begin in the one that gets it.  */
struct base
{
    uint32_t locals, places, projs, constants, lists, blocks;
};

/* Return O of the old function in the new one.  */
static opnd_t
moved (opnd_t o, const struct base *x)
{
    return !o ? 0 : o + (kindof (o) == v_const ? x->constants : x->places);
}

/* Put FROM, the MIR of function F, in place of statement K of block B.  */
static void
insert (mir_t *m, uint32_t b, uint32_t k, const mir_t *from, inst_t f)
{
    struct base x = { m->locals.n,    m->places.n, m->projs.n,
                      m->constants.n, m->lists.n,  m->blocks.n };
    stmt_t call = m->blocks.at[b].stmts.at[k];

    m->haslinks |= from->haslinks;

    uint32_t end = m->blocks.n + from->blocks.n;

    for (uint32_t i = 0; i < from->locals.n; i++)
    {
        local_t l = from->locals.at[i];

        l.isparam = false;
        push (&m->locals, l);
    }

    for (uint32_t i = 0; i < from->places.n; i++)
    {
        place_t p = from->places.at[i];

        p.local += x.locals;
        p.first += x.projs;
        push (&m->places, p);
    }

    for (uint32_t i = 0; i < from->projs.n; i++)
    {
        proj_t p = from->projs.at[i];

        p.a += p.kind == p_index ? x.locals : 0;
        push (&m->projs, p);
    }

    for (uint32_t i = 0; i < from->constants.n; i++)
    {
        constant_t c = from->constants.at[i];

        c.isfar = true;
        push (&m->constants, c);
    }

    pushall (&m->lists, from->lists.at, from->lists.n);

    for (uint32_t i = 0; i < from->blocks.n; i++)
    {
        block_t new = bare (from->blocks.at[i]);

        new.to[0] += x.blocks;
        new.to[1] += x.blocks;
        new.cond = moved (new.cond, &x);

        if (new.end == e_return)
        {
            new.end = e_goto;
            new.to[0] = end;
        }

        for (uint32_t j = 0; j < from->blocks.at[i].stmts.n; j++)
        {
            stmt_t s = from->blocks.at[i].stmts.at[j];

            if (s.check == x_open)
                s.check = x_far;

            s.dst += s.dst ? x.places : 0;
            s.place += s.place ? x.places : 0;
            s.a = moved (s.a, &x);
            s.b = moved (s.b, &x);

            if (s.list)
            {
                s.list += x.lists;

                for (uint32_t n = 1; n <= m->lists.at[s.list]; n++)
                    m->lists.at[s.list + n]
                        = moved (m->lists.at[s.list + n], &x);
            }

            push (&new.stmts, s);
        }

        push (&m->blocks, new);
    }

    /* What follows the call is a block of its own now.  */
    block_t *old = m->blocks.at + b, rest = bare (*old);

    if (call.dst && layout (F (f)->result)->size)
        push (&rest.stmts,
              (stmt_t){ .kind = s_use,
                        .pos = call.pos,
                        .dst = call.dst,
                        .a = opnd (v_move, addplace (m, x.locals)) });

    pushall (&rest.stmts, old->stmts.at + k + 1, old->stmts.n - k - 1);

    old->stmts.n = k;

    for (uint32_t i = 0; i < m->lists.at[call.list]; i++)
        push (&old->stmts, (stmt_t){ .kind = s_use,
                                     .pos = call.pos,
                                     .dst = addplace (m, x.locals + 1 + i),
                                     .a = m->lists.at[call.list + 1 + i] });

    old->end = e_goto;
    old->to[0] = x.blocks + 1;
    old->cond = 0;
    push (&m->blocks, rest);
}

/* Return the MIR that callers of I get, or NULL if it is not small.  */
static const mir_t *
bodyfor (inst_t i)
{
    static uint32_t depth;
    trap_t t;

    /* Its turn may come later, but it has to be complete to be known.  An error
       in it is none of its caller.  */
    if (F (i)->state < st_work && depth < mostdeep)
    {
        depth++;

        if (trapped (&t))
            ensure (i, st_owned);

        untrap (&t);
        depth--;
    }

    return smallof (i);
}

void
inlines (inst_t i)
{
    mir_t *m = F (i)->mir;
    uint32_t growth = 0;
    bool isnew = false;
    nums_t work = { 0 };

    pushall (&work, m->order.at, m->order.n);

    for (uint32_t n = 0; n < work.n; n++)
    {
        uint32_t at = work.at[n];

        for (uint32_t k = 0; k < m->blocks.at[at].stmts.n; k++)
        {
            const stmt_t *s = m->blocks.at[at].stmts.at + k;
            const mir_t *small = s->kind == s_call && s->fn && s->fn != i
                                     ? bodyfor (s->fn)
                                     : NULL;

            if (!small
                || growth > (F (s->fn)->inlining == in_always ? mostalways
                                                              : mostgrowth))
                continue;

            growth += small->places.n;
            insert (m, at, k, small, s->fn);

            /* The other calls of this block are behind it now.  */
            push (&work, m->blocks.n - 1);
            isnew = true;
            break;
        }
    }

    vecdrop (&work);

    if (isnew)
        flow (m);

    if (issmall (i))
    {
        F (i)->small = take (sizeof (mir_t));
        copymir (F (i)->small, m);
        tidy (F (i)->small);
    }
}
