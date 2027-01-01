/* impl.c - The functions of types.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "melo.h"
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
    many_gen,
    many_tuple = 1u << 29 /* And the number of its parts.  */
};

/* Return the key for the name NAME of core, or 0.  */
static uint32_t
manyof (sym_t name)
{
    return name == name_copy     ? many_copy
           : name == name_scalar ? many_scalar
           : name == name_int    ? many_int
           : name == name_float  ? many_float
           : name == name_list   ? many_list
           : name == name_gen    ? many_gen
                                 : 0;
}

/* Return the arguments that T tells for the names of the type in an impl of
   D.  */
static list_t
headargs (decl_t d, type_t t)
{
    const typeinfo_t *x = T (t);

    if (!D (d)->nhead)
        return 0;

    if (x->kind == t_gen)
        return listof (&x->of, 1);

    if (x->kind != t_array && x->kind != t_slice)
        return listof (&itemof (x->args, 0), countof (x->args));

    uint32_t args[] = { x->of, typevalue (x->value, ty_usize) };

    return listof (args, x->kind == t_array ? 2 : 1);
}

list_t
choiceof (decl_t d)
{
    declinfo_t *own = D (D (d)->of);
    uint32_t n = own->nhead, args[n + 1];
    env_t e = { .mod = own->home, .feats = own->feats };

    if (!own->ischoice || own->choice)
        return own->choice;

    for (uint32_t i = 0; i < n; i++)
    {
        node_t g = itemof (own->generics, i);

        args[i] = N (g)->d ? argfor (N (g)->d, g, &e) : 0;
    }

    return D (D (d)->of)->choice = listof (args, n);
}

/* Return the first of D and those behind it whose impl is for a T.  One whose
   types in <> are not known can be any.  */
static decl_t
fitting (decl_t d, type_t t)
{
    for (; d; d = D (d)->next)
    {
        bool good = true;

        if (!D (d)->ischoice)
            return d;

        list_t args = headargs (d, t);

        each (c, countof (args) ? choiceof (d) : 0)
            good &= !c || c == itemof (args, i_c);

        if (good)
            return d;
    }

    return 0;
}

decl_t
nextfor (decl_t d, type_t t)
{
    return fitting (D (d)->next, t);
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
        uint32_t x = keys[i] ? mapget (map, isfirst ? paired (other, keys[i])
                                                    : paired (keys[i], other))
                             : 0;

        x = fitting (x, t);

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

    if (T (t)->kind == t_gen)
        return many_gen;

    return d ? d : t <= ty_last ? t | 1u << 31 : 0;
}

bool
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
    i->ischoice = common->ischoice;
    i->generics = common->generics;
    i->nimpl = common->nimpl;
    i->nhead = common->nhead;
}

/* Return a parameter for N in the head of an impl in MOD: a new name, or else a
   type or a number, which the parameter always is.  It has the bounds and the
   type of OLD, that of the type, if this is not 0.  */
static node_t
newname (node_t n, node_t old, decl_t mod)
{
    const tree_t *x = N (n);
    list_t bounds = old ? N (old)->b : 0;
    node_t of = old ? N (old)->c : 0;
    env_t e = { .mod = mod };
    bool isnew = isident (n) && !typeby (x->a);

    if (isnew && !of)
        isnew = !itemat (n, &e, n_struct) && !itemat (n, &e, n_enum)
                && !itemat (n, &e, n_type);

    /* Nothing that a program writes is this name.  */
    return addnode (n_generic, 0, x->pos, isnew ? x->a : symof ("0"), bounds,
                    of, isnew ? 0 : n);
}

/* Return the parameters that the head N of an impl names: those of the type D,
   or of the kind of types that MANY gets.  */
