/* once.c - What can be checked in a generic function where it is defined.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A generic function becomes code for each set of types, and is checked there.
   But nobody should have to use one to learn of a mistake in it.  So this walks
   over its tree once, and reports what is wrong for all types: names that mean
   nothing, wrong numbers of arguments, and fields that a struct does not have.

   It never guesses.  What depends on a type in <> is left for later.  */

#include "gen/gen.h"
#include <string.h>

/* A tree of a type, and the declaration that its names are for.  */
struct seen
{
    node_t type; /* Or 0 if it is not known.  */
    decl_t in;
};

/* A variable.  */
struct known
{
    sym_t name;
    uint32_t mark;
    struct seen as;
};

static struct
{
    decl_t d; /* The function, or the trait that it is in.  */
    env_t env;
    vec (struct known) vars;
} o;

static void visit (node_t n);

static void
know (sym_t name, uint32_t mark, struct seen as)
{
    push (&o.vars, (struct known){ name, mark, as });
}

/* Return the variable that N names, or NULL.  */
static struct known *
variable (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind != n_name || x->b || x->c)
        return NULL;

    for (uint32_t i = o.vars.n; i-- > 0;)
        if (o.vars.at[i].name == x->a && o.vars.at[i].mark == x->mark)
            return o.vars.at + i;

    return NULL;
}

/* Return whether NAME stands for something that only a use of D tells.  */
static bool
isgiven (sym_t name, decl_t d)
{
    each (g, D (d)->generics)
        if (N (g)->a == name)
            return true;

    if (d == o.d)
        each (g, o.env.names)
            if (N (g)->a == name)
                return true;

    return !strcmp (textof (name), "Self");
}

/* Return whether the type N of the declaration in DATA has such a name in it,
   or a tree of a macro.  */
static bool
isopentype (node_t n, void *data)
{
    const tree_t *x = N (n);

    /* The others have numbers in them, or names of traits.  */
    return (x->kind != n_name && x->kind != n_ref && x->kind != n_ptr
            && x->kind != n_slice && x->kind != n_tuple && x->kind != n_sign)
           || (x->kind == n_name && !x->c && isgiven (x->a, *(decl_t *)data))
           || anypart (n, isopentype, data);
}

/* Check the type N.  */
static void
type (node_t n)
{
    if (!n)
        return;

    const tree_t *x = N (n);

    if (!isopentype (n, &o.d))
    {
        resolve (n, &o.env);

        return;
    }

    switch (x->kind)
    {
    case n_name:
    {
        sym_t rest;

        if (!x->c && !isgiven (x->a, o.d) && !typeby (x->a)
            && strcmp (textof (x->a), "gen") && strcmp (textof (x->a), "atomic")
            && strcmp (textof (x->a), "range")
            && !pathof (n, &o.env, &rest, NULL))
            fail (x->pos, "there is no type `%s`", textof (x->a));
        break;
    }

    case n_ref:
    case n_ptr:
    case n_slice:
        type (x->a);
        break;

    case n_tuple:
    case n_sign:
        each (a, x->a)
            type (a);
        break;
    }
}

/* Return the struct that a value of the type S is, behind all references, or
   0.  */
static decl_t
structof (struct seen s)
{
    while (s.type && N (s.type)->kind == n_ref)
        s.type = N (s.type)->a;

    if (!s.type || N (s.type)->kind != n_name)
        return 0;

    const tree_t *x = N (s.type);
    decl_t d = 0;

    if (!x->c && !strcmp (textof (x->a), "Self"))
    {
        node_t impl = D (s.in)->impl;

        if (!impl || N (impl)->kind != n_impl
            || N (N (impl)->a)->kind != n_name)
            return 0;

        s.type = N (impl)->a;
        x = N (s.type);
    }

    if (!x->c && isgiven (x->a, s.in))
        return 0;

    sym_t rest = 0;
    env_t e = { .mod = D (s.in)->mod, .names = D (s.in)->generics };

    d = pathof (s.type, &e, &rest, NULL);

    return !rest && d && D (d)->kind == n_struct ? d : 0;
}

