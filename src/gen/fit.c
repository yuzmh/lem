/* fit.c - What the names in <> of a call stand for.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.

   Three things tell them: what stands behind `::`, the arguments, and the type
   that is wanted.  What nothing tells follows later, which a trial finds.  */

#include "gen/gen.h"
#include <string.h>

/* Set the names in <> of D that the type T tells, which fits the bounds BOUNDS:
   `G: Iter<T>` tells what T is.  */
static void
inferbounds (list_t bounds, type_t t, decl_t d, uint32_t *args)
{
    env_t e = envof (d, 0, 0);

    each (b, bounds)
    {
        const tree_t *x = N (b);

        if (isloopbound (b, &e))
            infer (itemof (x->b, 0), givenby (t), d, args);
        else if (x->kind == n_name)
            each (a, x->b)
            {
                /* `Iter<Item = T>` tells it, too.  */
                decl_t own = N (a)->kind == n_init ? memberin (t, N (a)->a) : 0;

                if (own && D (own)->kind == n_type)
                    infer (N (a)->b, membertype (own, t), d, args);
            }
    }
}

/* Set the names in <> of D that the type T for the tree N tells.  ARGS has
   those that are known.  */
void
infer (node_t n, type_t t, decl_t d, uint32_t *args)
{
    const tree_t *x = N (n);
    const typeinfo_t *y = T (t);

    if (!t || t == ty_never)
        return;

    switch (x->kind)
    {
    case n_name:
    {
        if (x->c)
            break;

        /* Self has the names of the impl.  */
        if (x->a == name_Self && D (d)->impl)
        {
            list_t own = implargs (D (d)->of, t);

            for (uint32_t i = 0; i < D (d)->nhead && i < countof (own); i++)
                args[i] = args[i] ? args[i] : kept (itemof (own, i));

            break;
        }

        int own = nameat (D (d)->generics, x->a);

        if (own >= 0)
        {
            if (!args[own])
            {
                args[own] = kept (t);
                inferbounds (N (itemof (D (d)->generics, own))->b, args[own], d,
                             args);
            }

            return;
        }

        if (countof (x->b) && countof (x->b) == countof (y->args))
            each (a, x->b)
                infer (a, itemof (y->args, i_a), d, args);

        break;
    }

    case n_ref:
    case n_ptr:
        if (y->kind == (x->kind == n_ref ? t_ref : t_ptr))
            infer (x->a, y->of, d, args);
        break;

    case n_slice:
        if (y->kind == t_slice || y->kind == t_array)
            infer (x->a, y->of, d, args);
        break;

    case n_repeat:
        if (y->kind == t_array)
        {
            infer (x->a, y->of, d, args);

            if (N (x->b)->kind == n_name)
                infer (x->b, typevalue (y->value, ty_usize), d, args);
        }
        break;

    case n_sign:
    {
        list_t sign = signof (t);

        if (countof (sign) == countof (x->a))
            each (a, x->a)
                infer (a, itemof (sign, i_a), d, args);
        break;
    }

    case n_tuple:
        if (y->kind == t_tuple && countof (y->args) == countof (x->a))
            each (a, x->a)
                infer (a, itemof (y->args, i_a), d, args);
        break;
    }
}

/* Return whether the tree N has a name in <> of the function in DATA that this
   does not know yet.  */
static bool
isunknown (node_t n, void *data)
{
    const struct fit *f = data;
    const tree_t *x = N (n);

    if (x->kind == n_name && !x->c)
    {
        int own = nameat (D (f->d)->generics, x->a);

        if (own >= 0)
            return !f->args[own];

        if (D (f->d)->impl && x->a == name_Self)
            for (uint32_t i = 0; i < D (f->d)->nhead; i++)
                if (!f->args[i])
                    return true;
    }

    return anypart (n, isunknown, data);
}

type_t
typeof_ (node_t n, struct fit *f)
{
    if (n && isunknown (n, f))
        return 0;

    env_t e
        = envof (f->d, f->self, listof (f->args, countof (D (f->d)->generics)));

    return resolve (n, &e);
}

