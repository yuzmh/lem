/* feat.c - Features and attributes.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "item/part.h"
#include <string.h>

/* Features.  */

const char *const featnames[numfeatures] = {
#define x(name) #name,
    featurelist (x)
#undef x
};

uint32_t
featset (node_t a)
{
    uint32_t set = 0;

    each (x, N (a)->b)
    {
        const char *name
            = N (x)->kind == n_name && !N (x)->c ? textof (N (x)->a) : "";
        uint32_t one = !strcmp (name, "unsafe") ? f_unsafe : 0;

        for (int i = 0; i < numfeatures; i++)
            if (!strcmp (featnames[i], name))
                one = bit (i);

        if (!one)
            fail (N (x)->pos, "there is no feature with this name");

        set |= one;
    }

    return set;
}

/* Print the first feature in SET.  */
static const char *
firstof (uint32_t set)
{
    return featnames[__builtin_ctz (set)];
}

feats_t
scoped (feats_t f, list_t attrs)
{
    each (a, attrs)
    {
        const char *name = textof (N (a)->a);

        if (!strcmp (name, "enable"))
        {
            uint32_t set = featset (a);

            if (set & bit (i_f80) && !target.isx86)
                fail (N (a)->pos, "%s has no f80", target.name);

            if (set & f.locked)
                fail (N (a)->pos, "`%s` is forbidden by a scope around this",
                      firstof (set & f.locked));

            f.on |= set;
        }
        else if (!strcmp (name, "disable"))
            f.on &= ~featset (a);
        else if (!strcmp (name, "allow"))
            f.unused = u_allow;
        else if (!strcmp (name, "deny"))
            f.unused = u_deny;
        else if (!strcmp (name, "forbid"))
        {
            uint32_t set = featset (a);

            f.on &= ~set;
            f.locked |= set;
        }
    }

    return f;
}

void
needs (feats_t f, uint32_t want, uint32_t pos)
{
    uint32_t left = want & ~f.on;

    if (left)
        fail (pos, "`%s` is %s here", firstof (left),
              left & f.locked ? "forbidden" : "not enabled");
}

/* Attributes.  */

node_t
attrof (list_t attrs, const char *name)
{
    each (a, attrs)
        if (!strcmp (textof (N (a)->a), name))
            return a;

    return 0;
}

uint8_t
inliningof (list_t attrs)
{
    node_t a = attrof (attrs, "inline");

    if (!a)
        return in_any;

    if (!countof (N (a)->b))
        return in_hint;

    const tree_t *x = N (itemof (N (a)->b, 0));
    const char *how = x->kind == n_name && !x->c ? textof (x->a) : "";

    if (strcmp (how, "always") && strcmp (how, "never"))
        fail (x->pos, "write `always` or `never`");

    return *how == 'a' ? in_always : in_never;
}

/* Where an attribute can stand.  */
enum
{
    w_fn = 1,
    w_struct = 2,
    w_enum = 4,
    w_static = 8,
    w_member = 16,
    w_block = 32, /* A file, a module, or statements in braces.  */
    w_other = 64,
    w_if = 128,
    w_loop = 256,
    w_expr = 512,
    w_type = w_struct | w_enum,
    w_item = w_fn | w_type | w_static | w_block | w_other,
    w_code = w_if | w_loop | w_expr,
    w_scope = w_item | w_code
};

static const struct
{
    const char *name;
    uint16_t where;
    uint8_t least, most; /* How many arguments it has.  */
} known[] = {
    { "align", w_struct | w_static, 1, 1 },
    { "alloc", w_other, 0, 0 },
    { "allow", w_scope, 1, 9 },
    { "bare", w_enum, 0, 0 },
    { "bench", w_fn, 0, 0 },
    { "cold", w_fn, 0, 0 },
    { "copy", w_other, 0, 0 },
    { "deny", w_scope, 1, 9 },
    { "deprecated", w_item, 0, 1 },
    { "derive", w_type, 1, 99 },
    { "disable", w_scope, 1, 99 },
    { "drop", w_other, 0, 0 },
    { "dyn", w_struct, 0, 0 },
    { "enable", w_scope, 1, 99 },
    { "expose", w_fn | w_static, 0, 0 },
    { "forbid", w_scope, 1, 99 },
    { "gen", w_enum, 0, 0 },
    { "global", w_static, 0, 0 },
    { "hot", w_fn, 0, 0 },
    { "inline", w_fn, 0, 1 },
    { "inv", w_struct, 1, 99 },
    { "likely", w_if, 0, 0 },
    { "must_use", w_fn | w_type, 0, 0 },
    { "name", w_fn | w_static, 1, 1 },
    { "native", w_fn, 0, 0 },
    { "no_alloc", w_fn, 0, 0 },
    { "no_panic", w_fn, 0, 0 },
    { "op", w_other, 1, 1 },
    { "open", w_other, 0, 0 },
    { "packed", w_struct, 0, 0 },
    { "panic", w_fn, 0, 0 },
    { "post", w_fn, 1, 99 },
    { "pre", w_fn, 1, 99 },
    { "pure", w_fn, 0, 0 },
    { "rem", w_fn, 0, 0 },
    { "repr", w_type, 1, 1 },
    { "section", w_fn | w_static, 1, 1 },
    { "target", w_fn, 1, 99 },
    { "test", w_fn, 0, 1 },
    { "try", w_enum, 0, 0 },
    { "tuple", w_fn, 0, 0 },
    { "unlikely", w_if, 0, 0 },
    { "unroll", w_loop, 1, 1 },
    { "unsafe", w_fn | w_code, 1, 3 },
    { "vectorize", w_loop, 0, 1 },
    { "weak", w_fn | w_static, 0, 0 },
};