/* Return what is known of the type of N without a look at its value.  */
static struct seen
seenof (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind == n_name)
    {
        const struct known *v = variable (n);

        return v ? v->as : (struct seen){ 0, 0 };
    }

    if (x->kind == n_new)
        return (struct seen){ x->a, o.d };

    if (x->kind == n_ref)
        return seenof (x->a);

    if (x->kind == n_field)
    {
        decl_t d = structof (seenof (x->a));

        if (d)
            each (m, N (D (d)->node)->c)
                if (N (m)->a == x->b)
                    return (struct seen){ N (m)->b, d };
    }

    return (struct seen){ 0, 0 };
}

/* Fail unless something has a function NAME for its values.  */
static void
method (sym_t name, uint32_t pos)
{
    static map_t all;
    static decl_t last;
    static const char *const natives[]
        = { "len",  "bytes", "at",       "read",     "write",  "next",
            "load", "store", "swap",     "cas",      "add",    "sub",
            "and",  "or",    "xor",      "min",      "max",    "get",
            "name", "kind",  "text",     "number",   "isenum", "count",
            "type", "field", "variants", "generics", "istext" };

    for (; last < decls.n; last++)
        if (last && D (last)->kind == n_fn && D (last)->impl)
            *mapat (&all, D (last)->name) = 1;
        else if (last && D (last)->kind == n_trait)
            each (f, N (D (last)->node)->c)
                *mapat (&all, N (f)->a) = 1;

    if (mapget (&all, name))
        return;

    for (size_t i = 0; i < sizeof natives / sizeof *natives; i++)
        if (!strcmp (textof (name), natives[i]))
            return;

    fail (pos, "no type has a function `%s`", textof (name));
}

/* Check that the variant NAME of D has COUNT values, if this is not -1.  */
static void
variant (decl_t d, sym_t name, int count, uint32_t pos)
{
    node_t v = itemof (N (D (d)->node)->c, (uint32_t)memberof (d, name));
    uint32_t has = countof (N (v)->b);

    if (count >= 0 && has != (uint32_t)count)
        fail (pos, "`%s` has %u value%s, and not %d", textof (name), has,
              has == 1 ? "" : "s", count);
}

/* Check the path N of a value, which is called with COUNT arguments, or not if
   this is -1.  */
static void
path (node_t n, int count)
{
    const tree_t *x = N (n);
    sym_t rest;
    node_t owner = 0;

    each (a, x->b)
        if (!iswild (a))
            type (a);

    if (variable (n) || (!x->c && isgiven (x->a, o.d)))
        return;

    decl_t d = pathof (n, &o.env, &rest, &owner);

    if (!d && !rest)
    {
        decl_t of = bareof (x->a, o.env.mod);

        if (of)
        {
            variant (of, x->a, count, x->pos);

            return;
        }

        if (typeby (x->a))
            fail (x->pos, "`%s` is a type", textof (x->a));

        fail (x->pos, "there is no `%s` here", textof (x->a));
    }

    if (rest)
    {
        const tree_t *before = N (owner);

        if (!d && before->kind == n_name && !before->c
            && !isgiven (before->a, o.d) && !typeby (before->a)
            && strcmp (textof (before->a), "atomic"))
            fail (before->pos, "there is no type `%s`", textof (before->a));

        /* The functions of a type come from anywhere, but variants do not.  */
        if (d && D (d)->kind == n_enum && memberof (d, rest) >= 0)
            variant (d, rest, count, x->pos);

        return;
    }

    if (D (d)->kind != n_fn || count < 0)
        return;

    const tree_t *f = N (D (d)->node);

    /* The bodies of what is native are in the compiler.  */
    if (!f->ismacro && !f->op && !itemof (f->d, 1) == D (d)->isextern
        && countof (f->c) != (uint32_t)count)
        fail (x->pos, "`%s` has %u parameters, and not %d",
              textof (D (d)->name), countof (f->c), count);
}

/* Check the names in X, an object or a pattern with fields of a struct or of a
   variant.  */
static void
parts (const tree_t *x)
{
    if (N (x->a)->kind != n_name || isgiven (N (x->a)->a, o.d))
        return;

    sym_t rest = 0;
    decl_t d = pathof (x->a, &o.env, &rest, NULL);

    if (!d && !rest)
        fail (x->pos, "there is no type `%s`", textof (N (x->a)->a));

    each (i, x->b)
        if (d && !rest && D (d)->kind == n_struct && N (i)->a
            && memberof (d, N (i)->a) < 0)
            fail (N (i)->pos, "`%s` has no field `%s`", declpath (d),
                  textof (N (i)->a));
}

