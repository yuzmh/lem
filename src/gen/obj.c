/* obj.c - Objects: a `dyn` trait, or all that can be called alike.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   An object is an address and that of a table.  The table has a head of three
   words, which are the function that ends the value, its size and its
   alignment, and then the functions of the trait.  */

#include "gen/gen.h"
#include <string.h>

__typeof__ (tables) tables;

/* Return whether the type N has the type Self somewhere.  */
static bool
hasself (node_t n)
{
    const tree_t *x = N (n);

    if (!n)
        return false;

    switch (x->kind)
    {
    case n_name:
        if (!x->c && !strcmp (textof (x->a), "Self"))
            return true;

        each (a, x->b)
            if (hasself (a))
                return true;

        return false;

    case n_ref:
    case n_ptr:
    case n_slice:
    case n_repeat:
        return hasself (x->a);

    case n_tuple:
    case n_sign:
        each (a, x->a)
            if (hasself (a))
                return true;
    }

    return false;
}

/* Return whether an object can call the function N of a trait.  */
static bool
isfordyn (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind != n_fn || !countof (x->c) || countof (x->b))
        return false;

    each (p, x->c)
    {
        const tree_t *y = N (p);

        if (i_p ? hasself (y->b)
                : strcmp (textof (y->a), "self") || N (y->b)->kind != n_ref)
            return false;
    }

    node_t result = itemof (x->d, 0);

    return !result || (N (result)->kind != n_some && !hasself (result));
}

/* A trait with its arguments, whose items an object has.  */
struct part
{
    decl_t trait;
    list_t args;
};

typedef vec (struct part) parts_t;

/* Add TRAIT<ARGS> to ALL, and then the traits that it needs.  */
static void
addparts (parts_t *all, decl_t trait, list_t args)
{
    env_t e = { .mod = D (trait)->mod,
                .names = D (trait)->generics,
                .args = args,
                .feats = D (trait)->feats };

    for (uint32_t i = 0; i < all->n; i++)
        if (typedyn (all->at[i].trait, all->at[i].args)
            == typedyn (trait, args))
            return;

    push (all, (struct part){ trait, args });

    each (s, N (D (trait)->node)->d)
    {
        sym_t rest;
        decl_t to = pathof (s, &e, &rest, NULL);

        if (to && !rest && D (to)->kind == n_trait && to != roleof (r_copy))
            addparts (all, to, boundargs (s, to, &e));
    }
}

/* Return the function that calls a T, a closure or a function, which is behind
   the first parameter, like SIGN.  */
static inst_t
throughof (type_t t, type_t sign)
{
    static map_t known;
    uint32_t *at = mapat (&known, (uint64_t)t << 32 | sign);

    if (*at)
        return *at;

    inst_t i = *at = insts.n++;
    list_t parts = T (sign)->args;
    uint32_t n = countof (parts), params[n];

    params[0] = typeref (t, false);

    for (uint32_t k = 1; k < n; k++)
        params[k] = itemof (parts, k - 1);

    *F (i) = (instinfo_t){
        .name = print ("<%s as %s>", typetext (t), typetext (sign)),
        .params = listof (params, n),
        .result = itemof (parts, n - 1),
        .env = g->env,
        .object = t,
        .istaken = true,
    };

    return i;
}

/* Return whether a T can be the object AS.  */
static bool
isobject (type_t t, type_t as, uint32_t pos)
{
    const typeinfo_t *x = T (as);

    if (!x->of)
        return implements (t, x->decl, x->args);

    if (!iscallable (t, x->of))
        return false;

    if (changes (t))
        fail (pos,
              "this closure changes what it uses, or can only be called "
              "once, so it is no `%s`",
              typetext (as));

    return true;
}

