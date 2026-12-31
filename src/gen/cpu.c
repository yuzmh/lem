/* cpu.c - Assembly.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <stdlib.h>
#include <string.h>

__typeof__ (asms) asms;

/* Assembly.  */

/* Return the text that the argument I of the call N is.  */
static sym_t
textarg (node_t n, uint32_t i)
{
    node_t x = countof (N (n)->b) > i ? itemof (N (n)->b, i) : 0;

    if (!x || N (x)->kind != n_text)
        fail (pos_ (n), "the name of a register is expected, as in "
                        "`in(\"eax\") x`");

    return N (x)->a;
}

/* Fail if TEXT names more registers than the N that are there.  */
static void
checkasm (const char *text, uint32_t n, uint32_t pos)
{
    for (const char *c = text; (c = strchr (c, '{')); c++)
        if (c[1] >= '0' && c[1] <= '9' && strtoul (c + 1, NULL, 10) >= n)
            fail (pos, "`{%lu}` is no argument", strtoul (c + 1, NULL, 10));
}

val_t
assembly (list_t args, uint32_t pos)
{
    uint32_t count = countof (args), nouts = 0;
    asm_t new = { 0 };
    opnd_t in[count + 1];
    uint32_t names[count + 1], places[count + 1], types_[count + 1];
    uint32_t nnames = 0;

    needscap (bit (i_asm), "assembly", pos);

    if (!count || N (itemof (args, 0))->kind != n_text)
        fail (pos, "the text of the instructions comes first");

    new.text = N (itemof (args, 0))->a;

    /* First what goes in, then what comes out, then what changes.  */
    for (uint32_t i = 1; i < count; i++)
    {
        const tree_t *x = N (itemof (args, i));
        node_t call = x->kind == n_reg ? x->a : itemof (args, i);
        sym_t what = N (call)->kind == n_call ? identof (N (call)->a) : 0;
        bool isboth = what == name_inout;

        if (x->kind != n_reg)
        {
            if (what != name_clobber)
                fail (x->pos, "expected in, out, inout or clobber");

            names[nnames++] = textarg (call, 0);
            continue;
        }

        if (isboth || what == name_in)
        {
            val_t v = hold (expr (x->b, 0), pos);

            v = coerce (v, fixed (baseof (v.t)), pos);

            if (!isscalar (v.t) || isfat (v.t))
                fail (x->pos, "a register has a number or a pointer");

            if (!isboth)
                push (&new.order, new.in.n * 2);

            in[new.in.n] = v.o;
            push (&new.in, textarg (call, 0));
            push (&new.ties, 0);
        }
        else if (what != name_out)
            fail (x->pos, "expected in, out, inout or clobber");
    }

    uint32_t nins = 0, nregs = 0;

    for (uint32_t i = 1; i < count; i++)
    {
        const tree_t *x = N (itemof (args, i));
        sym_t what = x->kind == n_reg ? N (N (x->a)->a)->a : name_clobber;

        if (what == name_clobber)
            continue;

        uint32_t nth = nregs++;

        if (what != name_out)
            nins++;

        if (what == name_in)
            continue;

        if (what == name_inout)
            new.ties.at[nins - 1] = nouts + 1;

        /* It stands where the argument does.  */
        push (&new.order, 0);
        memmove (new.order.at + nth + 1, new.order.at + nth,
                 (new.order.n - 1 - nth) * sizeof *new.order.at);
        new.order.at[nth] = nouts * 2 + 1;

        uint32_t p = place (x->b);
        type_t t = placetype (p);

        if (!t || !isscalar (t) || isfat (t) || T (t)->kind == t_refine
            || T (t)->kind == t_ref || T (t)->kind == t_bool
            || T (t)->kind == t_fn)
            fail (x->pos, "this needs a variable with a number or a pointer, "
                          "whose type is known");

        if (M->places.at[p].n || !M->locals.at[M->places.at[p].local].islate)
            needsmut (p, pos);

        push (&new.out, textarg (x->a, 0));
        places[nouts] = p;
        types_[nouts++] = t;
    }

    checkasm (textof (new.text), nregs, pos);
    new.clobbers = listof (names, nnames);

    uint32_t l = 0, dst = 0;

    if (nouts)
    {
        type_t t = typetuple (listof (types_, nouts));

        layout (t);
        l = temp (t, pos);
        dst = placeof (l);
    }

    uint32_t list = M->lists.n;

    push (&M->lists, new.in.n);

    for (uint32_t i = 0; i < new.in.n; i++)
        push (&M->lists, in[i]);

    opnd_t a = addconst (
        M, (constant_t){ .type = ty_usize, .kind = c_asm, .a = asms.n });

    asms.at[asms.n++] = new;
    add ((stmt_t){ .kind = s_asm, .dst = dst, .a = a, .list = list }, pos);

    for (uint32_t i = 0; i < nouts; i++)
    {
        uint32_t from = stepto (placeof (l), p_field, i, types_[i]);

        storeto (places[i], (val_t){ opnd (v_copy, from), types_[i] }, pos);
    }

    return (val_t){ 0, ty_unit };
}
