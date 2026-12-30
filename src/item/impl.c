/* impl.c - The functions of types.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "item/part.h"
#include <string.h>

/* Impls.  */

/* Return the number that stands for all types like T, or for D.  */
static uint32_t
typekey (type_t t, decl_t d)
{
    if (t && T (t)->decl)
        d = T (t)->decl;

    return d ? d : t <= ty_last ? t | 1u << 31 : 0;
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
    bool isdrop = false;

    if (N (head)->kind == n_name)
    {
        native = N (head)->c ? 0 : typeby (N (head)->a);

        if (!native)
            d = pathof (head, &e, &rest, NULL);
    }

    if (rest
        || (!native
            && (!d
                || (D (d)->kind != n_struct && D (d)->kind != n_enum
                    && D (d)->kind != n_type))))
        fail (N (head)->pos, "only named types have functions");

    if (d)
    {
        /* The names in <> of the type get their meaning here.  */
        nums_t names = { 0 };
        list_t params = D (d)->generics;

        if (countof (params) != countof (N (head)->b))
            fail (N (head)->pos, "`%s` has %u parameters in <>",
                  textof (D (d)->name), countof (params));

        for (uint32_t i = 0; i < countof (params); i++)
        {
            const tree_t *x = N (itemof (N (head)->b, i));
            const tree_t *old = N (itemof (params, i));

            if (x->kind != n_name || x->b || x->c || typeby (x->a))
                fail (x->pos, "a new name for this parameter is expected");

            push (&names,
                  addnode (n_generic, 0, x->pos, x->a, old->b, old->c, 0));
        }

        generics = listof (names.at, names.n);
        __builtin_free (names.at);
    }

    if (N (n)->b)
    {
        isdrop = !N (N (n)->b)->c && !strcmp (textof (N (N (n)->b)->a), "Drop");

        if (!isdrop)
        {
            trait = pathof (N (n)->b, &e, &rest, NULL);

            if (!trait || rest || D (trait)->kind != n_trait)
                fail (N (N (n)->b)->pos, "this is not a trait");

            uint32_t *at = mapat (&impls, both (trait, typekey (native, d)));

            if (*at)
                fail (pos, "the type already has an impl of this trait");

            *at = n;

            if (D (trait)->mod != mod && (!d || D (d)->mod != mod))
                fail (pos, "an impl is in the module of the type or the trait");
        }
    }

    if (!trait && (d ? D (d)->mod != mod : D (rootof (mod))->name != 0))
        fail (pos, "this impl belongs into the module of the type");

    /* What the impl leaves out comes from the trait.  */
    nums_t all = { 0 };

    each (x, N (n)->c) push (&all, x);

    if (trait)
        each (x, N (D (trait)->node)->c)
        {
            bool has = false;

            each (y, N (n)->c) has |= N (y)->a == N (x)->a;

            if (!has && !itemof (N (x)->d, 1))
                fail (pos, "the function `%s` of the trait is missing",
                      textof (N (x)->a));

            if (!has)
                push (&all, x);
        }

    for (uint32_t i = 0; i < all.n; i++)
    {
        node_t x = all.at[i];
        bool isown = i < countof (N (n)->c);
        decl_t f = adddecl (isown ? mod : D (trait)->mod, x, N (x)->a);
        declinfo_t *info = D (f);
        uint32_t *at = mapat (&methods, both (typekey (native, d), N (x)->a));
        nums_t names = { 0 };

        checkattrs (info->attrs);

        if (*at)
            fail (N (x)->pos, "the type already has a function `%s`",
                  textof (N (x)->a));

        if (isdrop && strcmp (textof (N (x)->a), "drop"))
            fail (N (x)->pos, "Drop only has a function `drop`");

        *at = f;
        info->impl = n;
        info->ispub |= trait || isdrop;
        info->feats = scoped (D (info->mod)->feats, info->attrs);
        info->nimpl = countof (generics);

        each (g, generics) push (&names, g);

        each (g, N (x)->b) push (&names, g);

        info->generics = listof (names.at, names.n);
        __builtin_free (names.at);

        if (!itemof (N (x)->d, 1))
            fail (N (x)->pos, "this function has no body");
    }

    __builtin_free (all.at);
}

decl_t
methodof (type_t t, sym_t name)
{
    uint32_t key = typekey (t, 0);

    return key ? mapget (&methods, both (key, name)) : 0;
}

decl_t
dropof (type_t t)
{
    decl_t d = methodof (t, symof ("drop"));
    node_t trait = d ? N (D (d)->impl)->b : 0;

    return trait && !strcmp (textof (N (trait)->a), "Drop") ? d : 0;
}

bool
implements (type_t t, decl_t trait)
{
    uint32_t key = typekey (t, 0);

    return key && mapget (&impls, both (trait, key));
}
