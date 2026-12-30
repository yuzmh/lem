/* cpu.c - What only the processor can do: atomics and assembly.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <stdlib.h>
#include <string.h>

__typeof__ (asms) asms;

/* Atomics.  */

/* Return the order that the name N says, or -1.  */
static int
orderof (node_t n)
{
    static const char *const names[]
        = { "relaxed", "acquire", "release", "acqrel", "seqcst" };

    if (N (n)->kind != n_name || N (n)->c || findname (n))
        return -1;

    for (int i = 0; i < 5; i++)
        if (!strcmp (names[i], textof (N (n)->a)))
            return i;

    return -1;
}

/* Return a new statement of kind OP.  Its result is a T, if this is not 0.  */
static stmt_t *
atom (uint8_t op, uint8_t order, uint32_t p, type_t t, uint32_t *result,
      uint32_t pos)
{
    uint32_t dst = 0;

    *result = t ? temp (t, pos) : 0;

    if (t)
        dst = placeof (*result);

    stmt_t *s = put (s_atomic, pos);

    s->op = op;
    s->why = order;
    s->place = p;
    s->dst = dst;

    return s;
}

val_t
fence (list_t args, uint32_t pos)
{
    int order = countof (args) == 1 ? orderof (itemof (args, 0)) : -1;
    uint32_t l;

    if (order < or_acquire)
        fail (pos,
              "write `atomic::fence(order)` with acquire, release, acqrel or "
              "seqcst");

    needs (g->env.feats, bit (i_atomic), pos);
    atom (at_fence, order, 0, 0, &l, pos);

    return (val_t){ 0, ty_unit };
}

val_t
newatomic (list_t args, type_t want, uint32_t pos)
{
    want = baseof (want);

    if (countof (args) != 1)
        fail (pos, "`atomic::new` has one parameter");

    val_t v = expr (itemof (args, 0),
                    T (want)->kind == t_atomic ? T (want)->of : 0);

    if (T (want)->kind == t_atomic)
        v = coerce (v, T (want)->of, pos);

    type_t t = typeatomic (fixed (v.t), pos);

    needs (g->env.feats, bit (i_atomic), pos);

    return make (t, 0, &v, 1, pos);
}

