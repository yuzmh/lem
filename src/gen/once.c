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

    if (x->kind != n_name || x->c)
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
    each (g, D (d)->generics) if (N (g)->a == name) return true;

    if (d == o.d)
        each (g, o.env.names) if (N (g)->a == name) return true;

    return !strcmp (textof (name), "Self");
}

/* Return whether the type N of D has such a name in it, or a tree of a macro.
 */
static bool
isopentype (node_t n, decl_t d)
{
    if (!n)
        return false;

    const tree_t *x = N (n);

    switch (x->kind)
    {
    case n_name:
        if (x->c ? isopentype (x->c, d) : isgiven (x->a, d))
            return true;

        each (a, x->b) if (isopentype (a, d)) return true;

        return false;

    case n_ref:
    case n_ptr:
    case n_slice:
        return isopentype (x->a, d);

    case n_tuple:
    case n_sign:
        each (a, x->a) if (isopentype (a, d)) return true;

        return false;
    }

    /* The others have numbers in them, or names of traits.  */
    return true;
}

/* Check the type N.  */
static void
type (node_t n)
{
    if (!n)
        return;

    const tree_t *x = N (n);

    if (!isopentype (n, o.d))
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
        each (a, x->a) type (a);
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
            each (m, N (D (d)->node)->c) if (N (m)->a == x->b) return (
                struct seen){ N (m)->b, d };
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
            "load", "store", "swap",     "exchange", "add",    "sub",
            "and",  "or",    "xor",      "min",      "max",    "get",
            "name", "kind",  "text",     "number",   "isenum", "count",
            "type", "field", "variants", "generics" };

    for (; last < decls.n; last++)
        if (last && D (last)->kind == n_fn && D (last)->impl)
            *mapat (&all, D (last)->name) = 1;
        else if (last && D (last)->kind == n_trait)
            each (f, N (D (last)->node)->c) * mapat (&all, N (f)->a) = 1;

    if (mapget (&all, name))
        return;

    for (size_t i = 0; i < sizeof natives / sizeof *natives; i++)
        if (!strcmp (textof (name), natives[i]))
            return;

    fail (pos, "no type has a function `%s`", textof (name));
}

/* Return whether the compiler itself has a function or a variant NAME.  */
static bool
isnative (const char *name)
{
    static const char *const names[]
        = { "Some",  "None", "Ok",   "Err",      "size_of",   "align_of",
            "fence", "zero", "bits", "slice_of", "slice_mut", "tag" };

    for (size_t i = 0; i < sizeof names / sizeof *names; i++)
        if (!strcmp (name, names[i]))
            return true;

    return false;
}

/* Check the path N of a value, which is called with COUNT arguments, or not if
   this is -1.  */
