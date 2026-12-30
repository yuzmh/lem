/* body.c - Whole functions.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <stdlib.h>

/* Functions.  */

/* Begin the function I, whose result is a T.  */
struct gen *
begin (inst_t i, env_t e, type_t t)
{
    struct gen *new = lend (sizeof *new);

    if (!new)
        die ("there is no memory");

    new->before = g;
    new->inst = i;
    new->env = e;
    new->m = F (i)->mir = take (sizeof (mir_t));
    g = new;
    push (&M->places, (place_t){ 0 });
    push (&M->constants, (constant_t){ 0 });
    push (&M->lists, 0);
    push (&M->blocks, (block_t){ 0 });
    addlocal (M, t, 0, 0);
    g->cur = addblock (M);
    enter ();

    return g;
}

/* Give all numbers without a type an end, now that all their uses are known. */
void
closetypes (void)
{
    closefuns ();

    for (uint32_t i = 0; i < M->locals.n; i++)
        M->locals.at[i].type
            = M->locals.at[i].type ? fixed (M->locals.at[i].type) : ty_unit;

    for (uint32_t i = 1; i < M->places.n; i++)
    {
        place_t *p = M->places.at + i;

        p->type = p->n ? fixed (p->type) : M->locals.at[p->local].type;
    }

    for (uint32_t i = 1; i < M->constants.n; i++)
    {
        constant_t *c = M->constants.at + i;

        if (!T (c->type)->isopen)
            continue;

        c->type = fixed (c->type);

        if (wrap (c->type, c->bits) != c->bits)
            fail (c->a, "this number is not a `%s`", typetext (c->type));
    }
}

/* Forget the function in work.  */
void
finish (void)
{
    struct gen *old = g;

    g = old->before;
    vecdrop (&old->vars);
    vecdrop (&old->loops);
    vecdrop (&old->owned);
    vecdrop (&old->scopes);
    vecdrop (&old->indexed);
    giveback (old, sizeof *old);
}

/* Make the function that drops what its parameter points to.  */
static void
makeglue (inst_t i)
{
    type_t t = F (i)->glue;
    env_t e = { .feats = { ~0u, 0, u_allow }, .mod = 1 };

    begin (i, e, ty_unit);
    g->granted = f_unsafe;

    uint32_t p = addlocal (M, typeptr (t, true), 0, 0);
    const typeinfo_t *x = layout (t);

    M->locals.at[p].isparam = true;

#define target() deref (placeof (p))

    if (x->isown)
    {
        val_t v = refto (target (), true, 0);

        callinst (instof (dropof (t), t, x->args), &v, 1, 0);
    }

    if (x->kind == t_struct || x->kind == t_tuple || x->kind == t_closure)
        each (f, x->fields)
            if (layout (f)->isdrop)
            {
                uint32_t at = stepto (target (), p_field, i_f, f);

                put (s_drop, 0)->place = at;
            }

    if (x->kind == t_enum)
    {
        uint32_t tag = temp (tagof (t), 0), dst = placeof (tag);
        uint32_t from = target ();
        stmt_t *s = put (s_tag, 0);

        s->dst = dst;
        s->place = from;

        each (v, x->fields)
        {
            if (!layout (v)->isdrop)
                continue;

            uint32_t yes = addblock (M), no = addblock (M);
            val_t is = { opnd (v_copy, placeof (tag)), tagof (t) };

            branch (operate (o_eq, is, number (is.t, itemof (x->numbers, i_v)),
                             ty_bool, 0),
                    yes, no);
            g->cur = yes;

            each (f, T (v)->args)
                if (layout (f)->isdrop)
                {
                    uint32_t at = stepto (stepto (target (), p_variant, i_v, v),
                                          p_field, i_f, f);

                    put (s_drop, 0)->place = at;
                }

            jump (no);
            g->cur = no;
        }
    }

    if (x->kind == t_array && x->value)
    {
        /* All elements, one after another.  */
        uint32_t at = temp (ty_usize, 0), head = addblock (M);
        uint32_t body = addblock (M), end = addblock (M);

        storeto (placeof (at), number (ty_usize, 0), 0);
        jump (head);
        g->cur = head;

        val_t now = { opnd (v_copy, placeof (at)), ty_usize };

        branch (operate (o_lt, now, number (ty_usize, x->value), ty_bool, 0),
                body, end);
        g->cur = body;

        uint32_t element = stepto (target (), p_index, at, x->of);

        put (s_drop, 0)->place = element;
        now.o = opnd (v_copy, placeof (at));
        storeto (placeof (at),
                 operate (o_add, now, number (ty_usize, 1), ty_usize, 0), 0);
        jump (head);
        g->cur = end;
    }

#undef target

    M->blocks.at[g->cur].end = e_return;
    finish ();
}

