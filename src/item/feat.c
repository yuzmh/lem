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

#define x(name) name_##name,
static const uint16_t features[] = { featurelist (x) };
#undef x

uint32_t
featset (node_t a)
{
    uint32_t set = 0;

    each (x, N (a)->b)
    {
        sym_t name = identof (x);
        uint32_t one = name == name_unsafe ? f_unsafe : 0;

        for (int i = 0; i < numfeatures; i++)
            if (features[i] == name)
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
        sym_t name = N (a)->a;

        if (name == name_enable)
        {
            uint32_t set = featset (a);

            if (set & bit (i_f80) && !target.isx86)
                fail (N (a)->pos, "%s has no f80", target.name);

            if (set & f.locked)
                fail (N (a)->pos, "`%s` is forbidden by a scope around this",
                      firstof (set & f.locked));

            f.on |= set;
        }
        else if (name == name_disable)
            f.on &= ~featset (a);
        else if (name == name_allow)
            f.unused = u_allow;
        else if (name == name_deny)
            f.unused = u_deny;
        else if (name == name_forbid)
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
attrof (list_t attrs, sym_t name)
{
    each (a, attrs)
        if (N (a)->a == name)
            return a;

    return 0;
}

uint8_t
inliningof (list_t attrs)
{
    node_t a = attrof (attrs, name_inline);

    if (!a)
        return in_any;

    if (!countof (N (a)->b))
        return in_hint;

    node_t x = itemof (N (a)->b, 0);
    sym_t how = identof (x);

    if (how != name_always && how != name_never)
        fail (N (x)->pos, "write `always` or `never`");

    return how == name_always ? in_always : in_never;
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
    w_impl = 1024,
    w_type = w_struct | w_enum,
    w_item = w_fn | w_type | w_static | w_block | w_other,
    w_code = w_if | w_loop | w_expr,
    w_scope = w_item | w_code
};

static const struct
{
    uint16_t where;
    uint8_t least, most; /* How many arguments it has.  */
} known[] = {
    [name_align] = { w_struct | w_static, 1, 1 },
    [name_atomic] = { w_struct, 0, 0 },
    [name_alloc] = { w_other, 0, 0 },
    [name_allow] = { w_scope, 1, 9 },
    [name_bare] = { w_enum, 0, 0 },
    [name_bench] = { w_fn, 0, 0 },
    [name_cold] = { w_fn, 0, 0 },
    [name_copy] = { w_other, 0, 0 },
    [name_deny] = { w_scope, 1, 9 },
    [name_deprecated] = { w_item, 0, 1 },
    [name_derive] = { w_type, 1, 99 },
    [name_disable] = { w_scope, 1, 99 },
    [name_drop] = { w_other, 0, 0 },
    [name_dyn] = { w_struct, 0, 0 },
    [name_enable] = { w_scope, 1, 99 },
    [name_expose] = { w_fn | w_static, 0, 0 },
    [name_forbid] = { w_scope, 1, 99 },
    [name_global] = { w_static, 0, 0 },
    [name_hot] = { w_fn, 0, 0 },
    [name_inline] = { w_fn, 0, 1 },
    [name_inv] = { w_struct, 1, 99 },
    [name_likely] = { w_if, 0, 0 },
    [name_must_use] = { w_fn | w_type, 0, 0 },
    [name_name] = { w_fn | w_static, 1, 1 },
    [name_no_alloc] = { w_fn, 0, 0 },
    [name_no_panic] = { w_fn, 0, 0 },
    [name_op] = { w_other, 1, 1 },
    [name_open] = { w_other, 0, 0 },
    [name_packed] = { w_struct, 0, 0 },
    [name_panic] = { w_fn, 0, 0 },
    [name_post] = { w_fn, 1, 99 },
    [name_pre] = { w_fn, 1, 99 },
    [name_pure] = { w_fn, 0, 0 },
    [name_range] = { w_struct, 0, 0 },
    [name_rem] = { w_fn, 0, 0 },
    [name_repr] = { w_type, 1, 1 },
    [name_section] = { w_fn | w_static, 1, 1 },
    [name_target] = { w_fn, 1, 99 },
    [name_test] = { w_fn, 0, 1 },
    [name_try] = { w_enum, 0, 0 },
    [name_tuple] = { w_fn, 0, 0 },
    [name_unlikely] = { w_if, 0, 0 },
    [name_unroll] = { w_loop, 1, 1 },
    [name_send] = { w_other, 0, 0 },
    [name_unsafe] = { w_fn | w_code | w_impl, 1, 3 },
    [name_vectorize] = { w_loop, 0, 1 },
    [name_weak] = { w_fn | w_static, 0, 0 },
};

bool
isattr (sym_t name)
{
    return name < sizeof known / sizeof *known && known[name].where;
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
    case n_extern:
        return w_other;
    case n_impl:
        return w_other | w_impl;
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
        sym_t name = x->a;

        if (!isattr (name))
            fail (x->pos, "there is no attribute `%s`", textof (name));

        if (!(known[name].where & where))
            fail (x->pos, "`%s` has no meaning here", textof (name));

        if (countof (x->b) < known[name].least
            || countof (x->b) > known[name].most)
            fail (x->pos,
                  known[name].most ? "`%s` needs other arguments"
                                   : "`%s` has no arguments",
                  textof (name));

        /* Only the first of these would count.  */
        if (known[name].most <= 3 || name == name_target)
            each (y, attrs)
                if (y != a && i_y < i_a && N (y)->a == x->a)
                    fail (x->pos, "there already is a `%s`", textof (name));

        /* These are texts.  */
        if (name == name_name || name == name_section
            || name == name_deprecated)
            each (y, x->b)
                if (N (y)->kind != n_text)
                    fail (N (y)->pos, "a text is expected");

        if (name == name_op && N (itemof (x->b, 0))->kind != n_name)
            fail (x->pos, "write the name of an operator, such as `add`");

        if (name == name_inline)
            inliningof (attrs);

        if (name == name_unsafe && featset (a) & ~f_unsafe)
            fail (x->pos, "this is no unsafe capability");

        /* An enum also has numbers, which `tagof` checks.  */
        node_t first = itemof (x->b, 0);

        if (name == name_repr && where == w_struct
            && (N (first)->kind != n_name || N (first)->a != name_c))
            fail (N (first)->pos, "a struct has `repr(c)`; its address is "
                                  "for `align`");

        if (name == name_allow || name == name_deny)
            each (y, x->b)
                if (N (y)->kind != n_name || N (y)->a != name_unused)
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
attrtext (list_t attrs, sym_t name)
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
    node_t old = d ? attrof (D (d)->attrs, name_deprecated) : 0;

    if (!d)
        return;

    D (d)->isnamed = true;

    if (!old || *mapat (&seen, pos + 1))
        return;

    const char *text = attrtext (D (d)->attrs, name_deprecated);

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