/* Return the table of the functions that T has for the object type AS.  */
static uint32_t
tableof (type_t t, type_t as)
{
    static map_t known;
    uint32_t *at = mapat (&known, (uint64_t)t << 32 | as);

    if (*at)
        return *at;

    uint32_t i = *at = tables.n++;
    parts_t parts = { 0 };
    nums_t list = { 0 };

    if (T (as)->of)
        push (&list, throughof (t, T (as)->of));
    else
        addparts (&parts, T (as)->decl, T (as)->args);

    for (uint32_t k = 0; k < parts.n; k++)
        each (x, N (D (parts.at[k].trait)->node)->c)
        {
            inst_t fn = 0;

            if (isfordyn (x))
            {
                decl_t d = methodin (t, parts.at[k].trait, parts.at[k].args,
                                     N (x)->a);
                struct fit f = { .d = d, .self = t };

                beginfit (&f, 0, 0);
                fn = instof (d, t, allknown (&f, N (x)->pos));
                F (fn)->istaken = true;
            }

            push (&list, fn);
        }

    inst_t end = layout (t)->isdrop ? glueof (t) : 0;

    if (end)
        F (end)->istaken = true;

    tables.at[i] = (table_t){ t, as, listof (list.at, list.n), end };
    vecdrop (&list);
    vecdrop (&parts);

    return i;
}

/* Return the pointer or the reference V to a value as a WANT, one to an
   object.  */
static val_t
withtable (val_t v, type_t want, uint32_t pos)
{
    type_t of = T (v.t)->of, as = T (want)->of;
    constant_t c = { .type = ty_usize, .kind = c_table };

    c.bits = c.a = tableof (of, as);
    M->haslinks = true;

    val_t parts[] = { v, { addconst (M, c), ty_usize } };

    return make (want, 0, parts, 2, pos);
}

bool
toobject (val_t *v, type_t want, uint32_t pos)
{
    type_t from = T (v->t)->of, as = T (want)->of;

    if (T (as)->kind != t_dyn || isfat (v->t))
        return false;

    if (!isobject (from, as, pos))
        fail (pos,
              T (as)->of ? "`%s` is no `%s`"
                         : "`%s` has no impl of the trait `%s`",
              typetext (from), typetext (as) + strlen ("dyn "));

    *v = withtable (*v, want, pos);

    return true;
}

bool
toowner (val_t *v, type_t want, uint32_t pos)
{
    const typeinfo_t *from = T (v->t), *to = T (want);
    type_t of = 0, as = 0;

    if (!attrof (D (from->decl)->attrs, "dyn"))
        return false;

    each (a, to->args)
    {
        type_t old = itemof (from->args, i_a);

        if (a == old)
            continue;

        if (as || T (a)->kind != t_dyn || T (old)->kind == t_dyn)
            return false;

        of = old;
        as = a;
    }

    if (!isobject (of, as, pos))
        fail (pos,
              T (as)->of ? "`%s` is no `%s`"
                         : "`%s` has no impl of the trait `%s`",
              typetext (of), typetext (as) + strlen ("dyn "));

    /* The new one has all parts of the old one, which does not end.  */
    uint32_t l = keep (*v, pos), n = countof (layout (want)->fields);
    val_t parts[n + 1];

    M->locals.at[l].isapart = true;

    each (f, layout (want)->fields)
    {
        type_t old = itemof (layout (from - types.at)->fields, i_f);
        uint32_t p = stepto (placeof (l), p_field, i_f, old);

        parts[i_f] = isempty (old) ? (val_t){ 0, old } : loadfrom (p, pos);

        if (f == old)
            continue;

        if (T (f)->kind != t_ptr || T (f)->of != as || T (old)->of != of)
            fail (pos,
                  "`%s` cannot own an object, as its field `%s` is no "
                  "pointer to it",
                  typetext (want), partname (want, -1, i_f));

        parts[i_f] = withtable (parts[i_f], f, pos);
    }

    *v = make (want, 0, parts, n, pos);

    return true;
}