void
explicit (struct fit *f, list_t from, uint32_t first, uint32_t pos)
{
    uint32_t count = countof (D (f->d)->generics);

    if (!countof (from))
        return;

    /* The arguments have to tell what is left out at the end.  */
    if (countof (from) > count - first)
        fail (pos, "there are %u parameters in <>, and not %u", count - first,
              countof (from));

    each (a, from)
    {
        node_t p = itemof (D (f->d)->generics, first + i_a);

        /* The arguments have to tell this one.  */
        if (iswild (a))
            continue;

        if (N (p)->c)
        {
            env_t e = envof (f->d, f->self, 0);
            type_t of = resolve (N (p)->c, &e);

            if (N (a)->kind == n_name)
            {
                type_t t = resolve (a, &g->env);

                if (T (t)->kind == t_value)
                {
                    f->args[first + i_a] = t;
                    continue;
                }
            }

            f->args[first + i_a] = typevalue (numberof (a, of, &g->env), of);
        }
        else
            f->args[first + i_a] = resolve (a, &g->env);
    }
}

/* Set the arguments of the trait whose body F has, once its type is known.  */
static void
fittrait (struct fit *f)
{
    const declinfo_t *i = D (f->d);

    if (i->nimpl == i->nhead || f->args[i->nhead])
        return;

    for (uint32_t k = 0; k < i->nhead; k++)
        if (!f->args[k])
            return;

    type_t t
        = f->self ? f->self : envof (i->of, 0, listof (f->args, i->nhead)).self;

    each (a, traitargs (f->d, t))
        f->args[i->nhead + i_a] = a;
}

/* Return the list of the arguments in <>, or fail if one is unknown.  */
list_t
allknown (struct fit *f, uint32_t pos)
{
    uint32_t count = countof (D (f->d)->generics);

    fittrait (f);

    for (uint32_t i = 0; i < count; i++)
        if (!f->args[i])
            fail (pos, "nothing tells what `%s` is; write it as `%s::<...>`",
                  textof (N (itemof (D (f->d)->generics, i))->a),
                  textof (D (f->d)->name));

    list_t l = listof (f->args, count);

    checkargs (f->d, l, pos);

    return l;
}

void
beginfit (struct fit *f, list_t explicit_, uint32_t pos)
{
    decl_t d = f->d;

    if (countof (D (d)->generics) > mostnames)
        fail (pos, "there are more than %d parameters in <>", mostnames);

    if (f->self && D (d)->impl)
        each (a, implargs (d, f->self))
            f->args[i_a] = a;

    fittrait (f);

    explicit (f, explicit_,
              countof (explicit_) == countof (D (d)->generics) ? 0
                                                               : D (d)->nimpl,
              pos);
}

/* Return the tree fn(...) that a value for the parameter N has to be like, or
   0.  ISITEM tells whether it can be a closure.  */
static node_t
signfor (node_t n, const struct fit *f, bool *isitem)
{
    const tree_t *x = N (n);

    *isitem = false;

    if (x->kind == n_sign)
        return n;

    int own
        = x->kind == n_name && !x->c ? nameat (D (f->d)->generics, x->a) : -1;

    if (own >= 0)
        each (b, N (itemof (D (f->d)->generics, own))->b)
            if (N (b)->kind == n_sign)
            {
                *isitem = true;

                return b;
            }

    return 0;
}

/* Return the function N for a parameter like the tree SIGN.  */
static val_t
fitfunction (struct fit *f, node_t n, node_t sign, bool isitem)
{
    list_t parts = N (sign)->a;
    uint32_t types_[countof (parts)];

    each (p, parts)
        types_[i_p] = typeof_ (p, f);

    val_t v = function (n, listof (types_, countof (parts)), isitem);

    /* It may tell more about the others, such as what it returns.  */
    infer (sign, v.t, f->d, f->args);

    return v;
}

/* Return the best type for the value VALUE of a parameter like the tree N, when
   F does not know all of it.  The elements of a list do not depend on how many
   there are.  */
