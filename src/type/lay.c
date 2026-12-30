/* lay.c - Where the parts of a type are in memory.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"
#include <string.h>

/* Layout.  */

/* Return N rounded up to a multiple of TO.  */
static uint64_t
roundup (uint64_t n, uint64_t to)
{
    return (n + to - 1) / to * to;
}

/* Add what a part X means for all of T.  */
static void
include (typeinfo_t *t, const typeinfo_t *x)
{
    t->iscopy &= x->iscopy;
    t->isdrop |= x->isdrop;
    t->hasref |= x->hasref;
    t->haslink |= x->haslink;
    t->hasatomic |= x->hasatomic;
    t->feats |= x->feats;

    if (x->align > t->align)
        t->align = x->align;
}

/* Place the FIELDS of T one after another.  Unless they are KEPT in this order,
   those with a larger alignment come first, so that there are no gaps.  */
static void
arrange (typeinfo_t *t, list_t fields, bool iskept)
{
    bool isclose = t->ispacked;

    uint32_t n = countof (fields), offsets[n + 1];

    for (uint32_t i = 0; i < n; i++)
        include (t, layout (itemof (fields, i)));

    if (isclose)
        t->align = 1;

    for (uint32_t align = iskept || isclose ? 1 : 16; align; align /= 2)
        for (uint32_t i = 0; i < n; i++)
        {
            const typeinfo_t *x = T (itemof (fields, i));

            if (!iskept && !isclose && x->align != align)
                continue;

            t->size = isclose ? t->size : roundup (t->size, x->align);
            offsets[i] = t->size;

            if (x->size > INT32_MAX - t->size)
                fail (0, "a type has more than 2 GB");

            t->size += x->size;
        }

    t->fields = fields;
    t->places = listof (offsets, n);
}

/* Return whether the attributes of T ask for this ARG of NAME.  */
static bool
isasked (const typeinfo_t *t, const char *name, const char *arg)
{
    node_t a = attrof (D (t->decl)->attrs, name);

    if (a)
        each (x, N (a)->b) if (N (x)->kind == n_name
                               && !strcmp (textof (N (x)->a), arg)) return true;

    return false;
}

/* Set the layout of the struct or enum T.  */
static void
arrangenamed (typeinfo_t *t, type_t number)
{
    list_t parts = partsof (number);
    node_t align = attrof (D (t->decl)->attrs, "align");

    list_t attrs = D (t->decl)->attrs;

    t->isown = dropof (number) != 0;
    t->ispacked = attrof (attrs, "packed") != 0;

    if (t->kind == t_struct)
        arrange (t, parts, isasked (t, "repr", "c"));
    else
    {
        uint32_t n = countof (parts), offsets[n + 1];

        t->numbers = numbersof (number);
        t->state = 2;

        uint32_t tag = layout (tagof (number))->size;
        bool isc = isasked (t, "repr", "c");
        uint32_t most = tag;

        /* In C, the values are a union behind the tag.  */
        for (uint32_t i = 0; isc && i < n; i++)
            if (layout (itemof (parts, i))->align > most)
                most = layout (itemof (parts, i))->align;

        t->state = 1;
        t->align = tag;

        for (uint32_t i = 0; i < n; i++)
        {
            const typeinfo_t *x = layout (itemof (parts, i));

            include (t, x);
            offsets[i] = roundup (tag, isc ? most : x->align);

            if (offsets[i] + x->size > t->size)
                t->size = offsets[i] + x->size;
        }

        if (t->size < tag)
            t->size = tag;

        t->fields = parts;
        t->places = listof (offsets, n);
    }

    if (align)
    {
        uint32_t want = attrnumber (align, 4096);

        if (want > t->align)
            t->align = want;
    }

    if (!isasked (t, "derive", "Copy"))
        t->iscopy = false;
    else if ((!t->iscopy && !countof (t->args)) || t->isown)
        fail (D (t->decl)->node ? N (D (t->decl)->node)->pos : 0,
              "`%s` cannot be Copy, because %s", typetext (number),
              t->isown ? "it has a function `drop`"
                       : "one of its fields is not");

    t->isdrop |= t->isown;

    if (t->ispacked && t->isdrop)
        fail (N (D (t->decl)->node)->pos,
              "a packed struct cannot have fields that are dropped");
}

