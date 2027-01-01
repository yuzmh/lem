/* role.c - Which declarations the compiler itself uses.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   The compiler knows no name of `core`.  An attribute there says what a
   declaration is for: `#[op(add)]` stands before the trait that `a + b` calls,
   and `#[drop]` before the one for the end of a value.  So `core` is a cask as
   any other, and somebody can write a new one, or a program without it.  */

#include "melo.h"
#include <string.h>

static const struct
{
    uint16_t attr, text; /* The argument, or 0.  */
    const char *what;    /* For who has no `core`.  */
    uint8_t kind, count; /* Of a trait: how many functions it has.  */
#define anycount 255
} known[r_count] = {
    [o_add] = { name_op, name_add, "`+`", n_trait, 1 },
    [o_sub] = { name_op, name_sub, "`-`", n_trait, 1 },
    [o_mul] = { name_op, name_mul, "`*`", n_trait, 1 },
    [o_div] = { name_op, name_div, "`/`", n_trait, 1 },
    [o_rem] = { name_op, name_rem, "`%`", n_trait, 1 },
    [o_and] = { name_op, name_and, "`&`", n_trait, 1 },
    [o_or] = { name_op, name_or, "`|`", n_trait, 1 },
    [o_xor] = { name_op, name_xor, "`^`", n_trait, 1 },
    [o_shl] = { name_op, name_shl, "`<<`", n_trait, 1 },
    [o_shr] = { name_op, name_shr, "`>>`", n_trait, 1 },
    [o_addw] = { name_op, name_add_wrap, "`+%`", n_trait, 1 },
    [o_subw] = { name_op, name_sub_wrap, "`-%`", n_trait, 1 },
    [o_mulw] = { name_op, name_mul_wrap, "`*%`", n_trait, 1 },
    [o_eq] = { name_op, name_eq, "`==`", n_trait, 1 },
    [o_cmp] = { name_op, name_cmp, "`<=>`", n_trait, 1 },
    [o_not] = { name_op, name_not, "`!`", n_trait, 1 },
    [o_neg] = { name_op, name_neg, "`-`", n_trait, 1 },
    [r_deref] = { name_op, name_deref, "`*`", n_trait, 1 },
    [r_deref_mut] = { name_op, name_deref_mut, "a change of `*x`", n_trait, 1 },
    [r_assign + o_add] = { name_op, name_add_assign, "`+=`", n_trait, 1 },
    [r_assign + o_sub] = { name_op, name_sub_assign, "`-=`", n_trait, 1 },
    [r_assign + o_mul] = { name_op, name_mul_assign, "`*=`", n_trait, 1 },
    [r_assign + o_div] = { name_op, name_div_assign, "`/=`", n_trait, 1 },
    [r_assign + o_rem] = { name_op, name_rem_assign, "`%=`", n_trait, 1 },
    [r_assign + o_and] = { name_op, name_and_assign, "`&=`", n_trait, 1 },
    [r_assign + o_or] = { name_op, name_or_assign, "`|=`", n_trait, 1 },
    [r_assign + o_xor] = { name_op, name_xor_assign, "`^=`", n_trait, 1 },
    [r_assign + o_shl] = { name_op, name_shl_assign, "`<<=`", n_trait, 1 },
    [r_assign + o_shr] = { name_op, name_shr_assign, "`>>=`", n_trait, 1 },
    [r_index] = { name_op, name_index, "`a[i]`", n_trait, 1 },
    [r_change] = { name_op, name_index_mut, "a change of `a[i]`", n_trait, 1 },
    [r_next] = { name_op, name_next, "`for`", n_trait, 1 },
    [r_from] = { name_op, name_from, "an error of another type", n_trait, 1 },
    [r_drop] = { name_drop, 0, "the end of a value", n_trait, 1 },
    [r_copy] = { name_copy, 0, "a copy", n_trait, 0 },
    [r_send] = { name_send, 0, "other threads", n_trait, 0 },
    [r_range] = { name_range, 0, "a range", n_struct, 0 },
    [r_tuple] = { name_tuple, 0, "a tuple", n_fn, 0 },
    [r_panic] = { name_panic, 0, "a failed check", n_fn, 0 },
    [r_alloc] = { name_alloc, 0, "an allocator", n_trait, anycount },
    [r_global] = { name_global, 0, "all memory", n_static, 0 },
    [r_rem] = { name_rem, 0, "`%` of floats", n_fn, 0 },
    [r_args] = { name_args, 0, "the arguments", n_static, 0 },
};

static decl_t roles[r_count];

/* The enums whose variants need no path.  */
static nums_t bares;

/* Return whether D, a static for all memory, is that of the cask with the trait
   for it.  */