static type_t
hint (node_t n, struct fit *f, node_t value)
{
    const tree_t *x = N (n), *y = N (value);

    /* `0..5` for a `G: Iter<u32>` has numbers of this type.  */
    if (y->kind == n_range && x->kind == n_name && !x->c)
    {
        list_t all = D (f->d)->generics;
        int own = nameat (all, x->a);
        env_t e = envof (f->d, 0, 0);

        each (b, own < 0 ? 0 : N (itemof (all, own))->b)
        {
            type_t of
                = isloopbound (b, &e) ? typeof_ (itemof (N (b)->b, 0), f) : 0;

            if (of && T (baseof (of))->kind == t_int)
                return typenamed (t_struct, needrole (r_range, y->pos),
                                  listof (&of, 1));
        }

        return 0;
    }

    if (x->kind == n_ref && y->kind == n_ref)
    {
        type_t t = hint (x->a, f, y->a);

        return t ? typeref (t, x->op) : 0;
    }

    if (x->kind != n_repeat || (y->kind != n_array && y->kind != n_repeat))
        return 0;

    type_t of = typeof_ (x->a, f);

    return of ? typeslice (of) : 0;
}

void
inferwant (struct fit *f, node_t n, type_t want)
{
    const typeinfo_t *x = T (baseof (want));
    bool isowner = x->kind == t_struct && attrof (D (x->decl)->attrs, name_dyn);
    uint32_t known[countof (D (f->d)->generics) + 1];

    if (x->kind == t_later)
        return;

    memcpy (known, f->args, sizeof known);
    infer (n, want, f->d, f->args);

    for (uint32_t i = 0; isowner && i < countof (D (f->d)->generics); i++)
        if (!known[i] && T (f->args[i])->kind == t_dyn)
        {
            f->wish = T (f->args[i])->of;
            f->wishof = i;
            f->args[i] = 0;
        }
}

bool
islater (struct fit *f, node_t n, node_t result, uint32_t pos, val_t *to)
{
    uint32_t i = 0, count = countof (D (f->d)->generics);

    fittrait (f);

    while (i < count && f->args[i])
        i++;

    if (i == count || !n || g->mode || learned (n) || learning->isfinal)
        return false;

    /* Nothing is made of an unknown number, so then all is unknown.  */
    bool isnumber = false;

    for (; i < count; i++)
        if (!f->args[i])
        {
            isnumber |= N (itemof (D (f->d)->generics, i))->c != 0;
            f->args[i] = typelater ();
        }

    env_t e = envof (f->d, f->self, listof (f->args, count));
    uint8_t kind = D (f->d)->kind == n_enum ? t_enum : t_struct;
    type_t t = isnumber ? typelater ()
               : result ? resolve (result, &e)
                        : typenamed (kind, f->d, e.args);

    later (n, t);
    *to = (val_t){ opnd (v_move, placeof (temp (t, pos))), t };

    return true;
}

void
fitall (struct fit *f, const node_t *types_, const node_t *values,
        uint32_t count, val_t *to)
{
    for (int late = 0; late < 2; late++)
        for (uint32_t i = 0; i < count; i++)
        {
            fittrait (f);

            type_t t = late && to[i].t ? 0 : typeof_ (types_[i], f);

            bool isitem;
            node_t sign = signfor (types_[i], f, &isitem);
            bool isfun = sign && isfunction (values[i]);

            /* What an object is made of has the types that this calls.  */
            if (!t && !to[i].t && !sign && f->wish && isfunction (values[i])
                && N (types_[i])->kind == n_name
                && nameat (D (f->d)->generics, N (types_[i])->a)
                       == (int)f->wishof)
            {
                to[i] = function (values[i], T (f->wish)->args, true);
                infer (types_[i], to[i].t, f->d, f->args);
                continue;
            }

            if (late ? to[i].t != 0 : !t && (isfun || isopen (values[i])))
                continue;

            to[i] = isfun ? fitfunction (f, values[i], sign, isitem)
                          : expr (values[i],
                                  t ? t : hint (types_[i], f, values[i]));

            if (!t)
                infer (types_[i], to[i].t, f->d, f->args);

            t = typeof_ (types_[i], f);

            if (!t)
                fail (pos_ (values[i]), "the type of this is not clear");

            to[i] = coerce (to[i], t, pos_ (values[i]));
            to[i] = holdbefore (to[i], values + i + 1, count - i - 1,
                                pos_ (values[i]));
        }
}