bool
callatomic (uint32_t p, sym_t name, list_t args, uint32_t pos, val_t *v)
{
    static const struct
    {
        const char *name;
        uint8_t count;
    } all[] = {
        [at_load] = { "load", 0 }, [at_store] = { "store", 1 },
        [at_swap] = { "swap", 1 }, [at_add] = { "add", 1 },
        [at_sub] = { "sub", 1 },   [at_and] = { "and", 1 },
        [at_or] = { "or", 1 },     [at_xor] = { "xor", 1 },
        [at_min] = { "min", 1 },   [at_max] = { "max", 1 },
        [at_cas] = { "cas", 2 },
    };

    type_t t = T (baseof (placetype (p)))->of;
    uint8_t kind = T (t)->kind;
    int op = 0, order = or_seqcst;

    while (op < at_fence && strcmp (all[op].name, textof (name)))
        op++;

    if (op == at_fence)
        return false;

    uint32_t n = all[op].count, l;

    if (countof (args) == n + 1)
        order = orderof (itemof (args, n));

    if ((countof (args) != n && countof (args) != n + 1) || order < 0)
        fail (pos, "`%s` has %u parameters, and an order such as `relaxed`",
              all[op].name, n);

    if ((op == at_load && (order == or_release || order == or_acqrel))
        || (op == at_store && (order == or_acquire || order == or_acqrel)))
        fail (pos, "a `%s` cannot have this order", all[op].name);

    if (g->mode)
        fail (pos, "a condition cannot read what changes at any time");

    bool isbits = op >= at_and && op <= at_xor;

    if (op >= at_add && op <= at_max && kind != t_int
        && !(isbits && kind == t_bool))
        fail (pos, "an `%s` has no function `%s`",
              typetext (baseof (placetype (p))), all[op].name);

    val_t a[2] = { { 0, 0 }, { 0, 0 } };

    for (uint32_t i = 0; i < n; i++)
        a[i] = hold (exprto (itemof (args, i), t), pos);

    stmt_t *s = atom (op, order, p, op == at_store ? 0 : t, &l, pos);

    s->a = a[0].o;
    s->b = a[1].o;
    *v = op == at_store ? (val_t){ 0, ty_unit }
                        : (val_t){ opnd (v_copy, placeof (l)), t };

    return true;
}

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
    nums_t in = { 0 }, names = { 0 }, places = { 0 }, types_ = { 0 };

    needscap (bit (i_asm), "assembly", pos);

    if (!count || N (itemof (args, 0))->kind != n_text)
        fail (pos, "the text of the instructions comes first");

    new.text = N (itemof (args, 0))->a;

    /* First what goes in, then what comes out, then what changes.  */
    for (uint32_t i = 1; i < count; i++)
    {
        const tree_t *x = N (itemof (args, i));
        node_t call = x->kind == n_reg ? x->a : itemof (args, i);
        const char *what
            = N (call)->kind == n_call && N (N (call)->a)->kind == n_name
                  ? textof (N (N (call)->a)->a)
                  : "";
        bool isboth = !strcmp (what, "inout");

        if (x->kind != n_reg)
        {
            if (strcmp (what, "clobber"))
                fail (x->pos, "expected in, out, inout or clobber");

            push (&names, textarg (call, 0));
            continue;
        }

        if (isboth || !strcmp (what, "in"))
        {
            val_t v = hold (expr (x->b, 0), pos);

            v = coerce (v, fixed (baseof (v.t)), pos);

            if (!isscalar (v.t) || isfat (v.t))
                fail (x->pos, "a register has a number or a pointer");

            if (!isboth)
                push (&new.order, new.in.n * 2);

            push (&new.in, textarg (call, 0));
            push (&new.ties, 0);
            push (&in, v.o);
        }
        else if (strcmp (what, "out"))
            fail (x->pos, "expected in, out, inout or clobber");
    }

    uint32_t nins = 0, nregs = 0;

    for (uint32_t i = 1; i < count; i++)
    {
        const tree_t *x = N (itemof (args, i));
        const char *what
            = x->kind == n_reg ? textof (N (N (x->a)->a)->a) : "clobber";

        if (!strcmp (what, "clobber"))
            continue;

        uint32_t nth = nregs++;

        if (strcmp (what, "out"))
            nins++;

        if (!strcmp (what, "in"))
            continue;

        if (!strcmp (what, "inout"))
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
        push (&places, p);
        push (&types_, t);
        nouts++;
    }

    checkasm (textof (new.text), nregs, pos);
    new.clobbers = listof (names.at, names.n);

    uint32_t l = 0, dst = 0;

    if (nouts)
    {
        type_t t = typetuple (listof (types_.at, nouts));

        layout (t);
        l = temp (t, pos);
        dst = placeof (l);
    }

    uint32_t list = M->lists.n;

    push (&M->lists, in.n);

    for (uint32_t i = 0; i < in.n; i++)
        push (&M->lists, in.at[i]);

    opnd_t a = addconst (
        M, (constant_t){ .type = ty_usize, .kind = c_asm, .a = asms.n });

    asms.at[asms.n++] = new;

    stmt_t *s = put (s_asm, pos);

    s->dst = dst;
    s->a = a;
    s->list = list;

    for (uint32_t i = 0; i < nouts; i++)
    {
        uint32_t from = stepto (placeof (l), p_field, i, types_.at[i]);

        storeto (places.at[i], (val_t){ opnd (v_copy, from), types_.at[i] },
                 pos);
    }

    vecdrop (&in);
    vecdrop (&names);
    vecdrop (&places);
    vecdrop (&types_);

    return (val_t){ 0, ty_unit };
}