/* Look for references in T, whose types so far are in SEEN.  */
static bool
search (type_t t, nums_t *seen)
{
    const typeinfo_t *x = layout (t);

    if (x->hasref || x->borrows || x->kind == t_dyn)
        return x->hasref || x->borrows != 1;

    for (uint32_t i = 0; i < seen->n; i++)
        if (seen->at[i] == t)
            return false;

    push (seen, t);

    if (x->kind == t_ptr || x->kind == t_array || x->kind == t_slice
        || x->kind == t_refine)
        return search (x->of, seen);

    each (f, x->fields) if (search (f, seen)) return true;

    return false;
}

bool
borrowing (type_t t)
{
    typeinfo_t *x = layout (t);

    if (!x->borrows)
    {
        nums_t seen = { 0 };

        x->borrows = search (t, &seen) ? 2 : 1;
        vecdrop (&seen);
    }

    return x->borrows == 2;
}

/* The numbers that refinements allow.  */
struct limits
{
    wide_t low, high;
};

static vec (struct limits) limits;

/* Return whether N is the name `self`.  */
static bool
isself (node_t n)
{
    return N (n)->kind == n_name && !N (n)->c
           && !strcmp (textof (N (n)->a), "self");
}

/* Narrow X by the condition N, whose names mean what E says.  */
static void
narrow (struct limits *x, node_t n, type_t t, const env_t *e)
{
    const tree_t *c = N (n);

    if (c->kind != n_bin)
        return;

    if (c->op == o_both)
    {
        narrow (x, c->a, t, e);
        narrow (x, c->b, t, e);
        return;
    }

    if (c->op < o_eq || c->op > o_ge || c->op == o_ne)
        return;

    bool isleft = isself (c->a);
    node_t to = isleft ? c->b : c->a;

    /* Only what surely is a constant.  */
    if ((!isleft && !isself (c->b)) || isself (to)
        || (N (to)->kind != n_int
            && (N (to)->kind != n_name || N (to)->b || N (to)->c)))
        return;

    wide_t v = wrap (t, numberof (to, t, e));
    op_t op = (op_t)c->op;

    if (!isleft)
        op = op == o_lt   ? o_gt
             : op == o_le ? o_ge
             : op == o_gt ? o_lt
             : op == o_ge ? o_le
                          : op;

    if (op == o_eq || op == o_le || op == o_lt)
        x->high = v - (op == o_lt) < x->high ? v - (op == o_lt) : x->high;

    if (op == o_eq || op == o_ge || op == o_gt)
        x->low = v + (op == o_gt) > x->low ? v + (op == o_gt) : x->low;
}

void
limitsof (type_t t, wide_t *low, wide_t *high)
{
    const typeinfo_t *x = T (t);

    if (x->kind == t_refine && x->value)
    {
        *low = limits.at[x->value - 1].low;
        *high = limits.at[x->value - 1].high;
        return;
    }

    t = baseof (t);
    *low = T (t)->kind == t_bool ? 0 : typemin (t);
    *high = T (t)->kind == t_bool ? 1 : typemax (t);
}

