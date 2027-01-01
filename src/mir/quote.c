/* quote.c - Runs macros, and what they do with trees.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "mir/code.h"

/* The values for the names of a quotation.  */
struct inserted
{
    const uint32_t *list;
    const struct frame *f;
};

static node_t
insert (node_t name, void *data)
{
    const struct inserted *x = data;

    for (uint32_t i = 2; i < x->list[0]; i += 2)
        if (x->list[i] == name)
            return integer (x->f, x->list[i + 1]);

    return 0;
}

void
quoteof (const struct frame *f, const stmt_t *s, void *to)
{
    const uint32_t *list = f->m->lists.at + s->list;
    struct inserted x = { list, f };
    node_t n = copytree (list[1], running.mark, insert, &x);

    memcpy (to, &n, sizeof n);
}

/* The parts of the tree N that a macro can ask for: its fields or variants, or
   the values of a variant.  */
static list_t
fieldsof (node_t n)
{
    switch (N (n)->kind)
    {
    case n_struct:
    case n_enum:
    case n_fn:
        return N (n)->c;
    case n_variant:
        return N (n)->b;
    case n_items:
    case n_block:
        return partsoftree (n);
    }

    return 0;
}

/* Return the attributes of N, which is an item or a part of one.  */
static list_t
attrsof (node_t n)
{
    const tree_t *x = N (n);

    return x->kind == n_member    ? x->c
           : x->kind == n_variant ? x->d
           : x->kind >= n_fn      ? x->attrs
                                  : 0;
}

void
treeof (const struct frame *f, const stmt_t *s, void *to)
{
    struct
    {
        const char *at;
        uint64_t n;
    } text = { 0 };

    node_t n = 0;
    bool istext = s->op == tr_ident || s->op == tr_text || s->op == tr_error;

    if (istext)
    {
        text.at = (const char *)(uintptr_t)word (f, s->a, 0);
        text.n = word (f, s->a, 1);
    }
    else if (s->op != tr_number)
        n = integer (f, s->a);

    if (!istext && s->op != tr_number && s->op != tr_add && s->op != tr_istext)
    {
        if (!n)
            fail (running.pos, "there is no tree here");

        if (s->op != tr_said && N (n)->kind < n_attr && N (n)->kind != n_items
            && N (n)->kind != n_block)
            fail (running.pos, "this tree is no item, and no part of one");
    }

    const tree_t *x = n ? N (n) : NULL;
    node_t made = 0;

    switch (s->op)
    {
    case tr_error:
        fail (expansions.at[running.mark].pos, "%.*s", (int)text.n, text.at);

    case tr_istext:
        *(bool *)to = x && x->kind == n_text;
        return;

    case tr_said:
        if (x->kind != n_text)
            fail (running.pos, "this tree is no text");

        writeaddress (to, textof (x->a));
        writeword ((char *)to + target.word, lenof (x->a));
        return;

    case tr_text:
        if (s->b)
        {
            /* Two texts become one.  */
            uint64_t more = word (f, s->b, 1);
            char *all = take (text.n + more + 1);

            memcpy (all, text.at, text.n);
            memcpy (all + text.n, (const char *)(uintptr_t)word (f, s->b, 0),
                    more);
            text.at = all;
            text.n += more;
        }

        made = addnode (n_text, 0, running.pos, intern (text.at, text.n), 0, 0,
                        0);
        break;

    case tr_ident:
        if (s->b)
        {
            text.at = print ("%.*s%" PRIu64, (int)text.n, text.at,
                             (uint64_t)integer (f, s->b));
            text.n = strlen (text.at);
        }

        if (!text.n)
            fail (running.pos, "a name has at least one letter");

        for (uint64_t i = 0; i < text.n; i++)
            if (text.at[i] != '_' && !(text.at[i] >= '0' && text.at[i] <= '9')
                && !((text.at[i] | 32) >= 'a' && (text.at[i] | 32) <= 'z'))
                fail (running.pos, "`%.*s` is not a name", (int)text.n,
                      text.at);

        /* It means what it does where the macro is called.  */
        made = addnode (n_name, 0, running.pos, intern (text.at, text.n), 0, 0,
                        expansions.at[running.mark].mark);
        break;

    case tr_number:
        ints.at[ints.n] = integer (f, s->a);
        made = addnode (n_int, 0, running.pos, ints.n++, 0, 0, 0);
        break;

    case tr_add:
    {
        list_t all = concat (partsoftree (n), partsoftree (integer (f, s->b)));

        made = addnode (n_items, 0, x->pos, all, 0, 0, 0);
        break;
    }

    case tr_name:
        if (x->kind < n_attr || x->kind == n_impl || x->kind == n_extern)
            fail (running.pos, "this item has no name");

        writeaddress (to, textof (x->a));
        writeword ((char *)to + target.word, lenof (x->a));
        return;

    case tr_has:
    {
        const char *name = (const char *)(uintptr_t)word (f, s->b, 0);

        *(bool *)to
            = attrof (attrsof (n), intern (name, word (f, s->b, 1))) != 0;
        return;
    }

    case tr_isenum:
        *(bool *)to = x->kind == n_enum;
        return;

    case tr_count:
        writeword (to, countof (fieldsof (n)));
        return;

    case tr_field:
    {
        uint64_t i = integer (f, s->b);
        list_t l = fieldsof (n);

        if (i >= countof (l))
            fail (running.pos, "there is no field %" PRIu64, i);

        made = itemof (l, i);
        break;
    }

    case tr_type:
        if (x->kind == n_member || x->kind == n_param)
            made = x->b;
        else if (x->kind == n_struct || x->kind == n_enum)
        {
            /* The item with the names that it has in <>.  */
            uint32_t names[countof (x->b) + 1];

            each (g, x->b)
                names[i_g] = addnode (n_name, 0, x->pos, N (g)->a, 0, 0, 0);

            made = addnode (n_name, 0, x->pos, x->a,
                            listof (names, countof (x->b)), 0,
                            expansions.at[running.mark].mark);
        }
        else
            fail (running.pos, "this has no type");
        break;
    }

    memcpy (to, &made, sizeof made);
}

