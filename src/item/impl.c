/* impl.c - The functions of types.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "item/part.h"
#include <string.h>

/* Impls.  */

/* Keys for many types at once, which only the impls of core have.  */
enum
{
    many_copy = 1u << 30 | 1,
    many_scalar,
    many_int,
    many_float,
    many_list,
    many_array,
    many_slice,
    many_tuple = 1u << 29 /* And the number of its parts.  */
};

/* Return the key for the name NAME of core, or 0.  */
static uint32_t
manyof (const char *name)
{
    return !strcmp (name, "copy")     ? many_copy
           : !strcmp (name, "scalar") ? many_scalar
           : !strcmp (name, "int")    ? many_int
           : !strcmp (name, "float")  ? many_float
           : !strcmp (name, "list")   ? many_list
                                      : 0;
}

/* Return the value of the first of the keys of T that MAP has with OTHER.
   OTHER is the first half of a key if ISFIRST.  */
static uint32_t
findmany (const map_t *map, uint32_t other, type_t t, bool isfirst)
{
    t = baseof (t);

    uint8_t kind = T (t)->kind;
    uint32_t keys[] = {
        kind == t_int     ? many_int
        : kind == t_float ? many_float
                          : 0,
        kind == t_array   ? many_array
        : kind == t_slice ? many_slice
                          : 0,
        kind == t_array || kind == t_slice ? many_list
        : kind == t_bool || kind == t_int || kind == t_float || kind == t_ptr
            ? many_scalar
            : 0,
        kind != t_ref && !isunsized (kind) && kind != t_never
                && layout (t)->iscopy
            ? many_copy
            : 0,
    };

    for (int i = 0; i < 4; i++)
    {
        uint32_t x = keys[i] ? mapget (map, isfirst ? both (other, keys[i])
                                                    : both (keys[i], other))
                             : 0;

        if (x)
            return x;
    }

    return 0;
}

/* Return the number that stands for all types like T, or for D.  */
static uint32_t
typekey (type_t t, decl_t d)
{
    if (t && T (t)->decl)
        d = T (t)->decl;

    if (T (t)->kind == t_tuple && t != ty_unit)
        return many_tuple + countof (T (t)->args);

    return d ? d : t <= ty_last ? t | 1u << 31 : 0;
}

/* Return whether N, an item of a trait or an impl, only says what others have
   to give.  */
static bool
isbare (node_t n)
{
    const tree_t *x = N (n);

    return x->kind == n_fn ? !itemof (x->d, 1) : !x->c;
}

/* Return what N, an item of an impl, is.  */
static const char *
wordof (node_t n)
{
    uint8_t kind = N (n)->kind;

    return kind == n_fn ? "function" : kind == n_type ? "type" : "constant";
}

/* Tell D, an impl or something in it, what all in the impl have in COMMON.  */
static void
setowner (decl_t d, const declinfo_t *common)
{
    declinfo_t *i = D (d);

    i->impl = common->impl;
    i->home = common->home;
    i->of = common->of;
    i->trait = common->trait;
    i->ismany = common->ismany;
    i->generics = common->generics;
    i->nimpl = common->nimpl;
    i->nhead = common->nhead;
}

