/* tree.c - The tables of trees, and copies of them.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"
#include <string.h>

#ifdef __SANITIZE_ADDRESS__
#include <sanitizer/asan_interface.h>
#endif

__typeof__ (nodes) nodes;
__typeof__ (lists) lists;

const char *const signs[]
    = { "+",  "-",   "*",  "/",  "%",  "&",   "|",   "^",  "<<",
        ">>", "==",  "!=", "<",  "<=", ">",   ">=",  "+%", "-%",
        "*%", "<=>", "&&", "||", "!",  "neg", "root" };

/* The fields of each kind of tree, as in `treekinds`.  */
static const char *const shapes[] = { "",
#define x(name, fields) fields,
                                      treekinds (x)
#undef x
};

list_t
listof (const uint32_t *at, uint32_t n)
{
    if (!n)
        return 0;

    list_t l = lists.n;

    lists.at[l] = n;
    memcpy (lists.at + l + 1, at, n * sizeof *at);
    lists.n += n + 1;

    return l;
}

list_t
concat (list_t a, list_t b)
{
    uint32_t n = countof (a) + countof (b);

    if (!n)
        return 0;

    list_t l = lists.n;

    lists.at[l] = n;
    memcpy (&itemof (l, 0), &itemof (a, 0), countof (a) * sizeof (uint32_t));
    memcpy (&itemof (l, countof (a)), &itemof (b, 0),
            countof (b) * sizeof (uint32_t));
    lists.n += n + 1;

    return l;
}

/* How many words each kind of tree takes: two, and one for each field.  */
static const uint8_t sizes[] = { 2,
#define x(name, fields) sizeof fields + 1,
                                 treekinds (x)
#undef x
};

/* Return a new tree of KIND, which has no parts yet.  */
static node_t
newnode (uint8_t kind)
{
    node_t n = nodes.n;

#ifdef __SANITIZE_ADDRESS__
    /* This finds uses of fields that a tree does not have.  */
    n = (n + 7) & ~7u;
    nodes.n = n + 8;
    ASAN_POISON_MEMORY_REGION (nodes.at + n + sizes[kind],
                               (8 - sizes[kind]) * sizeof *nodes.at);
#else
    nodes.n += sizes[kind];
#endif

    return n;
}

node_t
addnode (uint8_t kind, uint8_t op, uint32_t pos, uint32_t a, uint32_t b,
         uint32_t c, uint32_t d)
{
    const uint32_t fields[] = { a, b, c, d };
    node_t n = newnode (kind);
    tree_t *x = N (n);

    x->kind = kind;
    x->op = op;
    x->pos = pos;

    for (uint32_t i = 0; i < 4 && shapes[kind][i]; i++)
        (&x->a)[i] = fields[i];

    return n;
}

/* Copies.  */

/* What a copy needs on its way.  */
struct copier
{
    uint32_t mark;
    node_t (*splice) (node_t, void *);
    void *data;
};

static node_t aspattern (node_t n);

/* Return the trees in L as patterns.  */
static list_t
patterns (list_t l)
{
    list_t all = concat (l, 0);

    each (y, all)
        itemof (all, i_y) = aspattern (y);

    return all;
}

bool
isident (node_t n)
{
    const tree_t *x = N (n);

    return x->kind == n_name && !x->b && !x->c;
}

bool
iswild (node_t n)
{
    const tree_t *x = N (n);

    return n && x->kind == n_name && !x->c && !strcmp (textof (x->a), "_");
}

/* Return N, which stands where a pattern is, as one.  */
static node_t
aspattern (node_t n)
{
    const tree_t *x = n ? N (n) : NULL;

    if (!n)
        return 0;

    if (iswild (n))
        return addnode (n_any, 0, x->pos, 0, 0, 0, 0);

    if (x->kind == n_name)
    {
        if (x->c || x->b)
            return addnode (n_part, 0, x->pos, n, 0, 0, 0);

        return addnode (n_bind, 0, x->pos, x->a, 0, 0, x->mark);
    }

    if (x->kind == n_call)
        return addnode (n_part, 0, x->pos, x->a, patterns (x->b), 0, 0);

    if (x->kind == n_tuple || x->kind == n_array)
        return addnode (x->kind, 0, x->pos, patterns (x->a), 0, 0, 0);

    if (x->kind == n_items)
        return addnode (n_items, 0, x->pos, patterns (x->a), 0, 0, 0);

    if (x->kind == n_bin && x->op == o_or)
    {
        node_t both[] = { aspattern (x->a), aspattern (x->b) };

        return addnode (n_alt, 0, x->pos, listof (both, 2), 0, 0, 0);
    }

    if (x->kind == n_new)
    {
        each (y, x->b)
            N (y)->b = aspattern (N (y)->b);

        return addnode (n_fields, 0, x->pos, x->a, x->b, 0, 0);
    }

    return n;
}

