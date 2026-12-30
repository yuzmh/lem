// Builds, walks and frees binary trees: one allocation for each node.
#include <stdint.h>
#include <stdlib.h>

typedef struct node
{
    struct node *left, *right;
} node;

static node *
build (int depth)
{
    node *n = malloc (sizeof *n);

    if (!n)
        abort ();

    n->left = depth > 0 ? build (depth - 1) : NULL;
    n->right = depth > 0 ? build (depth - 1) : NULL;

    return n;
}

static uint64_t
count (const node *n)
{
    return n ? 1 + count (n->left) + count (n->right) : 0;
}

static void
drop (node *n)
{
    if (!n)
        return;

    drop (n->left);
    drop (n->right);
    free (n);
}

int
main (void)
{
    uint64_t all = 0;
    node *kept = build (16);

    for (int i = 0; i < 100; i++)
    {
        node *t = build (15);

        all += count (t);
        drop (t);
    }

    all += count (kept);
    drop (kept);

    return all != 6684571;
}