static void
path (node_t n, int count)
{
    const tree_t *x = N (n);
    sym_t rest;
    node_t owner = 0;

    each (a, x->b) type (a);

    if (variable (n) || (!x->c && isgiven (x->a, o.d)))
        return;

    decl_t d = pathof (n, &o.env, &rest, &owner);

    if (!d && !rest)
    {
        if (isnative (textof (x->a)))
        {
            /* Some, Ok and Err.  */
            if (textof (x->a)[0] <= 'Z' && textof (x->a)[0] != 'N' && count >= 0
                && count != 1)
                fail (x->pos, "`%s` has 1 value, and not %d", textof (x->a),
                      count);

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
        if (d && D (d)->kind == n_enum && memberof (d, rest) >= 0 && count >= 0)
        {
            node_t v
                = itemof (N (D (d)->node)->c, (uint32_t)memberof (d, rest));

            if (countof (N (v)->b) != (uint32_t)count)
                fail (x->pos, "`%s` has %u values, and not %d", textof (rest),
                      countof (N (v)->b), count);
        }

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

/* Bind the names of the pattern N, for values of the type AS.  */
static void
pattern (node_t n, struct seen as)
{
    sym_t rest;

    if (!n)
        return;

    const tree_t *x = N (n);

    switch (x->kind)
    {
    case n_bind:
        know (x->a, x->mark, as);
        break;

    case n_part:
        path (x->a, (int)countof (x->b));
        each (p, x->b) pattern (p, (struct seen){ 0, 0 });
        break;

    case n_fields:
    {
        decl_t d = 0;

        if (N (x->a)->kind == n_name && !isgiven (N (x->a)->a, o.d))
            d = pathof (x->a, &o.env, &rest, NULL);

        each (f, x->b)
        {
            if (d && !rest && D (d)->kind == n_struct
                && memberof (d, N (f)->a) < 0)
                fail (N (f)->pos, "there is no field `%s`", textof (N (f)->a));

            pattern (N (f)->b, (struct seen){ 0, 0 });
        }
        break;
    }

    case n_tuple:
    case n_array:
    case n_alt:
        each (p, x->a) pattern (p, (struct seen){ 0, 0 });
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
    static const char *const natives[] = { "assert", "panic" };
    const tree_t *name = N (x->a);

    if (name->kind != n_name)
        return;

    for (int i = 0; i < 2; i++)
        if (!name->c && !strcmp (textof (name->a), natives[i]))
        {
            each (a, x->b) visit (a);

            return;
        }

    if (!name->c && !strcmp (textof (name->a), "asm"))
        return;

    decl_t d = macroof (x->a, o.env.mod);

    if (!d)
        fail (x->pos, "there is no macro `%s`", textof (name->a));

    /* Those of core take values.  What others take is their matter.  */
    each (a, x->b) if (D (d)->mod == coremod) visit (a);
    else maybe (a);
}

/* Check the object with the parts LIST: a struct, or a variant of an enum.  */
static void
object (const tree_t *x)
{
    sym_t rest = 0;
    decl_t d = 0;

    if (N (x->a)->kind == n_name && !isgiven (N (x->a)->a, o.d))
        d = pathof (x->a, &o.env, &rest, NULL);

    each (i, x->b)
    {
        if (d && !rest && D (d)->kind == n_struct && memberof (d, N (i)->a) < 0)
            fail (N (i)->pos, "`%s` has no field `%s`", declpath (d),
                  textof (N (i)->a));

        visit (N (i)->b);
    }

    if (N (x->a)->kind == n_name && !d && !rest && !isgiven (N (x->a)->a, o.d))
        fail (x->pos, "there is no type `%s`", textof (N (x->a)->a));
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
    case n_do:
    case n_break:
    case n_return:
    case n_yield:
        visit (x->a);
        break;

    case n_bin:
    case n_set:
    case n_index:
    case n_range:
        visit (x->a);
        visit (x->b);
        break;

    case n_repeat:
        visit (x->a);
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

        /* These have names of orders in them.  */
        if (f->kind == n_name && !f->c && !strcmp (textof (f->a), "fence"))
            break;

        each (a, x->b) visit (a);
        break;
    }

    case n_method:
        visit (x->a);
        method (x->b, x->pos);
        each (t, x->d) type (t);

        each (a, x->c)
        {
            static const char *const orders[]
                = { "relaxed", "acquire", "release", "acqrel", "seqcst" };
            bool isorder = false;

            for (int i = 0; i < 5 && N (a)->kind == n_name; i++)
                isorder |= !strcmp (textof (N (a)->a), orders[i]);

            if (!isorder)
                visit (a);
        }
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
        object (x);
        break;

    case n_tuple:
    case n_array:
        each (a, x->a) visit (a);
        break;

    case n_block:
        each (s, x->a) visit (s);
        visit (x->b);
        o.vars.n = outer;
        break;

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

    case n_loop:
        visit (x->a);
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

        struct seen as = x->b   ? (struct seen){ x->b, o.d }
                         : x->c ? seenof (x->c)
                                : nothing;

        pattern (x->a, as);
        break;
    }
    }
}

/* Check the function N, which D is or has in it.  */
static void
onefn (decl_t d, node_t n)
{
    const tree_t *x = N (n);

    if (x->ismacro || !itemof (x->d, 1))
        return;

    o.d = d;
    o.vars.n = 0;
    o.env = (env_t){ .mod = D (d)->mod,
                     .names = D (d)->kind == n_fn ? D (d)->generics : x->b,
                     .feats = D (d)->feats };

    each (p, x->c)
    {
        type (N (p)->b);
        know (N (p)->a, N (p)->mark, (struct seen){ N (p)->b, d });
    }

    type (itemof (x->d, 0));
    visit (itemof (x->d, 1));
}

void
checkonce (decl_t d)
{
    if (D (d)->kind == n_fn)
        onefn (d, D (d)->node);
    else
        each (f, N (D (d)->node)->c) onefn (d, f);
}
