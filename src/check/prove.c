/* prove.c - Removes the checks that cannot fail.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   Overflow, bounds, refinements, contracts and assertions all are conditions at
   a place of the program.  This walks the blocks so that each comes after those
   that dominate it, and keeps the facts that hold there: conditions of branches
   that led here, and checks that did not fail.

   A condition is tried in three ways, the cheapest first:

   1. The ranges of both sides.
   2. A chain of facts, such as i < n and n <= len.
   3. Z3, if the program wrote the condition itself or needs it to hold.

   What none of them proves stays a check at run time, or is an error in a
   function with `#[no_panic]`.  Z3 counts steps and not time, so each computer
   gives the same answer.  */

#include "check/prove.h"

struct proofs proofs;
_Thread_local struct prover v;

/* Checks.  */

static const char *const reasons[]
    = { "this overflows",
        "this divides by zero",
        "this shifts by too many bits",
        "this index is out of bounds",
        "this value does not fit its type",
        "this call breaks a condition of the function",
        "this result breaks a condition of the function",
        "this breaks the invariant of the struct",
        "this assertion fails",
        "this ends the program" };

const char *
reasonof (const mir_t *m, const stmt_t *s)
{
    return s->kind == s_check && s->b
               ? textof (m->constants.at[indexof (s->b)].a)
               : reasons[s->why];
}

/* Return whether all that S computes with is of this function.  What a call
   returns may be known because the call was replaced by its function.  If it
   then always fails, this only is an error once it happens.  */
static bool
isown (const stmt_t *s, int depth)
{
    const opnd_t both[] = { s->a, s->b };

    if (s->check == x_far)
        return false;

    for (int i = 0; i < 2 && depth < 20; i++)
    {
        opnd_t o = both[i];

        if (kindof (o) == v_const)
        {
            if (v.m->constants.at[indexof (o)].isfar)
                return false;
        }
        else if (o)
        {
            const stmt_t *from = setof (v.m->places.at[indexof (o)].local);

            if (from && !isown (from, depth + 1))
                return false;
        }
    }

    return true;
}

/* Return whether the result of S always fits its type.  */
static bool
fits (const stmt_t *s, bool isasking)
{
    type_t t = baseof (v.m->places.at[s->dst].type);

    if (T (t)->bits > 64)
        return v.dead;

    wide_t min = typemin (t), max = typemax (t), a[2], b[2], low, high;
    uint32_t x = s->kind == s_un ? constof (0) : exprof (s->a);
    uint32_t y = s->kind == s_un ? exprof (s->a) : exprof (s->b);
    op_t op = s->kind == s_un ? o_sub : (op_t)s->op;

    if (v.dead)
        return true;

    rangeof (x, a, 3);
    rangeof (y, b, 3);

    if (op == o_div || op == o_rem)
        return a[0] > min || b[0] > -1 || b[1] < -1;

    if (combine (op, a, b, &low, &high) && low >= min && high <= max)
        return true;

    if (combine (op, a, b, &low, &high) && low <= high
        && (low > max || high < min) && isown (s, 0))
        fail (s->pos, "%s", reasonof (v.m, s));

    if (op == o_add && istotal (s, min, max))
        return true;

    v.steps = mosttries;

    if (T (t)->issigned)
        return false;

    if (op == o_mul)
        return isrow (x, y, constof (max), 0, 4)
               || isrow (y, x, constof (max), 0, 4);

    /* a + b <= max if a <= max - b, and a - b >= 0 if b <= a.  */
    if (op == o_sub)
        return below (y, x, 0, 5) || (isasking && byz3 (o_le, y, x));

    struct shown sum = { .op = o_add, .a = x, .b = y };

    return below (x, constof (max), b[1], 4)
           || below (y, constof (max), a[1], 4)
           || intable (sum, constof (max), 0, 4);
}

