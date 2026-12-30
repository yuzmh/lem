/* macro.c - Quotations, and calls of macros.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <stdlib.h>
#include <string.h>

/* Macros.  */

/* Remember the names that a quotation inserts.  */
static node_t
collectname (sym_t name, void *list)
{
    nums_t *l = list;

    for (uint32_t i = 0; i < l->n; i++)
        if (l->at[i] == name)
            return 0;

    push (l, name);

    return 0;
}

val_t
quote (node_t n)
{
    const tree_t *x = N (n);
    nums_t found = { 0 }, ops = { 0 };

    if (!g->inst || !F (g->inst)->decl
        || !N (D (F (g->inst)->decl)->node)->ismacro)
        fail (x->pos, "only a macro can quote");

    copytree (x->a, 0, collectname, &found);

    for (uint32_t i = 0; i < found.n; i++)
    {
        node_t name = addnode (n_name, 0, x->pos, found.at[i], 0, 0, 0);

        push (&ops, exprto (name, ty_tree).o);
    }

    uint32_t l = temp (ty_tree, x->pos), dst = placeof (l);
    uint32_t list = M->lists.n;

    push (&M->lists, 1 + 2 * found.n);
    push (&M->lists, x->a);

    for (uint32_t i = 0; i < found.n; i++)
    {
        push (&M->lists, found.at[i]);
        push (&M->lists, ops.at[i]);
    }

    stmt_t *s = put (s_quote, x->pos);

    s->dst = dst;
    s->list = list;
    vecdrop (&found);
    vecdrop (&ops);

    return (val_t){ opnd (v_copy, placeof (l)), ty_tree };
}

/* Return the value of `name!(arguments)`.  */
val_t
macro (node_t n, type_t want)
{
    static uint32_t depth;
    const tree_t *x = N (n);
    const char *name = N (x->a)->c ? "" : textof (N (x->a)->a);
    sym_t rest;

    needs (g->env.feats, bit (i_macro), x->pos);

    if (!strcmp (name, "assert") && countof (x->b) == 1)
    {
        ensurethat (exprto (itemof (x->b, 0), ty_bool), y_assert, x->pos);

        return (val_t){ 0, ty_unit };
    }

    if (!strcmp (name, "panic") && !countof (x->b))
    {
        ensurethat (number (ty_bool, 0), y_panic, x->pos);
        stop (e_stop);

        return (val_t){ 0, ty_never };
    }

    if (!strcmp (name, "asm"))
        return assembly (x->b, x->pos);

    decl_t d = pathof (x->a, &g->env, &rest, NULL);

    if (!d || rest || D (d)->kind != n_fn || !N (D (d)->node)->ismacro)
        fail (x->pos, "there is no macro `%s`", textof (N (x->a)->a));

    if (countof (x->b) != countof (N (D (d)->node)->c))
        fail (x->pos, "`%s` has %u parameters", textof (D (d)->name),
              countof (N (D (d)->node)->c));

    if (depth > 64)
        fail (x->pos, "macros call one another too deeply");

    trap_t t;
    val_t v = { 0, 0 };

    depth++;

    if (!trapped (&t))
    {
        untrap (&t);
        depth--;
        note (x->pos, "in this call of the macro `%s`", textof (D (d)->name));
        leave ();
    }

    node_t made = expand (instof (d, 0, 0), x->b, x->pos);

    v = expr (made, want);
    untrap (&t);
    depth--;

    return v;
}