typeinfo_t *
layout (type_t number)
{
    typeinfo_t *t = T (number);

    if (t->state == 2)
        return t;

    if (t->state == 3)
        fail (0, "nothing tells the types of the parameters of this closure");

    if (t->state == 1 && t->kind == t_gen)
        fail (N (D (F (gens.at[t->value].make)->decl)->node)->pos,
              "a generator cannot contain itself");

    if (t->state == 1)
        fail (N (D (t->decl)->node)->pos, "`%s` contains itself; use a pointer",
              typetext (number));

    t->state = 1;
    t->align = 1;
    t->iscopy = true;

    switch (t->kind)
    {
    case t_bool:
        t->size = 1;
        break;

    case t_tree:
    case t_int:
    case t_float:
        t->size = t->bits == 80 ? 16 : t->bits / 8;
        t->align = t->size;
        break;

    case t_ref:
    case t_ptr:
        t->size = isfat (number) ? 16 : 8;
        t->align = 8;
        t->iscopy = t->kind == t_ptr || !t->ismut;
        t->hasref = t->kind == t_ref;
        t->haslink = t->hasref;
        break;

    case t_fn:
        t->size = t->align = 8;
        t->haslink = true;
        break;

    case t_atomic:
        t->size = t->align = layout (t->of)->size;
        t->iscopy = false;
        t->hasatomic = true;
        break;

    case t_dyn:
        t->iscopy = false;
        t->hasatomic = true;
        break;

    case t_array:
    {
        const typeinfo_t *x = layout (t->of);

        include (t, x);

        if (x->size && t->value > INT32_MAX / x->size)
            fail (0, "`%s` has more than 2 GB", typetext (number));

        t->size = x->size * t->value;
        break;
    }

    case t_slice:
        include (t, layout (t->of));
        break;

    case t_tuple:
    case t_closure:
        arrange (t, t->args, false);
        break;

    case t_gen:
    {
        list_t fields = 0;

        if (!t->value)
            fail (here, "`%s` only is what a function returns, or a bound",
                  typetext (number));

        /* Its body may have an error, which nothing here is about.  */
        trap_t trap;

        if (!trapped (&trap))
        {
            untrap (&trap);
            t->state = 0;
            leave ();
        }

        layoutgen (t->value, &fields);
        untrap (&trap);
        arrange (t, fields, false);
        t->isdrop = gens.at[t->value].isdrop;
        t->iscopy = false;
        break;
    }

    case t_range:
    {
        uint32_t ends[] = { t->of, t->of };

        arrange (t, listof (ends, 2), true);
        break;
    }

    case t_struct:
    case t_enum:
        arrangenamed (t, number);
        break;

    case t_refine:
    {
        const typeinfo_t *x = layout (t->of);

        include (t, x);
        t->size = x->size;

        /* The numbers of its condition may need the type.  */
        t->state = 2;

        type_t base = baseof (number);

        if (T (base)->kind == t_int && T (base)->bits <= 64)
        {
            env_t e = envof (t->decl, 0, t->args);
            struct limits new;

            limitsof (t->of, &new.low, &new.high);

            if (N (D (t->decl)->node)->d)
                narrow (&new, N (D (t->decl)->node)->d, base, &e);

            if (new.low <= new.high)
            {
                push (&limits, new);
                t->value = limits.n;
            }
        }
        break;
    }
    }

    t->size = roundup (t->size, t->align);
    t->state = 2;

    return t;
}

type_t
tagof (type_t t)
{
    uint32_t most = 0;
    node_t repr = attrof (D (T (t)->decl)->attrs, "repr");

    /* An enum of C is an int, and others can have a type that they name.  */
    if (repr)
    {
        node_t x = itemof (N (repr)->b, 0);
        type_t to = N (x)->kind == n_name ? typeby (N (x)->a) : 0;

        if (T (to)->kind == t_int && T (to)->bits <= 32 && !T (to)->issigned)
            return to;

        if (N (x)->kind != n_name || strcmp (textof (N (x)->a), "c"))
            fail (N (x)->pos, "`repr` has `c`, or u8, u16 or u32 for an enum");

        return ty_u32;
    }

    each (x, T (t)->numbers) if (x > most) most = x;

    return most < 256 ? ty_u8 : most < 65536 ? ty_u16 : ty_u32;
}

bool
isfat (type_t t)
{
    t = baseof (t);

    if (T (t)->kind != t_ref && T (t)->kind != t_ptr)
        return false;

    uint8_t kind = T (T (t)->of)->kind;

    return isunsized (kind);
}

bool
isscalar (type_t t)
{
    uint8_t kind = T (baseof (t))->kind;

    return kind >= t_bool && kind <= t_fn;
}