static list_t
headnames (node_t n, decl_t d, decl_t mod, uint32_t *many)
{
    const tree_t *x = N (n);
    list_t from = d || *many ? x->b : x->kind == n_tuple ? x->a : 0;
    list_t olds = d ? D (d)->generics : 0;
    uint32_t count = countof (from), names[count + 2];

    if (d && countof (olds) != count)
        fail (x->pos, "`%s` has %u parameters in <>", textof (D (d)->name),
              countof (olds));

    if (*many && count != (*many == many_gen))
        fail (x->pos, "`%s` has %u parameters in <>", textof (x->a),
              *many == many_gen);

    each (y, from)
        names[i_y] = newname (y, d ? itemof (olds, i_y) : 0, mod);

    /* `impl Show for (A, B)`, for all types A and B, `impl [T]`, and
       `impl Show for [T; N]`, for all lengths N.  */
    if (x->kind == n_tuple && count)
        *many = many_tuple + count;
    else if (x->kind == n_slice || x->kind == n_repeat)
    {
        *many = x->kind == n_slice ? many_slice : many_array;
        names[count++] = newname (x->a, 0, mod);
    }

    if (x->kind == n_repeat)
    {
        names[count++] = newname (x->b, 0, mod);
        N (names[1])->c = addnode (n_name, 0, x->pos, name_usize, 0, 0, 0);
    }

    return listof (names, count);
}

/* Fail unless an impl that promises that other threads can have what the type D
   has may stand at POS, with the attribute CAP and FEATS.  */
static void
promise (decl_t d, node_t cap, feats_t feats, uint32_t pos)
{
    uint32_t set = cap ? featset (cap) : 0;

    if (!d)
        fail (pos, "only a struct or an enum needs a promise for threads");

    if (!(set & bit (i_mem)))
        fail (pos, "nothing checks this promise, so it needs "
                   "`#[unsafe(mem)]`");

    needs (feats, set, pos);
}