__typeof__ (expansions) expansions;

node_t
expand (inst_t i, list_t args, uint32_t pos, uint32_t mark, bool isitem)
{
    const instinfo_t *f = F (i);
    const tree_t *x = N (D (f->decl)->node);
    uint32_t n = countof (x->c), count = countof (args);
    void *at[n + 1];
    node_t *trees = take ((count + 1) * sizeof *trees), result = 0;
    char rest[16];

    if (f->result != ty_tree)
        fail (x->pos, "a macro returns an Expr or Items");

    each (a, args)
        trees[i_a] = a;

    each (p, x->c)
    {
        type_t t = itemof (f->params, i_p);

        /* The last one can take all that are left.  */
        if (t != ty_tree && T (t)->kind == t_ref)
        {
            writeaddress (rest, trees + i_p);
            writeword (rest + target.word, count - i_p);
            at[i_p] = rest;
        }
        else if (t != ty_tree)
            fail (N (p)->pos, "a macro has parameters of the types Expr, Type "
                              "and Item, and [Expr] at the end");
        else
            at[i_p] = trees + i_p;
    }

    if (expansions.n > 1000000)
        fail (pos, "there are too many calls of macros");

    uint32_t before = running.mark;

    expansions.at[expansions.n]
        = (struct expansion){ f->decl, pos, mark, 0, isitem };
    running.mark = expansions.n++;

    trap_t t;

    if (!trapped (&t))
    {
        untrap (&t);
        running.mark = before;
        leave ();
    }

    evaluate (i, at, &result, pos);
    untrap (&t);
    running.mark = before;

    if (!result)
        fail (pos, "this macro returns nothing");

    return result;
}
