/* macro.c - Quotations, and calls of macros.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "gen/gen.h"
#include <string.h>

/* Macros.  */

/* Remember the expressions that a quotation inserts.  */
static node_t
collectnode (node_t n, void *list)
{
    nums_t *l = list;

    push (l, n);

    return 0;
}

/* Return whether the code in work is that of a macro, or of a function that
   helps one: it takes or returns trees, which nothing else has.  */
static bool
ismacro (void)
{
    const instinfo_t *f = F (g->inst);

    if (!g->inst || !f->decl)
        return false;

    bool is = f->result == ty_tree;

    each (p, f->params)
        is |= p == ty_tree;

    return is || N (D (f->decl)->node)->ismacro;
}

val_t
quote (node_t n)
{
    const tree_t *x = N (n);
    nums_t found = { 0 };

    if (!ismacro ())
        fail (x->pos, "only a macro can quote");

    copytree (x->a, 0, collectnode, &found);

    opnd_t ops[found.n + 1];

    for (uint32_t i = 0; i < found.n; i++)
        ops[i] = exprto (found.at[i], ty_tree).o;

    uint32_t list = M->lists.n;

    push (&M->lists, 1 + 2 * found.n);
    push (&M->lists, x->a);

    for (uint32_t i = 0; i < found.n; i++)
    {
        push (&M->lists, found.at[i]);
        push (&M->lists, ops[i]);
    }

    vecdrop (&found);

    return give ((stmt_t){ .kind = s_quote, .list = list }, ty_tree, x->pos);
}

/* Return what OP makes of A and B, which is a T.  */
static val_t
treeval (uint8_t op, opnd_t a, opnd_t b, type_t t, uint32_t pos)
{
    return give ((stmt_t){ .kind = s_tree, .op = op, .a = a, .b = b }, t, pos);
}

val_t
jointrees (val_t a, val_t b, uint32_t pos)
{
    return treeval (tr_add, a.o, b.o, ty_tree, pos);
}

val_t
maketree (sym_t name, list_t args, uint32_t pos)
{
    static const uint16_t names[]
        = { name_ident, name_text, name_number, name_error };

    uint32_t count = countof (args);

    if (!ismacro () || !count)
        return (val_t){ 0, 0 };

    for (int i = 0; i < 4; i++)
    {
        /* A name can have a number at its end, and a text another one.  */
        if (name != names[i] || count > (i <= tr_text ? 2 : 1))
            continue;

        type_t want = i == tr_number ? ty_usize : typeref (ty_str, false);
        val_t v = exprto (itemof (args, 0), want);

        if (i != tr_error)
        {
            v = hold (v, pos);

            type_t second = i == tr_ident ? ty_usize : want;
            opnd_t b = 0;

            if (count > 1)
                b = hold (exprto (itemof (args, 1), second), pos).o;

            return treeval (i, v.o, b, ty_tree, pos);
        }

        add ((stmt_t){ .kind = s_tree, .op = tr_error, .a = v.o }, pos);
        stop (e_stop);

        return (val_t){ 0, ty_never };
    }

    return (val_t){ 0, 0 };
}

val_t
asktree (uint32_t at, sym_t name, list_t args, uint32_t pos)
{
    static const struct
    {
        uint16_t name;
        uint8_t op, args;
        type_t type;
    } all[] = {
        { name_name, tr_name, 0, 0 },
        { name_isenum, tr_isenum, 0, ty_bool },
        { name_count, tr_count, 0, ty_usize },
        { name_field, tr_field, 1, ty_tree },
        { name_type, tr_type, 0, ty_tree },
        { name_istext, tr_istext, 0, ty_bool },
        { name_has, tr_has, 1, ty_bool },
        { name_text, tr_said, 0, 0 },
    };

    for (size_t i = 0; i < sizeof all / sizeof *all; i++)
    {
        if (all[i].name != name || all[i].args != countof (args))
            continue;

        opnd_t o = loadfrom (at, pos).o;
        type_t text = typeref (ty_str, false);
        type_t want = all[i].op == tr_has ? text : ty_usize;
        opnd_t b = countof (args) ? exprto (itemof (args, 0), want).o : 0;
        type_t t = all[i].type ? all[i].type : text;

        return treeval (all[i].op, o, b, t, pos);
    }

    fail (pos, "a tree has no function `%s`", textof (name));
}

