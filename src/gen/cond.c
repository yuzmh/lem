/* cond.c - Conditions that types and functions have.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <string.h>

/* Contracts.  */

/* Return whether the condition N can be an assumption: no part of it could be
   without a value.  */
static bool
isplain (node_t n)
{
    const tree_t *x = N (n);

    switch (x->kind)
    {
    case n_int:
    case n_bool:
    case n_name:
        return true;
    case n_field:
    case n_cast:
    case n_un:
    case n_deref:
        return isplain (x->a);
    case n_method:
        return !strcmp (textof (x->b), "len") && !countof (x->c)
               && isplain (x->a);
    case n_bin:
        return x->op != o_div && x->op != o_rem && x->op != o_shl
               && x->op != o_shr && x->op != o_either && x->op != o_both
               && isplain (x->a) && isplain (x->b);
    }

    return false;
}

/* Check the condition N, or assume it if this is mode 2.  */
void
require (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind == n_bin && x->op == o_both)
    {
        require (x->a);
        require (x->b);

        return;
    }

    if (g->mode == 2 && !isplain (n))
        return;

    val_t v = exprto (n, ty_bool);
    stmt_t *s = put (g->mode == 2 ? s_assume : s_check, x->pos);

    s->a = v.o;
    s->why = g->why;
    s->check = g->mode == 2 ? x_never : x_open;
}

/* Let names mean what they do in E, until `back`.  Errors are those of POS, as
   whoever has to keep a condition is there.  */
struct outside
inside (env_t e, uint8_t mode, uint8_t why, uint32_t pos)
{
    struct outside o
        = { g->env, g->granted, g->hidden, g->vars.n, g->at, g->mode, g->why };

    if (!g->at)
        g->at = pos;

    g->env = e;
    g->granted = 0;
    g->hidden = g->vars.n;
    g->mode = mode;
    g->why = why;

    return o;
}

void
back (struct outside o)
{
    g->env = o.env;
    g->granted = o.granted;
    g->hidden = o.hidden;
    g->vars.n = o.nvars;
    g->at = o.at;
    g->mode = o.mode;
    g->why = o.why;
}

/* Check or assume all conditions of the attribute NAME.  */
void
requireall (list_t attrs, const char *name)
{
    each (a, attrs)
        if (!strcmp (textof (N (a)->a), name))
            each (x, N (a)->b)
                require (x);
}

/* Check or assume that LOCAL fits the refinement T.  */
void
refined (type_t t, uint32_t local, uint8_t mode, uint32_t pos)
{
    decl_t d = T (t)->decl;
    env_t e = { D (d)->mod, 0, D (d)->generics, T (t)->args, D (d)->feats };
    struct outside o = inside (e, mode, y_refine, pos);

    bindname (symof ("self"), 0, local);
    require (N (D (d)->node)->d);
    back (o);
}

/* Return whether T is a struct with an invariant.  */
bool
hasinv (type_t t)
{
    return T (t)->kind == t_struct && attrof (D (T (t)->decl)->attrs, "inv");
}

/* Check or assume the invariant of the struct in PLACE.  */
void
invariant (uint32_t place, uint8_t mode, uint32_t pos)
{
    type_t t = placetype (place);
    decl_t d = T (t)->decl;
    env_t e = { D (d)->mod, t, D (d)->generics, T (t)->args, D (d)->feats };

    if (g->mode)
        return;

    val_t r = refto (place, false, pos);
    uint32_t l = keep (r, pos);
    struct outside o = inside (e, mode, y_inv, pos);

    bindname (symof ("self"), 0, l);
    requireall (D (d)->attrs, "inv");
    back (o);
}

/* Return whether the tree N reads the field NAME of self.  */
static bool
mentions (node_t n, sym_t name)
{
    const tree_t *x = N (n);

    switch (x->kind)
    {
    case n_field:
        return x->b == name || mentions (x->a, name);
    case n_bin:
    case n_index:
        return mentions (x->a, name) || mentions (x->b, name);
    case n_un:
    case n_cast:
    case n_deref:
    case n_method:
        return mentions (x->a, name);
    case n_int:
    case n_bool:
    case n_name:
        return false;
    }

    return true;
}

/* For each struct with an invariant around PLACE whose invariant reads this
   field: check it, or fail if PLACE is to be borrowed.  */
void
guard (uint32_t place, bool isborrow, uint32_t pos)
{
    place_t p = M->places.at[place];
    type_t t = M->locals.at[p.local].type;

    for (uint32_t i = 0; i < p.n; i++)
    {
        proj_t x = M->projs.at[p.first + i];
        type_t base = baseof (t);

        if (x.kind == p_field && hasinv (base))
        {
            decl_t d = T (base)->decl;
            sym_t name = N (itemof (N (D (d)->node)->c, x.a))->a;
            bool isread = false;

            each (a, D (d)->attrs)
                if (!strcmp (textof (N (a)->a), "inv"))
                    each (y, N (a)->b)
                        isread |= mentions (y, name);

            if (isread && isborrow)
                fail (pos,
                      "`%s` is part of an invariant, so nobody can borrow "
                      "it with &mut",
                      textof (name));

            if (isread)
            {
                push (&M->places, (place_t){ p.local, base, p.first, i });
                invariant (M->places.n - 1, 1, pos);
            }
        }

        /* The type behind this step.  */
        switch (x.kind)
        {
        case p_deref:
        case p_index:
            t = T (base)->of;
            break;
        case p_field:
            t = itemof (T (base)->kind == t_range   ? layout (base)->fields
                        : T (base)->kind == t_tuple ? T (base)->args
                                                    : layout (base)->fields,
                        x.a);
            break;
        case p_variant:
            t = itemof (layout (base)->fields, x.a);
            break;
        }
    }
}
