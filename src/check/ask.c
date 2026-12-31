/* ask.c - Asks Z3, and keeps its answers.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "check/prove.h"
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <z3.h>

/* Z3.  */

#define functions(x)                                                           \
    x (mk_config) x (mk_context) x (mk_simple_solver) x (solver_inc_ref)       \
        x (solver_push) x (solver_pop) x (solver_assert) x (solver_check)      \
            x (mk_int_sort) x (mk_int_symbol) x (mk_const) x (mk_numeral)      \
                x (mk_add) x (mk_sub) x (mk_mul) x (mk_div) x (mk_mod)         \
                    x (mk_le) x (mk_lt) x (mk_eq) x (mk_not)                   \
                        x (global_param_set) x (set_error_handler)

static struct
{
    void *library;
    Z3_context c;
    Z3_solver s;
    Z3_sort sort;

#define x(name) __typeof__ (Z3_##name) *name;
    functions (x)
#undef x
} z;

/* What Z3 may do for one condition, in its own steps.  */
#define moststeps "200000"

/* The answers from before, by the first half of the key: 1 for no and 2 for
   yes, and above that a part of the second half.  */
static map_t answers;

/* The file with them, or NULL.  */
static char *answersfile;
static bool isloaded, ischanged;

/* Load Z3.  Return false if it is not there.  */
static bool
startz3 (void)
{
    if (z.library)
        return z.c;

    z.library = dlopen ("libz3.so", RTLD_NOW | RTLD_LOCAL);

    if (!z.library)
    {
        z.library = &z;
        return false;
    }

#define x(name)                                                                \
    z.name = (__typeof__ (z.name))dlsym (z.library, "Z3_" #name);              \
    if (!z.name)                                                               \
        return false;
    functions (x)
#undef x

        z.global_param_set ("rlimit", moststeps);
    z.c = z.mk_context (z.mk_config ());
    z.set_error_handler (z.c, NULL);
    z.s = z.mk_simple_solver (z.c);
    z.solver_inc_ref (z.c, z.s);
    z.sort = z.mk_int_sort (z.c);

    return true;
}

/* A question: the expressions that matter, each with a number.  */
struct question
{
    nums_t exprs, facts;
    map_t number;
    lemkey_t key;
};

/* Return the number of E in Q, plus 1.  */
static uint32_t
include (struct question *q, uint32_t e)
{
    uint32_t *at = mapat (&q->number, e);

    if (!*at)
    {
        push (&q->exprs, e);
        *at = q->exprs.n;
    }

    return *at;
}

/* The most expressions of a question.  */
#define mostexprs 48

/* Find all that can matter for A and B.  */
static void
gather (struct question *q, uint32_t a, uint32_t b)
{
    map_t seen = { 0 };

    include (q, a);
    include (q, b);

    for (uint32_t i = 0; i < q->exprs.n && q->exprs.n < mostexprs; i++)
    {
        uint32_t e = q->exprs.at[i];
        struct shown x = v.all.at[e];

        if (x.shape == h_bin && x.op <= o_rem)
        {
            include (q, x.a);
            include (q, x.b);
        }

        /* Everybody knows the constants, so they connect nothing.  */
        if (x.shape == h_const)
            continue;

        eachfact (e)
        {
            uint32_t *at = mapat (&seen, i_);

            if (*at)
                continue;

            *at = 1;
            push (&q->facts, i_);
            include (q, v.facts.at[i_].a);
            include (q, v.facts.at[i_].b);
        }
    }

    mapdrop (&seen);
}

/* Return the number N for Z3.  */
static Z3_ast
numeral (wide_t n)
{
    char text[48], *at = text + sizeof text - 1;
    uwide_t left = n < 0 ? -(uwide_t)n : (uwide_t)n;

    *at = 0;

    do
        *--at = '0' + (int)(left % 10);
    while (left /= 10);

    if (n < 0)
        *--at = '-';

    return z.mk_numeral (z.c, at, z.sort);
}

/* Return `a op b` for Z3.  */
static Z3_ast
relation (uint8_t op, Z3_ast a, Z3_ast b)
{
    return op == o_lt   ? z.mk_lt (z.c, a, b)
           : op == o_le ? z.mk_le (z.c, a, b)
           : op == o_eq ? z.mk_eq (z.c, a, b)
                        : z.mk_not (z.c, z.mk_eq (z.c, a, b));
}

/* Ask Z3 the question Q, whether `a op b`.  */
static bool
ask (const struct question *q, uint8_t op, uint32_t a, uint32_t b)
{
    if (!startz3 ())
        return false;

    Z3_ast at[q->exprs.n];

    z.solver_push (z.c, z.s);

    for (uint32_t i = 0; i < q->exprs.n; i++)
    {
        const struct shown *x = v.all.at + q->exprs.at[i];

        if (x->shape == h_const)
        {
            at[i] = numeral (x->low);
            continue;
        }

        at[i] = z.mk_const (z.c, z.mk_int_symbol (z.c, i), z.sort);

        if (x->low != nolow)
            z.solver_assert (z.c, z.s, z.mk_le (z.c, numeral (x->low), at[i]));

        if (x->high != nohigh)
            z.solver_assert (z.c, z.s, z.mk_le (z.c, at[i], numeral (x->high)));
    }

    for (uint32_t i = 0; i < q->exprs.n; i++)
    {
        const struct shown *x = v.all.at + q->exprs.at[i];
        uint32_t left = mapget (&q->number, x->a);
        uint32_t right = mapget (&q->number, x->b);

        if (x->shape != h_bin || x->op > o_rem || !left || !right)
            continue;

        Z3_ast sides[] = { at[left - 1], at[right - 1] };
        Z3_ast value = x->op == o_add   ? z.mk_add (z.c, 2, sides)
                       : x->op == o_sub ? z.mk_sub (z.c, 2, sides)
                       : x->op == o_mul ? z.mk_mul (z.c, 2, sides)
                       : x->op == o_div ? z.mk_div (z.c, sides[0], sides[1])
                                        : z.mk_mod (z.c, sides[0], sides[1]);

        z.solver_assert (z.c, z.s, z.mk_eq (z.c, at[i], value));
    }

    for (uint32_t i = 0; i < q->facts.n; i++)
    {
        const struct fact *f = v.facts.at + q->facts.at[i];
        uint32_t left = mapget (&q->number, f->a);
        uint32_t right = mapget (&q->number, f->b);

        if (left && right)
            z.solver_assert (z.c, z.s,
                             relation (f->op, at[left - 1], at[right - 1]));
    }

    z.solver_assert (
        z.c, z.s,
        z.mk_not (z.c, relation (op, at[mapget (&q->number, a) - 1],
                                 at[mapget (&q->number, b) - 1])));

    bool good = z.solver_check (z.c, z.s) == Z3_L_FALSE;

    z.solver_pop (z.c, z.s, 1);

    return good;
}

/* Read the answers of earlier runs.  */
static void
loadanswers (void)
{
    size_t size;
    char *text = cacheload (toolkey (), "proof", &size, &answersfile);

    isloaded = true;

    if (!text)
        return;

    for (size_t i = 0; i + 16 <= size; i += 16)
    {
        uint64_t entry[2];

        memcpy (entry, text + i, 16);

        if (entry[0])
            *mapat (&answers, entry[0]) = entry[1];
    }

    free (text);
}

void
proveclose (void)
{
    if (!ischanged)
        return;

    uint64_t *all = zeros (answers.n, 2 * sizeof *all);
    uint32_t n = 0;

    for (uint32_t i = 0; i < answers.cap; i++)
        if (answers.keys[i])
        {
            all[n++] = answers.keys[i];
            all[n++] = answers.values[i];
        }

    char *new = cachesave (toolkey (), "proof", all, (size_t)n * 8);

    if (new && answersfile && strcmp (new, answersfile))
        unlink (answersfile);
    done (all);
}

/* Return whether Z3 proves `a op b`, now or in an earlier run.  */
bool
byz3 (uint8_t op, uint32_t a, uint32_t b)
{
    struct question q = { 0 };

    if (!isloaded)
        loadanswers ();

    gather (&q, a, b);
    keyadd (&q.key, moststeps, sizeof moststeps);
    keynum (&q.key, op);

    /* The question only depends on numbers of its own.  */
    for (uint32_t i = 0; i < q.exprs.n; i++)
    {
        const struct shown *x = v.all.at + q.exprs.at[i];
        wide_t range[] = { x->low, x->high };

        keyadd (&q.key, range, sizeof range);
        keynum (&q.key, x->shape * 64 + x->op);

        if (x->shape == h_bin && x->op <= o_rem)
        {
            keynum (&q.key, mapget (&q.number, x->a));
            keynum (&q.key, mapget (&q.number, x->b));
        }
    }

    for (uint32_t i = 0; i < q.facts.n; i++)
    {
        const struct fact *f = v.facts.at + q.facts.at[i];

        keynum (&q.key, f->op);
        keynum (&q.key, mapget (&q.number, f->a));
        keynum (&q.key, mapget (&q.number, f->b));
    }

    uint32_t *at = mapat (&answers, q.key.a | 1), rest = q.key.b << 2;

    if (*at && *at >> 2 == rest >> 2)
        proofs.fromcache++;
    else
    {
        *at = rest | (ask (&q, op, a, b) ? 2 : 1);
        ischanged = true;
    }

    vecdrop (&q.exprs);
    vecdrop (&q.facts);
    mapdrop (&q.number);

    return (*at & 3) == 2;
}

/* Return whether Z3 proves that E is TRUTH.  */
bool
asked (uint32_t e, bool truth)
{
    struct shown x = v.all.at[e];

    if (x.shape == h_not)
        return asked (x.a, !truth);

    if (x.shape == h_bin && (x.op == o_and || x.op == o_or))
        return (x.op == o_and) == truth
                   ? asked (x.a, truth) && asked (x.b, truth)
                   : asked (x.a, truth) || asked (x.b, truth);

    if (x.shape != h_bin || x.op < o_eq || x.op > o_le)
        return false;

    struct fact f = told (&x, truth);

    return byz3 (f.op, f.a, f.b);
}