static bool
isusual (decl_t d)
{
    decl_t trait = roles[r_alloc];

    return trait && rootof (D (d)->mod) == rootof (D (trait)->mod);
}

/* Fail if the trait D does not begin with COUNT functions that others give, or
   has more of them.  With these, it can also have some with a body.  */
static void
checkcount (decl_t d, uint32_t count, uint32_t pos)
{
    list_t all = N (D (d)->node)->c;
    bool isgood = count ? countof (all) >= count : !countof (all);

    each (x, all)
        isgood &= isbare (x) == (i_x < count);

    if (!isgood)
        fail (pos, "this trait has to have %s",
              count ? "one function without a body, which is the first"
                    : "no functions");
}

void
addroles (decl_t d)
{
    each (a, D (d)->attrs)
    {
        sym_t name = N (a)->a;
        const char *text = attrarg (a, 0);
        sym_t first = text ? symof (text) : 0;
        uint32_t pos = N (a)->pos;
        int r = 0;

        if (name == name_bare)
            push (&bares, d);

        while (r < r_count
               && (known[r].attr != name
                   || (known[r].text && known[r].text != first)))
            r++;

        if (r == r_count)
        {
            if (name == name_op)
                fail (pos, "there is no operator `%s` for a trait", text);

            continue;
        }

        if (D (d)->kind != known[r].kind)
            fail (pos, "`%s` has no meaning here", textof (name));

        if (r == r_args && !attrof (D (d)->attrs, name_name))
            fail (pos, "`args` also needs a `name`");

        if (known[r].kind == n_trait && known[r].count != anycount)
            checkcount (d, known[r].count, pos);

        /* The one in the cask of the trait is only there until the program has
           its own.  */
        if (r == r_global && roles[r] && isours (d) && isusual (roles[r]))
        {
            roles[r] = 0;
            forgetlib ();
        }
        else if (r == r_global && roles[r] && isusual (d))
            continue;

        if (roles[r])
            fail (pos, "`%s` is for %s already", declpath (roles[r]),
                  known[r].what);

        roles[r] = d;
        D (d)->isnamed = true;
    }
}

/* Fail if the static D cannot give memory.  */
static void
checkglobal (decl_t d)
{
    decl_t trait = roles[r_alloc];

    if (!trait)
        return;

    valueof (d);

    if (!implements (D (d)->type, trait, 0))
        fail (N (D (d)->node)->pos,
              "`%s` has no impl of `%s`, so it gives no memory; the program "
              "needs a static with `#[global]` that has one",
              typetext (D (d)->type), declpath (trait));
}

decl_t
currentof (decl_t d)
{
    static decl_t good;

    if (!d || D (d)->kind != n_static || !attrof (D (d)->attrs, name_global))
        return d;

    d = roles[r_global];

    if (d != good)
        checkglobal (d);

    return good = d;
}

decl_t
roleof (uint8_t r)
{
    return roles[r];
}

decl_t
needrole (uint8_t r, uint32_t pos)
{
    if (!roles[r])
        fail (pos, "nothing is there for %s; `core` has it with `#[%s%s%s%s]`",
              known[r].what, textof (known[r].attr), known[r].text ? "(" : "",
              textof (known[r].text), known[r].text ? ")" : "");

    return roles[r];
}

sym_t
rolename (uint8_t r)
{
    return roles[r] ? N (itemof (N (D (roles[r])->node)->c, 0))->a : 0;
}

decl_t
methodfor (type_t t, uint8_t r)
{
    decl_t d = roles[r] ? methodof (t, rolename (r)) : 0;

    return d && D (d)->trait == roles[r] ? d : 0;
}

type_t
ordering (uint32_t pos)
{
    decl_t trait = needrole (o_cmp, pos);
    node_t of = itemof (N (itemof (N (D (trait)->node)->c, 0))->d, 0);
    env_t e = traitenv (trait, 0, 0);
    type_t t = of ? resolve (of, &e) : 0;

    if (!t || T (t)->kind != t_enum || countof (layout (t)->fields) != 3
        || T (t)->size != 1)
        fail (N (D (trait)->node)->pos,
              "`<=>` gives an enum with three variants for less, the same and "
              "greater");

    return t;
}

decl_t
bareof (sym_t name, decl_t mod)
{
    for (uint32_t i = 0; i < bares.n; i++)
        if (memberof (bares.at[i], name) >= 0
            && (iscore (bares.at[i])
                || rootof (D (bares.at[i])->mod) == rootof (mod)))
            return bares.at[i];

    return 0;
}

bool
isvariable (decl_t d)
{
    return D (d)->isextern || N (D (d)->node)->op;
}

bool
iscore (decl_t d)
{
    return coremod && rootof (d) == coremod;
}

void
walkroles (struct store *w)
{
    walkone (w, &roles);
    walkvec (w, &bares);
}