/* Make the function I, which puts its parameters into a new generator.  */
static void
start (inst_t i)
{
    instinfo_t *f = F (i);
    decl_t d = f->decl;
    const tree_t *x = N (D (d)->node);
    env_t e = envof (d, f->self, f->args);
    const uint32_t *fields = NULL;

    begin (i, e, f->result);

    /* The body has the same numbers for the parameters.  */
    list_t types_ = layout (f->result)->fields;

    fields = gens.at[f->maker].fields;

    each (p, x->c)
    {
        uint32_t l = addlocal (M, itemof (f->params, i_p), N (p)->a, pos_ (p));

        M->locals.at[l].isparam = true;
    }

    storeto (stepto (placeof (0), p_field, 0, itemof (types_, 0)),
             number (itemof (types_, 0), 0), x->pos);

    each (p, x->c)
        if (fields[i_p + 1])
        {
            uint32_t k = fields[i_p + 1];

            storeto (stepto (placeof (0), p_field, k, itemof (types_, k)),
                     loadfrom (placeof (i_p + 1), pos_ (p)), pos_ (p));
        }

    stop (e_return);
    closetypes ();
    finish ();
}

void
generate (inst_t i)
{
    instinfo_t *f = F (i);

    if (f->glue && T (f->glue)->kind == t_gen)
    {
        makestep (i, T (f->glue)->value, true);
        return;
    }

    if (f->glue)
    {
        makeglue (i);
        return;
    }

    if (f->maker && f->part == g_next)
    {
        makestep (i, f->maker, false);
        return;
    }

    if (f->calls)
    {
        /* The call checks what its function asks for.  */
        uint32_t n = countof (f->params);
        val_t v[n + 1];

        begin (i, f->env, f->result);
        g->granted = f_unsafe;

        each (p, f->params)
            M->locals.at[addlocal (M, p, 0, 0)].isparam = true;

        for (uint32_t k = 0; k < n; k++)
        {
            M->locals.at[k + 1].name = symof (print ("%u", k));
            v[k] = loadfrom (placeof (k + 1), 0);
        }

        leavewith (callinst (f->calls, v, n, 0), 0);
        closetypes ();
        finish ();
        return;
    }

    if (f->maker && f->part == g_make)
    {
        start (i);
        return;
    }

    if (f->expr)
    {
        begin (i, f->env, f->result);
        leavewith (expr (f->expr, f->result), pos_ (f->expr));
        closetypes ();
        finish ();
        return;
    }

    decl_t d = f->decl;
    const tree_t *x = N (D (d)->node);
    env_t e = envof (d, f->self, f->args);
    node_t body = itemof (x->d, 1);

    begin (i, e, f->result);

    each (p, x->c)
    {
        uint32_t l = addlocal (M, itemof (f->params, i_p), N (p)->a, pos_ (p));

        M->locals.at[l].isparam = true;
        M->locals.at[l].ismut = N (p)->op;
        push (&g->owned, l);
        bindname (N (p)->a, N (p)->mark, l);
    }

    /* What callers have made sure of.  */
    if (attrof (D (d)->attrs, "pre"))
    {
        uint32_t locals[countof (x->c) + 1];

        each (p, x->c)
            locals[i_p] = i_p + 1;

        struct outside o = inside (e, 2, y_pre, x->pos);

        bindparams (d, locals);
        requireall (D (d)->attrs, "pre");
        back (o);
    }

    each (p, x->c)
    {
        type_t t = itemof (f->params, i_p);
        uint32_t at = placeof (i_p + 1);

        if (T (t)->kind == t_ref)
        {
            at = deref (at);
            t = T (t)->of;
        }

        if (hasinv (t))
            invariant (at, 2, 0);
    }

    if (f->maker)
    {
        firstyield (x->pos);
        exprto (body, ty_unit);
        leavewith ((val_t){ 0, ty_unit }, x->pos);
    }
    else
        leavewith (expr (body, f->result),
                   pos_ (N (body)->b ? N (body)->b : body));

    closetypes ();
    finish ();
}
