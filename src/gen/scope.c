/* scope.c - Blocks, scopes and names.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <string.h>

/* Blocks and scopes.  */

void
jump (uint32_t to)
{
    block_t *b = M->blocks.at + g->cur;

    b->end = e_goto;
    b->to[0] = to;
}

void
branch (val_t v, uint32_t yes, uint32_t no)
{
    block_t *b = M->blocks.at + g->cur;

    b->end = e_if;
    b->cond = v.o;
    b->to[0] = yes;
    b->to[1] = no;

    /* After a value that never comes there is no branch.  */
    if (!v.o)
        b->end = e_stop;
}

/* Go on in a block that nothing reaches.  */
void
stop (uint8_t end)
{
    M->blocks.at[g->cur].end = end;
    g->cur = addblock (M);
}

void
enter (void)
{
    push (&g->scopes, g->owned.n);
    push (&g->scopes, g->vars.n);
}

void
leavescopes (uint32_t depth, uint32_t pos)
{
    for (uint32_t i = g->owned.n; i-- > g->scopes.at[depth];)
    {
        uint32_t l = g->owned.at[i];
        const local_t *x = M->locals.at + l;
        bool isdrop = x->type && !x->isapart && layout (x->type)->isdrop;
        bool isborrowed = x->isborrowed;

        if (isdrop)
            put (s_drop, pos)->place = placeof (l);

        if (isborrowed)
            put (s_dead, pos)->place = placeof (l);
    }
}

void
quit (uint32_t pos)
{
    leavescopes (g->scopes.n - 2, pos);

    /* What the program names should have a use.  */
    for (uint32_t i = g->scopes.at[g->scopes.n - 1]; i < g->vars.n; i++)
    {
        const local_t *l = M->locals.at + g->vars.at[i].local;

        /* One that is dropped may be there for this.  */
        if (!l->isread && l->name && !g->vars.at[i].mark && !g->mode
            && (!l->type || T (l->type)->state != 2
                || !layout (l->type)->isdrop))
            unused (g->env.feats, l->pos, "the variable", textof (l->name));
    }

    g->vars.n = g->scopes.at[--g->scopes.n];
    g->owned.n = g->scopes.at[--g->scopes.n];
}

/* End the scope at END, but keep V, which is at POS.  */
val_t
quitwith (val_t v, uint32_t pos, uint32_t end)
{
    if (v.o && kindof (v.o) != v_const)
    {
        /* The result belongs to the scope outside.  */
        uint32_t l = addlocal (M, v.t, 0, pos);

        storeto (placeof (l), v, pos);
        quit (end);
        push (&g->owned, l);

        return loadfrom (placeof (l), pos);
    }

    quit (end);

    return v;
}

void
bindname (sym_t name, uint32_t mark, uint32_t local)
{
    push (&g->vars, (struct var){ name, mark, local });
}

/* Return the local for the name N, or 0.  */
uint32_t
findname (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind != n_name || x->b || x->c)
        return 0;

    for (uint32_t i = g->vars.n; i-- > g->hidden;)
        if (g->vars.at[i].name == x->a && g->vars.at[i].mark == x->mark)
        {
            M->locals.at[g->vars.at[i].local].isread = true;

            return g->vars.at[i].local;
        }

    /* `self` and `result` of a contract that a macro wrote.  */
    if (x->mark && g->mode)
        for (uint32_t i = g->vars.n; i-- > g->hidden;)
            if (!g->vars.at[i].mark && g->vars.at[i].name == x->a
                && (!strcmp (textof (x->a), "self")
                    || !strcmp (textof (x->a), "result")))
                return g->vars.at[i].local;

    return outername (n);
}

decl_t
itemnamed (node_t n, uint8_t kind)
{
    sym_t rest = 0;
    decl_t d = N (n)->kind != n_name || findname (n)
                   ? 0
                   : pathof (n, &g->env, &rest, NULL);

    return d && !rest && D (d)->kind == kind ? d : 0;
}