/* Add the functions of the impl N in MOD.  */
void
addimpl (decl_t mod, node_t n)
{
    env_t e = { .mod = mod };
    node_t head = N (n)->a;
    uint32_t pos = N (n)->pos;
    decl_t d = 0, trait = 0;
    list_t generics = 0;
    sym_t rest = 0;
    type_t native = 0;
    uint32_t many = 0;

    /* These words mean many types, unless something has the name.  */
    if (isident (head) && !typeby (N (head)->a))
    {
        decl_t other = pathof (head, &e, &rest, NULL);

        if (!other || D (other)->kind == n_mod)
            many = manyof (textof (N (head)->a));
    }

    if (N (head)->kind == n_name && !many)
    {
        native = N (head)->c ? 0 : typeby (N (head)->a);

        if (!native)
            d = pathof (head, &e, &rest, NULL);
    }

    if (N (head)->kind == n_tuple && countof (N (head)->a))
    {
        /* `impl Show for (A, B)`, for all types A and B.  */
        uint32_t count = countof (N (head)->a), names[count];

        many = many_tuple + count;

        each (x, N (head)->a)
        {
            if (!isident (x))
                fail (N (x)->pos, "a new name for this part is expected");

            names[i_x] = addnode (n_generic, 0, N (x)->pos, N (x)->a, 0, 0, 0);
        }

        generics = listof (names, count);
    }

    if (N (head)->kind == n_repeat)
    {
        /* `impl Show for [T; N]`, for all types T and lengths N.  */
        node_t of = N (head)->a, n_ = N (head)->b;

        if (!isident (of) || !isident (n_))
            fail (N (head)->pos, "new names for the type and the length are "
                                 "expected");

        node_t size = addnode (n_name, 0, pos, symof ("usize"), 0, 0, 0);
        uint32_t names[]
            = { addnode (n_generic, 0, pos, N (of)->a, 0, 0, 0),
                addnode (n_generic, 0, pos, N (n_)->a, 0, size, 0) };

        many = many_array;
        generics = listof (names, 2);
    }

    if (N (head)->kind == n_slice)
    {
        /* `impl [T]`, for the slices of all types T.  */
        node_t of = N (head)->a;

        if (!isident (of))
            fail (N (of)->pos, "a new name for the elements is expected");

        node_t x = addnode (n_generic, 0, pos, N (of)->a, 0, 0, 0);

        many = many_slice;
        generics = listof (&x, 1);
    }

    if (rest
        || (!native && !many
            && (!d
                || (D (d)->kind != n_struct && D (d)->kind != n_enum
                    && D (d)->kind != n_type))))
        fail (N (head)->pos, "only named types have functions");

    if (d)
    {
        /* The names in <> of the type get their meaning here.  */
        list_t params = D (d)->generics;

        if (countof (params) != countof (N (head)->b))
            fail (N (head)->pos, "`%s` has %u parameters in <>",
                  textof (D (d)->name), countof (params));

        uint32_t names[countof (params) + 1];

        for (uint32_t i = 0; i < countof (params); i++)
        {
            node_t of = itemof (N (head)->b, i);
            const tree_t *x = N (of), *old = N (itemof (params, i));

            if (!isident (of) || typeby (x->a))
                fail (x->pos, "a new name for this parameter is expected");

            names[i] = addnode (n_generic, 0, x->pos, x->a, old->b, old->c, 0);
        }

        generics = listof (names, countof (params));
    }

    /* `std` is a part of `core` that needs a system.  */
    bool isbase = iscore (mod) || rootof (mod) == stdmod;

    decl_t own = adddecl (mod, n, 0);
    uint32_t key = many ? many : typekey (native, d);

    if (N (n)->b)
    {
        trait = pathof (N (n)->b, &e, &rest, NULL);

        if (!trait || rest || D (trait)->kind != n_trait)
            fail (N (N (n)->b)->pos, "this is not a trait");

        if (trait == roleof (r_copy))
            fail (pos, "write `#[derive(%s)]` for this", declpath (trait));

        if (trait == roleof (r_drop) && !d)
            fail (pos, "only a struct or an enum has something to clean up");

        uint32_t *at = mapat (&impls, both (trait, key));

        /* One with parameters can have several, for other arguments.  */
        if (*at && !countof (D (trait)->generics))
            fail (pos, "the type already has an impl of this trait");

        D (own)->next = *at;
        *at = own;

        if (many && !isbase && rootof (D (trait)->mod) != rootof (mod))
            fail (pos, "only the cask of a trait can have an impl for many "
                       "types");

        bool isnear = D (trait)->mod == mod || (d && D (d)->mod == mod);

        /* A type in its <> also tells that no other cask can have it.  */
        each (x, N (N (n)->b)->b)
            if (!isnear && N (x)->kind == n_name)
            {
                decl_t to = pathof (x, &e, &rest, NULL);

                isnear = to && !rest && D (to)->mod == mod;
            }

        if (!isnear && !many && !(isbase && iscore (trait)))
            fail (pos, "an impl is in the module of the type or the trait");
    }

    if (!trait
        && (d ? D (d)->mod != mod && !(isbase && iscore (d))
              : (many || D (rootof (mod))->isextern) && !isbase))
        fail (pos, "this impl belongs into the module of the type");

    const declinfo_t common = { .impl = n,
                                .home = mod,
                                .of = own,
                                .trait = trait,
                                .ismany = many != 0,
                                .generics = generics,
                                .nimpl = countof (generics),
                                .nhead = countof (generics) };

    setowner (own, &common);

    /* What the impl leaves out comes from the trait.  */
    nums_t all = { 0 };

    each (x, N (n)->c)
        push (&all, x);

    if (trait)
        each (x, N (D (trait)->node)->c)
        {
            bool has = false;

            each (y, N (n)->c)
                has |= N (y)->a == N (x)->a;

            if (!has && isbare (x))
                fail (pos, "the %s `%s` of the trait is missing", wordof (x),
                      textof (N (x)->a));

            if (!has)
                push (&all, x);
        }

    for (uint32_t i = 0; i < all.n; i++)
    {
        node_t x = all.at[i];
        bool isown = i < countof (N (n)->c);

        if (isbare (x))
            fail (N (x)->pos, N (x)->kind == n_fn ? "this function has no body"
                                                  : "this has no value");

        decl_t f = adddecl (isown ? mod : D (trait)->mod, x, N (x)->a);
        declinfo_t *info = D (f);
        uint32_t *at = mapat (&methods, both (key, N (x)->a));

        checkattrs (info->attrs, x);

        if (*at && (D (*at)->trait != trait || !trait || D (*at)->of == own))
            fail (N (x)->pos, "the type already has a %s `%s`", wordof (x),
                  textof (N (x)->a));

        info->next = *at;
        *at = f;
        setowner (f, &common);
        info->ispub |= trait != 0;
        info->feats = scoped (D (info->mod)->feats, info->attrs);

        /* The body of a trait uses the names of this.  */
        if (!isown)
        {
            info->generics = concat (generics, D (trait)->generics);
            info->nimpl = countof (info->generics);
        }

        if (N (x)->kind == n_fn)
            info->generics = concat (info->generics, N (x)->b);
    }

    vecdrop (&all);
}