void
addimpl (decl_t mod, node_t n)
{
    env_t e = { .mod = mod };
    node_t head = N (n)->a;
    uint32_t pos = N (n)->pos, many = 0;
    decl_t d = 0, trait = 0;
    sym_t rest = 0;
    type_t native = 0;

    if (N (head)->kind == n_name)
    {
        native = N (head)->c ? 0 : typeby (N (head)->a);

        if (!native)
            d = pathof (head, &e, &rest, NULL);

        /* These words mean many types, unless something has the name.  */
        if (!native && !N (head)->c && (!d || D (d)->kind == n_mod)
            && (many = manyof (N (head)->a)))
            d = rest = 0;
    }

    if (rest
        || (d && D (d)->kind != n_struct && D (d)->kind != n_enum
            && D (d)->kind != n_type))
        fail (N (head)->pos, "only named types have functions");

    list_t generics = native ? 0 : headnames (head, d, mod, &many);

    if (!native && !many && !d)
        fail (N (head)->pos, "only named types have functions");

    /* `std` is a part of `core` that needs a system.  */
    bool isbase = iscore (mod) || rootof (mod) == stdmod;

    decl_t own = adddecl (mod, n, 0);
    feats_t feats = scoped (D (mod)->feats, N (n)->attrs);
    uint32_t key = many ? many : typekey (native, d);
    node_t cap = attrof (N (n)->attrs, name_unsafe);
    bool ischoice = false;

    each (g, generics)
        ischoice |= N (g)->d != 0;

    if (N (n)->b)
    {
        trait = needtrait (N (n)->b, &e);

        if (trait == roleof (r_copy))
            fail (pos, "write `#[derive(%s)]` for this", declpath (trait));

        if (trait == roleof (r_drop) && !d)
            fail (pos, "only a struct or an enum has something to clean up");

        if (trait == roleof (r_send))
            promise (d, cap, feats, pos);

        if (trait == roleof (r_drop) && ischoice)
            fail (pos, "`drop` is for all types in <>");

        uint32_t *at = mapat (maps + m_impls, paired (trait, key));

        /* One with parameters can have several, for other arguments.  Whether
           those for a choice overlap is known later, with all types.  */
        if (*at && !countof (D (trait)->generics) && !ischoice
            && !D (*at)->ischoice)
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

    if (cap && (!trait || trait != roleof (r_send)))
        fail (N (cap)->pos, "`unsafe` has no meaning here");

    if (!trait
        && (d ? D (d)->mod != mod && !(isbase && iscore (d))
              : (many || D (rootof (mod))->isextern) && !isbase))
        fail (pos, "this impl belongs into the module of the type");

    const declinfo_t common = { .impl = n,
                                .home = mod,
                                .of = own,
                                .trait = trait,
                                .ismany = many != 0,
                                .ischoice = ischoice,
                                .generics = generics,
                                .nimpl = countof (generics),
                                .nhead = countof (generics) };

    setowner (own, &common);
    D (own)->feats = feats;

    /* What the impl leaves out comes from the trait.  */
    nums_t all = { 0 };

    each (x, N (n)->c)
        push (&all, x);

    if (trait)
        each (x, N (D (trait)->node)->c)
        {
            if (nameat (N (n)->c, N (x)->a) >= 0)
                continue;

            if (isbare (x))
                fail (pos, "the %s `%s` of the trait is missing", wordof (x),
                      textof (N (x)->a));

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
        uint32_t *at = mapat (maps + m_methods, paired (key, N (x)->a));

        setowner (f, &common);
        checkattrs (info->attrs, x);

        if (*at
            && (D (*at)->of == own
                || ((D (*at)->trait != trait || !trait) && !ischoice
                    && !D (*at)->ischoice)))
            fail (N (x)->pos, "the type already has a %s `%s`", wordof (x),
                  textof (N (x)->a));

        info->next = *at;
        *at = f;
        info->ispub |= trait != 0;
        info->feats = scoped (isown ? feats : D (trait)->feats, info->attrs);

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
    decl_t d = roleof (r_tuple);

    if (T (t)->kind != t_tuple || t == ty_unit || !d)
        return;

    uint32_t n = countof (T (t)->args), names[n];
    uint32_t *at = mapat (maps + m_tuples, n);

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
    decl_t d
        = key ? fitting (mapget (maps + m_methods, paired (key, name)), t) : 0;

    return d ? d : findmany (maps + m_methods, name, t, false);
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

    while (d && nextfor (d, t) && !issame (traitargs (d, t), args))
        d = nextfor (d, t);

    return d && D (d)->trait == trait ? d : 0;
}

decl_t
copymethod (type_t t, sym_t name)
{
    return T (t)->kind == t_ref && !T (t)->ismut
               ? mapget (maps + m_methods, paired (many_copy, name))
               : 0;
}

decl_t
dropof (type_t t)
{
    /* The layout of T asks this, so it must not need a layout.  */
    uint32_t key = typekey (t, 0);
    sym_t name = rolename (r_drop);
    decl_t d = key && name ? mapget (maps + m_methods, paired (key, name)) : 0;

    return d && D (d)->trait == roleof (r_drop) ? d : 0;
}

/* Return whether N has the type Self somewhere.  */
bool
hasself (node_t n, void *data)
{
    return n
           && ((N (n)->kind == n_name && N (n)->a == name_Self)
               || anypart (n, hasself, data));
}

/* Return whether N is `&Self`.  */
static bool
isselfref (node_t n)
{
    const tree_t *x = N (n);

    return x->kind == n_ref && !x->op && identof (x->a) == name_Self;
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

        if (!countof (params) || N (itemof (params, 0))->a != name_self
            || N (N (itemof (params, 0))->b)->kind != n_ref
            || N (N (itemof (params, 0))->b)->op
            || hasself (itemof (N (f)->d, 0), NULL))
            return false;

        each (p, params)
            if (i_p && hasself (N (p)->b, NULL) && !isselfref (N (p)->b))
                return false;
    }

    return true;
}

/* Return whether the trait FROM<ARGS> needs TRAIT<WANT>, or is this.  */
static bool
inherits (decl_t from, list_t args, decl_t trait, list_t want, type_t self)
{
    if (from == trait)
        return !want || issame (args, want);

    env_t e = envof (from, self, args);

    each (s, N (D (from)->node)->d)
    {
        decl_t to = itemat (s, &e, n_trait);

        if (to && inherits (to, boundargs (s, to, &e), trait, want, self))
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

/* Return whether an impl promises that other threads can have a T.  */
static bool
promised (type_t t)
{
    decl_t d
        = mapget (maps + m_impls, paired (roleof (r_send), typekey (t, 0)));

    for (d = fitting (d, t); d; d = nextfor (d, t))
        if (holds (d, t))
            return true;

    return false;
}

/* Do what `unsent` does, but for the types that are in SEEN.  */
static type_t
findunsent (type_t t, nums_t *seen)
{
    if (T (t)->kind == t_value)
        return 0;

    const typeinfo_t *x = layout (t);

    for (uint32_t i = 0; i < seen->n; i++)
        if (seen->at[i] == t)
            return 0;

    push (seen, t);

    if (x->kind == t_dyn)
        return x->decl && inherits (x->decl, x->args, roleof (r_send), 0, t)
                   ? 0
                   : t;

    if (x->kind == t_ptr)
        return t;

    if (x->kind == t_ref || x->kind == t_slice || x->kind == t_array
        || x->kind == t_refine)
        return findunsent (x->of, seen);

    if (x->decl && attrof (D (x->decl)->attrs, name_atomic))
        return 0;

    each (p, x->decl && promised (t) ? x->args : x->fields)
    {
        type_t bad = findunsent (p, seen);

        if (bad)
            return bad;
    }

    return 0;
}

type_t
unsent (type_t t)
{
    nums_t seen = { 0 };
    type_t bad = findunsent (t, &seen);

    vecdrop (&seen);

    return bad;
}

bool
implements (type_t t, decl_t trait, list_t args)
{
    if (trait == roleof (r_send))
        return !unsent (t);

    needtuple (t);

    uint32_t key = typekey (t, 0);

    /* A call finds what is behind a reference.  */
    if (T (t)->kind == t_ref && !T (t)->ismut && onlyreads (trait))
        return implements (baseof (T (t)->of), trait, args)
               || implements (T (t)->of, trait, args)
               || mapget (maps + m_impls, paired (trait, many_copy));

    /* The reference itself is copied.  */
    if (T (t)->kind == t_ref && !T (t)->ismut)
        return mapget (maps + m_impls, paired (trait, many_copy)) != 0;

    if (T (t)->kind == t_dyn)
        return T (t)->decl
               && inherits (T (t)->decl, T (t)->args, trait, args, t);

    decl_t d
        = key ? fitting (mapget (maps + m_impls, paired (trait, key)), t) : 0;

    for (d = d ? d : findmany (maps + m_impls, trait, t, true); d;
         d = nextfor (d, t))
        if ((!countof (args) || issame (traitargs (d, t), args))
            && holds (d, t))
            return true;

    return false;
}

type_t
selfof (decl_t d)
{
    const declinfo_t *i = D (d);
    list_t args = i->ischoice ? choiceof (d) : 0;

    if (!i->impl || i->ismany || (i->nhead && !args))
        return 0;

    each (a, args)
        if (!a)
            return 0;

    return envof (d, 0, args).self;
}

void
checkalone (decl_t d)
{
    const declinfo_t *i = D (d);
    list_t mine = choiceof (d);
    bool isimpl = i->kind == n_impl;

    /* `impl Show for Copy` and its like are only in core.  */
    if (i->ismany && !i->nhead)
        return;

    for (decl_t o = i->next; o; o = D (o)->next)
    {
        list_t other = choiceof (o);
        uint32_t args[i->nhead + 1];
        bool isapart = false;

        /* What both are for, with `()` for names, if there is such a type.  */
        for (uint32_t k = 0; k < i->nhead; k++)
        {
            type_t a = mine ? itemof (mine, k) : 0;
            type_t b = other ? itemof (other, k) : 0;

            isapart |= a && b && a != b;
            args[k] = a ? a : b ? b : ty_unit;
        }

        if (isapart || (!isimpl && i->trait && D (o)->trait == i->trait))
            continue;

        type_t t = envof (d, 0, listof (args, i->nhead)).self;

        if (!isimpl)
            fail (N (i->node)->pos, "the type already has a %s `%s`",
                  wordof (i->node), textof (i->name));

        if (issame (traitargs (d, t), traitargs (o, t)))
            fail (N (i->node)->pos,
                  "the type already has an impl of this trait");
    }
}

void
checkneeds (decl_t d)
{
    decl_t trait = D (d)->trait;
    uint32_t pos = N (D (d)->node)->pos;

    /* What depends on types in <> is only known with them.  */
    type_t self = trait ? selfof (d) : 0;

    if (!self)
        return;

    env_t e = envof (trait, self, traitargs (d, self));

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

    if (x->kind == t_gen)
        return x->of;

    if (x->kind == t_ref
        && (T (x->of)->kind == t_slice || T (x->of)->kind == t_array))
        return typeref (T (x->of)->of, x->ismut);

    /* What gives values can be borrowed for some of them.  */
    if (x->kind == t_ref && x->ismut)
        return givenby (x->of);

    decl_t d = methodfor (t, r_next);

    if (!d)
        return 0;

    /* It returns an enum whose first type is that of the value.  */
    type_t given = F (instof (d, t, T (baseof (t))->args))->result;

    return itemof (T (given)->args, 0);
}