static node_t copy (node_t n, const struct copier *c);

/* Return a copy of the list L for a tree of KIND.  */
static list_t
copylist (list_t l, uint8_t kind, const struct copier *c)
{
    nums_t all = { 0 };

    each (y, l)
    {
        node_t n = copy (y, c);

        /* Trees that belong together take the place of one.  */
        if (!n || N (n)->kind != n_items)
            push (&all, n);
        else
            each (z, N (n)->a)
                push (&all, z);
    }

    if (kind == n_new || kind == n_fields)
        for (uint32_t i = 0; i < all.n; i++)
            if (all.at[i] && N (all.at[i])->kind != n_init)
                fail (N (all.at[i])->pos, "a field is expected here");

    l = listof (all.at, all.n);
    vecdrop (&all);

    return l;
}

static node_t
copy (node_t n, const struct copier *c)
{
    if (!n)
        return 0;

    readlate (n);

    const tree_t *old = N (n);
    const char *shape = shapes[old->kind];
    uint32_t fields[5] = { 0 }, mark = c->mark;

    if (old->kind == n_splice)
    {
        struct copier plain = { 0, c->splice, c->data };

        return copy (c->splice (old->a, c->data), &plain);
    }

    for (uint32_t i = 0; shape[i]; i++)
    {
        uint32_t x = (&old->a)[i];

        if (shape[i] == 'n')
            x = copy (x, c);
        else if (shape[i] == 'l' && x)
            x = copylist (x, old->kind, c);
        else if (shape[i] == 's' && isspliced (x))
        {
            node_t from = c->splice (x & ~(1u << 31), c->data);

            /* They are only collected.  */
            if (!from)
                continue;

            const tree_t *y = N (from);

            if (old->kind == n_bind && !isident (from))
            {
                struct copier plain = { 0, c->splice, c->data };

                return aspattern (copy (from, &plain));
            }

            /* The parts of a tuple have numbers.  */
            if (y->kind == n_int && old->kind == n_field)
            {
                x = symof (print ("%" PRIu64, (uint64_t)ints.at[y->a]));
                fields[i] = x;
                continue;
            }

            if (!isident (from))
                fail (old->pos, "a name is expected here");

            /* It already knows where it is from.  */
            x = y->a;
            mark = 0;
            fields[3] = y->mark;
        }
        else if (shape[i] == 'm')
            x = mark ? mark : c->mark ? fields[3] : x;

        fields[i] = x;
    }

    /* The value of a field is a pattern here.  */
    if (old->kind == n_fields)
        each (y, fields[1])
            if (N (y)->kind == n_init)
                N (y)->b = aspattern (N (y)->b);

    node_t to = newnode (old->kind);
    tree_t *new = N (to);

    memcpy (new, old, offsetof (tree_t, a));
    memcpy (&new->a, fields, (sizes[old->kind] - 2) * sizeof *fields);

    return to;
}

node_t
copytree (node_t n, uint32_t mark, node_t (*splice) (node_t, void *),
          void *data)
{
    struct copier c = { mark, splice, data };

    return copy (n, &c);
}

bool
iscalled (node_t n, const char *text)
{
    const tree_t *x = N (n);

    return x->kind == n_name && !x->c && !strcmp (textof (x->a), text);
}

bool
anypart (node_t n, bool (*is) (node_t, void *), void *data)
{
    const tree_t *x = N (n);
    const char *shape = shapes[x->kind];

    for (uint32_t i = 0; shape[i]; i++)
    {
        uint32_t part = (&x->a)[i];

        if (shape[i] == 'n' && part && is (part, data))
            return true;

        if (shape[i] == 'l')
            each (y, part)
                if (y && is (y, data))
                    return true;
    }

    return false;
}

list_t
partsoftree (node_t n)
{
    const tree_t *x = N (n);

    if (x->kind == n_items)
        return x->a;

    /* `quote {}` is nothing.  */
    if (x->kind == n_block && !x->b && !countof (x->a) && !countof (x->c))
        return 0;

    return listof (&n, 1);
}