/* Bind the names of the pattern N, for values of the type AS.  */
static void
pattern (node_t n, struct seen as)
{
    if (!n)
        return;

    const tree_t *x = N (n);

    switch (x->kind)
    {
    case n_bind:
        know (x->a, x->mark, as);
        pattern (x->b, as);
        break;

    case n_part:
        path (x->a, (int)countof (x->b));
        each (p, x->b)
            pattern (p, (struct seen){ 0, 0 });
        break;

    case n_fields:
        parts (x);

        each (f, x->b)
            pattern (N (f)->b, (struct seen){ 0, 0 });
        break;

    case n_tuple:
    case n_array:
    case n_alt:
        each (p, x->a)
            pattern (p, (struct seen){ 0, 0 });
        break;

    case n_ref:
        pattern (x->a, as);
        break;

    case n_with:
        pattern (x->b, as);
        break;
    }
}

/* Let the names in N that mean nothing be variables, as a macro that gets them
   can declare them.  */
static void
maybe (node_t n)
{
    sym_t rest;

    if (n && N (n)->kind == n_name && !N (n)->c && !variable (n)
        && !isgiven (N (n)->a, o.d) && !pathof (n, &o.env, &rest, NULL))
        know (N (n)->a, N (n)->mark, (struct seen){ 0, 0 });
}

static void
macrocall (const tree_t *x)
{
    const tree_t *name = N (x->a);

    if (name->kind != n_name)
        return;

    const char *text = name->c ? "" : textof (name->a);

    if (!strcmp (text, "assert") || !strcmp (text, "panic"))
    {
        each (a, x->b)
            visit (a);

        return;
    }

    if (!strcmp (text, "asm"))
        return;

    decl_t d = macroof (x->a, o.env.mod);

    if (!d)
        fail (x->pos, "there is no macro `%s`", textof (name->a));

    /* Those of core take values.  What others take is their matter.  */
    each (a, x->b)
        if (iscore (d))
            visit (a);
        else
            maybe (a);
}

/* Check the tree N.  Names that it binds stay until its owner ends.  */
static void
visit (node_t n)
{
    static const struct seen nothing;

    if (!n)
        return;

    const tree_t *x = N (n);
    uint32_t outer = o.vars.n;

    switch (x->kind)
    {
    case n_name:
        path (n, -1);
        break;

    case n_un:
    case n_ref:
    case n_deref:
    case n_try:
    case n_break:
    case n_return:
    case n_yield:
    case n_repeat:
    case n_loop:
        visit (x->a);
        break;

    case n_bin:
    case n_set:
    case n_index:
    case n_range:
        visit (x->a);
        visit (x->b);
        break;

    case n_cast:
        visit (x->a);
        type (x->b);
        break;

    case n_call:
    {
        const tree_t *f = N (x->a);

        if (f->kind == n_name)
            path (x->a, (int)countof (x->b));
        else
            visit (x->a);

        /* An order is only a name here.  */
        if (f->kind == n_name && f->c && !strcmp (textof (f->a), "fence"))
            break;

        each (a, x->b)
            visit (a);
        break;
    }

    case n_method:
        visit (x->a);
        method (x->b, x->pos);
        each (t, x->d)
            type (t);

        each (a, x->c)
            if (N (a)->kind != n_name || ordernamed (N (a)->a) < 0)
                visit (a);
        break;

    case n_field:
    {
        visit (x->a);

        decl_t d = structof (seenof (x->a));

        if (d && memberof (d, x->b) < 0)
            fail (x->pos, "`%s` has no field `%s`", declpath (d),
                  textof (x->b));
        break;
    }

    case n_new:
        parts (x);

        each (i, x->b)
            visit (N (i)->b);
        break;

    case n_tuple:
    case n_array:
        each (a, x->a)
            visit (a);
        break;

    case n_block:
    {
        decl_t mod = o.env.mod;

        if (x->op)
            o.env.mod = blockof (n, mod, D (o.d)->name, o.env.feats, 0);

        each (s, x->a)
            visit (s);
        visit (x->b);
        o.env.mod = mod;
        o.vars.n = outer;
        break;
    }

    case n_if:
        visit (x->a);
        visit (x->b);
        o.vars.n = outer;
        visit (x->c);
        break;

    case n_is:
        visit (x->b);
        pattern (x->a, nothing);
        break;

    case n_while:
        visit (x->a);
        visit (x->b);
        o.vars.n = outer;
        break;

    case n_for:
        visit (x->b);
        pattern (x->a, nothing);
        visit (x->c);
        o.vars.n = outer;
        break;

    case n_match:
        visit (x->a);

        each (a, x->b)
        {
            uint32_t before = o.vars.n;

            if (N (a)->kind != n_arm)
                continue;

            pattern (N (a)->a, nothing);
            visit (N (a)->b);
            visit (N (a)->c);
            o.vars.n = before;
        }
        break;

    case n_closure:
        each (p, x->a)
        {
            type (N (p)->b);
            pattern (N (p)->a, (struct seen){ N (p)->b, o.d });
        }

        type (x->b);
        visit (x->c);
        o.vars.n = outer;
        break;

    case n_macro:
        macrocall (x);
        break;

    case n_with:
        visit (x->b);
        break;

    case n_let:
    {
        type (x->b);
        visit (x->c);
        visit (x->d);

        struct seen as = x->b   ? (struct seen){ x->b, o.d }
                         : x->c ? seenof (x->c)
                                : nothing;

        pattern (x->a, as);
        break;
    }
    }
}