/* Let the macro of core make the impls for tuples of as many parts as T, when
   the first one is needed.  */
static void
needtuple (type_t t)
{
    static map_t known;
    decl_t d = roleof (r_tuple);

    if (T (t)->kind != t_tuple || t == ty_unit || !d)
        return;

    uint32_t n = countof (T (t)->args), names[n];
    uint32_t *at = mapat (&known, n);

    if (*at)
        return;

    *at = 1;

    for (uint32_t i = 0; i < n; i++)
        names[i]
            = addnode (n_name, 0, posof (d), symof (print ("T%u", i)), 0, 0, 0);

    makeitems (d, listof (names, n));
}

/* Return whether A and B have the same types.  */
static bool
issame (list_t a, list_t b)
{
    if (countof (a) != countof (b))
        return false;

    each (x, a)
        if (x != itemof (b, i_x))
            return false;

    return true;
}

/* Return the arguments that T tells for the names of the type in an impl of
   D.  */
static list_t
headargs (decl_t d, type_t t)
{
    const typeinfo_t *x = T (t);

    if (!D (d)->nhead)
        return 0;

    if (x->kind != t_array && x->kind != t_slice)
        return listof (&itemof (x->args, 0), countof (x->args));

    uint32_t args[] = { x->of, typevalue (x->value, ty_usize) };

    return listof (args, x->kind == t_array ? 2 : 1);
}

list_t
traitargs (decl_t d, type_t t)
{
    d = D (d)->of;

    if (!D (d)->trait || !countof (D (D (d)->trait)->generics))
        return 0;

    env_t e = envof (d, t, headargs (d, t));

    return boundargs (N (D (d)->node)->b, D (d)->trait, &e);
}

list_t
implargs (decl_t d, type_t t)
{
    list_t own = headargs (d, t);

    return D (d)->nimpl > D (d)->nhead ? concat (own, traitargs (d, t)) : own;
}

decl_t
memberin (type_t t, sym_t name)
{
    needtuple (t);

    uint32_t key = typekey (t, 0);
    decl_t d = key ? mapget (&methods, both (key, name)) : 0;

    return d || T (t)->kind == t_later ? d
                                       : findmany (&methods, name, t, false);
}

decl_t
methodof (type_t t, sym_t name)
{
    decl_t d = memberin (t, name);

    return d && D (d)->kind == n_fn ? d : 0;
}

decl_t
methodin (type_t t, decl_t trait, list_t args, sym_t name)
{
    decl_t d = methodof (t, name);

    while (d && D (d)->next && !issame (traitargs (d, t), args))
        d = D (d)->next;

    return d && D (d)->trait == trait ? d : 0;
}

decl_t
copymethod (type_t t, sym_t name)
{
    return T (t)->kind == t_ref && !T (t)->ismut
               ? mapget (&methods, both (many_copy, name))
               : 0;
}

decl_t
dropof (type_t t)
{
    /* The layout of T asks this, so it must not need a layout.  */
    uint32_t key = typekey (t, 0);
    sym_t name = rolename (r_drop);
    decl_t d = key && name ? mapget (&methods, both (key, name)) : 0;

    return d && D (d)->trait == roleof (r_drop) ? d : 0;
}

/* Return whether N is or has the type Self.  */
static bool
hasself (node_t n)
{
    if (!n)
        return false;

    const tree_t *x = N (n);
    bool has = false;

    switch (x->kind)
    {
    case n_name:
        each (y, x->b)
            has |= hasself (y);

        return has || hasself (x->c) || !strcmp (textof (x->a), "Self");

    case n_tuple:
    case n_sign:
        each (y, x->a)
            has |= hasself (y);

        return has;

    case n_ref:
    case n_ptr:
    case n_slice:
    case n_repeat:
        return hasself (x->a);
    }

    return false;
}