/* Return the number of the attribute NAME in `known`, or -1.  */
static int
findattr (const char *name)
{
    for (size_t i = 0; i < sizeof known / sizeof *known; i++)
        if (!strcmp (known[i].name, name))
            return i;

    return -1;
}

bool
isattr (sym_t name)
{
    return findattr (textof (name)) >= 0;
}

/* Return where the tree N has its attributes.  */
static uint32_t
whereof (node_t n)
{
    switch (n ? N (n)->kind : n_mod)
    {
    case n_fn:
        return w_fn;
    case n_struct:
        return w_struct;
    case n_enum:
        return w_enum;
    case n_static:
        return w_static;
    case n_mod:
        return w_block;
    case n_block:
        return w_block | w_expr;
    case n_member:
    case n_variant:
        return w_member;
    case n_trait:
    case n_type:
    case n_const:
    case n_use:
    case n_impl:
    case n_extern:
        return w_other;
    case n_if:
        return w_if;
    case n_while:
    case n_loop:
    case n_for:
        return w_loop;
    }

    return w_expr;
}

void
checkattrs (list_t attrs, node_t n)
{
    uint32_t where = whereof (n);

    each (a, attrs)
    {
        const tree_t *x = N (a);
        const char *name = textof (x->a);
        int i = findattr (name);

        if (i < 0)
            fail (x->pos, "there is no attribute `%s`", name);

        if (!(known[i].where & where))
            fail (x->pos, "`%s` has no meaning here", name);

        if (countof (x->b) < known[i].least || countof (x->b) > known[i].most)
            fail (x->pos,
                  known[i].most ? "`%s` needs other arguments"
                                : "`%s` has no arguments",
                  name);

        /* Only the first of these would count.  */
        if (known[i].most <= 3 || !strcmp (name, "target"))
            each (y, attrs)
                if (y != a && i_y < i_a && N (y)->a == x->a)
                    fail (x->pos, "there already is a `%s`", name);

        /* These are texts.  */
        if (!strcmp (name, "name") || !strcmp (name, "section")
            || !strcmp (name, "deprecated"))
            each (y, x->b)
                if (N (y)->kind != n_text)
                    fail (N (y)->pos, "a text is expected");

        if (!strcmp (name, "op") && N (itemof (x->b, 0))->kind != n_name)
            fail (x->pos, "write the name of an operator, such as `add`");

        if (!strcmp (name, "inline"))
            inliningof (attrs);

        if (!strcmp (name, "unsafe") && featset (a) & ~f_unsafe)
            fail (x->pos, "this is no unsafe capability");

        /* An enum also has numbers, which `tagof` checks.  */
        node_t first = itemof (x->b, 0);

        if (!strcmp (name, "repr") && where == w_struct
            && (N (first)->kind != n_name
                || strcmp (textof (N (first)->a), "c")))
            fail (N (first)->pos, "a struct has `repr(c)`; its address is "
                                  "for `align`");

        if (!strcmp (name, "allow") || !strcmp (name, "deny"))
            each (y, x->b)
                if (N (y)->kind != n_name
                    || strcmp (textof (N (y)->a), "unused"))
                    fail (N (y)->pos,
                          "the only warning with a name is `unused`");
    }
}

const char *
attrarg (node_t a, uint32_t i)
{
    return a && i < countof (N (a)->b) ? textof (N (itemof (N (a)->b, i))->a)
                                       : NULL;
}

const char *
attrtext (list_t attrs, const char *name)
{
    return attrarg (attrof (attrs, name), 0);
}

uint32_t
attrnumber (node_t a, uint32_t most)
{
    if (!countof (N (a)->b))
        return 0;

    const tree_t *x = N (itemof (N (a)->b, 0));

    if (x->kind != n_int || !ints.at[x->a] || ints.at[x->a] > most
        || ints.at[x->a] & (ints.at[x->a] - 1))
        fail (x->pos, "a power of two up to %u is expected", most);

    return ints.at[x->a];
}

/* What is used.  */

void
mention (decl_t d, uint32_t pos)
{
    static map_t seen;
    node_t old = d ? attrof (D (d)->attrs, "deprecated") : 0;

    if (!d)
        return;

    D (d)->isnamed = true;

    if (!old || *mapat (&seen, pos + 1))
        return;

    const char *text = attrtext (D (d)->attrs, "deprecated");

    *mapat (&seen, pos + 1) = 1;
    warn (pos, "`%s` is deprecated%s%s", declpath (d), text ? ": " : "",
          text ? text : "");
}

void
unused (feats_t f, uint32_t pos, const char *what, const char *name)
{
    static map_t seen;

    if (*name == '_' || f.unused == u_allow || !pos || *mapat (&seen, pos))
        return;

    *mapat (&seen, pos) = 1;

    if (f.unused == u_deny)
        report (pos, "%s `%s` is never used", what, name);
    else
        warn (pos, "%s `%s` is never used", what, name);
}