/* Check that all in BOUNDS are traits.  */
static void
aretraits (list_t bounds)
{
    each (b, bounds)
    {
        sym_t rest;

        if (N (b)->kind != n_name || isgenbound (b))
            continue;

        decl_t d = pathof (b, &o.env, &rest, NULL);

        if (!d || rest || D (d)->kind != n_trait)
            fail (pos_ (b), "this is not a trait");
    }
}

/* Check the conditions of D, and the bounds of its types, which nothing else
   looks at before somebody uses it.  */
static void
conditions (decl_t d)
{
    const tree_t *x = N (D (d)->node);

    each (g, D (d)->generics)
        if (N (g)->kind == n_generic)
            aretraits (N (g)->b);

    if (x->kind == n_fn)
        each (w, itemof (x->d, 2))
            aretraits (N (w)->b);

    know (symof ("self"), 0, (struct seen){ 0, 0 });

    if (x->kind == n_type && !x->op)
        visit (x->d);

    each (a, D (d)->attrs)
    {
        const char *name = textof (N (a)->a);

        if (!strcmp (name, "post"))
            know (symof ("result"), 0, (struct seen){ 0, 0 });

        if (!strcmp (name, "pre") || !strcmp (name, "post")
            || !strcmp (name, "inv"))
            each (c, N (a)->b)
                visit (c);
    }
}

/* Check the function N, which D is or has in it.  */
static void
onefn (decl_t d, node_t n)
{
    const tree_t *x = N (n);

    if (x->kind != n_fn || x->ismacro || !itemof (x->d, 1))
        return;

    o.d = d;
    o.vars.n = 0;
    o.env = (env_t){ .mod = D (d)->mod,
                     .names = D (d)->kind == n_fn
                                  ? D (d)->generics
                                  : concat (D (d)->generics, x->b),
                     .feats = D (d)->feats };

    each (p, x->c)
    {
        type (N (p)->b);
        know (N (p)->a, N (p)->mark, (struct seen){ N (p)->b, d });
    }

    /* What `impl Trait` stands for is only known with the body.  */
    node_t result = itemof (x->d, 0);

    if (result && N (result)->kind != n_some)
        type (result);

    visit (itemof (x->d, 1));
}

void
checkonce (decl_t d, bool isall)
{
    const tree_t *x = N (D (d)->node);

    o.d = d;
    o.vars.n = 0;
    o.env = (env_t){ .mod = D (d)->mod,
                     .names = D (d)->generics,
                     .feats = D (d)->feats };

    if (x->kind == n_fn)
        each (p, x->c)
            know (N (p)->a, N (p)->mark, (struct seen){ N (p)->b, d });

    conditions (d);

    if (isall && x->kind == n_fn)
        onefn (d, D (d)->node);
    else if (isall)
        each (f, x->c)
            onefn (d, f);
}