/* Return whether N is `&Self`.  */
static bool
isselfref (node_t n)
{
    const tree_t *x = N (n);

    return x->kind == n_ref && !x->op && N (x->a)->kind == n_name
           && !N (x->a)->c && !strcmp (textof (N (x->a)->a), "Self");
}

/* Return whether all functions of TRAIT take `&self`, and other values only as
   `&Self`.  */
static bool
onlyreads (decl_t trait)
{
    each (f, N (D (trait)->node)->c)
    {
        list_t params = N (f)->c;

        if (N (f)->kind != n_fn)
            return false;

        if (!countof (params)
            || strcmp (textof (N (itemof (params, 0))->a), "self")
            || N (N (itemof (params, 0))->b)->kind != n_ref
            || N (N (itemof (params, 0))->b)->op
            || hasself (itemof (N (f)->d, 0)))
            return false;

        each (p, params)
            if (i_p && hasself (N (p)->b) && !isselfref (N (p)->b))
                return false;
    }

    return true;
}

/* Return whether the trait FROM<ARGS> needs TRAIT<WANT>, or is this.  */
static bool
inherits (decl_t from, list_t args, decl_t trait, list_t want, type_t self)
{
    const declinfo_t *i = D (from);

    if (from == trait)
        return !want || issame (args, want);

    env_t e = envof (from, self, args);

    each (s, N (i->node)->d)
    {
        sym_t rest;
        decl_t to = pathof (s, &e, &rest, NULL);

        if (to && !rest && D (to)->kind == n_trait
            && inherits (to, boundargs (s, to, &e), trait, want, self))
            return true;
    }

    return false;
}

/* Return whether T fits what is behind `where` in the impl D.  */
static bool
holds (decl_t d, type_t t)
{
    env_t e = envof (d, t, headargs (d, t));

    each (w, N (D (d)->node)->d)
    {
        type_t of = resolve (N (w)->a, &e);

        each (b, N (w)->b)
            if (misfit (of, b, &e))
                return false;
    }

    return true;
}

bool
implements (type_t t, decl_t trait, list_t args)
{
    needtuple (t);

    uint32_t key = typekey (t, 0);

    /* A call finds what is behind a reference.  */
    if (T (t)->kind == t_ref && !T (t)->ismut && onlyreads (trait))
        return implements (baseof (T (t)->of), trait, args)
               || implements (T (t)->of, trait, args)
               || mapget (&impls, both (trait, many_copy));

    if (T (t)->kind == t_dyn)
        return T (t)->decl
               && inherits (T (t)->decl, T (t)->args, trait, args, t);

    decl_t d = key ? mapget (&impls, both (trait, key)) : 0;

    for (d = d ? d : findmany (&impls, trait, t, true); d; d = D (d)->next)
        if ((!countof (args) || issame (traitargs (d, t), args))
            && holds (d, t))
            return true;

    return false;
}

void
checkneeds (decl_t d)
{
    decl_t trait = D (d)->trait;
    uint32_t pos = N (D (d)->node)->pos;

    /* What depends on types in <> is only known with them.  */
    if (!trait || D (d)->ismany || D (d)->nhead)
        return;

    type_t self = envof (d, 0, 0).self;
    list_t args = traitargs (d, self);
    env_t e = envof (trait, self, args);

    for (decl_t o = D (d)->next; o; o = D (o)->next)
        if (issame (traitargs (o, self), args))
            fail (pos, "the type already has an impl of this trait");

    each (s, N (D (trait)->node)->d)
    {
        const char *why = misfit (self, s, &e);

        if (why)
            fail (pos, "%s, which `%s` needs", why, declpath (trait));
    }

    each (x, N (D (trait)->node)->c)
    {
        const tree_t *y = N (x);
        decl_t own = y->kind == n_type ? memberin (self, y->a) : 0;

        while (own && D (own)->of != d)
            own = D (own)->next;

        if (own && y->op)
            each (b, y->b)
            {
                const char *why = misfit (membertype (own, self), b, &e);

                if (why)
                    fail (pos, "%s, as the type `%s` has to", why,
                          textof (y->a));
            }
    }
}

type_t
givenby (type_t t)
{
    const typeinfo_t *x = T (t);

    if (x->kind == t_gen || x->kind == t_range)
        return x->of;

    if (x->kind == t_ref
        && (T (x->of)->kind == t_slice || T (x->of)->kind == t_array))
        return typeref (T (x->of)->of, x->ismut);

    decl_t d = methodfor (t, r_next);

    if (!d)
        return 0;

    /* It returns an enum whose first type is that of the value.  */
    type_t given = F (instof (d, t, T (baseof (t))->args))->result;

    return itemof (T (given)->args, 0);
}
