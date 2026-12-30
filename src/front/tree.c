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

/* Return a new tree of KIND, which has no parts yet.  */
static node_t
newnode (uint8_t kind)
{
    static uint8_t sizes[sizeof shapes / sizeof *shapes];

    if (!sizes[n_name])
        for (size_t i = 0; i < sizeof sizes; i++)
            sizes[i] = 2 + strlen (shapes[i]);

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

node_t
copytree (node_t n, uint32_t mark, node_t (*splice) (sym_t, void *), void *data)
{
    if (!n)
        return 0;

    const tree_t *old = N (n);
    const char *shape = shapes[old->kind];
    uint32_t fields[5];

    if (old->kind == n_splice)
        return copytree (splice (old->a, data), 0, splice, data);

    for (uint32_t i = 0; shape[i]; i++)
    {
        uint32_t x = (&old->a)[i];

        if (shape[i] == 'n')
            x = copytree (x, mark, splice, data);
        else if (shape[i] == 'l' && x)
        {
            nums_t copy = { 0 };

            each (y, x) push (&copy, copytree (y, mark, splice, data));

            x = listof (copy.at, copy.n);
            vecdrop (&copy);
        }

        fields[i] = x;
    }

    node_t to = newnode (old->kind);
    tree_t *new = N (to);

    memcpy (new, old, offsetof (tree_t, a));
    memcpy (&new->a, fields, strlen (shape) * sizeof *fields);

    /* Names that come from an argument already know where they are from.  */
    if (mark && (old->kind == n_name || old->kind == n_bind))
        new->mark = mark;

    return to;
}