val_t
tableword (uint32_t p, uint32_t i, uint32_t pos)
{
    val_t at = castto (lengthof (p, pos), typeptr (ty_usize, false), pos);
    val_t n = number (ty_usize, i);

    at = give ((stmt_t){ .kind = s_offset, .a = at.o, .b = n.o }, at.t, pos);

    uint32_t from
        = deref (M->places.at[indexof (at.o)].n ? placeof (keep (at, pos))
                                                : indexof (at.o));

    return loadfrom (from, pos);
}

void
dropobject (val_t at, uint32_t pos)
{
    uint32_t object = placeof (keep (at, pos));
    uint32_t yes = addblock (M), end = addblock (M);
    val_t f = { opnd (v_copy,
                      placeof (keep (tableword (deref (object), 0, pos), pos))),
                ty_usize };

    branch (operate (o_ne, f, number (ty_usize, 0), ty_bool, pos), yes, end);
    g->cur = yes;
    at = castto ((val_t){ opnd (v_copy, object), at.t }, typeptr (ty_u8, true),
                 pos);

    uint32_t sign[] = { at.t, ty_unit };
    type_t shape = typefn (listof (sign, 2));

    layout (shape);
    indirect (castto (f, shape, pos).o, false, &at, 1, ty_unit, pos);
    jump (end);
    g->cur = end;
}

val_t
callobject (uint32_t p, sym_t name, list_t args, uint32_t pos)
{
    type_t t = baseof (placetype (p));
    uint32_t k = 0, n = countof (args) + 1;
    parts_t parts = { 0 };
    struct part from = { 0 };
    node_t f = 0;

    if (T (t)->decl)
        addparts (&parts, T (t)->decl, T (t)->args);

    for (uint32_t i = 0; i < parts.n && !f; i++)
        each (x, N (D (parts.at[i].trait)->node)->c)
        {
            if (N (x)->a == name && N (x)->kind == n_fn)
            {
                f = x;
                from = parts.at[i];
                break;
            }

            k++;
        }

    vecdrop (&parts);

    if (!f)
        fail (pos, "`%s` has no function `%s`", typetext (t), textof (name));

    decl_t trait = from.trait;
    const tree_t *x = N (f);
    env_t e = { .mod = D (trait)->mod,
                .self = t,
                .names = D (trait)->generics,
                .args = from.args,
                .feats = D (trait)->feats };
    uint32_t sign[n + 1], locals[n + 1];
    val_t v[n + 1];
    list_t attrs = x->attrs;
    node_t cap = attrof (attrs, "unsafe");

    if (!isfordyn (f))
        fail (pos,
              "an object cannot call `%s`: it needs `&self`, no names in "
              "<>, and no other `Self`",
              textof (name));

    if (countof (x->c) != n)
        fail (pos, "`%s` has %u parameters, and not %u", textof (name),
              countof (x->c) - 1, n - 1);

    if (cap)
        needscap (featset (cap), print ("calling `%s`", textof (name)), pos);

    for (uint32_t i = 0; i < n; i++)
        sign[i] = resolve (N (itemof (x->c, i))->b, &e);

    sign[n] = itemof (x->d, 0) ? resolve (itemof (x->d, 0), &e) : ty_unit;
    passall (args, sign + 1, v + 1);

    if (T (sign[0])->ismut)
        needsmut (p, pos);

    v[0] = refto (p, T (sign[0])->ismut, pos);

    if (attrof (attrs, "pre"))
    {
        for (uint32_t i = 0; i < n; i++)
        {
            if (isempty (v[i].t))
                continue;

            locals[i] = keep (v[i], pos);
            v[i].o = opnd (kindof (v[i].o) == v_move ? v_move : v_copy,
                           placeof (locals[i]));
        }

        struct outside o = inside (e, 1, y_pre, pos);

        each (q, x->c)
            bindname (N (q)->a, 0, locals[i_q]);
        requireall (attrs, "pre");
        back (o);
    }

    type_t shape = typefn (listof (sign, n + 1));

    layout (shape);

    return indirect (addbits (M, shape, k), true, v, n, sign[n], pos);
}