/* Return the type that the expression N looks like, such as `[u8; 4]`.  */
static node_t
astype (node_t n)
{
    const tree_t *x = N (n);

    switch (x->kind)
    {
    case n_ref:
        return addnode (n_ref, x->op, x->pos, astype (x->a), 0, 0, 0);

    case n_array:
        if (countof (x->a) == 1)
            return addnode (n_slice, 0, x->pos, astype (itemof (x->a, 0)), 0, 0,
                            0);
        break;

    case n_repeat:
        return addnode (n_repeat, 0, x->pos, astype (x->a), x->b, 0, 0);

    case n_tuple:
    {
        uint32_t all[countof (x->a) + 1];

        each (y, x->a)
            all[i_y] = astype (y);

        return addnode (n_tuple, 0, x->pos, listof (all, countof (x->a)), 0, 0,
                        0);
    }

    case n_name:
    case n_slice:
    case n_ptr:
    case n_sign:
    case n_dyn:
        return n;
    }

    fail (x->pos, "a type is expected");
}

list_t
checkmacro (decl_t d, list_t args, uint32_t pos, int first, int result)
{
    const tree_t *x = N (D (d)->node);
    const char *name = textof (D (d)->name);
    uint32_t n = countof (x->c), count = countof (args), all[count + 1];
    node_t last = n ? N (itemof (x->c, n - 1))->b : 0;
    bool isopen = last && N (last)->kind == n_slice;
    int made = treekind (itemof (x->d, 0));

    if (isopen ? count + 1 < n : count != n)
        fail (pos, "`%s` needs %s%u argument%s", name,
              isopen ? "at least " : "", n - isopen,
              n - isopen == 1 ? "" : "s");

    if ((made == 4) != (result == 4))
        fail (pos,
              result == 4 ? "`%s` makes no items, which are expected here"
                          : "`%s` makes items, and no value",
              name);

    if (first && treekind (N (itemof (x->c, 0))->b) != first)
        fail (pos, "`%s` has no parameter of the type Item", name);

    each (a, args)
    {
        bool isrest = isopen && i_a >= n - 1;
        node_t t = isrest ? N (last)->a : N (itemof (x->c, i_a))->b;

        all[i_a] = treekind (t) == 2 ? astype (a) : a;

        if (treekind (t) == 3 && N (a)->kind < n_fn)
            fail (N (a)->pos, "`%s` stands before an item, as an attribute",
                  name);
    }

    return listof (all, count);
}

/* Return the text that is number I of ARGS as an operand, or 0 without one.  It
   has to be known here, as the check does not carry it along.  */
static opnd_t
saying (list_t args, uint32_t i)
{
    if (i >= countof (args))
        return 0;

    const tree_t *x = N (itemof (args, i));

    if (x->kind != n_text)
        fail (x->pos, "this has to be a text, such as \"it is empty\"");

    return expr (itemof (args, i), 0).o;
}

val_t
macro (node_t n, type_t want)
{
    /* What a call makes, and the expansion before that, for each time that its
       function is generated.  */
    static map_t known;
    static vec (struct {
        node_t made;
        uint32_t before;
    }) all;
    static uint32_t depth;
    const tree_t *x = N (n);
    const tree_t *path = N (x->a);
    sym_t name = identof (x->a);

    needs (g->env.feats, bit (i_macro), x->pos);

    if (name == name_assert && (countof (x->b) == 1 || countof (x->b) == 2))
    {
        val_t v = exprto (itemof (x->b, 0), ty_bool);

        ensurethat (v, y_assert, saying (x->b, 1), x->pos);

        return (val_t){ 0, ty_unit };
    }

    if (name == name_panic && countof (x->b) <= 1)
    {
        ensurethat (number (ty_bool, 0), y_panic, saying (x->b, 0), x->pos);
        stop (e_stop);

        return (val_t){ 0, ty_never };
    }

    if (name == name_asm)
        return assembly (x->b, x->pos);

    decl_t d = macroof (x->a, g->env.mod);

    if (!d && name == name_panic)
        fail (x->pos, "`panic!` takes one text at most");

    if (!d)
        fail (x->pos, "there is no macro `%s`",
              path->kind == n_name ? textof (path->a) : "");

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

    uint32_t before = g->made, at = g->at, i = mapget (&known, n);

    if (!i)
    {
        list_t args = checkmacro (d, x->b, x->pos, 0, 1);
        uint32_t own = expansions.n;
        node_t made
            = expand (instof (d, 0, 0), args, x->pos, path->mark, false);

        push (&all, (__typeof__ (*all.at)){ made, own });
        *mapat (&known, n) = i = all.n;
    }

    /* What is wrong with the values is so where the user wrote them, and not
       in the code of another cask.  */
    if (!at && !isours (d))
        g->at = x->pos;

    g->made = all.at[i - 1].before;
    v = expr (all.at[i - 1].made, want);
    g->made = before;
    g->at = at;
    untrap (&t);
    depth--;

    return v;
}