/* Try the check of S, which nobody has proven yet.  */
static void
trycheck (stmt_t *s)
{
    bool ishere = s->why >= y_refine && s->why <= y_assert;
    bool isasking = v.isstrict || ishere, good, isbad = false;
    uint32_t e = 0;

    tally (all);
    v.steps = mosttries;
    v.pos = s->pos;

    if (s->kind == s_check)
    {
        e = exprof (s->a);
        good = istrue (e, true, holds);
        v.steps = mosttries;
        isbad = !good && s->why != y_assert && s->why != y_panic
                && istrue (e, false, holds);
    }
    else if (s->kind == s_bound)
    {
        uint32_t a = exprof (s->a), b = exprof (s->b);

        good = holds (o_lt, a, b);
        v.steps = mosttries;
        isbad = !good && holds (o_le, b, a);
        e = binof (o_lt, a, b, ty_bool, true);
    }
    else
    {
        good = fits (s, false);

        if (!good && isasking && fits (s, true))
        {
            tally (byz3);
            s->check = x_never;
            return;
        }
    }

    if (good)
        tally (byrange);
    else if (isbad && isown (s, 0))
        fail (s->pos, "%s", reasonof (v.m, s));
    else if (isasking && e && istrue (e, true, byz3))
    {
        tally (byz3);
        good = true;
    }
    else if (v.isstrict)
        fail (s->pos,
              "nothing proves that %s never happens here, which "
              "`#[no_panic]` needs",
              s->why == y_over    ? "an overflow"
              : s->why == y_zero  ? "a division by zero"
              : s->why == y_shift ? "a shift by too many bits"
              : s->why == y_bound ? "an index out of bounds"
              : s->why == y_panic ? "this"
                                  : "a broken condition");
    else
    {
        tally (left);

        /* Copies of a function have the same ones.  */
        static map_t told;
        uint32_t *at = v.istold && s->pos
                           ? mapat (&told, (uint64_t)s->pos << 8 | s->why)
                           : NULL;

        if (at && !(*at)++)
            note (s->pos, "%s, unless this is checked at run time",
                  reasonof (v.m, s));
    }

    s->check = good ? x_never : x_checked;
}

/* What is asked before loops, when all is proven.  */
static _Thread_local vec (struct doubt) doubts;

/* Walk the block B, and then all that it dominates.  */
static void
walk (uint32_t b, const uint32_t *child, const uint32_t *next)
{
    block_t *x = v.m->blocks.at + b;
    uint32_t nfacts = v.facts.n, dead = v.dead;

    if (x->from.n == 1)
    {
        const block_t *from = v.m->blocks.at + x->from.at[0];

        if (from->end == e_if && from->to[0] != from->to[1] && from->cond)
            learn (exprof (from->cond), from->to[0] == b);
    }

    if (x->from.n > 1)
        relate (b);

    eachstmt (s, x)
    {
        if (s->check == x_open || s->check == x_far)
            trycheck (s);

        /* LLVM makes two loops then, and only one of them has the check.  */
        struct doubt q;

        if (options.level >= l_max && s->check == x_checked
            && doubtful (s, b, &q))
        {
            q.block = b;
            q.number = s - x->stmts.at;
            push (&doubts, q);
        }

        if (options.level > l_dev)
            besure (s);

        /* What is known of a division may only depend on what holds here, and
           not on what holds where it is used first.  */
        if (s->kind == s_bin && (s->op == o_div || s->op == o_rem))
            exprof (opnd (v_copy, s->dst));

        /* Whoever gets behind a check knows that it held.  */
        if (s->kind == s_check || s->kind == s_assume)
            learn (exprof (s->a), true);
        else if (s->kind == s_bound)
            pushfact (o_lt, exprof (s->a), exprof (s->b));
    }

    for (uint32_t c = child[b]; c; c = next[c])
        walk (c, child, next);

    popfacts (nfacts);
    v.dead = dead;
}

void
prove (inst_t i)
{
    mir_t *m = F (i)->mir;
    decl_t d = F (i)->decl;
    bool isneeded = false;

    eachblock (n, m)
    {
        const block_t *x = m->blocks.at + n;

        eachstmt (s, x)
            isneeded |= s->check == x_open || s->check == x_far;
    }

    /* Only the passes of LLVM ask for more.  */
    if (!isneeded && options.level <= l_dev)
        return;

    uint32_t *child = zeros (m->blocks.n, sizeof *child);
    uint32_t *next = zeros (m->blocks.n, sizeof *next);

    v.m = m;
    v.dead = 0;
    v.isahead = false;
    v.isstrict = d && attrof (D (d)->attrs, name_no_panic);
    v.istold = options.ischecks && (!d || isours (d));
    v.all.n = v.facts.n = v.of.n = v.sets.n = 0;
    push (&v.all, (struct shown){ 0 });
    push (&v.facts, (struct fact){ 0 });
    mapdrop (&v.known);

    vecfill (&v.sets, m->locals.n);

    for (uint32_t k = m->order.n; k-- > 0;)
    {
        uint32_t b = m->order.at[k];
        block_t *x = m->blocks.at + b;

        if (k)
        {
            next[b] = child[x->idom];
            child[x->idom] = b;
        }

        for (uint32_t j = 0; j < x->stmts.n; j++)
        {
            stmt_t *s = x->stmts.at + j;

            if (s->dst && !m->places.at[s->dst].n)
                v.sets.at[m->places.at[s->dst].local] = s;
        }
    }

    doubts.n = 0;
    walk (1, child, next);

    for (uint32_t k = 0; k < doubts.n; k++)
    {
        const struct doubt *q = doubts.at + k;

        askbefore (q, m->blocks.at[q->block].stmts.at + q->number);
    }

    done (child);
    done (next);
}
