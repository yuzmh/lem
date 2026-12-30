/* tree.c - The tables of trees, and copies of them.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "lem.h"
#include <string.h>

__typeof__ (nodes) nodes;
__typeof__ (lists) lists;

/* The fields of each kind of tree, as in `treekinds`.  */
static const char *const shapes[] = { "____",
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

node_t
addnode (uint8_t kind, uint8_t op, uint32_t pos, uint32_t a, uint32_t b,
         uint32_t c, uint32_t d)
{
    nodes.at[nodes.n] = (tree_t){
        .kind = kind, .op = op, .pos = pos, .a = a, .b = b, .c = c, .d = d
    };

    return nodes.n++;
}

/* Copies.  */

node_t
copytree (node_t n, uint32_t mark, node_t (*splice) (sym_t, void *), void *data)
{
    if (!n)
        return 0;

    tree_t t = *N (n);
    uint32_t *fields[] = { &t.a, &t.b, &t.c, &t.d };

    if (t.kind == n_splice)
        return copytree (splice (t.a, data), 0, splice, data);

    /* Names that come from an argument already know where they are from.  */
    if (mark && (t.kind == n_name || t.kind == n_bind))
        t.extra = mark;

    for (int i = 0; i < 4; i++)
    {
        char shape = shapes[t.kind][i];

        if (shape == 'n')
            *fields[i] = copytree (*fields[i], mark, splice, data);
        else if (shape == 'l' && *fields[i])
        {
            nums_t copy = { 0 };

            each (x, *fields[i]) push (&copy, copytree (x, mark, splice, data));

            *fields[i] = listof (copy.at, copy.n);
            __builtin_free (copy.at);
        }
    }

    nodes.at[nodes.n] = t;

    return nodes.n++;
}
